#include "interfaces.hpp"
#include "script_registration.hpp"

// Registration and callbacks use the host script interface declared in interfaces.hpp.
namespace AVS { namespace Random {

extern "C" int __cdecl releaseCallback(Vm object) {
    if (object) static_cast<Generator*>(object)->release();
    return 0;
}

extern "C" int __cdecl constructCallback(Vm vm) {
    int count = script->top(vm) - 1;
    if (count != 1 && count != 2) return script->error(vm, labels.constructorError);
    unsigned type = 0;
    script->integer(vm, 2, &type);
    Generator* object = instance->create(type);
    if (!object) return 0;
    if (count == 2) {
        unsigned value = 0;
        script->integer(vm, 3, &value);
        object->seed(value);
    }
    script->pushObject(vm, services.scriptClass);
    script->newInstance(vm, -1);
    script->remove(vm, -2);
    script->setInstance(vm, -1, object);
    script->releaseHook(vm, -1, releaseCallback);
    return 1;
}

extern "C" int __cdecl seedCallback(Vm vm) {
    Generator* object = nullptr;
    script->getInstance(vm, 1, &object, nullptr);
    if (!object) return script->error(vm, labels.seedError);
    unsigned value;
    script->integer(vm, 2, &value);
    const int result = object->seed(value);
    script->pushInteger(vm, result);
    return 1;
}

extern "C" int __cdecl nextCallback(Vm vm) {
    Generator* object = nullptr;
    script->getInstance(vm, 1, &object, nullptr);
    if (!object) return script->error(vm, labels.nextError);
    const unsigned result = object->next() & 0x7fffffu;
    script->pushInteger(vm, result);
    return 1;
}

static void addMethod(Vm vm, const char* name, Callback method) {
    RandomScriptRegistration::addMethod(script, vm, name, method);
}

static void addConstant(Vm vm, const char* name, unsigned value) {
    RandomScriptRegistration::addConstant(script, vm, name, value);
}

extern "C" __declspec(noinline) int __cdecl bindScript() {
    Vm vm = script->vm();
    script->pushRoot(vm);
    addMethod(vm, labels.creatorName, constructCallback);
    script->pop(vm, 1);
    script->newClass(vm, 0);
    addMethod(vm, labels.seedName, seedCallback);
    addMethod(vm, labels.nextName, nextCallback);
    addMethod(vm, labels.callName, nextCallback);
    script->getObject(vm, -1, &services.scriptClass);
    // This external root belongs to the owning Shared table, not the COM service reference.
    script->addRef(vm, &services.scriptClass);
    script->pop(vm, 1);
    addConstant(vm, labels.standardName, 0);
    addConstant(vm, labels.mtName, 1);
    return 0;
}
} } // namespace AVS::Random
