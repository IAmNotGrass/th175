#include "script.hpp"
extern "C" {
extern ScriptService *script;
extern FileService *files;
extern ScriptObject csvClass;
__declspec(selectany) extern const char argumentError[] = "invalid arguments";
int __cdecl registerClass(Vm);
int __cdecl releaseObject(void *, int);
int __cdecl openCsvCallback(Vm);

int __cdecl openCsvCallback(Vm vm) {
    int top = script->top(vm);
    if (top - 1 != 1)
        return script->error(vm, argumentError);
    int index = 2;
    const char *st_filepath;
    script->getString(vm, index++, &st_filepath);
    void *p_csv = nullptr;
    if (files->lookup(st_filepath, &p_csv) < 0)
        return 0;
    script->pushObject(vm, csvClass);
    script->newInstance(vm, -1);
    script->remove(vm, -2);
    script->setInstance(vm, -1, p_csv);
    script->setReleaseHook(vm, -1, releaseObject);
    return 1;
}
}
