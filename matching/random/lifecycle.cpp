// Model of the plugin exports and their interfaces, built together with exception.cpp.
inline void* operator new(unsigned, void* storage) noexcept { return storage; }

#include "interfaces.hpp"

void* operator new(unsigned size) {
    if (avs::allocator) return avs::allocator->allocate(size);
    void* result = avs::malloc(size);
    if (result) return result;
    throw abi::BadAlloc();
}

namespace avs {
extern "C" int __stdcall avs_initialize_instance(Unknown* host) {
    // The allocator is optional. Only the fallback path throws on failure.
    host->query(allocId, (void**)&allocator);
    if (host->query(registryId, (void**)&registry) < 0 ||
        host->query(logId, (void**)&logService) < 0)
        return 0x80004005;
    Api* api;
    if (allocator) {
        api = static_cast<Api*>(allocator->allocate(sizeof(Api)));
    } else {
        api = static_cast<Api*>(malloc(sizeof(Api)));
        if (!api) throw abi::BadAlloc();
    }
    if (api) {
        instance = new (api) Api;
    } else {
        instance = nullptr;
        if (logService) logService->error(format, module, allocationError);
        return 0x80004005;
    }
    registry->add(instance);
    // Script registration errors are logged but do not undo registration.
    if (host->query(scriptId, (void**)&script) < 0) {
        if (logService) logService->warn(format, module, noScript);
    } else if (bindScript() < 0) {
        if (logService) logService->error(format, module, initError);
    }
    if (logService) logService->info(format, module, ready);
    return 0;
}

template<class T> void drop(T*& p) {
    if (p) { p->release(); p = nullptr; }
}

extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (registry) registry->remove(instance);
        if (instance->release() && logService)
            logService->warn(format, module, refError);
    }
    // The instance pointer is not cleared by this entry point.
    drop(script);
    drop(registry);
    drop(allocator);
    if (logService) logService->info(format, module, stopped);
    drop(logService);
    return 0;
}
} // namespace avs

extern "C" void __cdecl free(void*);
extern "C" int __cdecl memcmp(const void*, const void*, unsigned);
extern "C" long _InterlockedIncrement(volatile long*);
extern "C" long _InterlockedDecrement(volatile long*);
#pragma intrinsic(memcmp, _InterlockedIncrement, _InterlockedDecrement)

void __cdecl operator delete(void* storage) noexcept {
    if (avs::allocator) avs::allocator->deallocate(storage);
    else free(storage);
}

namespace avs {
static int queryFor(Unknown* object, const Id& key, const Id& id, void** out) {
    if (!out) return 0x80070057;
    if (memcmp(&id, &key, sizeof(Id))) return 0x80004002;
    *out = object;
    object->retain();
    return 0;
}

int __stdcall Api::query(const Id& id, void** out) { return queryFor(this, apiId, id, out); }
int __stdcall Mt::query(const Id& id, void** out) { return queryFor(this, mtId, id, out); }
int __stdcall Lcg::query(const Id& id, void** out) { return queryFor(this, lcgId, id, out); }

unsigned __stdcall Counted::retain() {
    _InterlockedIncrement(&references);
    return references;
}

template<class T> unsigned dropReference(T* object) {
    long remaining = _InterlockedDecrement(&object->references);
    if (!remaining) {
        delete object;
        return 0;
    }
    return object->references;
}

unsigned __stdcall Api::release() { return dropReference(this); }
unsigned __stdcall Generator::release() { return dropReference(this); }

} // namespace avs

// Keep the CRT forwarding call distinct from the allocator dispatch.
#pragma optimize("s", on)
__declspec(noinline) void __cdecl operator delete(void* storage, unsigned) noexcept {
    ::operator delete(storage);
}
#pragma optimize("", on)
