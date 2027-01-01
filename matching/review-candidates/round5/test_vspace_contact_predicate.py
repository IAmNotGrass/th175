#!/usr/bin/env python3
"""Check only the contact-index scan, using the exact old and new source snippets and a synthetic list."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

BASE_SHA256 = "42db825941972ce950b66d6369c96eadd9d61f58764022ba071408ed49eb0b44"
CANDIDATES = (
    ("nexti", "27d4de8a0b3b96a230b16aadf1c40c601669f9f6e2036750da86d17bfa85bd7a"),
    ("get", "ded9947d91ccc3d74284155f16ced2b4894b276ee7d0940ef963711a72d01cdf"),
    ("both", "6a21f756a77c7187f61e3731f76bfedac60f7b220f1d4e14f8eb1bf5471e43cf"),
)
LOOP = """    while (index < list->count) {
        if (hasContact(list->items[index]))
            break;
        ++index;
    }
"""
NEW_LOOP = """    while (index < list->count && !hasContact(list->items[index]))
        ++index;
"""

def checked_text(path, expected):
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != expected:
        raise ValueError(f"unexpected source digest: {path.name}")
    return raw.decode("utf-8")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate_directory", type=Path)
    args = parser.parse_args()
    baseline = checked_text(args.baseline, BASE_SHA256)
    if baseline.count(LOOP) != 2:
        raise ValueError("unexpected baseline loop count")
    prefix, middle, suffix = baseline.split(LOOP)
    expected = {
        "nexti": prefix + NEW_LOOP + middle + LOOP + suffix,
        "get": prefix + LOOP + middle + NEW_LOOP + suffix,
        "both": prefix + NEW_LOOP + middle + NEW_LOOP + suffix,
    }
    actual = {}
    for name, digest in CANDIDATES:
        actual[name] = checked_text(args.candidate_directory / (name + ".hpp"), digest)
        if actual[name] != expected[name] or actual[name].replace(NEW_LOOP, LOOP) != baseline:
            raise ValueError("unexpected candidate changes")
    # Compile only extracted loop spellings, with synthetic objects and callbacks.
    loop = baseline[baseline.index(LOOP):baseline.index(LOOP) + len(LOOP)]
    new_loop = actual["both"][actual["both"].index(NEW_LOOP):actual["both"].index(NEW_LOOP) + len(NEW_LOOP)]
    cpp = """#include <iostream>
#include <vector>
struct Entity { int id; bool live; };
struct ContactList { int count; Entity **items; };
std::vector<int> trace;
ContactList *truncateList = nullptr;
bool hasContact(Entity *entity) {
    trace.push_back(entity ? entity->id : -1);
    if (truncateList && trace.size() == 1)
        truncateList->count = 1;
    return entity && entity->live;
}
int originalScan(ContactList *list, int index) {
""" + loop + """    return index;
}
int candidateScan(ContactList *list, int index) {
""" + new_loop + """    return index;
}
int main() {
    Entity stale{0, false}, yes{1, true}, other{2, true};
    Entity *choices[] = {nullptr, &stale, &yes, &other};
    unsigned cases = 0;
    unsigned combinations = 1;
    for (int count = 0; count <= 5; ++count, combinations *= 4) {
        for (unsigned bits = 0; bits < combinations; ++bits) {
            auto cursor = bits;
            std::vector<Entity *> items;
            for (int i = 0; i < count; ++i, cursor /= 4)
                items.push_back(choices[cursor % 4]);
            for (int start = 0; start <= count + 1; ++start) {
                ContactList list{count, items.data()};
                std::vector<int> expected;
                int expectedIndex = start;
                for (; expectedIndex < count; ++expectedIndex) {
                    auto entity = items[expectedIndex];
                    expected.push_back(entity ? entity->id : -1);
                    if (entity && entity->live)
                        break;
                }
                trace.clear();
                const int oldIndex = originalScan(&list, start);
                if (oldIndex != expectedIndex || trace != expected)
                    return 1;
                trace.clear();
                const int newIndex = candidateScan(&list, start);
                if (newIndex != oldIndex || trace != expected)
                    return 2;
                ++cases;
            }
        }
    }
    // Also check that neither spelling caches count across callback side effects.
    Entity *items[] = {&stale, &yes};
    ContactList list{2, items};
    truncateList = &list;
    trace.clear();
    const int oldIndex = originalScan(&list, 0);
    if (oldIndex != 1 || trace != std::vector<int>{0} || list.count != 1)
        return 3;
    list.count = 2;
    trace.clear();
    const int newIndex = candidateScan(&list, 0);
    if (newIndex != oldIndex || trace != std::vector<int>{0} || list.count != 1)
        return 4;
    truncateList = nullptr;
    ++cases;
    std::cout << cases << " synthetic scan cases passed" << std::endl;
}
"""
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        source, exe = root / "scan.cpp", root / "scan"
        source.write_text(cpp, encoding="utf-8")
        subprocess.run(["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                        str(source), "-o", str(exe)], check=True)
        result = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
        if not re.fullmatch(r"9103 synthetic scan cases passed\n", result.stdout):
            raise ValueError("unexpected synthetic case count")
        print(result.stdout, end="")

if __name__ == "__main__":
    main()
