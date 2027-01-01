#pragma once
// Reconstructed table; see matching/script_abi.toml for documented status and known failure limits.
struct VmState;
using Vm = VmState *;
using Callback = int(__cdecl *)(Vm);
struct ScriptObject {
    unsigned type, value;
};
struct Csv {
    virtual void slot0() = 0;
    virtual void slot1() = 0;
    virtual void slot2() = 0;
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual const char *get(int x, int y) = 0;
};
struct ScriptApi {
    void *unused000[26];
    void(__cdecl *pop)(Vm, int); // 0x068
    void *unused06c;
    void *remove;          // 0x070
    int(__cdecl *top)(Vm); // 0x074
    void *unused078[8];
    void(__cdecl *closure)(Vm, Callback, unsigned); // 0x098
    void *unused09c[4];
    void(__cdecl *pushString)(Vm, const char *, int); // 0x0ac
    void *unused0b0[15];
    int(__cdecl *integer)(Vm, int, int *); // 0x0ec
    void *unused0f0[15];
    int(__cdecl *getInstance)(Vm, int, Csv **, void *); // 0x12c
    void *unused130;
    int(__cdecl *newClass)(Vm, int); // 0x134
    void *unused138[14];
    int(__cdecl *newSlot)(Vm, int, int); // 0x170
    void *unused174[26];
    int(__cdecl *error)(Vm, const char *); // 0x1dc
    void *unused1e0[3];
    int(__cdecl *getObject)(Vm, int, ScriptObject *); // 0x1ec
    void *unused1f0;
    void(__cdecl *addRef)(Vm, ScriptObject *); // 0x1f4
};
static_assert(sizeof(void *) == 4, "x86");
static_assert(sizeof(ScriptApi) == 0x1f8, "script layout");

// registerCsv calls this after retaining csvClass. A return of 0 does not certify successful registration.
extern "C" int __cdecl registerRows(Vm);
