"""D07 root-null hardening on the accepted registration macro baseline."""
import argparse
from hashlib import sha256
from pathlib import Path
import re

ANCHOR = b"    Vm vm = script->rootVm();\n#define BIND_INPUT_SCRIPT"
GUARD = b"    Vm vm = script->rootVm();\n    if (!vm)\n        return 0x80004005;\n#define BIND_INPUT_SCRIPT"
BEGIN = b"__declspec(noinline) int registerScript() {"
ERROR = -2147467259
BS = bytes([92])
PREFIX = b"#define INPUT_SCRIPT_CALLBACKS(X) " + BS + b"\n"
DECL = b'#define DECLARE_INPUT_SCRIPT(name, callback) extern "C" int __cdecl callback(Vm);\nINPUT_SCRIPT_CALLBACKS(DECLARE_INPUT_SCRIPT)\n#undef DECLARE_INPUT_SCRIPT\n'
BIND = b'#define BIND_INPUT_SCRIPT(name, callback) bindFunction(vm, INPUT_LABEL(name), callback);\n    INPUT_SCRIPT_CALLBACKS(BIND_INPUT_SCRIPT)\n#undef BIND_INPUT_SCRIPT\n#undef INPUT_SCRIPT_CALLBACKS\n'
KEY = b'#define INPUT_KEY(name, value) bindCode(vm, INPUT_LABEL(key_##name), value);\n#include "keys.hpp"\n#undef INPUT_KEY'
PAIR = re.compile(rb"    X\((\w+), (\w+)\)")


def sequence(source, keys):
    assert all(source.count(x) == 1 for x in (BEGIN, PREFIX, DECL, BIND, KEY))
    start = source.index(PREFIX) + len(PREFIX)
    end = source.index(DECL, start)
    lines = source[start:end].splitlines(keepends=True)
    assert len(lines) == 15
    callbacks = []
    for i, line in enumerate(lines):
        suffix = b" " + BS + b"\n" if i < len(lines) - 1 else b"\n"
        assert line.endswith(suffix)
        hit = PAIR.fullmatch(line[:-len(suffix)])
        assert hit is not None
        callbacks.append(hit.groups())
    assert len({a for a, _ in callbacks}) == len({b for _, b in callbacks}) == 15
    body = source.split(BEGIN, 1)[1].split(b"\n}", 1)[0]
    assert body.startswith(b"\n    if (!script)\n        return 0x80004005;")
    assert BIND in body and KEY in body and body.index(BIND) < body.index(KEY)
    constants = re.findall(rb"(?m)^INPUT_KEY\((\w+), ([^)]+)\)$", keys)
    assert len(constants) == 207
    return [(b"function", *x) for x in callbacks] + [(b"constant", *x) for x in constants]


def synthetic(operations, guard, service, root, no_effect=None):
    if not service:
        return ERROR, [], []
    trace = [("root", root)]
    applied = []
    if not root:
        if guard:
            return ERROR, trace, applied
        return "unsafe-null-precondition", trace, applied
    for i, operation in enumerate(operations):
        trace.append(operation)
        if i != no_effect:
            applied.append(operation)
    return 0, trace, applied


def verify(before, after, keys):
    assert before.count(ANCHOR) == after.count(GUARD) == 1
    assert after.replace(GUARD, ANCHOR) == before
    old, new = sequence(before, keys), sequence(after, keys)
    assert new == old
    assert synthetic(old, False, False, False) == synthetic(new, True, False, False) == (ERROR, [], [])
    assert synthetic(old, False, True, False)[0] == "unsafe-null-precondition"
    assert synthetic(new, True, True, False) == (ERROR, [("root", False)], [])
    assert synthetic(old, False, True, True) == synthetic(new, True, True, True)
    for failure in range(len(old)):
        assert synthetic(old, False, True, True, failure) == synthetic(new, True, True, True, failure)
    print("before", sha256(before).hexdigest())
    print("after ", sha256(after).hexdigest())
    print("15 macro callbacks and 207 constants preserve valid-path ordering; 225 synthetic cases checked.")
    print("Null-root is deliberately hardened, not established as historically matching; actual VM lifetime and slot/stack rollback remain unverified.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("keys", type=Path)
    args = parser.parse_args()
    verify(args.before.read_bytes(), args.after.read_bytes(), args.keys.read_bytes())
