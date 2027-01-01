"""Ordinary public Morton-index geometry fixture; not a historical match score."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import subprocess

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--compiler", action="append")
    args = parser.parse_args()
    s = args.source.read_text()
    a = s.index("using CellIndex = unsigned long long;")
    b = s.index("\n#pragma pack(push, 4)", a)
    algorithm = s[a:b]
    fixture = Path(__file__).with_name("morton-fixture.cpp").read_text()
    prefix = "#include <cassert>\n#include <cstdio>\n#include <array>\n#define __stdcall\n#define __declspec(x)\n"
    with TemporaryDirectory(prefix="vspace-morton-") as tmp:
        d=Path(tmp); src=d/"test.cpp"; exe=d/"test"
        src.write_text(prefix+algorithm+"\n"+fixture)
        for cc in args.compiler or ("g++","clang++"):
            for opt in ("-O0","-O2"):
                subprocess.run([cc,"-std=c++14",opt,"-Wall","-Wextra","-pedantic-errors",str(src),"-o",str(exe)],check=True)
                print(cc,opt,flush=True)
                subprocess.run([str(exe)],check=True)

if __name__ == "__main__":
    main()
