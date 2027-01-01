"""Source-bound differential for shared random registration; no game or original input."""
import ast
from argparse import ArgumentParser
from pathlib import Path
import subprocess
import tempfile
import tomllib


def registration(path):
    source = path.read_text(encoding="utf-8")
    start = source.index("static void addMethod")
    end = source.index("} } // namespace AVS::Random" if "/linked/" in path.as_posix()
                       else "} // namespace avs", start)
    # The synthetic variants must coexist in one translation unit. Only remove
    # their public linkage/annotation in the fixture; function bodies are exact.
    return source[start:end].replace('extern "C" __declspec(noinline) int __cdecl ', "int ")


def verify_input_route(candidate):
    root = candidate / "matching"
    with (root / "random/module.toml").open("rb") as file:
        assert tomllib.load(file)["ltcg"]["headers"].count("script_registration.hpp") == 1
    with (root / "random/linked/link.toml").open("rb") as file:
        assert tomllib.load(file)["inputs"].count("script_registration.hpp") == 1
    tree = ast.parse((root / "link_avs.py").read_text(encoding="utf-8"))
    function = next(node for node in tree.body if isinstance(node, ast.FunctionDef)
                    and node.name == "input_path")
    namespace = {"relative_input": Path, "SHARED_SOURCES": {"system": {"model.cpp"}}}
    exec(compile(ast.Module(body=[function], type_ignores=[]), "<synthetic source routing>", "exec"),
         namespace)
    source = Path("sample/random/linked")
    route = namespace["input_path"]
    assert route(source, "random", "script_registration.hpp") == source.parent / "script_registration.hpp"
    assert route(source, "random", "script.cpp") == source / "script.cpp"
    assert route(Path("sample/system/linked"), "system", "model.cpp") == Path("sample/system/model.cpp")


PRELUDE = r'''
#include <cassert>
#include <map>
#include <string>
#include <tuple>
#include <vector>

using Vm=int;
using Callback=int (*)(Vm);
int constructCallback(Vm) { return 1; }
int seedCallback(Vm) { return 2; }
int nextCallback(Vm) { return 3; }
struct ScriptObject { int id=0; };
struct Host;
struct State {
    std::vector<std::string> trace;
    std::vector<int> stack;
    std::map<int,int> refs;
    int steps=0, fail_at=0, switch_at=0, next_id=1;
    Host **current=nullptr;
    Host *alternate=nullptr;
    bool record(int service,const std::string& operation) {
        trace.push_back(std::to_string(service)+":"+operation);
        ++steps;
        if(steps==switch_at) *current=alternate;
        return steps==fail_at;
    }
    void take(int count) {
        for(int i=0;i<count && !stack.empty();++i) stack.pop_back();
    }
};
struct Host {
    State *state;
    int id;
    bool record(const std::string& name) { return state->record(id,name); }
    Vm vm() { record("vm"); return 7; }
    void pushRoot(Vm vm) { record("root:"+std::to_string(vm)); state->stack.push_back(10); }
    void pushConstants(Vm vm) { record("constants:"+std::to_string(vm)); state->stack.push_back(11); }
    void pushString(Vm vm,const char* name,int length) {
        record("string:"+std::to_string(vm)+":"+name+":"+std::to_string(length)); state->stack.push_back(20);
    }
    void closure(Vm vm,Callback f,unsigned captures) {
        int kind=f==constructCallback?1:f==seedCallback?2:f==nextCallback?3:0;
        record("closure:"+std::to_string(vm)+":"+std::to_string(kind)+":"+std::to_string(captures));
        state->stack.push_back(kind);
    }
    int newSlot(Vm,int index,int flags) {
        if(record("slot:"+std::to_string(index)+":"+std::to_string(flags))) return -1;
        state->take(2); return 0;
    }
    void pushInteger(Vm,unsigned value) {
        record("integer:"+std::to_string(value)); state->stack.push_back(int(value)+100);
    }
    int set(Vm,int index) {
        if(record("set:"+std::to_string(index))) return -1;
        state->take(2); return 0;
    }
    void pop(Vm,int count) { record("pop:"+std::to_string(count)); state->take(count); }
    int newClass(Vm,int flags) {
        if(record("class:"+std::to_string(flags))) return -1;
        state->stack.push_back(1000+state->next_id++); return 0;
    }
    int getObject(Vm,int index,ScriptObject* object) {
        if(record("get:"+std::to_string(index))) return -1;
        object->id=state->stack.empty()?0:state->stack.back(); return 0;
    }
    void addRef(Vm,ScriptObject* object) {
        record("retain:"+std::to_string(object->id));
        if(object->id) ++state->refs[object->id];
    }
};
struct Result {
    int first,second,held;
    std::vector<std::string> trace;
    std::vector<int> stack;
    std::map<int,int> refs;
    bool operator==(const Result& right) const {
        return std::tie(first,second,held,trace,stack,refs)==
               std::tie(right.first,right.second,right.held,right.trace,right.stack,right.refs);
    }
};
Result run(Host *&script,ScriptObject& object,int(*bind)(),int failure,int switching) {
    State state;
    Host one{&state,1},two{&state,2};
    state.current=&script; state.alternate=&two; state.fail_at=failure; state.switch_at=switching;
    script=&one; object={};
    int first=bind(), second=bind();
    Result result{first,second,object.id,state.trace,state.stack,state.refs};
    script=nullptr; object={};
    return result;
}
'''

