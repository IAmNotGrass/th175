struct Service {
    virtual int __stdcall query(const void *, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
};
// Inferred x86 Squirrel callbacks. Compile with the pinned MSVC /Od /ZI /JMC /RTC1 flags.
struct Vm;
struct Object {
    unsigned type;
    union {
        int integer;
        void *pointer;
        float number;
    } value;
};
struct Csv {
    virtual void slot0();
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int count();
    virtual void slot4();
    virtual void slot5();
    virtual void set(int, int, const char *);
    virtual void slot7();
    virtual void slot8();
    virtual void slot9();
    virtual void swapRow(int, int);
};
struct ScriptApi {
    void *reserved00[29];
    int(__cdecl *getTop)(Vm *);
    void *reserved78[15];
    void(__cdecl *pushInteger)(Vm *, int);
    void *reservedb8[12];
    int(__cdecl *getString)(Vm *, int, const char **);
    int(__cdecl *getInteger)(Vm *, int, int *);
    void *reservedf0[15];
    int(__cdecl *getInstanceUp)(Vm *, int, void **, void *);
    void *reserved130[43];
    int(__cdecl *throwError)(Vm *, const char *);
    void *reserved1e0[3];
    int(__cdecl *getObject)(Vm *, int, Object *);
};
extern "C" {
extern ScriptApi *squirrel;
extern const char invalidInstance[], invalidArguments[];
int __cdecl fileNextIndex(Vm *p_csv_vm) {
    Csv *p_csv = nullptr;
    squirrel->getInstanceUp(p_csv_vm, 1, reinterpret_cast<void **>(&p_csv), nullptr);
    if (!p_csv)
        return squirrel->throwError(p_csv_vm, invalidInstance);
    int index = 2;
    Object obj;
    squirrel->getObject(p_csv_vm, index, &obj);
    if (obj.type == 0x01000001) {
        squirrel->pushInteger(p_csv_vm, 0);
        return 1;
    }
    int ite = 0;
    squirrel->getInteger(p_csv_vm, index++, &ite);
    ++ite;
    if (ite >= p_csv->count())
        return 0;
    squirrel->pushInteger(p_csv_vm, ite);
    return 1;
}
int __cdecl releaseService(void *context) {
    Service *service = static_cast<Service *>(context);
    if (service)
        service->release();
    return 0;
}
int __cdecl fileSet(Vm *vm) {
    Csv *p_csv = nullptr;
    squirrel->getInstanceUp(vm, 1, reinterpret_cast<void **>(&p_csv), nullptr);
    if (!p_csv)
        return squirrel->throwError(vm, invalidInstance);
    int count = squirrel->getTop(vm);
    if (count - 1 != 3)
        return squirrel->throwError(vm, invalidArguments);
    int x = -1;
    squirrel->getInteger(vm, 2, &x);
    int y = -1;
    squirrel->getInteger(vm, 3, &y);
    const char *st_data = nullptr;
    squirrel->getString(vm, 4, &st_data);
    p_csv->set(x, y, st_data);
    return 0;
}
int __cdecl fileSwapRow(Vm *vm) {
    Csv *p_csv = nullptr;
    squirrel->getInstanceUp(vm, 1, reinterpret_cast<void **>(&p_csv), nullptr);
    if (!p_csv)
        return squirrel->throwError(vm, invalidInstance);
    int argumentCount = squirrel->getTop(vm) - 1;
    if (argumentCount != 2)
        return squirrel->throwError(vm, invalidArguments);
    int position1 = -1;
    squirrel->getInteger(vm, 2, &position1);
    int position2 = -1;
    squirrel->getInteger(vm, 3, &position2);
    p_csv->swapRow(position1, position2);
    return 0;
}
}
