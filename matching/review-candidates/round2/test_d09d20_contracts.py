"""Source-bound synthetic tests for D09/D20; loads only the named C++ source files."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess
import tempfile


def section(path, start, end):
    text = path.read_text(encoding="utf-8")
    i = text.index(start)
    return text[i:text.index(end, i)]


def lexical(root, candidate):
    path = root / "matching/lang_cgs/model.cpp"
    start = ("template <class T> static inline void releaseLexicalArray"
             if candidate else "int Lexical::reset(const char *text)")
    text = section(path, start, "// Buffer released during compiler file-input cleanup.")
    # Identical fixture instrumentation in both copies: inject allocation failure
    # explicitly, without presuming a real host new[] failure convention.
    text = text.replace("new char[length + 1]", "synthetic_allocate<char>(length + 1)")
    text = text.replace("new char *[length + 1]", "synthetic_allocate<char *>(length + 1)")
    for name in ("source", "buffer", "positions", "storage"):
        text = text.replace(f"delete[] {name};", f"synthetic_delete({name});")
    return text


LEX_DECL = r'''
using std::strlen;
using std::strcpy;
using ::synthetic_allocate;
using ::synthetic_delete;
struct Lexical {
    char *source = nullptr, *cursor = nullptr;
    char **positions = nullptr;
    int length = 0, field18 = 0, field1c = 0;
    char *buffer = nullptr;
    int reset(const char*);
};
'''

ENC_DECL = r'''
using ::strcpy_s;
using ::ucnv_convert_71;
struct TranscoderAPI {
    int convert(const char *, int, char *, int, int, int);
};
'''

PREAMBLE = r'''
#include <array>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <new>
#include <string>
#include <tuple>
#include <vector>

static int alloc_calls, fail_at;
static std::array<const void*,3> observed;
static std::vector<int> released;
template <class T> T *synthetic_allocate(std::size_t count) {
    if (++alloc_calls == fail_at)
        return nullptr;
    return new T[count];
}
template <class T> void synthetic_delete(T *p) {
    for (int i=0; i<3; ++i)
        if (observed[i] == p)
            released.push_back(i);
    delete[] p;
}

struct EncodingTrace {
    std::vector<const char*> constants;
    std::string dst, src;
    int calls=0, capacity=0, length=0, status=0;
    std::ptrdiff_t offset=0;
    bool operator==(const EncodingTrace& right) const {
        return std::tie(dst,src,calls,capacity,length,status,offset) ==
               std::tie(right.dst,right.src,right.calls,right.capacity,right.length,right.status,right.offset);
    }
};
static EncodingTrace trace;
static int copy_fail_at;
static const char *input_base;
int strcpy_s(char *name, unsigned size, const char *encoding) {
    trace.constants.push_back(encoding);
    assert(size == 64);
    if (int(trace.constants.size()) == copy_fail_at)
        return 7;
    std::strcpy(name, encoding);
    return 0;
}
int ucnv_convert_71(const char *dst, const char *src, char *, int capacity,
                    const char *text, int length, int *status) {
    ++trace.calls;
    trace.dst=dst; trace.src=src;
    trace.capacity=capacity; trace.length=length; trace.status=*status;
    trace.offset=text-input_base;
    return 314;
}
'''

HARNESS = r'''
struct LexResult {
    int result, length, field18, field1c, allocations;
    bool source, positions, buffer, cursor_at_source, zero_positions;
    std::string text;
    std::vector<int> released_order;
    bool operator==(const LexResult& rhs) const {
        return std::tie(result,length,field18,field1c,allocations,source,positions,buffer,cursor_at_source,
                        zero_positions,text,released_order) ==
               std::tie(rhs.result,rhs.length,rhs.field18,rhs.field1c,rhs.allocations,rhs.source,rhs.positions,
                        rhs.buffer,rhs.cursor_at_source,rhs.zero_positions,rhs.text,rhs.released_order);
    }
};
template <class Lexical> LexResult check_lexical(const char *text, int failure) {
    Lexical lex;
    lex.source = new char[4]; std::strcpy(lex.source,"old");
    lex.buffer = new char[4];
    lex.positions = new char*[4];
    lex.cursor = lex.source+1;
    lex.length=3; lex.field18=2; lex.field1c=1;
    observed={lex.source,lex.buffer,lex.positions};
    released.clear(); alloc_calls=0; fail_at=failure;
    int result=lex.reset(text);
    bool zero=true;
    if (lex.positions)
        for (int i=0; i<lex.length+1; ++i) zero &= lex.positions[i] == nullptr;
    LexResult out{result,lex.length,lex.field18,lex.field1c,alloc_calls,
                  bool(lex.source),bool(lex.positions),bool(lex.buffer),lex.cursor==lex.source,zero,
                  (lex.source && lex.cursor) ? lex.source : "",released};
    observed={}; fail_at=0; lex.reset(nullptr);
    return out;
}

static const char *old_dst[]={OldEncoding::copyDstAscii,OldEncoding::copyDstSjis,OldEncoding::copyDstUtf8,
    OldEncoding::copyDstUtf16,OldEncoding::copyDstUtf16Be,OldEncoding::copyDstEuc,OldEncoding::copyDstJis};
static const char *old_src[]={OldEncoding::copySrcAscii,OldEncoding::copySrcSjis,OldEncoding::copySrcUtf8,
    OldEncoding::copySrcUtf16,OldEncoding::copySrcUtf16Be,OldEncoding::copySrcEuc,OldEncoding::copySrcJis};
static const char *new_dst[]={NewEncoding::copyDstAscii,NewEncoding::copyDstSjis,NewEncoding::copyDstUtf8,
    NewEncoding::copyDstUtf16,NewEncoding::copyDstUtf16Be,NewEncoding::copyDstEuc,NewEncoding::copyDstJis};
static const char *new_src[]={NewEncoding::copySrcAscii,NewEncoding::copySrcSjis,NewEncoding::copySrcUtf8,
    NewEncoding::copySrcUtf16,NewEncoding::copySrcUtf16Be,NewEncoding::copySrcEuc,NewEncoding::copySrcJis};
int main() {
    const char *texts[]={nullptr,"","abc"};
    int lexical_cases=0;
    for (const char *text : texts) for (int failure : {0,1,2}) {
        auto old=check_lexical<OldLexical::Lexical>(text,failure);
        auto candidate=check_lexical<NewLexical::Lexical>(text,failure);
        assert(old==candidate && (old.released_order==std::vector<int>{0,1,2}));
        if (text && *text && failure==2) {
            assert(old.result!=0 && old.source && !old.positions && old.cursor_at_source);
        } else if (text && *text && failure==1) {
            assert(old.result!=0 && !old.source && !old.positions);
        } else {
            assert(old.result==0 && old.zero_positions);
        }
        ++lexical_cases;
    }
    assert(lexical_cases==9);
    const char with_bom[]={char(0xef),char(0xbb),char(0xbf),'x','y',0};
    const char without_bom[]="plain";
    const char prefix_only_mismatch[]={char(0xef),char(0xbb),'x','y',0};
    int codes[]={0,932,65001,1200,1201,20932,50220,-55};
    int cases=0;
    OldEncoding::TranscoderAPI old_api;
    NewEncoding::TranscoderAPI new_api;
    for (int i=0; i<8; ++i) for (int j=0; j<8; ++j)
        for (const char *text : {with_bom,without_bom,prefix_only_mismatch})
            for (int length : {-1,3,5}) for (int failure : {0,1,2}) {
                input_base=text; copy_fail_at=failure;
                char output[12]={};
                trace={}; int a=old_api.convert(text,length,output,sizeof(output),codes[i],codes[j]);
                auto old=trace;
                trace={}; int b=new_api.convert(text,length,output,sizeof(output),codes[i],codes[j]);
                auto candidate=trace;
                assert(a==b && old==candidate);
                std::vector<const char *> expected_old,expected_new;
                if(i<7){ expected_old.push_back(old_dst[i]); expected_new.push_back(new_dst[i]); }
                if(i<7 && j<7){ expected_old.push_back(old_src[j]); expected_new.push_back(new_src[j]); }
                assert(old.constants==expected_old && candidate.constants==expected_new);
                if(i<7 && j<7) {
                    assert(a==314 && old.calls==1 && old.status==0 && old.length==length);
                    assert(old.offset==(text==with_bom && codes[j]==65001 ? 3 : 0));
                } else assert(a==0 && old.calls==0);
                ++cases;
            }
    assert(cases==1728);
}
'''


def main():
    parser = ArgumentParser()
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--compiler", default="c++")
    args = parser.parse_args()
    parts = [PREAMBLE]
    for root, name, candidate in ((args.baseline, "Old", False), (args.candidate, "New", True)):
        parts.extend([f"namespace {name}Lexical {{", LEX_DECL, lexical(root, candidate), "}"])
        encoding = section(root / "matching/transcoder_icu/model.cpp",
                           "extern const char copyDstAscii[]", "extern const char moduleName[]")
        parts.extend([f"namespace {name}Encoding {{", ENC_DECL, encoding, "}"])
    parts.append(HARNESS)
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "source_bound.cpp"
        executable = Path(tmp) / "source_bound"
        source.write_text("\n".join(parts), encoding="utf-8")
        subprocess.run([args.compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-pedantic",
                        str(source), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True)
    print("PASS: 9 injected lexical cases, 1728 stub transcoder cases")


if __name__ == "__main__":
    main()
