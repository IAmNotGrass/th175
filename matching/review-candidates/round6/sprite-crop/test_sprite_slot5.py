"""Source-bound ordinary Sprite crop tests and an x86 declaration-only layout check."""
from pathlib import Path
import subprocess
import sys
import tempfile

model, header = (Path(name).read_text() for name in sys.argv[1:3])
start = model.index("int Sprite::slot5(")
end = model.index("struct SpriteTextureService", start)
method = model[start:end]
assert "memcpy(state->corners, state->backupCorners, sizeof(state->corners));" in method
start = header.index("struct SpritePlacement {")
end = header.index('static_assert(sizeof(SpriteState)', start)
states = header[start:end]
assert "Corner backupCorners[4];" in states

prefix = r"""
#include <cassert>
#include <cmath>
#include <cstring>
struct IUnknown {};
int screenWidth=800, screenHeight=600;
"""
fixture = r"""
struct Sprite {
    SpriteState *state;
    float left, top, width, height, centerX, centerY;
    int slot5(float,float,float,float,float,float);
};
"""
tests = r"""
bool near(float a,float b) { return std::fabs(a-b) < 0.00001f; }
void assertCase(float left,float top,float limit,float x,float y,float third,float w,float h,float sixth,
                float expectedX,float expectedY,float expectedW,float expectedH) {
    SpriteState s{};
    s.width=64; s.height=32; s.sourceWidth=100; s.sourceHeight=200;
    s.centerX=3; s.centerY=-2;
    s.offsetX=90; s.offsetY=91; s.transformFlags=7;
    for(int i=0;i<4;++i) {
        s.backupCorners[i]={float(i+1),float(i+2),float(i+3),float(i+4)};
        s.corners[i]={100,100,100,100};
    }
    SpriteState::Corner backup[4];
    std::memcpy(backup,s.backupCorners,sizeof(backup));
    Sprite sprite{&s,left,top,limit,70,0,0};
    assert(sprite.slot5(x,y,third,w,h,sixth)==0);
    assert(s.offsetX==-400 && s.offsetY==300 && s.transformFlags==7);
    assert(std::memcmp(backup,s.backupCorners,sizeof(backup))==0);
    const float u0=expectedX/100,v0=expectedY/200;
    const float u1=(expectedX+expectedW)/100,v1=(expectedY+expectedH)/200;
    SpriteState::Corner expected[4]={{-3,2,u0,v0},{expectedW-3,2,u1,v0},
        {expectedW-3,2-expectedH,u1,v1},{-3,2-expectedH,u0,v1}};
    for(int i=0;i<4;++i) {
        assert(near(s.corners[i].x, expected[i].x));
        assert(near(s.corners[i].y, expected[i].y));
        assert(near(s.corners[i].u, expected[i].u));
        assert(near(s.corners[i].v, expected[i].v));
    }
}
int main() {
    // Positive frame offset, ordinary rectangle, and ignored slots.
    assertCase(10,20,80,5,7,99,30,40,123,15,27,30,40);
    assertCase(10,20,80,5,7,-99,30,40,-123,15,27,30,40);
    // Left outside: shift origin and reduce requested width.
    assertCase(-5,0,80,-3,7,0,30,40,0,0,7,22,40);
    // Historical negative-y effect deliberately reduces WIDTH, not HEIGHT.
    assertCase(0,-7,80,2,-3,0,30,40,0,2,0,20,40);
    // Width restriction occurs before the negative-y adjustment.
    assertCase(0,-3,50,2,-2,0,100,40,0,2,0,45,40);
    assertCase(0,0,50,2,1,0,100,40,0,2,1,50,40);
    // Negative sizes use the pre-existing resource dimensions.
    assertCase(0,0,80,2,1,0,-1,40,0,2,1,64,40);
    assertCase(0,0,80,2,1,0,30,-1,0,2,1,30,32);
    // Negative-y reduces width below zero, invoking its width-only fallback.
    assertCase(0,-40,80,2,0,0,10,10,0,2,0,64,10);
    Sprite unavailable{nullptr,0,0,0,0,0,0};
    assert(unavailable.slot5(0,0,0,20,20,0)==static_cast<int>(0x80004005u));
}
"""
layout = r"""
struct IUnknown {};
""" + states + r"""
static_assert(sizeof(void*)==4,"x86");
static_assert(sizeof(SpriteState::Corner)==16,"Corner");
static_assert(sizeof(SpriteState)==0xe0,"SpriteState");
static_assert(__builtin_offsetof(SpriteState,corners)==0x38,"current corners");
static_assert(__builtin_offsetof(SpriteState,backupCorners)==0x78,"backup corners");
static_assert(__builtin_offsetof(SpriteState,color)==0xb8,"following fields");
"""
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    (p/"layout.cpp").write_text(layout)
    subprocess.run(["g++","-m32","-std=c++17","-fsyntax-only",str(p/"layout.cpp")],check=True)
    (p/"mock.cpp").write_text(prefix+states+fixture+method+tests)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(p/"mock.cpp"),"-o",str(p/"mock")],check=True)
    subprocess.run([str(p/"mock")],check=True)
print("9 valid rectangle cases, one unavailable-state return, and x86 layout passed")
