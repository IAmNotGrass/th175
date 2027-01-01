"""Numeric curve controls only: no font inputs or target execution."""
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
start = model.index("int FontAPI_FT::slot17(")
end = model.index("float FontAPI_FT::get30()", start)
method = model[start:end]
prefix = r"""
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
"""
mock = r"""
struct FontAPI_FT { State *state; int slot17(float); };
"""
control = r"""
unsigned expected(unsigned i,float exponent) {
    const double fraction=static_cast<double>(i)/255.0;
    const double integerShade=std::floor(std::pow(fraction,static_cast<double>(exponent))*255.0);
    const unsigned clamped=static_cast<unsigned>(
        std::clamp(std::floor(integerShade*2.0/1.9),0.0,255.0));
    return i<15 ? (clamped/16)*16 : (clamped/16)*16+15;
}
int main() {
    State state{};
    state.flags=85;
    state.field24=17; state.field28=29;
    state.field2c=1; state.field2d=2; state.field2e=3;
    std::memset(state.reserved,0x75,sizeof(state.reserved));
    FontAPI_FT font{&state};
    std::array<unsigned char,256> previous{};
    bool first=true;
    for (float exponent : {0.5f,0.75f,1.f,1.5f,2.f,3.f}) {
        std::memset(state.curveTable,0x5a,sizeof(state.curveTable));
        unsigned char unchanged[sizeof(State)];
        std::memcpy(unchanged,&state,sizeof(state));
        assert(font.slot17(exponent)==0 && state.field30==exponent);
        assert(state.curveTable[0]==0 && state.curveTable[255]==255);
        for (unsigned i=0;i<256;++i) {
            const unsigned actual=state.curveTable[i];
            assert(actual==expected(i,exponent));
            assert((actual & 15)==(i<15?0:15));
            if (i) assert(actual>=state.curveTable[i-1]);
            if (!first) assert(actual<=previous[i]);
        }
        if (exponent==1.f) {
            assert(state.curveTable[14]==0 && state.curveTable[15]==15);
            assert(state.curveTable[16]==31 && state.curveTable[127]==143);
        }
        std::copy(std::begin(state.curveTable),std::end(state.curveTable),previous.begin());
        first=false;
        const auto *after=reinterpret_cast<const unsigned char *>(&state);
        const auto field=__builtin_offsetof(State,field30);
        const auto table=__builtin_offsetof(State,curveTable);
        for (unsigned i=0;i<sizeof(State);++i)
            if ((i<field || i>=field+sizeof(float)) && (i<table || i>=table+256))
                assert(after[i]==unchanged[i]);
    }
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
print("x86 state prefix and 6 positive exponent curves (1536 entries) pass")
