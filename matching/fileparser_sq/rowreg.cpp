#include "csv_api.hpp"

extern "C" {
extern ScriptApi *scriptApi;
extern ScriptObject rowClass;
extern const char nextIndexName[], indexGetName[];
int __cdecl rowNextIndexCallback(Vm);
int __cdecl rowIndexGetCallback(Vm);

int __cdecl registerRows(Vm vm) {
    scriptApi->newClass(vm, 0);
    scriptApi->pushString(vm, nextIndexName, -1);
    scriptApi->closure(vm, rowNextIndexCallback, 0);
    scriptApi->newSlot(vm, -3, 0);
    scriptApi->pushString(vm, indexGetName, -1);
    scriptApi->closure(vm, rowIndexGetCallback, 0);
    scriptApi->newSlot(vm, -3, 0);
    scriptApi->getObject(vm, -1, &rowClass);
    scriptApi->addRef(vm, &rowClass);
    scriptApi->pop(vm, 1);
    return 0;
}
}
