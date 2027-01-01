#pragma once
// ABI sketch for fileparser_sq. Slot names follow the shared Squirrel host ABI.

struct Id;
struct Ref {
    virtual int __stdcall query(const Id &, void **) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
using Vm = Ref *;
using Callback = int(__cdecl *)(Vm);
using ReleaseHook = int(__cdecl *)(void *, int);
struct ScriptObject {
    unsigned type, value;
};
struct ScriptService : Ref {
    virtual void reserved3() = 0;
    virtual Vm rootVm() = 0;
    void *reserved04[25];
    void(__cdecl *pop)(Vm, int); // 068
    void *reserved6c;
    void(__cdecl *remove)(Vm, int); // 070
    int(__cdecl *top)(Vm);          // 074
    void *reserved78[8];
    void(__cdecl *pushClosure)(Vm, Callback, int); // 098
    void *reserved9c[4];
    void(__cdecl *pushString)(Vm, const char *, int); // 0ac
    void *reservedb0[14];
    int(__cdecl *getString)(Vm, int, const char **); // 0e8
    void *reservedec[8];
    void(__cdecl *setReleaseHook)(Vm, int, ReleaseHook); // 10c
    void *reserved110[6];
    int(__cdecl *setInstance)(Vm, int, void *); // 128
    void *reserved12c[3];
    int(__cdecl *newInstance)(Vm, int); // 138
    void *reserved13c[8];
    void(__cdecl *pushRoot)(Vm); // 15c
    void *reserved160[4];
    int(__cdecl *newSlot)(Vm, int, int); // 170
    void *reserved174[26];
    int(__cdecl *error)(Vm, const char *); // 1dc
    void *reserved1e0[4];
    void(__cdecl *pushObject)(Vm, ScriptObject); // 1f0
};
struct FileService : Ref {
    virtual int lookup(const char *, void **) = 0; // virtual slot 3
};
