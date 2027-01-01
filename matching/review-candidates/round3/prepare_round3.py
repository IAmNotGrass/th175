"""Build individual candidate files from known public source; never alters the input.
Call: python3 prepare_round3.py NAME PUBLIC_WORKTREE OUTPUT
The output must not exist. Review and historically verify each before applying.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import re

def one(source, old, new):
    assert source.count(old) == 1, old[:80]
    return source.replace(old, new, 1)

def audio(old, mode):
    counter = b"    auto counter = reinterpret_cast<volatile long *>(reinterpret_cast<unsigned>(this) + sizeof(void *));\n"
    if mode == "release":
        anchor = b'extern "C" int __stdcall avs_release_instance() {'
        helper = b"inline void releaseAndClear(Service *&service) {\n    if (service) {\n        service->release();\n        service = nullptr;\n    }\n}\n"
        old = one(old, anchor, helper + anchor)
        for name in (b"xaAc0", b"xaAac", b"xaAa4", b"xaAa0", b"xaA98"):
            block = b"    if (" + name + b") {\n        " + name + b"->release();\n        " + name + b" = nullptr;\n    }\n"
            old = one(old, block, b"    releaseAndClear(" + name + b");\n")
        return old
    for name in (b"AudioAPI", b"OGG"):
        if mode.startswith(name.decode()) or mode.startswith("both"):
            marker = b"    if (_InterlockedDecrement(counter))\n        return references;\n    " + name + b" *self"
            change = marker if not mode.endswith("direct") else marker.replace(b"(counter)", b"(&references)")
            old = one(old, counter + marker, (b"" if mode.endswith("direct") else b"    auto counter = &references;\n") + change)
    return old

def vspace(old):
    loop = b"    while (index < list->count) {\n        if (hasContact(list->items[index]))\n            break;\n        ++index;\n    }\n"
    assert old.count(loop) == 2
    old = old.replace(loop, b"    index = findNextLiveContact(list, index);\n")
    anchor = b"int __cdecl nextiCallback(void *context) {"
    helper = b"inline int findNextLiveContact(ContactList *list, int index) {\n" + loop + b"    return index;\n}\n"
    return one(old, anchor, helper + anchor)

def capture(old):
    helper = b"""__forceinline void captureCallback(GameObjectSq &owner, unsigned index, const char *name, const char *fallback) {
    script->pushString(owner.vm, name, -1);
    if (script->getSlot(owner.vm, -2) < 0) {
        script->pushString(owner.vm, fallback, -1);
        script->pushClosure(owner.vm, emptyCallback, 0);
        script->newSlot(owner.vm, -3, 0);
    } else {
        script->getObject(owner.vm, -1, &owner.callbacks[index]);
        script->popCount(owner.vm, 1);
    }
}
"""
    body = b"\n".join(helper.splitlines()[1:-1]) + b"\n"
    for n in range(7):
        i = str(n).encode()
        original = body.replace(b"owner.vm", b"vm").replace(b"owner.callbacks[index]", b"callbacks[" + i + b"]")
        original = re.sub(rb"\bname\b", b"labels.captureName" + i, original)
        original = re.sub(rb"\bfallback\b", b"labels.fallbackName" + i, original)
        old = one(old, original, b"    captureCallback(*this, " + i + b", labels.captureName" + i + b", labels.fallbackName" + i + b");\n")
    anchor = b"int GameObjectSq::capture()"
    return one(old, anchor, helper + anchor)

def texture(old):
    helper = b"""__forceinline void bindCallback(Vm vm, const char *name, Callback cb)
{
    services.script->pushString(vm, name, -1);
    services.script->closure(vm, cb, 0);
    services.script->newSlot(vm, -3, 0);
}

"""
    for name, cb in ((b"createName",b"constructCallback"),(b"getName",b"getCallback"),(b"stepName",b"stepCallback")):
        original = b"        services.script->pushString(vm, labels." + name + b", -1);\n        services.script->closure(vm, " + cb + b", 0);\n        services.script->newSlot(vm, -3, 0);\n"
        old = one(old, original, b"        bindCallback(vm, labels." + name + b", " + cb + b");\n")
    anchor = b"Api *instance;\n"
    return one(old, anchor, anchor + helper)

def composition(old):
    helper = b"""// Preserve the common host-call sequence; failure cleanup and ownership still require review.
__forceinline void pushScriptInstanceWithReleaseHook(void *vm, const ScriptObject &classHandle,
                                                    void *object, int(__cdecl *releaseHook)(void *)) {
    squirrel->pushObject(vm, classHandle);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, object);
    squirrel->setReleaseHook(vm, -1, releaseHook);
}

