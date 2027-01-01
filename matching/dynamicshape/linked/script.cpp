#include "interfaces.hpp"
#include "trail.hpp"
namespace AVS
{
namespace DynamicShape
{
extern "C" int __cdecl createTrail(Vm vm)
{
    if (services.scriptService->top(vm) - 1 != 3)
        return services.scriptService->error(vm, labels.createError);
    int length = 16;
    services.scriptService->integer(vm, 2, &length);
    float width = 5.0f;
    services.scriptService->getFloat(vm, 3, &width);
    Unknown *texture = nullptr;
    services.scriptService->getInstance(vm, 4, (void **)&texture, nullptr);
    Trail *trail = apiInstance->create(length, width, texture);
    if (!trail)
        return 0;
    services.scriptService->pushObject(vm, remaining.scriptValue);
    services.scriptService->newInstance(vm, -1);
    services.scriptService->remove(vm, -2);
    services.scriptService->setInstance(vm, -1, trail);
    services.scriptService->releaseHook(vm, -1, releaseTrail);
    return 1;
}
extern "C" int __cdecl push(Vm vm)
{
    Trail *trail = nullptr;
    services.scriptService->getInstance(vm, 1, (void **)&trail, nullptr);
    if (trail)
    {
        float x = 0;
        services.scriptService->getFloat(vm, 2, &x);
        float y = 0;
        services.scriptService->getFloat(vm, 3, &y);
        float z = 0;
        services.scriptService->getFloat(vm, 4, &z);
        trail->push(x, y, z);
    }
    return 0;
}
extern "C" int __cdecl reset(Vm vm)
{
    Trail *trail = nullptr;
    services.scriptService->getInstance(vm, 1, (void **)&trail, nullptr);
    if (trail)
        trail->reset();
    return 0;
}
} // namespace DynamicShape
} // namespace AVS
