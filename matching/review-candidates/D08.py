"""Compile-only synthetic differential for the pending XInput branch-dedup candidate."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess

HARNESS = r'''
constexpr bool trial(State state, int index, bool enabled) {
    OldInput a{state,index,enabled}; NewInput b{state,index,enabled};
    for (int k=0;k<256;++k)
        if (a.pressed(static_cast<unsigned char>(k)) != b.pressed(static_cast<unsigned char>(k)) ||
            a.keyState(static_cast<unsigned char>(k)) != b.keyState(static_cast<unsigned char>(k)))
           return false;
    return true;
}
constexpr bool allTrials() {
    constexpr int deltas[] = {-8001,-8000,-7999,-201,-200,-199,0,199,200,201,7999,8000,8001};
    for (int j=0;j<13;++j) {
        State s{};
        s.lx=deltas[j]; s.ly=deltas[(j+2)%13];
        s.rx=deltas[(j+4)%13]; s.ry=deltas[(j+6)%13];
        s.tx=deltas[(j+8)%13]; s.ty=deltas[(j+10)%13];
        s.markers[0]=(j-6)*70001;
        if (!trial(s,-1,true) || !trial(s,0,false)) return false;
        for (int m=0;m<19;++m) {
            s.buttons = static_cast<unsigned short>(m<16 ? (1u<<m) : m==16?0u:m==17?65535u:0xa53cu);
            if (!trial(s,0,true)) return false;
        }
    }
    return true;
}
static_assert(allTrials(),"grouped cases differ");
'''


def fragment(text):
    start = text.index("bool XInput::pressed")
    return text[start:text.index("bool XInput::enable", start)]


def model(name, body):
    return (
        f"struct {name} {{\n State state{{}}; int index{{}}; bool enabled{{}};\n"
        " constexpr bool pressed(unsigned char); constexpr unsigned short keyState(unsigned char);\n};\n"
        + body.replace("XInput::", name+"::")
        .replace("bool "+name+"::pressed", "constexpr bool "+name+"::pressed", 1)
        .replace("unsigned short "+name+"::keyState", "constexpr unsigned short "+name+"::keyState", 1)
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("devices", type=Path)
    parser.add_argument("--compiler", default="g++")
    args = parser.parse_args()
    dev = args.devices.read_text(encoding="utf-8")
    state = dev[dev.index("struct State {"):dev.index("static_assert(sizeof(State)")]
    generated = state + "\n" + model("OldInput", fragment(args.before.read_text(encoding="utf-8"))) + "\n" + model("NewInput", fragment(args.after.read_text(encoding="utf-8"))) + HARNESS
    print("fixture sha256", sha256(generated.encode()).hexdigest(), flush=True)
    result = subprocess.run([args.compiler, "-x", "c++", "-std=c++17",
                             "-fconstexpr-ops-limit=100000000", "-Wall", "-Wextra",
                             "-Werror", "-fsyntax-only", "-"], input=generated, text=True)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
