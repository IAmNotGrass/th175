"""Ordinary two-phase Resource records; instrument public source writes using generated valid paths."""
from pathlib import Path
import subprocess
import sys
import tempfile
import re

model, header = (Path(name).read_text() for name in sys.argv[1:3])
start = model.index("int Resource::slot14(")
end = model.index("int Resource::slot5(", start)
method = model[start:end]
identity = re.search(r"extern const Id resourceQueryId1 = [^;]+;", model)[0]
start = header.index("    struct Record {")
end = header.index("    } record;", start) + len("    } record;")
record = header[start:end]
prefix = r"""
#include <cassert>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
struct Id { unsigned words[4]; };
struct ResourceData {
""" + record + r"""
    char name[0x2d4 - 0xc8];
};
static_assert(sizeof(Id)==16, "outer ID");
static_assert(sizeof(ResourceData::Record)==12, "inner record");
static_assert(__builtin_offsetof(ResourceData::Record,version)==4, "version");
static_assert(__builtin_offsetof(ResourceData::Record,flags)==5, "flags");
static_assert(__builtin_offsetof(ResourceData::Record,nameSize)==8, "name size");
struct Resource { ResourceData *state; int slot14(void *, unsigned); };

std::vector<std::string> events;
struct Scan { unsigned size,version,flags,nameSize; };
std::vector<Scan> scans;
ResourceData *current=nullptr;
unsigned char *output=nullptr;
unsigned outputSize=0;
void *observeMemcpy(void *destination,const void *source,std::size_t count) {
    auto addr=reinterpret_cast<std::uintptr_t>(destination);
    auto base=reinterpret_cast<std::uintptr_t>(output);
    assert(addr>=base && addr+count<=base+outputSize);
    events.push_back("copy:"+std::to_string(addr-base)+":"+std::to_string(count));
    return std::memcpy(destination,source,count);
}
std::size_t observeStrlen(const char *name) {
    assert(name==current->name);
    const auto &r=current->record;
    scans.push_back({r.size,r.version,r.flags,r.nameSize});
    events.push_back("scan");
    return std::strlen(name);
}
#define memcpy observeMemcpy
#define strlen observeStrlen
"""
suffix = r"""
#undef memcpy
#undef strlen
unsigned readUnsigned(const unsigned char *p) { unsigned n; std::memcpy(&n,p,4); return n; }
void expectEvents(std::initializer_list<std::string> expected) {
    assert(events==std::vector<std::string>(expected));
    events.clear();
}
void expectScan(unsigned size,unsigned version,unsigned flags,unsigned nameSize) {
    assert(scans.size()==1);
    auto s=scans[0];
    assert(s.size==size && s.version==version && s.flags==flags && s.nameSize==nameSize);
    scans.clear();
}
void ordinary(const char *path,unsigned padding) {
    ResourceData data{};
    data.record.size=19; data.record.version=0; data.record.flags=1;
    data.record.reserved6[0]=0x37; data.record.reserved6[1]=0x52; data.record.nameSize=23;
    std::strcpy(data.name,path);
    auto previous=data.record;
    Resource resource{&data}; current=&data;
    std::vector<unsigned char> head(20+padding,0x9b);
    output=head.data()+padding; outputSize=20;
    assert(resource.slot14(output,20)==1);
    expectEvents({"copy:4:16","scan","copy:0:4"});
    expectScan(19,0,1,23);
    assert(std::memcmp(&previous,&data.record,sizeof(previous))==0);
    assert(std::memcmp(output+4,&resourceQueryId1,sizeof(Id))==0);
    const unsigned nameLength=std::strlen(path)+1;
    const unsigned total=readUnsigned(output);
    assert(total==20+sizeof(ResourceData::Record)+nameLength);
    std::vector<unsigned char> full(total+padding,0x9b);
    std::memcpy(full.data()+padding,output,20);
    output=full.data()+padding; outputSize=total;
    assert(resource.slot14(output,total)==0);
    expectEvents({"copy:4:16","scan","copy:20:12"}); // No full-stage total write.
    expectScan(12,1,1,23); // Scanning occurs after size/version, before flags/nameSize.
    assert(readUnsigned(output)==total);
    assert(std::memcmp(output+4,&resourceQueryId1,sizeof(Id))==0);
    ResourceData::Record wire;
    std::memcpy(&wire,output+20,sizeof(wire));
    assert(wire.size==12 && wire.version==1 && wire.flags==0 && wire.nameSize==nameLength);
    assert(wire.reserved6[0]==0x37 && wire.reserved6[1]==0x52);
    assert(std::memcmp(&wire,&data.record,sizeof(wire))==0);
    assert(std::memcmp(output+32,path,nameLength)==0 && output[total-1]==0);
}
int main() {
    for (const char *path : {"a.bmp","data/sprites/sample.png","folder/with space.png",u8"素材/图像.png"})
        for (unsigned padding : {0u,1u}) ordinary(path,padding);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    unit=p/"mock.cpp"
    unit.write_text(prefix+identity+"\n"+method+suffix)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(unit),"-o",str(p/"mock")],check=True)
    subprocess.run([str(p/"mock")],check=True)
print("8 ordinary valid two-phase records pass (including nested alignment and write order)")
