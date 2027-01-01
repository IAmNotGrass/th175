#include <string>
#include <cstring>
#include "interfaces.hpp"
#include "ripple.hpp"

namespace AVS
{
namespace DynamicTexture
{

// This release hook returns zero. No ownership transfer is inferred here.
extern "C" int __cdecl releaseCallback(Vm)
{
    return 0;
}

// 013a2930--013a2a2a.
extern "C" int __cdecl constructCallback(Vm vm)
{
    if (services.script->top(vm) - 1 != 2)
        return services.script->error(vm, labels.createError);
    int width = 256;
    int height = 256;
    services.script->integer(vm, 2, &width);
    services.script->integer(vm, 3, &height);
    Ripple *object = instance->create(width, height);
    if (!object)
        return 0;
    services.script->pushObject(vm, app.scriptClass);
    services.script->newInstance(vm, -1);
    services.script->remove(vm, -2);
    services.script->setInstance(vm, -1, object);
    services.script->releaseHook(vm, -1, releaseCallback);
    return 1;
}

// 013a2ac0--013a2ce2; std::string also emits the original MSVC helpers.
int __cdecl getCallback(Vm vm)
{
    const char *name;
    services.script->getString(vm, 2, &name);
    Ripple *object = nullptr;
    services.script->getInstance(vm, 1, reinterpret_cast<void **>(&object), nullptr);
    if (std::strcmp(name, labels.widthName) == 0)
    {
        float first = 0, second = 0, result = 0;
        object->getSize(&result, &second, &first);
        services.script->pushInteger(vm, static_cast<int>(result));
    }
    else if (std::strcmp(name, labels.heightName) == 0)
    {
        float first = 0, second = 0, result = 0;
        object->getSize(&first, &result, &second);
        services.script->pushInteger(vm, static_cast<int>(result));
    }
    else if (std::strcmp(name, labels.tallName) == 0)
    {
        float first = 0, second = 0, result = 0;
        object->getSize(&first, &second, &result);
        services.script->pushInteger(vm, static_cast<int>(result));
    }
    else
    {
        std::string message(labels.indexPrefix, 11);
        message.append(name);
        message.append(labels.indexSuffix);
        return services.script->error(vm, message.c_str());
    }
    return 1;
}

// 013a2cf0--013a2d27.
extern "C" int __cdecl stepCallback(Vm vm)
{
    Ripple *object = nullptr;
    services.script->getInstance(vm, 1, reinterpret_cast<void **>(&object), nullptr);
    if (object)
        object->update();
    return 0;
}

} // namespace DynamicTexture
} // namespace AVS
