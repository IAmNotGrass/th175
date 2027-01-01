#pragma once
// Shared Squirrel table view for the two callbacks using fileScript.
struct Vm;
struct ScriptObject;
using ReleaseHook = int(__cdecl *)(void *, int);
struct FileIndexScriptApi {
    unsigned char pad70[0x70];
    void(__cdecl *remove)(Vm *, int);
    int(__cdecl *top)(Vm *);
    unsigned char pad78[0x34];
    void(__cdecl *pushString)(Vm *, const char *, int);
    unsigned char padb0[4];
    void(__cdecl *pushInteger)(Vm *, int);
    unsigned char padb8[0x30];
    int(__cdecl *getString)(Vm *, int, const char **);
    int(__cdecl *getInteger)(Vm *, int, int *);
    unsigned char padf0[0x1c];
    void(__cdecl *setReleaseHook)(Vm *, int, ReleaseHook);
    unsigned char pad110[0x18];
    int(__cdecl *setInstance)(Vm *, int, void *);
    int(__cdecl *getInstance)(Vm *, int, void **, void *);
    unsigned char pad130[8];
    int(__cdecl *createInstance)(Vm *, int);
    unsigned char pad13c[0xa0];
    int(__cdecl *raiseError)(Vm *, const char *);
    unsigned char pad1e0[0x10];
    void(__cdecl *pushObject)(Vm *, ScriptObject);
};
