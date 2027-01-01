#!/usr/bin/env python3
"""Check the D03 helper expansion against actual original initializer call order."""
import re
import sys
from pathlib import Path

INIT = 'extern "C" int __cdecl initializeObjectBindings()'
HELPER = "__forceinline void getAndPopTopObject("
CALL = re.compile(r"\bgetAndPopTopObject\((\w+),\s*(\w+)\);")

def body(source, marker):
    start = source.index("{", source.index(marker))
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start + 1:i]
    raise ValueError(marker)

def canonical(text):
    return re.sub(r"\s+", "", re.sub(r"//[^\n]*", "", text))

def equivalent(before, after):
    try:
        original = body(before, INIT)
        modified = body(after, INIT)
        helper = body(after, HELPER)
        if len(CALL.findall(modified)) != 2:
            return False
        def expand(match):
            text = re.sub(r"\bv\b", match[1], helper)
            return re.sub(r"\bobject\b", match[2], text)
        return canonical(original) == canonical(CALL.sub(expand, modified))
    except ValueError:
        return False

def run(before, after):
    def replace_once(text, old, new):
        assert old in text, old
        return text.replace(old, new, 1)
    assert equivalent(before, after), "source-bound forward expansion"
    inverse = replace_once(after, "    script->getObject(v, -1, &object);\n    script->pop(v);",
                           "    script->pop(v);\n    script->getObject(v, -1, &object);")
    assert not equivalent(before, inverse), "inverse get/pop accepted"
    missing = replace_once(after, "    script->getObject(v, -1, &object);\n    script->pop(v);",
                           "    script->getObject(v, -1, &object);")
    assert not equivalent(before, missing), "missing pop accepted"
    wrong_capture = replace_once(after, "getAndPopTopObject(vm, root);", "getAndPopTopObject(vm, constants);")
    assert not equivalent(before, wrong_capture), "wrong capture accepted"
    refs = replace_once(after, "        script->addRef(vm, &root);\n        script->addRef(vm, &constants);",
                        "        script->addRef(vm, &constants);\n        script->addRef(vm, &root);")
    assert not equivalent(before, refs), "inverse retain accepted"
    threads = replace_once(after, "    setupThread(vm, scriptVm0);\n    setupThread(vm, scriptVm1);",
                           "    setupThread(vm, scriptVm1);\n    setupThread(vm, scriptVm0);")
    assert not equivalent(before, threads), "inverse thread setup accepted"
    print("D03 source-order: original/candidate equal; 5 invalid mutations rejected")

if __name__ == "__main__":
    run(Path(sys.argv[1]).read_text(), Path(sys.argv[2]).read_text())