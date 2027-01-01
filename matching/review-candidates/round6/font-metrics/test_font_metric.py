"""Ordinary font metric arithmetic with synthetic public ABI views, no font data."""
from pathlib import Path
import subprocess
import sys
import tempfile

model = Path(sys.argv[1]).read_text()
start = model.index("struct FontName {")
end = model.index("// Slot and property numbers", start)
state_x86 = model[start:end]
state_host = "\n".join(line for line in state_x86.splitlines()
                       if not line.startswith("static_assert(")) + "\n"
start = model.index("int FontAPI_FT::slot20(")
end = model.index("} // namespace Font", start)
method = model[start:end]
prefix = r"""
#include <cassert>
#include <cstring>
struct FontAPI_FT;
constexpr int invalidArgument=0x80070057;
"""
mock = r"""
struct FontAPI_FT { State *state; int slot20(int *,int *); };
"""
control = r"""
void ordinary(int threshold,long advanceX,long advanceY,int bitmapWidth,int bitmapRows,
              int expectedWidth,int expectedHeight) {
    GlyphSlotView glyph{};
    FaceView face{};
    FontHandle handle{};
    State state{};
    face.glyph=&glyph;
    handle.face=&face;
    state.handle=&handle;
    state.field20=threshold;
    state.field24=11; state.field28=17;
    state.field2c=2; state.field2d=3; state.field2e=4; state.field30=1.5f;
    std::memset(state.curveTable,0x66,sizeof(state.curveTable));
    glyph.metrics.horiAdvance=advanceX;
    glyph.metrics.vertAdvance=advanceY;
    glyph.metrics.width=512;
    glyph.metrics.height=768;
    glyph.bitmap.width=bitmapWidth;
    glyph.bitmap.rows=bitmapRows;
    unsigned char originalState[sizeof(State)], originalGlyph[sizeof(GlyphSlotView)];
    std::memcpy(originalState,&state,sizeof(state));
    std::memcpy(originalGlyph,&glyph,sizeof(glyph));
    FontAPI_FT font{&state};
    int width=115,height=233;
    assert(font.slot20(&width,&height)==0);
    assert(width==expectedWidth && height==expectedHeight);
    assert(std::memcmp(&state,originalState,sizeof(state))==0);
    assert(std::memcmp(&glyph,originalGlyph,sizeof(glyph))==0);
    assert(handle.face==&face && face.glyph==&glyph);
}
int main() {
    ordinary(16,1280,960,40,33,0,0);
    ordinary(31,1280,960,40,33,0,0);
    ordinary(32,640,896,8,12,10,14);
    ordinary(32,639,831,8,8,9,12);
    ordinary(48,639,831,11,8,11,12);
    ordinary(64,639,831,8,15,9,15);
    ordinary(64,639,831,11,15,11,15);
    ordinary(96,640,896,10,14,10,14);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    layout = root / "layout.cpp"
    layout.write_text(state_x86)
    subprocess.run(["g++","-m32","-std=c++17","-fsyntax-only",str(layout)],check=True)
    source = root / "mock.cpp"
    source.write_text(prefix + state_host + mock + method + control)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(source),"-o",str(root/"mock")],check=True)
    subprocess.run([str(root/"mock")],check=True)
print("x86 public prefixes and 8 ordinary glyph metric combinations pass")
