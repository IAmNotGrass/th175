#include "interfaces.hpp"

namespace AVS { namespace KeyBuffer {
// Object order places these two globals after the rings from api.cpp.
alignas(8) unsigned keyWrite;
long previousProc;

extern "C" int __cdecl flushCallback(Vm vm) {
    if (services.script->top(vm) - 1 != 0)
        return services.script->error(vm, labels.flushError);
    instance->clear();
    return 0;
}

extern "C" int __cdecl getCharCallback(Vm vm) {
    if (services.script->top(vm) - 1 != 0)
        return services.script->error(vm, labels.getCharError);
    char value[2];
    value[0] = instance->get();
    value[1] = 0;
    services.script->pushString(vm, value, -1);
    return 1;
}

extern "C" int __cdecl enableImeCallback(Vm) {
    return 0;
}

extern "C" int __cdecl getEventCallback(Vm vm) {
    if (services.script->top(vm) - 1 != 0)
        return services.script->error(vm, labels.getEventError);
    const unsigned value = instance->getKey();
    services.script->pushInteger(vm, value);
    return 1;
}

static void addMethod(Vm vm, const char* name, Callback method) {
    services.script->pushString(vm, name, -1);
    services.script->closure(vm, method, 0);
    services.script->newSlot(vm, -3, 0);
}

extern "C" int __cdecl bindScript() {
    Vm vm = services.script->vm();
    services.script->pushRoot(vm);
    addMethod(vm, labels.flushName, flushCallback);
    addMethod(vm, labels.getCharName, getCharCallback);
    addMethod(vm, labels.enableImeName, enableImeCallback);
    addMethod(vm, labels.getEventName, getEventCallback);
    services.script->pop(vm, 1);
    return 0;
}

} } // namespace AVS::KeyBuffer
