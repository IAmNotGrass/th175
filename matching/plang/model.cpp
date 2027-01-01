extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
#ifdef AVS_PLANG_LINK
#define AVS_MESSAGES_HEADER "constants.hpp"
#endif
#include "avs_abi.hpp"
#include "script.hpp"
#ifndef AVS_PLANG_LINK
extern "C" unsigned long long printfFlags;
extern "C" __declspec(noinline) inline unsigned long long *__cdecl __local_stdio_printf_options() {
    return &printfFlags;
}
extern "C" int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *, void *,
                                               char *);
extern "C" int __cdecl formatText(char *out, const char *format, ...) {
    int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, out, ~0u, format, nullptr,
                                         reinterpret_cast<char *>(&format) + 4);
    return result < 0 ? -1 : result;
}

void *operator new(unsigned size) {
    return allocateStorage(size);
}
#endif
namespace AVS {
namespace PLangEx {
extern long long bufferCount;
char *allocateBuffer(unsigned bytes) {
    ++bufferCount;
    if (allocator)
        return static_cast<char *>(allocator->allocate(bytes));
    if (auto p = malloc(bytes))
        return static_cast<char *>(p);
    throw std::bad_alloc();
}

struct Squirrel : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void *vm() = 0;
};
struct ShaderHost : IUnknown {
    virtual void reserved3() = 0;
    virtual void setShader(const void *, unsigned, const char *, const char *) = 0;
};
// Only the relocation to this external resource is checked.
#ifndef AVS_PLANG_LINK
extern const unsigned char shaderData[];
#endif
int initializeScripts();
int __stdcall firstCallback(Context *, void *, int *);
int __stdcall secondCallback(Context *, void *, void *, int);
extern IUnknown *service3;
extern IUnknown *service1;
extern IUnknown *service4;
extern IUnknown *service2;
extern Logger *logger;
extern void *vmObject;
#ifndef AVS_PLANG_LINK
extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}};
extern const Id squirrelId = {{0xd8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id service1Id = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id scriptId = {{0x43b0b1cc, 0x4e4e2113, 0xac1e23ab, 0xedf0f2b6}};
extern const Id service3Id = {{0xeef6eac0, 0x4aa73836, 0xdbff1c99, 0x26af3239}};
extern const Id extraId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
extern const Id service2Id = {{0xf0460ee, 0x438303c7, 0x79f1cdb6, 0x4b5a88ff}};
extern const Id service4Id = {{0xfc1c8518, 0x41ee1932, 0xed733682, 0x6766132b}};
extern const char moduleName[] = "plang";
extern const char messageFormat[] = "%s: %s";
extern const char profile[] = "ps_4_0";
extern const char shaderEntry[] = "PS";
extern const char missing[] = "squirrel interface not found";
extern const char failure[] = "Initialize failure";
extern const char initialized[] = "initialized";
extern const char released[] = "released";
#endif
extern "C" int __stdcall avs_initialize_instance(IUnknown *registry) {
    registry->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (registry->query(service1Id, reinterpret_cast<void **>(&service1)) < 0 ||
        registry->query(loggerId, reinterpret_cast<void **>(&logger)) < 0 ||
        registry->query(service2Id, reinterpret_cast<void **>(&service2)) < 0 ||
        registry->query(service3Id, reinterpret_cast<void **>(&service3)) < 0)
        return 0x80004005;
    IUnknown *temporary = nullptr;
    if (service3->query(squirrelId, reinterpret_cast<void **>(&temporary)) >= 0) {
        vmObject = reinterpret_cast<Squirrel *>(temporary)->vm();
        if (vmObject)
            reinterpret_cast<ShaderHost *>(vmObject)->setShader(shaderData, 0x370, shaderEntry, profile);
        temporary->release();
    }
    service3->release();
    if (registry->query(service4Id, reinterpret_cast<void **>(&service4)) < 0 ||
        registry->query(scriptId, reinterpret_cast<void **>(&script)) < 0)
        return 0x80004005;
    script->registerFirst(reinterpret_cast<void *>(&firstCallback));
    script->registerSecond(reinterpret_cast<void *>(&secondCallback));
    if (registry->query(extraId, reinterpret_cast<void **>(&extra)) < 0) {
        if (logger)
            logger->warn(messageFormat, moduleName, missing);
    } else if (initializeScripts() < 0) {
        if (logger)
            logger->error(messageFormat, moduleName, failure);
    }
    if (logger)
        logger->info(messageFormat, moduleName, initialized);
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (script)
        script->release();
    script = nullptr;
    if (extra)
        extra->release();
    extra = nullptr;
    if (service1)
        service1->release();
    service1 = nullptr;
    if (service3)
        service3->release();
    service3 = nullptr;
    if (allocator)
        allocator->release();
    allocator = nullptr;
    if (logger)
        logger->info(messageFormat, moduleName, released);
    if (logger) {
        logger->release();
        logger = nullptr;
        return 0;
    }
    logger = nullptr;
    return 0;
}
extern "C" int __stdcall avs_interactive() {
    return 0;
}
extern "C" int __stdcall avs_post_render() {
    return 0;
}

} // namespace PLangEx
} // namespace AVS
