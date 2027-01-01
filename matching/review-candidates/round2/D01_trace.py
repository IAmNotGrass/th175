"""Source-bound D01 refactor evidence; synthetic only, not a target execution."""
import argparse
from hashlib import sha256
from pathlib import Path
import re

OLD = re.compile(
    rb"    squirrel->getObject\(vm, -1, &(\w+Class)\);\n"
    rb"    squirrel->addRef\(vm, &\1\);\n"
    rb"    squirrel->pop\(vm, 1\);\n"
)
CALL = re.compile(rb"    captureClassAndPop\(vm, (\w+Class)\);\n")
HELPER = re.compile(
    rb"^// Keep the existing class-capture sequence; failure handling is still under review\.\n"
    rb"__forceinline void captureClassAndPop\(void \*vm, ScriptObject &handle\) \{\n"
    rb"(?P<body>.*?)^\}\n",
    re.M | re.S,
)
OPS = (
    ("get", re.compile(rb"squirrel->getObject\(vm, -1, &(\w+)\);")),
    ("retain", re.compile(rb"squirrel->addRef\(vm, &(\w+)\);")),
    ("pop", re.compile(rb"squirrel->pop\(vm, 1\);")),
)


def operations(block):
    result = []
    for line in block.splitlines():
        matches = [(name, pat.fullmatch(line.strip())) for name, pat in OPS]
        matches = [(name, hit) for name, hit in matches if hit]
        assert len(matches) == 1, line
        name, hit = matches[0]
        result.append((name, hit.group(1) if hit.lastindex else None))
    return result


def simulated_trace(seq, failure):
    stack = ["prior", "class"]
    handle = "previous"
    trace = []
    error = None
    for op, name in seq:
        if op == "get":
            trace.append((op, name))
            if failure != "get":
                handle = "new"
        elif op == "retain":
            trace.append((op, name, handle))
            if failure == "retain":
                error = "synthetic"
                break
        elif op == "pop":
            trace.append((op,))
            stack.pop()
    return trace, stack, handle, error


def verify(before, after):
    original = list(OLD.finditer(before))
    calls = list(CALL.finditer(after))
    helpers = list(HELPER.finditer(after))
    assert len(helpers) == 1
    helper = helpers[0]
    body = helper.group("body")
    names = [item.group(1) for item in original]
    assert len(names) == len(set(names)) == len(calls) == 11
    assert names == [item.group(1) for item in calls]

    def expanded(name):
        return body.replace(b"&handle", b"&" + name)

    without_helper = after[:helper.start()] + after[helper.end():]
    assert CALL.sub(lambda hit: expanded(hit.group(1)), without_helper) == before

    for item, name in zip(original, names):
        expected = operations(item.group())
        actual = operations(expanded(name))
        assert actual == expected
        for failure in (None, "get", "retain"):
            assert simulated_trace(expected, failure) == simulated_trace(actual, failure)
    print("before", sha256(before).hexdigest())
    print("after ", sha256(after).hexdigest())
    print("11 source-bound call sites expand exactly to the original source; 33 synthetic traces agree.")
    print("This does not establish actual host failure behavior, target byte matching, or runtime execution.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    verify(args.before.read_bytes(), args.after.read_bytes())
