"""Rebuild one optional behavior-changing candidate from exact public baseline.

Use source from commit 8006b343f1d6ec30194157b35a2b35c4c0716f97.
Candidates are NOT canonical historical matches; do not apply automatically.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path

SPECS = json.loads("{\"fileparser-root\":[\"matching/fileparser_sq/bindings.cpp\",\"int __cdecl registerBindings() {\\n    Vm vm = script->rootVm();\\n\",\"int __cdecl registerBindings() {\\n    if (!script)\\n        return 0x80004005;\\n    Vm vm = script->rootVm();\\n    if (!vm)\\n        return 0x80004005;\\n\",1,\"78b475e7fae8aa1aa6613ebfdfbc1da0815a265e5beb9c6ac9085db68fc1df0b\",\"a8776a58311b3337b44933646abb06fbcf7ab4dcb9403cfd6583b04976fd08c6\"],\"input-root\":[\"matching/input/bindings.hpp\",\"    Vm vm = script->rootVm();\\n#define BIND_INPUT_SCRIPT\",\"    Vm vm = script->rootVm();\\n    if (!vm)\\n        return 0x80004005;\\n#define BIND_INPUT_SCRIPT\",1,\"2ee98351810bddcb3279e005ede500fd255f612c132db7fc298974c00131227f\",\"37a48d8064d6569faa85ae3e47ff0c59dd1fb709a4a3810602275f249aedcf0c\"],\"plang-texture\":[\"matching/plang/commands.cpp\",\"                style.background->query(textureId, reinterpret_cast<void **>(&texture));\\n                static_cast<TextureBindings *>(service3)->bind(1, texture);\\n                texture->release();\",\"                if (style.background->query(textureId, reinterpret_cast<void **>(&texture)) >= 0 && texture) {\\n                    static_cast<TextureBindings *>(service3)->bind(1, texture);\\n                    texture->release();\\n                } else\\n                    static_cast<TextureBindings *>(service3)->bind(1, nullptr);\",1,\"8ea8b00ab875f3ee7149ce757b93f85ebe1ee67ab27dbc8681c5a767a4b7e4f5\",\"ce3904d33012661bd972b5ef12acfefc1d2fd65bf2c00917a58e9e32e96f1cac\"],\"plang-command\":[\"matching/plang/commands.cpp\",\"    const char *name;\\n    sq()->getString(vm, 2, &name);\\n    Instance *owner = instance;\",\"    const char *name = nullptr;\\n    const int result = sq()->getString(vm, 2, &name);\\n    if (result < 0)\\n        return result;\\n    if (!name)\\n        return sq()->error(vm, invalidArguments);\\n    Instance *owner = instance;\",2,\"8ea8b00ab875f3ee7149ce757b93f85ebe1ee67ab27dbc8681c5a767a4b7e4f5\",\"75d30a8cf9db917960f77317d89644d8a7859154498ace65aa5c94d1238b26cb\"],\"random-seed\":[\"matching/random/script.cpp\",\"    unsigned value;\\n    script->integer(vm, 2, &value);\\n    const int result = object->seed(value);\",\"    unsigned value;\\n    const int status = script->integer(vm, 2, &value);\\n    if (status < 0)\\n        return status;\\n    const int result = object->seed(value);\",1,\"cdcf43adbd59f9523915fbb57a86e2f7e4f7f91eb06176fb7616f49d7253a410\",\"d023f9b3d267ac0db0926f6dfab3c49d4e94dd6bc678ed876d9db5e3d6fa4170\"],\"random-linked-seed\":[\"matching/random/linked/script.cpp\",\"    unsigned value;\\n    script->integer(vm, 2, &value);\\n    const int result = object->seed(value);\",\"    unsigned value;\\n    const int status = script->integer(vm, 2, &value);\\n    if (status < 0)\\n        return status;\\n    const int result = object->seed(value);\",1,\"46d2147a9cfc0e8b068082f0d5c84996b33bf2945441a5b303df417756f5cc4e\",\"fb396871e1d8edded9001cb5b33bd5fb745392b2576d091f4cdc677c65197b70\"],\"lexical-null-alloc\":[\"matching/lang_cgs/model.cpp\",\"        source = new char[length + 1];\\n        if (!source)\\n            return 0x80004005;\\n        strcpy(source, text);\\n        cursor = source;\\n        positions = new char *[length + 1];\\n        if (!positions)\\n            return 0x80004005;\",\"        source = new char[length + 1];\\n        if (!source) {\\n            length = 0;\\n            return 0x80004005;\\n        }\\n        strcpy(source, text);\\n        cursor = source;\\n        positions = new char *[length + 1];\\n        if (!positions) {\\n            releaseLexicalArray(source);\\n            cursor = nullptr;\\n            length = 0;\\n            return 0x80004005;\\n        }\",1,\"dce57dbadb22d76df0717dbed37747be84485d1a6ca8e22df6c24975d47fa7a6\",\"91981d9624efa0a18e056469d6a6f0e34fdb69fbde6a1485db2b0c2d09c9605a\"],\"gameobject-cycle\":[\"matching/gameobject/model.cpp\",\"    if (!child)\\n        return 0x80070057;\\n    detach(child);\",\"    if (!child)\\n        return 0x80070057;\\n    for (Node *ancestor = p; ancestor; ancestor = ancestor->parent) {\\n        if (ancestor == child) {\\n            if (logger)\\n                logger->error(labels.logFormat, labels.moduleName, labels.loopError);\\n            return 0x80070057;\\n        }\\n    }\\n    detach(child);\",1,\"2fa0d1138c602efef4d3be2771b9f7c7637e67a444ed09e088baba686c5d9cef\",\"a58144806c198bf3e2fa911934f9f27726b57eea374571d5fc656bc549b860ac\"],\"graphics-write-free\":[\"matching/graphics_dx11/model.cpp\",\"            else\\n                free(state->data);\\n            state->data = allocateBuffer(bytes);\",\"            else\\n                free(state->data);\\n            state->data = nullptr;\\n            state->data = allocateBuffer(bytes);\",1,\"28e184da11c7d6d787e8d4e49fce98c11144b75e27b337f49b1fb497907efd13\",\"534f2252cc1e031bf75bf370f25c6278d001da00bfc7fc58ee4c62fc88924c5d\"]}")

def produce(source, spec):
    path, before, after, count, source_hash, candidate_hash = spec
    old = before.encode()
    new = after.encode()
    assert sha256(source).hexdigest() == source_hash, "wrong public baseline: " + path
    assert source.count(old) == count
    result = source.replace(old, new)
    assert result.replace(new, old) == source
    assert sha256(result).hexdigest() == candidate_hash, "wrong candidate: " + path
    return result

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("name", choices=sorted(SPECS))
    p.add_argument("root", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    spec = SPECS[args.name]
    source = (args.root / spec[0]).read_bytes()
    result = produce(source, spec)
    with args.output.open("xb") as f:
        f.write(result)
    print(spec[0], spec[-2], spec[-1])

if __name__ == "__main__":
    main()
