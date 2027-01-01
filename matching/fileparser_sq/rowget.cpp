// Static reconstruction of the index instance's _get callback.
struct Vm;
struct FileInstance {
    virtual int __stdcall query(const void *, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int row();
    virtual int column();
    virtual const char *cell(int, int);
    virtual void slot6();
    virtual int codepage();
};
struct IndexRef {
    FileInstance *owner;
    int index;
};
struct ScriptApi {
    unsigned char pad70[0x70];
    void(__cdecl *remove)(Vm *, int);
    int(__cdecl *top)(Vm *);
    unsigned char pad78[0x34];
    void(__cdecl *pushString)(Vm *, const char *, int);
    unsigned char padb0[0x3c];
    int(__cdecl *getInteger)(Vm *, int, int *);
    unsigned char padf0[0x3c];
    int(__cdecl *getInstance)(Vm *, int, void **, void *);
    unsigned char pad130[0xac];
    int(__cdecl *raiseError)(Vm *, const char *);
};
extern "C" {
extern ScriptApi *fileScript;
extern const char invalidInstance[], invalidArguments[];
int __cdecl getIndexCell(Vm *vm) {
    IndexRef *p_instance = nullptr;
    fileScript->getInstance(vm, 1, reinterpret_cast<void **>(&p_instance), nullptr);
    if (!p_instance)
        return fileScript->raiseError(vm, invalidInstance);
    int count = fileScript->top(vm);
    if (count - 1 != 1)
        return fileScript->raiseError(vm, invalidArguments);
    int i = 2;
    int ite = -1;
    if (fileScript->getInteger(vm, i++, &ite) < 0)
        return 0;
    if (ite < 0 || ite >= p_instance->owner->column())
        return fileScript->raiseError(vm, invalidArguments);
    const char *result = p_instance->owner->cell(ite, p_instance->index);
    if (!result)
        return 0;
    fileScript->pushString(vm, result, -1);
    return 1;
}
}
