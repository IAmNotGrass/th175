#pragma once

namespace RandomScriptRegistration {

// Use the service variable by reference: host calls may change it before the
// next operation. Preserve the modeled unchecked statuses and existing pops.
template <class Service, class Vm, class Callback>
inline void addMethod(Service *&script, Vm vm, const char *name, Callback method) {
    script->pushString(vm, name, -1);
    script->closure(vm, method, 0);
    script->newSlot(vm, -3, 0);
}

template <class Service, class Vm>
inline void addConstant(Service *&script, Vm vm, const char *name, unsigned value) {
    script->pushConstants(vm);
    script->pushString(vm, name, -1);
    script->pushInteger(vm, value);
    script->set(vm, -3);
    script->pop(vm, 1);
}

} // namespace RandomScriptRegistration