"""
    anchor=b"int __cdecl releaseScriptObject(void *p) {"
    pattern=rb"(?m)^(?P<ind> +)squirrel->pushObject\(vm, (?P<cls>\w+Class)\);\n(?P=ind)squirrel->createInstance\(vm, -1\);\n(?P=ind)squirrel->remove\(vm, -2\);\n(?P=ind)squirrel->setInstance\(vm, -1, (?P<native>\w+)\);\n(?P=ind)squirrel->setReleaseHook\(vm, -1, (?P<hook>\w+)\);\n"
    output,n=re.subn(pattern,rb"\g<ind>pushScriptInstanceWithReleaseHook(vm, \g<cls>, \g<native>, \g<hook>);\n",one(old,anchor,helper+anchor))
    assert n == 8
    return output

def csv(old):
    anchor = b'extern "C" int __cdecl insert_cell(void *vm) {'
    assert old.count(anchor) == 1
    lines = [
        "// Keep the arity-specific validation and argument order identical across the six mutations.",
        "#define CSV_MUTATE_ONE(callback, method)",
        '    extern "C" int __cdecl callback(void *vm) {',
        "        Csv *p_csv = nullptr;",
        "        squirrel->getInstance(vm, 1, reinterpret_cast<void **>(&p_csv), nullptr);",
        "        if (!p_csv)",
        '            return squirrel->throwError(vm, "invalid instance");',
        "        int count = squirrel->getTop(vm) - 1;",
        "        if (count != 1)",
        "            return squirrel->throwError(vm, argumentError);",
        "        int position = -1;",
        "        squirrel->getInteger(vm, 2, &position);",
        "        p_csv->method(position);",
        "        return 0;",
        "    }",
    ]
    next_lines=lines[1:9].copy()
    next_lines[0]="#define CSV_MUTATE_TWO(callback, method)"
    next_lines[-1]="        if (count != 2)"
    next_lines+=["            return squirrel->throwError(vm, argumentError);","        int x = -1;","        squirrel->getInteger(vm, 2, &x);","        int y = -1;","        squirrel->getInteger(vm, 3, &y);","        p_csv->method(x, y);","        return 0;","    }"]
    def macro(seq): return " \\\n".join(seq)
    end="\n".join(["CSV_MUTATE_TWO(insert_cell, insertCell)","CSV_MUTATE_ONE(insert_column, insertColumn)","CSV_MUTATE_ONE(insert_row, insertRow)","CSV_MUTATE_TWO(delete_cell, deleteCell)","CSV_MUTATE_ONE(delete_column, deleteColumn)","CSV_MUTATE_ONE(delete_row, deleteRow)","#undef CSV_MUTATE_TWO","#undef CSV_MUTATE_ONE",""])
    return old[:old.index(anchor)] + (lines[0]+"\n"+macro(lines[1:])+"\n\n"+macro(next_lines)+"\n\n"+end).encode()

CASES={
  "vspace": ("matching/vspace/bindings.hpp","42db825941972ce950b66d6369c96eadd9d61f58764022ba071408ed49eb0b44","e806752fb61b3015e7b0138e7b68d6a344d6c2622d361547f2bfe563e8e51644",vspace),
  "capture": ("matching/gameobject/model.cpp","2fa0d1138c602efef4d3be2771b9f7c7637e67a444ed09e088baba686c5d9cef","0e75e0d614379aa5fd4aeed6cebe0cbd1fdbe0bf6467903c341e6aec4f0a59bd",capture),
  "texture": ("matching/dynamictexture/linked/model.cpp","08d80b8f7bcdf668eefa6afbe48f16c2e812e5b440f55d7b4eb630863e8f85b9","52f09b98f216213f7fba717c87cd4c3a1321507dc738de6f0d730f55422cce90",texture),
  "composition": ("matching/composition/model.cpp","e292576f19d744a291499b34431582b0220cac6af1fbb1a158dea07e4e08c105","40838bc10db9c7114f9c7f41310d326b3d9b014c584371aacc71e764a1f305f3",composition),
  "csv": ("matching/fileparser_sq/mutations.cpp","7547686e7d4de3141b3f388556507b485464edb1011ee79ff4d6ef826b870914","fc1b15b079dd0da4612893d224fb268df444150f2a78892d196546496482b394",csv),
}
AUDIO_HASHES={"baseline":"3acc07c5f1d5a3306faa8e471973a373d3c6348e380507e6100adb95261511be","AudioAPI":"2d59c22fabcd64da6ecff2304ad2bc7255f79fd37781cbc85e836e3f3cd34414","OGG":"3b07e317d7aee84c832cca78d34fb86fe1ace257b31ef97849c281dfde3b17ac","both":"a90244d5af3465c1c32653efe379ce1d9e28169d564feb0bfc5465995eba6889","release":"265c1c50e855fcc23b3c8774da8862e0eefa2be4961d4d405ccdea37a7a27efb","AudioAPI-direct":"aaee5106a0a8fd00c9a7b7a9ff3385555114ff44242f7520a24df79bd0d9b8c0","OGG-direct":"f1fe132adbc23c2926dcb2f535772ba039d2b7e9a10df10f54b1bba65c9d697b","both-direct":"d1b187ac013c37d49727be0f1b0ca6d1059e76555a04636ad31dc30659b29a74"}
for k,h in AUDIO_HASHES.items():
    if k!="baseline":
        CASES["audio-"+k]=("matching/audio_xa2/model.cpp",AUDIO_HASHES["baseline"],h,lambda b, k=k:audio(b,k))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("name",choices=sorted(CASES))
    p.add_argument("root",type=Path)
    p.add_argument("output",type=Path)
    args=p.parse_args()
    path,old_hash,new_hash,transform=CASES[args.name]
    data=(args.root/path).read_bytes()
    assert sha256(data).hexdigest()==old_hash, "wrong base"
    new=transform(data)
    assert sha256(new).hexdigest()==new_hash, "wrong candidate"
    with args.output.open("xb") as out: out.write(new)
    print(path, old_hash, new_hash)

if __name__=="__main__": main()
