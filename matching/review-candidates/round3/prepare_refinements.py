"""Rebuild follow-up variants from the original round3 exact sources."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
from prepare_round3 import CASES, composition, vspace

EXPECTED = {
    "vspace-force": ("vspace", "b4375fc593116775d4ed85ef3bf85402c415ef4deafaac4a60207a470da56ed3", ()),
    "composition-exclude-six-seven": ("composition", "42241cf96cead3ce3acdbde053167a561316ff1a7608dc32391c5b8ecdb8f624", (6,7)),
    "composition-exclude-six": ("composition", "0f726b5bbdf6ce8b3bd9ffd0b44cfcc94c606a63d593e99af5b7ca727bb18acf", (6,)),
    "composition-exclude-seven": ("composition", "7c070e6f34e0d76f3fcc4017d40b8c6e70eabe22d6968149691c0a85aa49e223", (7,)),
}
PATTERN=rb"(?m)^(?P<ind> +)squirrel->pushObject\(vm, (?P<cls>\w+Class)\);\n(?P=ind)squirrel->createInstance\(vm, -1\);\n(?P=ind)squirrel->remove\(vm, -2\);\n(?P=ind)squirrel->setInstance\(vm, -1, (?P<native>\w+)\);\n(?P=ind)squirrel->setReleaseHook\(vm, -1, (?P<hook>\w+)\);\n"
CALL=rb"\g<ind>pushScriptInstanceWithReleaseHook(vm, \g<cls>, \g<native>, \g<hook>);\n"

def produce(mode, source):
    original_name, expected_hash, exclude = EXPECTED[mode]
    _, original_hash, _, _ = CASES[original_name]
    assert sha256(source).hexdigest() == original_hash
    if original_name == "vspace":
        candidate = vspace(source).replace(b"inline int findNextLiveContact", b"__forceinline int findNextLiveContact")
    else:
        candidate = composition(source)
        blocks = list(re.finditer(PATTERN, source))
        assert len(blocks) == 8
        for i in exclude:
            call = blocks[i].expand(CALL)
            assert candidate.count(call) == 1
            candidate = candidate.replace(call, blocks[i].group(), 1)
    assert sha256(candidate).hexdigest() == expected_hash
    return candidate

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=sorted(EXPECTED))
    p.add_argument("root", type=Path)
    p.add_argument("output", type=Path)
    args=p.parse_args()
    path=CASES[EXPECTED[args.mode][0]][0]
    with args.output.open("xb") as f:
        f.write(produce(args.mode, (args.root / path).read_bytes()))

if __name__=="__main__":main()
