// Static reconstruction of the file parser's _get callback.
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
    virtual void slot5();
    virtual void slot6();
    virtual int codepage();
};
struct IndexRef {
    FileInstance *owner;
    int index;
};
using ReleaseHook = int(__cdecl *)(void *, int);
struct ScriptApi {
    unsigned char pad70[0x70];
    void(__cdecl *remove)(Vm *, int);
    unsigned char pad74[0x40];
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
extern "C" {
extern ScriptApi *fileScript;
extern ScriptObject indexClass;
__declspec(selectany) extern const char rowName[] = "row";
__declspec(selectany) extern const char columnName[] = "column";
__declspec(selectany) extern const char codepageName[] = "codepage";
__declspec(selectany) extern const char indexFormat[] = "the index \"%s\" is not found.";
int __cdecl compareIndex(const char *, const char *);
int __cdecl formatIndex(char *, const char *, ...);
int __cdecl releaseIndex(void *, int);
}
int __cdecl getFileIndex(Vm *vm) {
    const char *key = "";
    fileScript->getString(vm, 2, &key);
    FileInstance *p_instance = nullptr;
    fileScript->getInstance(vm, 1, reinterpret_cast<void **>(&p_instance), nullptr);
    if (!compareIndex(key, rowName)) {
        int row = p_instance->row();
        fileScript->pushInteger(vm, row);
    } else if (!compareIndex(key, columnName)) {
        int column = p_instance->column();
        fileScript->pushInteger(vm, column);
    } else if (!compareIndex(key, codepageName)) {
        int codepage = p_instance->codepage();
        fileScript->pushInteger(vm, codepage);
    } else {
        const char *cursor = key;
        // The debug build retains a loop back-edge after the error return.
        while (*cursor) {
            char st_message[1000] = "";
            formatIndex(st_message, indexFormat, key);
            return fileScript->raiseError(vm, st_message);
        }
        int row_index = 0;
        if (fileScript->getInteger(vm, 2, &row_index) < 0) {
            char st_message[1000] = "";
            formatIndex(st_message, indexFormat, key);
            return fileScript->raiseError(vm, st_message);
        }
        IndexRef *ref = new IndexRef;
        ref->owner = p_instance;
        ref->owner->retain();
        ref->index = row_index;
        fileScript->pushObject(vm, indexClass);
        fileScript->createInstance(vm, -1);
        fileScript->remove(vm, -2);
        fileScript->setInstance(vm, -1, ref);
        fileScript->setReleaseHook(vm, -1, releaseIndex);
    }
    return 1;
}
