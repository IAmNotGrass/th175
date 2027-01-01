#!/usr/bin/env python3
"""Run only host-side synthetic tests of five existing public getters."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

NAMES = ("frame", "totalFrame", "keyCount", "currentKeyframe", "keyIndex")

def extract(text):
    methods = []
    for name in NAMES:
        pattern = r"\bint FramePointer::" + name + r"\([^)]*\)\s*\{([^{}]*)\}"
        found = list(re.finditer(pattern, text))
        if len(found) != 1:
            raise AssertionError("Expected one complete method: " + name)
        methods.append(found[0].group())
    return "\n".join(methods)

PRE = r"""
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
struct IndexedScriptTarget { int token; };
void require(bool valid, int line) {
    if (!valid) {
        std::fprintf(stderr, "fixture assertion failed at line %d\n", line);
        std::exit(1);
    }
}
#define REQUIRE(c) require((c), __LINE__)
struct KeyframeCollection {
    int count, total, ends[5];
    int timeCalls, countCalls, findCalls, copyCalls;
    int lastPosition, lastCopied, copyStatus;
    IndexedScriptTarget records[5];
    int getTime() { ++timeCalls; return total; }
    int frameCount() { ++countCalls; return count; }
    int findFrame(int pos) {
        ++findCalls; lastPosition = pos;
        REQUIRE(0 <= pos && pos < total);
        for (int i = 0; i < count; ++i)
            if (pos < ends[i]) return i;
        std::exit(1);
    }
    int copyFrame(int key, IndexedScriptTarget **out) {
        ++copyCalls; lastCopied = key;
        REQUIRE(0 <= key && key < count);
        if (copyStatus >= 0) *out = &records[key];
        return copyStatus;
    }
};
struct FramePointer {
    bool attached;
    int position, drawPosition, currentIndex;
    KeyframeCollection *frames;
    bool frameSet() const { return attached; }
    int frame();
    int totalFrame();
    int keyCount();
    int currentKeyframe(IndexedScriptTarget **);
    int keyIndex();
};
"""
POST = r"""
int main() {
    const int lengths[][5] = {{1}, {2,3}, {5,1,3}, {1,1,1,1}, {2,4,1,5,3}, {4,4,2}};
    const int counts[] = {1,2,3,4,5,3};
    const int noFrame = static_cast<int>(0x80004005u);
    const int statuses[] = {0, 1, noFrame};
    int cases = 0;
    for (int shape = 0; shape != 6; ++shape) {
        int total = 0;
        int expectedKey[30] = {};
        for (int key = 0; key < counts[shape]; ++key)
            for (int tick = 0; tick < lengths[shape][key]; ++tick)
                expectedKey[total++] = key;
        for (int pos = 0; pos < total; ++pos)
            for (bool attached : {false, true})
                for (bool hasFrames : {false, true})
                    for (int status : statuses) {
                        KeyframeCollection c{};
                        c.count = counts[shape]; c.total = total;
                        int end = 0;
                        for (int i = 0; i < c.count; ++i) {
                            c.ends[i] = (end += lengths[shape][i]);
                            c.records[i].token = 101 + i;
                        }
                        c.lastPosition = c.lastCopied = -1;
                        c.copyStatus = status;
                        const int key = expectedKey[pos];
                        const int drawPos = (pos + 1) % total;
                        const int drawKey = (key + 1) % c.count;
                        FramePointer f{attached, pos, drawPos, drawKey,
                                       hasFrames ? &c : nullptr};
                        const bool available = attached && hasFrames;
                        REQUIRE(f.frame() == (attached ? pos : -1));
                        REQUIRE(c.timeCalls+c.countCalls+c.findCalls+c.copyCalls == 0);
                        REQUIRE(f.totalFrame() == (available ? total : 0));
                        REQUIRE(c.timeCalls == (available ? 1 : 0) && !c.countCalls);
                        REQUIRE(f.keyCount() == (available ? c.count : 0));
                        REQUIRE(c.countCalls == (available ? 1 : 0));
                        REQUIRE(f.keyIndex() == (available ? key : 0));
                        REQUIRE(c.findCalls == (available ? 1 : 0) && !c.copyCalls);
                        REQUIRE(c.lastPosition == (available ? pos : -1));
                        IndexedScriptTarget sentinel{-1};
                        IndexedScriptTarget *out = &sentinel;
                        REQUIRE(f.currentKeyframe(&out) == (available ? status : noFrame));
                        REQUIRE(c.findCalls == (available ? 2 : 0));
                        REQUIRE(c.copyCalls == (available ? 1 : 0));
                        REQUIRE(c.lastCopied == (available ? key : -1));
                        REQUIRE(out == (available && status >= 0 ? &c.records[key] : &sentinel));
                        REQUIRE(sentinel.token == -1);
                        REQUIRE(f.position == pos && f.drawPosition == drawPos &&
                                f.currentIndex == drawKey);
                        ++cases;
                    }
    }
    REQUIRE(cases == 528);
    std::printf("%d ordinary FramePointer getter and borrowed-output cases passed\n", cases);
}
"""
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?",
                        default=Path("matching/composition/model.cpp"))
    parser.add_argument("--cxx", action="append", help="host C++ compiler; repeat for more")
    args = parser.parse_args()
    compilers = args.cxx or [os.environ.get("CXX") or shutil.which("g++") or
                             shutil.which("clang++")]
    if not all(compilers):
        raise SystemExit("A host C++17 compiler is required.")
    code = PRE + extract(args.source.read_text(encoding="utf-8")) + POST
    with tempfile.TemporaryDirectory(prefix="frame-getters-test-") as work:
        directory = Path(work)
        fixture = directory / "synthetic.cpp"
        fixture.write_text(code, encoding="utf-8")
        for compiler in compilers:
            for opt in ("-O0", "-O2"):
                executable = directory / "synthetic"
                print(f"{compiler} {opt}", flush=True)
                subprocess.run([compiler, "-std=c++17", opt, str(fixture), "-o",
                                str(executable)], check=True, timeout=60)
                subprocess.run([str(executable)], check=True, timeout=30)

if __name__ == "__main__":
    main()