STANDALONE = r'''
using ::Vm; using ::Callback; using ::constructCallback; using ::seedCallback; using ::nextCallback;
Host *script=nullptr;
ScriptObject scriptClass;
const char *creatorName="create", *seedName="seed", *nextName="next", *callName="call";
const char *standardName="standard", *mtName="mt";
'''
LINKED = r'''
using ::Vm; using ::Callback; using ::constructCallback; using ::seedCallback; using ::nextCallback;
Host *script=nullptr;
struct Services { ScriptObject scriptClass; } services;
struct Labels { const char *creatorName,*seedName,*nextName,*callName,*standardName,*mtName; };
const Labels labels{"create","seed","next","call","standard","mt"};
'''
MAIN = r'''
int main() {
    int cases=0;
    for(int failure=0;failure<=60;++failure) for(int switching=0;switching<=60;++switching) {
        auto a=run(OldStandalone::script,OldStandalone::scriptClass,OldStandalone::bindScript,failure,switching);
        auto b=run(NewStandalone::script,NewStandalone::scriptClass,NewStandalone::bindScript,failure,switching);
        assert(a==b);
        auto c=run(OldLinked::script,OldLinked::services.scriptClass,OldLinked::bindScript,failure,switching);
        auto d=run(NewLinked::script,NewLinked::services.scriptClass,NewLinked::bindScript,failure,switching);
        assert(c==d && a==c);
        cases+=2;
    }
    assert(cases==7442);
}
'''


def main():
    parser = ArgumentParser()
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--compiler", default="c++")
    args = parser.parse_args()
    header = args.candidate / "matching/random/script_registration.hpp"
    parts = [PRELUDE]
    if header.exists():
        verify_input_route(args.candidate)
        parts.append(header.read_text(encoding="utf-8").replace("#pragma once\n", "", 1))
    for root, prefix in ((args.baseline,"Old"), (args.candidate,"New")):
        for path, suffix, declarations in (
            ("matching/random/script.cpp","Standalone",STANDALONE),
            ("matching/random/linked/script.cpp","Linked",LINKED),
        ):
            parts.extend([f"namespace {prefix}{suffix} {{", declarations, registration(root / path), "}"])
    parts.append(MAIN)
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "registration.cpp"
        executable = Path(tmp) / "registration"
        source.write_text("\n".join(parts), encoding="utf-8")
        subprocess.run([args.compiler,"-std=c++17","-O2","-Wall","-Wextra","-pedantic",
                        str(source),"-o",str(executable)],check=True)
        subprocess.run([str(executable)],check=True)
    print("PASS: 7442 paired synthetic registration traces (each twice); input route checked if shared")


if __name__=="__main__":
    main()
