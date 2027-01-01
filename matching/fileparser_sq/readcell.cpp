#include "csv_api.hpp"
extern "C" {
extern ScriptApi *scriptApi;
extern const char invalidInstance[], invalidArguments[];

int __cdecl getCallback(Vm vm) {
    Csv *p_csv = nullptr;
    scriptApi->getInstance(vm, 1, &p_csv, nullptr);
    if (!p_csv)
        return scriptApi->error(vm, invalidInstance);
    int count = scriptApi->top(vm);
    if (count - 1 != 2)
        return scriptApi->error(vm, invalidArguments);
    int i = 2;
    int x = -1;
    int y = -1;
    scriptApi->integer(vm, i++, &x);
    scriptApi->integer(vm, i++, &y);
    const char *result = p_csv->get(x, y);
    if (!result)
        return 0;
    scriptApi->pushString(vm, result, -1);
    return 1;
}
}
