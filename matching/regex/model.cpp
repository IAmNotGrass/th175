#ifndef AVS_REGEX_LINK
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "api.hpp"
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned);
extern "C" void __cdecl free(void *) noexcept;
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, memcmp)
#include "array.hpp"
#else
#include "labels.hpp"
extern const char *const moduleName;
extern const char *const messageFormat;
#endif

namespace AVS {
namespace Regex {
#ifdef AVS_REGEX_LINK
constexpr auto &regexId = labels.regexId;
constexpr auto &matchError = labels.matchError;
constexpr auto &searchError = labels.searchError;
constexpr auto &allocationFailure = labels.allocationFailure;
constexpr auto &missingSquirrel = labels.missingSquirrel;
constexpr auto &initialized = labels.initialized;
constexpr auto &invalidRefCount = labels.invalidRefCount;
constexpr auto &released = labels.released;
constexpr auto &matchName = labels.matchName;
constexpr auto &searchName = labels.searchName;
constexpr auto &loggerId = labels.loggerId;
constexpr auto &allocatorId = labels.allocatorId;
constexpr auto &registryId = labels.registryId;
constexpr auto &squirrelId = labels.squirrelId;
#else
extern const Id regexId = {{0xe6fbf94f, 0x4d796cf1, 0xdc24eaa3, 0x97f8d01d}};
extern const char matchError[] = "invalid arguments. (USAGE: _regex_match(_st_text, _st_regex);)";
extern const char searchError[] = "invalid arguments. (USAGE: _regex_match(_st_text, _st_regex);)";
extern const char moduleName[] = "regex";
extern const char messageFormat[] = "%s: %s";
extern const char allocationFailure[] = "Allocation failure for RegexAPI.";
extern const char missingSquirrel[] = "squirrel interface not found";
extern const char initialized[] = "initialized";
extern const char invalidRefCount[] = "regex_api returned invalid refcount.";
extern const char released[] = "released";
extern const char matchName[] = "_regex_match";
extern const char searchName[] = "_regex_search";
extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x086ef185, 0x7d7e99f5}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id registryId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id squirrelId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
#endif

int __stdcall RegexAPI::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &regexId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall RegexAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall RegexAPI::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
using Vm = void *;

using ScriptCallback = int(__cdecl *)(Vm);
struct ScriptService : IUnknown {
    virtual void slot3() = 0;
    virtual Vm context() = 0;
    char reserved04[0x64];
    void(__cdecl *pop)(Vm, int);
    char reserved6c[8];
    int(__cdecl *top)(Vm);
    char reserved78[0x20];
    void(__cdecl *newClosure)(Vm, ScriptCallback, int);
    char reserved9c[0x10];
    void(__cdecl *pushString)(Vm, const char *, int);
    char reservedb0[8];
    void(__cdecl *pushBool)(Vm, int);
    char reservedbc[0x2c];
    int(__cdecl *getString)(Vm, int, const char **);
    char reservedec[0x70];
    void(__cdecl *pushRootTable)(Vm);
    char reserved160[0x10];
    int(__cdecl *newSlot)(Vm, int, int);
    char reserved174[0x68];
    int(__cdecl *error)(Vm, const char *);
};
extern ScriptService *g_squirrel;
extern RegexAPI *g_regex;
// Registration establishes no native type mask; getter failures are not handled by these historical callbacks.
int __cdecl matchCallback(Vm vm) {
    if (g_squirrel->top(vm) != 3)
        return g_squirrel->error(vm, matchError);
    const char *text = nullptr, *pattern = nullptr;
    g_squirrel->getString(vm, 2, &text);
    g_squirrel->getString(vm, 3, &pattern);
    bool result = g_regex->match(text, pattern);
    g_squirrel->pushBool(vm, result == 1);
    return 1;
}
int __cdecl searchCallback(Vm vm) {
    if (g_squirrel->top(vm) != 3)
        return g_squirrel->error(vm, searchError);
    const char *text = nullptr, *pattern = nullptr;
    g_squirrel->getString(vm, 2, &text);
    g_squirrel->getString(vm, 3, &pattern);
    bool result = g_regex->search(text, pattern);
    g_squirrel->pushBool(vm, result == 1);
    return 1;
}
extern Registry *registry;
extern Logger *logger;
__forceinline void bindScript(void *context, const char *name, ScriptCallback callback) {
    g_squirrel->pushString(context, name, -1);
    g_squirrel->newClosure(context, callback, 0);
    g_squirrel->newSlot(context, -3, 0);
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (host->query(registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(loggerId, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    g_regex = new RegexAPI;
    if (!g_regex) {
        if (logger)
            logger->error(messageFormat, moduleName, allocationFailure);
        return 0x80004005;
    }
    registry->add(g_regex);
    if (host->query(squirrelId, reinterpret_cast<void **>(&g_squirrel)) < 0) {
        if (logger)
            logger->warn(messageFormat, moduleName, missingSquirrel);
    } else {
        void *context = g_squirrel->context();
        g_squirrel->pushRootTable(context);
        bindScript(context, matchName, &matchCallback);
        bindScript(context, searchName, &searchCallback);
        g_squirrel->pop(context, 1);
    }
    if (logger)
        logger->info(messageFormat, moduleName, initialized);
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (g_regex) {
        if (registry)
            registry->remove(g_regex);
        if (g_regex->release() && logger)
            logger->warn(messageFormat, moduleName, invalidRefCount);
    }
    drop(g_squirrel);
    drop(registry);
    drop(allocator);
    if (logger) {
        logger->info(messageFormat, moduleName, released);
        drop(logger);
    }
    return 0;
}

} // namespace Regex
} // namespace AVS
