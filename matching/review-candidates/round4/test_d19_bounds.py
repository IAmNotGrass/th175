"""D19 source-bound characterization, not host/runtime conformance."""
import argparse
from hashlib import sha1, sha256
from pathlib import Path
import re
from itertools import product

BLOBS = {
    "bindings.hpp": "5c3309d42b02aec437d0e324be4b45bb2fd1cd45",
    "resource.cpp": "ed12b9af47be1411d536796c450d0dcf7cc312fa",
    "model.cpp": "062ecfb63df0e15ef1d49505fc66cd4da9f81a8c",
    "types.hpp": "afc2fbbd0cd46495b8fca60e52b9f76093bb2470",
    "register_chip.cpp": "a45f9117165cd9584d9edb7c0b0927f24e09d840",
}

def blob(s):
    return sha1(("blob " + str(len(s)) + "\0").encode() + s).hexdigest()

def take(source, signature):
    start = source.index(signature)
    assert source.count(signature) == 1
    return source[start:source.index("\n}", start) + 2]

def ordered(source, *needles):
    cursor = 0
    for needle in needles:
        cursor = source.index(needle, cursor) + len(needle)

def verify(raw):
    assert {name: blob(raw[name]) for name in BLOBS} == BLOBS
    src = {name: content.decode() for name, content in raw.items()}
    res, bind, model, types, reg = (src[n] for n in (
        "resource.cpp", "bindings.hpp", "model.cpp", "types.hpp", "register_chip.cpp"))
    get = take(res, "int ChipResource::getBounds(")
    getter = re.fullmatch(r"int ChipResource::getBounds\(int \*a, int \*b, int \*c, int \*d\) \{\n"
        r"    auto p = chip\(\);\n    if \(!p\)\n        return (0x[0-9a-f]+);\n"
        r"((?:    if \([a-d]\)\n        \*[a-d] = p->rest\[\d+\];\n){4})"
        r"    return 0;\n\}", get)
    assert getter is not None
    neg = int(getter[1], 16) - 2**32
    assert neg < 0
    entries = re.findall(r"if \(([a-d])\)\n        \*([a-d]) = p->rest\[(\d+)\];", getter[2])
    assert [a for a, _, _ in entries] == list("abcd")
    assert all(a == b for a, b, _ in entries)
    indices = {a: int(i) for a, _, i in entries}
    assert indices == dict(zip("abcd", range(4)))
    setter = take(res, "int ChipResource::setBounds(")
    front = re.fullmatch(r"int ChipResource::setBounds\(int a, int b, int c, int d\) \{\n"
        r"    auto p = chip\(\);\n    if \(!p\)\n        return (0x[0-9a-f]+);\n"
        r"((?:    p->rest\[\d+\] = [a-d];\n){4})    if \(p->object\) \{.*\n    return 0;\n\}", setter, re.S)
    assert front is not None and front[1] == getter[1]
    put = [(int(i), a) for i, a in re.findall(r"p->rest\[(\d+)\] = ([a-d]);", front[2])]
    assert put == list(enumerate("abcd"))
    write = take(bind, 'extern "C" int __cdecl writeChip(')
    ordered(write, "script->getString(vm, 2, &key);", "ChipResource *chip = nullptr;", "boundInstance(vm, 1, chip);")
    shape = re.compile(r'else if \(strcmp\(key, labels.names.write(Left|Top|Width|Height)\) == 0\) \{\n'
        r'        int value;\n        script->getInteger\(vm, 3, &value\);\n'
        r'        int left, top, width, height;\n        chip->getBounds\(&left, &top, &width, &height\);\n'
        r'        chip->setBounds\(([^)]+)\);\n    \}')
    choices = {label: args.split(", ") for label, args in shape.findall(write)}
    labels = ("Left", "Top", "Width", "Height")
    fields = tuple(x.lower() for x in labels)
    expected = {label: ["value" if i == j else field for i, field in enumerate(fields)]
                for j, label in enumerate(labels)}
    assert choices == expected
    assert write.endswith("    return 1;\n}")
    # Pure model of extracted assignments: no uninitialized reads or pointer operations.
    def get_bounds(rest, outputs, mask):
        if rest is None:
            return neg
        for j, field in enumerate("abcd"):
            if mask & (1 << j):
                outputs[j] = rest[indices[field]]
        return 0

    def set_bounds(rest, arguments):
        if rest is None:
            return neg
        words = dict(zip("abcd", arguments))
        for i, field in put:
            rest[i] = words[field]
        return 0

    samples = [(3, 5, 7, 11), (-21, 0, 8, 14), (2**31-1, -(2**31), 0, 1)]
    sentinel = [101, 103, 107, 109]
    counts = [0, 0, 0, 0]
    for bounds, mask in product(samples, range(16)):
        result = sentinel.copy()
        assert get_bounds(bounds, result, mask) == 0
        assert result == [bounds[i] if mask & (1 << i) else sentinel[i] for i in range(4)]
        counts[0] += 1
    for mask in range(16):
        result = sentinel.copy()
        assert get_bounds(None, result, mask) == neg and result == sentinel
        counts[1] += 1
    for bounds, label, replacement in product(samples, labels, (-9, 0, 17, 2**31-1)):
        rest = list(bounds) + [119, 127]
        output = sentinel.copy()
        assert get_bounds(rest, output, 15) == 0
        variables = dict(zip(fields, output), value=replacement)
        assert set_bounds(rest, [variables[a] for a in choices[label]]) == 0
        expected_rest = list(bounds) + [119, 127]
        expected_rest[labels.index(label)] = replacement
        assert rest == expected_rest
        counts[2] += 1
    assert set_bounds(None, (1, 2, 3, 4)) == neg
    # Check public-source lifetime observations, then model both unknown host contracts.
    assert "ChipResource() : references(1)" in types
    lookup = types[types.index("__forceinline Chip *chip(unsigned key)"):types.index("struct MapView;")]
    ordered(lookup, "context->lookup[key]", "if (n != 65535)", "return context->chips + n;", "return nullptr;")
    ordered(reg, "auto wrapper = new ChipResource;", "wrapper->index = id;", "wrapper->context =", "chip.other = wrapper;")
    push = take(bind, "__forceinline void pushInstance(")
    ordered(push, "script->pushObject", "script->makeInstance", "script->remove", "script->setInstance")
    assert "retain(" not in push and "release(" not in push
    lookup_callback = take(bind, 'extern "C" int __cdecl readChipList(')
    ordered(lookup_callback, "auto chip = owner->chips.begin[pos].other;", "if (!chip)", "pushInstance(vm, chipClass, chip);")
    release = take(res, "unsigned __stdcall ChipResource::release(")
    ordered(release, "_InterlockedDecrement", "if (!n)", "delete this;")
    remove = take(model, "int TileMapAPI::slot10(")
    ordered(remove, ".other->release();", ".other = nullptr;", "lookup = 0xffff;")
    destroy = take(model, "int TileMapAPI::slot4(")
    ordered(destroy, "slot8(view);", "delete map;")
    def state(host_retains, remove_entry, destroy_context):
        # Host retain is a hypothesis, not a finding; destruction also removes map ownership.
        removed = remove_entry or destroy_context
        refs = 1 + int(host_retains) - int(removed)
        if refs == 0:
            return "would require live wrapper; not executed"
        if destroy_context:
            return "would require live context; not executed"
        if removed:
            return "live wrapper, missing mapping"
        return "live wrapper, live context and mapping"
    for retained, removed, destroyed in product((False, True), repeat=3):
        got = state(retained, removed, destroyed)
        if not removed and not destroyed:
            expected = "live wrapper, live context and mapping"
        elif not retained:
            expected = "would require live wrapper; not executed"
        elif destroyed:
            expected = "would require live context; not executed"
        else:
            expected = "live wrapper, missing mapping"
        assert got == expected
        counts[3] += 1
    print("pinned public blobs: 5")
    print("getBounds valid optional-output cases:", counts[0])
    print("getBounds missing-mapping cases:", counts[1])
    print("writeChip valid selected-field storage cases:", counts[2])
    print("missing setter case: 1; lifetime hypothesis cases:", counts[3])
    print("characterization only; VM validation, region/image side effects, context and host ownership not proved")
    print("old unsafe callback/lifetime branches were not run")
    print("total cases:", sum(counts)+1)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tilemap", type=Path)
    args = p.parse_args()
    verify({n: (args.tilemap / n).read_bytes() for n in BLOBS})
