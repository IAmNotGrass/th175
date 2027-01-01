"""Ordinary two-phase FrameSet serialization, including distinct stage identifiers."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

model, header = (Path(path).read_text() for path in sys.argv[1:3])
first = model.index("#pragma pack(push, 1)", model.index("// Nesting in other serialized records"))
last = model.index("int FrameSet::slot14(", first)
wire_header = model[first:last]
first = last
last = model.index("} // namespace Composition", first)
method = model[first:last]
ids = "\n".join(re.search(r"extern const Id " + name + r" = [^;]+;", model)[0]
                for name in ("frameResourceId", "frameSetId"))
first = header.index("struct FrameSetState {")
last = header.index("struct FrameSet :", first)
state = header[first:last].replace("KeyframeCollection *frames;", "unsigned frames;")
# The only erased pointer in the mock is represented as one x86 word; this
# avoids a host x64 pointer growing the public serialized state-size query.
prefix = r"""
#include <cassert>
#include <cstring>
#include <cstdint>
#include <new>
#include <string>
#include <vector>
struct Id { unsigned words[4]; };
"""
mock = r"""
struct FrameSet { FrameSetState *state; int slot14(void *,unsigned); };
FrameSetState *current=nullptr;
unsigned char *output=nullptr;
std::vector<std::string> events;
struct Snapshot { unsigned size,version,flags,nameSize; };
std::vector<Snapshot> scans;
std::size_t observeStrlen(const char *value) {
    assert(value==current->name);
    const auto &r=current->record;
    scans.push_back({r.headerSize,r.version,r.flags,r.nameSize});
    events.push_back("scan");
    return std::strlen(value);
}
void *observeMemcpy(void *dst,const void *src,std::size_t size) {
    auto offset=reinterpret_cast<std::uintptr_t>(dst)-reinterpret_cast<std::uintptr_t>(output);
    events.push_back("copy:"+std::to_string(offset)+":"+std::to_string(size));
    if (offset==20) {
        const auto &r=current->record;
        assert(src==&r && r.headerSize==12 && r.version==1 && r.flags==0);
        assert(r.nameSize==std::strlen(current->name)+1);
    }
    return std::memcpy(dst,src,size);
}
int observeStrcpy(char *dst,std::size_t capacity,const char *src) {
    assert(reinterpret_cast<unsigned char *>(dst)==output+32 && src==current->name);
    assert(capacity==sizeof(current->name) && std::strlen(src)+1<=capacity);
    events.push_back("name");
    std::strcpy(dst,src);
    return 0;
}
#define strlen observeStrlen
#define memcpy observeMemcpy
#define strcpy_s observeStrcpy
"""
control = r"""
#undef strlen
#undef memcpy
#undef strcpy_s
unsigned totalAt(const unsigned char *p) { unsigned v; std::memcpy(&v,p,4); return v; }
void checkTrace(std::initializer_list<std::string> want,unsigned size,unsigned version,unsigned flags,unsigned oldLength) {
    assert(events==std::vector<std::string>(want));
    events.clear();
    assert(scans.size()==1);
    auto s=scans[0];
    assert(s.size==size && s.version==version && s.flags==flags && s.nameSize==oldLength);
    scans.clear();
}
void ordinary(const char *name,unsigned padding) {
    FrameSetState data{};
    data.record.headerSize=19; data.record.version=0; data.record.flags=4;
    data.record.reserved[0]=0x37; data.record.reserved[1]=0x52; data.record.nameSize=23;
    std::strcpy(data.name,name);
    const auto previous=data.record;
    current=&data; FrameSet frame{&data};
    std::vector<unsigned char> queried(20+padding,0x9b);
    output=queried.data()+padding;
    assert(frame.slot14(output,20)==1);
    checkTrace({"scan"},19,0,4,23);
    assert(std::memcmp(&previous,&data.record,sizeof(previous))==0);
    assert(std::memcmp(output+4,&frameResourceId,sizeof(Id))==0);
    const auto total=totalAt(output);
    const auto length=std::strlen(name)+1;
    assert(total==20+sizeof(FrameSetState)+length);
    std::vector<unsigned char> full(total+padding,0x9b);
    std::memcpy(full.data()+padding,output,20);
    output=full.data()+padding;
    assert(frame.slot14(output,total)==0);
    checkTrace({"copy:4:16","scan","copy:20:12","name"},12,1,4,23);
    assert(totalAt(output)==total && std::memcmp(output+4,&frameSetId,sizeof(Id))==0);
    FrameSetState::Record written;
    std::memcpy(&written,output+20,sizeof(written));
    assert(written.headerSize==12 && written.version==1 && written.flags==0);
    assert(written.nameSize==length && written.reserved[0]==0x37 && written.reserved[1]==0x52);
    assert(std::memcmp(&written,&data.record,sizeof(written))==0);
    assert(std::memcmp(output+32,name,length)==0);
    assert(output[32+length]==0x9b && output[total-1]==0x9b);
}
int main() {
    for (const char *name : {"a.gif","data/sprites/sample.gif","name with space.gif",u8"素材/图像.gif"})
        for (unsigned padding : {0u,1u}) ordinary(name,padding);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    source = root / "mock.cpp"
    source.write_text(prefix + ids + "\n" + state + wire_header + mock + method + control)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(source),"-o",str(root/"mock")],check=True)
    subprocess.run([str(root/"mock")],check=True)
print("8 ordinary two-phase FrameSet records pass; observer cannot distinguish adjacent stores")
