"""Normal first-character offset records, using the actual public candidate method."""
from pathlib import Path
import subprocess
import sys
import tempfile

cache, header = (Path(path).read_text() for path in sys.argv[1:3])
begin = cache.index("struct GlyphOffset {")
end = cache.index("extern IUnknown *transcoderService;", begin)
offsets = cache[begin:end]
begin = end
end = cache.index("using GlyphQueue", begin)
method = cache[begin:end]
start = header.index("namespace AVS {")
interface = header[start:].replace('static_assert(sizeof(TranscoderAPI) == 8, "x86");', '')
prefix = r"""
#include <cassert>
#include <map>
#include <new>
#include <cstring>
#define __stdcall
#define __forceinline inline
struct Id {};
struct IUnknown {
    virtual int query(const Id &,void **)=0;
    virtual unsigned retain()=0;
    virtual unsigned release()=0;
};
"""
pre_offsets = r"""
namespace AVS { namespace Composition {
struct MirrorOffset { unsigned code; int length; float x,y; };
struct TextOffsets {
    alignas(std::map<unsigned,MirrorOffset>) unsigned char storage[sizeof(std::map<unsigned,MirrorOffset>)];
    TextOffsets();
    ~TextOffsets() noexcept;
};
struct State {
    int codePage;
    TextOffsets offsets;
};
struct Textbox { State *state; int setCharacterOffset(const char *,float,float); };
"""
# The public class is copied unmodified except its x86-size assertion in this host mock.
# The map storage in the mock intentionally uses host size/alignment.
suffix = r"""
IUnknown *transcoderService;
} }
using AVS::Transcoder::TranscoderAPI;
int TranscoderAPI::query(const Id &,void **) { return 0; }
unsigned TranscoderAPI::retain() { return 1; }
unsigned TranscoderAPI::release() { return 1; }
int TranscoderAPI::measure(const char *,int,int,int) { assert(false); return 0; }
int TranscoderAPI::convert(const char *,int,char *,int,int,int) { assert(false); return 0; }
int TranscoderAPI::detectEncoding(const unsigned char *,int) { assert(false); return 0; }
const unsigned char *TranscoderAPI::nextChar(const unsigned char *,int) { assert(false); return nullptr; }
bool TranscoderAPI::hasBom(const unsigned char *) { assert(false); return false; }

struct Mock : TranscoderAPI {
    const unsigned char *expected=nullptr;
    int codePage=0, length=0, calls=0;
    const unsigned char *nextChar(const unsigned char *first,int cp) override {
        assert(first==expected && cp==codePage);
        ++calls;
        return first+length;
    }
};
using namespace AVS::Composition;
void expect(Textbox &box,Mock &mock,const char *word,int cp,int length,unsigned code,float x,float y,bool fresh) {
    auto &map=offsetMap(box.state->offsets);
    auto count=map.size();
    box.state->codePage=cp;
    mock.expected=reinterpret_cast<const unsigned char *>(word);
    mock.codePage=cp;
    mock.length=length;
    const auto oldCalls=mock.calls;
    assert(box.setCharacterOffset(word,x,y)==0);
    assert(mock.calls==oldCalls+1);
    assert(map.size()==count+(fresh?1:0));
    const auto &record=map.at(code);
    assert(record.code==code && record.length==length && record.x==x && record.y==y);
}
int main() {
    State state{};
    Textbox box{&state};
    Mock mock;
    transcoderService=&mock;
    expect(box,mock,"A-tail",65001,1,0x41,1.25f,-2,true);
    expect(box,mock,"\xc3\xa9" "-tail",65001,2,0xa9c3,-3,4,true);
    expect(box,mock,"\xe4\xb8\xad" "-tail",65001,3,0xadb8e4,0,0,true);
    expect(box,mock,"\xf0\x9f\x8c\x9f" "-tail",65001,4,0x9f8c9ff0,0.25f,6,true);
    expect(box,mock,"\x82\xa0" "-tail",932,2,0xa082,7,8,true);
    expect(box,mock,"A-other",932,1,0x41,-1,-2,false);
    expect(box,mock,"\xe4\xb8\xad" "-other",65001,3,0xadb8e4,9.5f,-0.5f,false);
    assert(offsetMap(state.offsets).at(0xa9c3).x==-3);
    assert(offsetMap(state.offsets).at(0x9f8c9ff0).y==6);
    assert(offsetMap(state.offsets).at(0xa082).length==2);
    assert(offsetMap(state.offsets).size()==5 && mock.calls==7);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    source = path / "mock.cpp"
    source.write_text(prefix + interface + pre_offsets + offsets + method + suffix)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(source),"-o",str(path/"mock")],check=True)
    subprocess.run([str(path/"mock")],check=True)
print("7 normal first-character operations and retained records pass")
