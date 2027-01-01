// Static reconstruction for the indexed CSV instance callbacks.
struct Vm;
struct ScriptObject {
    unsigned type, value;
};
struct FileInstance {
    virtual int __stdcall query(const void *, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int row();
    virtual int column();
};
struct IndexRef {
    FileInstance *owner;
    int index;
};
static_assert(sizeof(IndexRef) == 8, "x86 index reference");
struct ScriptApi {
    void *beforeTop[29];
    int(__cdecl *top)(Vm *);
    void *beforePushInteger[15];
    void(__cdecl *pushInteger)(Vm *, int);
    void *beforeInteger[13];
    int(__cdecl *integer)(Vm *, int, int *);
    void *beforeInstance[15];
    int(__cdecl *getInstance)(Vm *, int, void **, void *);
    void *beforeError[43];
    int(__cdecl *error)(Vm *, const char *);
    void *beforeObject[3];
    int(__cdecl *getObject)(Vm *, int, ScriptObject *);
};
extern "C" {
extern ScriptApi *squirrel;
extern const char invalidInstance[];
int __cdecl indexNextCallback(Vm *vm) {
    IndexRef *p_instance = nullptr;
    squirrel->getInstance(vm, 1, reinterpret_cast<void **>(&p_instance), nullptr);
    if (!p_instance)
        return squirrel->error(vm, invalidInstance);
    int index = 2;
    ScriptObject obj;
    squirrel->getObject(vm, index, &obj);
    if (obj.type == 0x01000001) {
        squirrel->pushInteger(vm, 0);
        return 1;
    }
    int ite = 0;
    squirrel->integer(vm, index++, &ite);
    ++ite;
    if (ite >= p_instance->owner->column() - 1)
        return 0;
    squirrel->pushInteger(vm, ite);
    return 1;
}
int __cdecl releaseIndex(void *context, int) {
    IndexRef *p_instance = static_cast<IndexRef *>(context);
    if (p_instance) {
        p_instance->owner->release();
        delete p_instance;
    }
    return 0;
}
}
