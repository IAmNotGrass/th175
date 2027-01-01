"""Read-only D11 registration-list evidence; no host or target execution."""
import argparse
from hashlib import sha256
from pathlib import Path
import re

BS = bytes([92])
PREFIX = b"// Keep callback declarations and registration order in one list.\n#define LIQUID_SCRIPT_BINDINGS(X) " + BS + b"\n"
DECLARATIONS = (
    b"#define LIQUID_DECLARE_BINDING(name, callback) int __cdecl callback(Vm);\n"
    b"LIQUID_SCRIPT_BINDINGS(LIQUID_DECLARE_BINDING)\n"
    b"#undef LIQUID_DECLARE_BINDING\n"
)
BINDINGS = (
    b"#define LIQUID_BIND_ONE(name, callback) bind(vm, LIQUID_VALUE(name), callback);\n"
    b"    LIQUID_SCRIPT_BINDINGS(LIQUID_BIND_ONE)\n"
    b"#undef LIQUID_BIND_ONE\n"
)
END = b"#undef LIQUID_SCRIPT_BINDINGS\n"
OLD_DECL = re.compile(rb"(?:^int __cdecl \w+Callback\(Vm\);\n){14}", re.M)
OLD_BIND = re.compile(rb"(?:^    bind\(vm, LIQUID_VALUE\(\w+Name\), \w+Callback\);\n){14}", re.M)
PAIR = re.compile(rb"    X\((\w+Name), (\w+Callback)\)")
BIND_PAIR = re.compile(rb"    bind\(vm, LIQUID_VALUE\((\w+Name)\), (\w+Callback)\);\n")


def synthetic_trace(pairs, failure=None, throwing=False):
    trace = []
    for index, pair in enumerate(pairs):
        trace.append(pair)
        if index == failure and throwing:
            return trace, "synthetic throw"
    return trace, 0


def verify(before, after):
    old_decl = OLD_DECL.findall(before)
    old_bind = OLD_BIND.findall(before)
    assert len(old_decl) == len(old_bind) == 1
    old_pairs = BIND_PAIR.findall(old_bind[0])
    assert [cb for _, cb in old_pairs] == re.findall(
        rb"int __cdecl (\w+Callback)\(Vm\);\n", old_decl[0]
    )

    assert all(after.count(item) == 1 for item in (PREFIX, DECLARATIONS, BINDINGS, END))
    start = after.index(PREFIX)
    finish = after.index(DECLARATIONS, start)
    body = after[start + len(PREFIX):finish]
    lines = body.splitlines(keepends=True)
    assert len(lines) == 14
    pairs = []
    for i, line in enumerate(lines):
        suffix = b" " + BS + b"\n" if i < len(lines) - 1 else b"\n"
        assert line.endswith(suffix), line
        hit = PAIR.fullmatch(line[:-len(suffix)])
        assert hit is not None, line
        pairs.append(hit.groups())
    assert len(set(pairs)) == 14
    assert len({name for name, _ in pairs}) == len({cb for _, cb in pairs}) == 14
    assert pairs == old_pairs
    declared = b"".join(b"int __cdecl " + cb + b"(Vm);\n" for _, cb in pairs)
    bound = b"".join(b"    bind(vm, LIQUID_VALUE(" + name + b"), " + cb + b");\n" for name, cb in pairs)
    restored = after.replace(PREFIX + body + DECLARATIONS, declared).replace(BINDINGS, bound).replace(END, b"")
    assert restored == before

    assert synthetic_trace(old_pairs) == synthetic_trace(pairs)
    for failure in range(14):
        for throwing in (False, True):
            assert synthetic_trace(old_pairs, failure, throwing) == synthetic_trace(pairs, failure, throwing)
    print("before", sha256(before).hexdigest())
    print("after ", sha256(after).hexdigest())
    print("14 declaration/registration pairs restored exactly; 29 synthetic traces agree.")
    print("This establishes source ordering only, not actual root/slot/stack failure, machine-code matching or runtime behavior.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    verify(args.before.read_bytes(), args.after.read_bytes())
