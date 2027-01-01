// Static reconstruction of the index instance's _get callback.
struct Vm;
#include "index_ref.hpp"
#include "file_index_script.hpp"
extern "C" {
extern FileIndexScriptApi *fileScript;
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
