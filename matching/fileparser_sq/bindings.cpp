#include "script.hpp"
extern "C" {
extern ScriptService *script;
extern FileService *files;
extern ScriptObject csvClass;
__declspec(selectany) extern const char openCsvName[] = "_fileparser_opencsv";
int __cdecl registerClass(Vm);
int __cdecl releaseObject(void *, int);
int __cdecl openCsvCallback(Vm);

int __cdecl registerBindings() {
    Vm vm = script->rootVm();
    script->pushRoot(vm);
    script->pushString(vm, openCsvName, -1);
    script->pushClosure(vm, openCsvCallback, 0);
    script->newSlot(vm, -3, 0);
    registerClass(vm);
    script->pop(vm, 1);
    return 0;
}
}
