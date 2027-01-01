"""Normal sample-range control mock: no sound samples, audio APIs, or target runtime."""
from pathlib import Path
import subprocess
import sys
import tempfile

source = Path(sys.argv[1]).read_text()
start = source.index("class OGG {") + len("class OGG {")
end = source.index("  public:", start)
fields = source[start:end]
start = source.index("int OGG::slot8(")
end = source.index("void OGG::setLevel(", start)
method = source[start:end]
declaration = r"""
struct Voice;
struct VoiceNode;
#pragma pack(push, 4)
struct OGG {
    void *vtable;
""" + fields + r"""
    int slot8(int,int,int,int);
};
#pragma pack(pop)
"""
layout = r"""
static_assert(sizeof(OGG)==0x9c && alignof(OGG)==4,"x86 public prefix layout");
static_assert(__builtin_offsetof(OGG,rangeRate)==0x54,"rate offset");
static_assert(__builtin_offsetof(OGG,streamPosition)==0x64,"stream position offset");
static_assert(__builtin_offsetof(OGG,voices)==0x6c,"voices offset");
static_assert(__builtin_offsetof(OGG,rangeStartLow)==0x70,"first low offset");
static_assert(__builtin_offsetof(OGG,rangeStartHigh)==0x74,"first high offset");
static_assert(__builtin_offsetof(OGG,rangeEndLow)==0x78,"second low offset");
static_assert(__builtin_offsetof(OGG,rangeEndHigh)==0x7c,"second high offset");
static_assert(__builtin_offsetof(OGG,rangeStartSeconds)==0x80,"first seconds offset");
static_assert(__builtin_offsetof(OGG,rangeEndSeconds)==0x88,"second seconds offset");
static_assert(__builtin_offsetof(OGG,reserved90)==0x90,"remaining unknown offset");
static_assert(__builtin_offsetof(OGG,voice)==0x98,"voice offset");
"""
control = r"""
void ordinary(unsigned rate,unsigned low0,unsigned high0,unsigned low1,unsigned high1,
              double startSeconds,double endSeconds) {
    OGG ogg{};
    std::memset(ogg.reserved50,0x3a,sizeof(ogg.reserved50));
    std::memset(ogg.reserved58,0x4b,sizeof(ogg.reserved58));
    std::memset(ogg.reserved90,0x57,sizeof(ogg.reserved90));
    ogg.streamPosition=123;
    ogg.rangeRate=rate;
    unsigned char before[sizeof(OGG)];
    std::memcpy(before,&ogg,sizeof(ogg));
    assert(ogg.slot8(static_cast<int>(low0),static_cast<int>(high0),
                     static_cast<int>(low1),static_cast<int>(high1))==0);
    assert(ogg.rangeStartLow==low0 && ogg.rangeStartHigh==high0);
    assert(ogg.rangeEndLow==low1 && ogg.rangeEndHigh==high1);
    assert(ogg.rangeStartSeconds==startSeconds && ogg.rangeEndSeconds==endSeconds);
    const auto *after=reinterpret_cast<const unsigned char *>(&ogg);
    const auto begin=__builtin_offsetof(OGG,rangeStartLow);
    const auto end=__builtin_offsetof(OGG,reserved90);
    for (unsigned i=0; i<sizeof(OGG); ++i)
        if (i<begin || i>=end) assert(after[i]==before[i]);
}
int main() {
    ordinary(48000,0,0,48000,0,0,1);
    ordinary(44100,22050,0,66150,0,0.5,1.5);
    ordinary(32000,32000,0,128000,0,1,4);
    ordinary(48000,0x80000000u,0,0,1,2147483648.0/48000,4294967296.0/48000);
    ordinary(48000,48000,1,96000,2,4295015296.0/48000,8590030592.0/48000);
    ordinary(96000,0xffff0000u,1,0x00010000u,2,8589869056.0/96000,8590000128.0/96000);
}
"""
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    x86 = root / "layout.cpp"
    x86.write_text(declaration + layout)
    subprocess.run(["g++","-m32","-std=c++17","-fsyntax-only",str(x86)],check=True)
    mock = root / "mock.cpp"
    mock.write_text("#include <cassert>\n#include <cstring>\n" + declaration + method + control)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(mock),"-o",str(root/"mock")],check=True)
    subprocess.run([str(root/"mock")],check=True)
print("OGG x86 layout and 6 ordinary positive-rate range controls pass")
