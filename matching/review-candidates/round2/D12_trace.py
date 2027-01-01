"""Read-only, source-bound D12 extraction check. Not a game or host test."""
import argparse
from hashlib import sha256
from pathlib import Path
import re

OLD = re.compile(
    rb"    scriptApi\(\)->getFloat\(vm, 2, &(x)\);\n"
    rb"    scriptApi\(\)->getFloat\(vm, 3, &(y)\);\n"
    rb"    scriptApi\(\)->getFloat\(vm, 4, &(a|width)\);\n"
    rb"    scriptApi\(\)->getFloat\(vm, 5, &(b|height)\);\n"
)
CALL = re.compile(rb"    readFourFloatArgs\(vm, (\w+), (\w+), (\w+), (\w+)\);\n")
HELPER = re.compile(
    rb"^// Getter status is intentionally not propagated; the failure contract remains under review\.\n"
    rb"__forceinline void readFourFloatArgs\(Vm vm, float &first, float &second, float &third, float &fourth\) \{\n"
    rb"(?P<body>.*?)^\}\n", re.M | re.S
)
FORMALS = (b"first", b"second", b"third", b"fourth")
OP = re.compile(rb"scriptApi\(\)->getFloat\(vm, (\d+), &(\w+)\);")


def operations(block):
    result = []
    for line in block.splitlines():
        hit = OP.fullmatch(line.strip())
        assert hit is not None, line
        result.append((int(hit.group(1)), hit.group(2)))
    return result


def synthetic(seq, no_write=None, raises=None):
    vals = {name: "unwritten" for _, name in seq}
    trace = []
    stopped = False
    for index, name in seq:
        trace.append((index, name))
        if index == raises:
            stopped = True
            break
        if index != no_write:
            vals[name] = index + 0.25
    return trace, vals, stopped


def verify(before, after):
    original = list(OLD.finditer(before))
    calls = list(CALL.finditer(after))
    helpers = list(HELPER.finditer(after))
    assert len(helpers) == 1 and len(original) == len(calls) == 4
    h = helpers[0]
    body = h.group("body")
    assert operations(body) == list(zip(range(2, 6), FORMALS))
    assert [x.groups() for x in original] == [x.groups() for x in calls]

    def expanded(names):
        mapping = dict(zip(FORMALS, names))
        return re.sub(rb"&([A-Za-z]+)\b", lambda m: b"&" + mapping[m.group(1)], body)

    without_helper = after[:h.start()] + after[h.end():]
    assert CALL.sub(lambda m: expanded(m.groups()), without_helper) == before

    failures = [(None, None)] + [(i, None) for i in range(2, 6)] + [(None, i) for i in range(2, 6)]
    for old, call in zip(original, calls):
        expected = operations(old.group())
        actual = operations(expanded(call.groups()))
        assert expected == actual
        for no_write, raises in failures:
            assert synthetic(expected, no_write, raises) == synthetic(actual, no_write, raises)

    print("before", sha256(before).hexdigest())
    print("after ", sha256(after).hexdigest())
    print("4 actual four-getter sequences exactly restored; 36 source-bound synthetic traces agree.")
    print("No real host failure, target byte matching, conversions, or synchronization behavior is established.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    verify(args.before.read_bytes(), args.after.read_bytes())
