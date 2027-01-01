#pragma once
namespace AVS {
namespace PLangEx {
// VM operations invoked through the script service vtable.
struct Script : IUnknown {
    virtual void *loadContext(const char *) = 0;
    virtual void unregisterVM(void *) = 0;
    virtual int getState(void *) = 0;
    virtual void *getContext(void *) = 0;
    virtual void setBlankLineSkip(void *, bool) = 0;
    virtual void registerVM(void *, void *) = 0;
    virtual void reserved9() = 0;
    virtual void interactive(void *) = 0;
    virtual void registerSecond(void *) = 0;
    virtual void reserved12() = 0;
    virtual void registerFirst(void *) = 0;
    virtual void reserved14() = 0;
    virtual void schedule(void *, void *) = 0;
    virtual void setEvent(void *, int) = 0;
    virtual bool getEvent(void *, int) = 0;
    virtual void resetEvent(void *, int) = 0;
    virtual void reserved19() = 0;
    virtual void goSub(void *, const char *const *) = 0;
    virtual void goTo(void *, const char *const *) = 0;
    virtual void reserved22() = 0;
    virtual void reserved23() = 0;
    virtual void reserved24() = 0;
    virtual void reserved25() = 0;
    virtual void reserved26() = 0;
    virtual void reserved27() = 0;
    virtual int tableName(void *, char *, int) = 0;
    virtual int dispatch(void *, const void *) = 0;
    virtual int routineName(void *, char *, int) = 0;
    virtual void reserved31() = 0;
    virtual void reserved32() = 0;
    virtual int load(void *, const char *) = 0;
    virtual const char *literal(void *, int) = 0;
};
extern Script *script;
extern IUnknown *extra;
// This interface passes the two-word script object by value.
struct ScriptObject {
    int type;
    void *value;
};
using Callback = int(__cdecl *)(void *);
// Squirrel exposes a vtable followed by a table of cdecl function pointers.
struct ScriptAPI : IUnknown {
    virtual void reserved() = 0;
    virtual void *getVm() = 0;
    unsigned char pad4[0x64];
    void(__cdecl *pop)(void *, int);
    unsigned char pad6c[4];
    void(__cdecl *remove)(void *, int);
    int(__cdecl *getTop)(void *);
    unsigned char pad78[0x20];
    void(__cdecl *newClosure)(void *, Callback, int);
    unsigned char pad9c[0x10];
    void(__cdecl *pushString)(void *, const char *, int);
    unsigned char padb0[4];
    void(__cdecl *pushInteger)(void *, int);
    void(__cdecl *pushBool)(void *, int);
    unsigned char padbc[0x2c];
    int(__cdecl *getString)(void *, int, const char **);
    int(__cdecl *getInteger)(void *, int, int *);
    unsigned char padf0[4];
    int(__cdecl *getBool)(void *, int, int *);
    unsigned char padf8[0x14];
    void(__cdecl *setReleaseHook)(void *, int, int(__cdecl *)(void *, int));
    unsigned char pad110[0x18];
    int(__cdecl *setInstance)(void *, int, void *);
    int(__cdecl *getInstance)(void *, int, void **, void *);
    unsigned char pad130[4];
    int(__cdecl *newClass)(void *, int);
    int(__cdecl *createInstance)(void *, int);
    unsigned char pad13c[0x20];
    void(__cdecl *pushRoot)(void *);
    unsigned char pad160[4];
    void(__cdecl *pushConstants)(void *);
    unsigned char pad168[8];
    int(__cdecl *newSlot)(void *, int, int);
    unsigned char pad174[0x10];
    int(__cdecl *set)(void *, int);
    unsigned char pad188[0x54];
    int(__cdecl *error)(void *, const char *);
    unsigned char pad1e0[0xc];
    int(__cdecl *getObject)(void *, int, ScriptObject *);
    void(__cdecl *pushObject)(void *, ScriptObject);
    void(__cdecl *addRef)(void *, ScriptObject *);
};
extern ScriptObject vmClass;
__forceinline ScriptAPI *sq() {
    return static_cast<ScriptAPI *>(extra);
}
__forceinline void bind(void *vm, const char *name, Callback cb) {
    sq()->pushString(vm, name, -1);
    sq()->newClosure(vm, cb, 0);
    sq()->newSlot(vm, -3, 0);
}
__forceinline void constant(void *vm, const char *name, int value) {
    sq()->pushConstants(vm);
    sq()->pushString(vm, name, -1);
    sq()->pushInteger(vm, value);
    sq()->set(vm, -3);
    sq()->pop(vm, 1);
}
struct Instance;
struct PositionNode;

struct Context {
    virtual void reserved0() = 0;
    virtual void reserved1() = 0;
    virtual unsigned __stdcall release() = 0;
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void *resolve(void *) = 0;
};
} // namespace PLangEx
} // namespace AVS
