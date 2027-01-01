#include "interfaces.hpp"

// Model the MSVC x86 exception ABI without pulling in the C++ headers.
namespace std {
struct Message {
    const char* text;
    bool owned;
};

extern "C" void __cdecl __std_exception_copy(const Message*, Message*) noexcept;
extern "C" void __cdecl __std_exception_destroy(Message*) noexcept;

class exception {
public:
    exception(const exception&) noexcept;
    virtual ~exception() noexcept { __std_exception_destroy(&message); }
    virtual const char* what() const noexcept;

protected:
    explicit exception(const char* literal) noexcept : message{} { message.text = literal; }
    Message message;
};

inline exception::exception(const exception& source) noexcept : message{} {
    __std_exception_copy(&source.message, &message);
}

inline const char* exception::what() const noexcept {
    return message.text ? message.text : avs::labels.unknownException;
}

class bad_alloc : public exception {
public:
    bad_alloc() noexcept;
    bad_alloc(const bad_alloc&) noexcept;
};

inline bad_alloc::bad_alloc() noexcept : exception(avs::labels.badAllocation) {}
inline bad_alloc::bad_alloc(const bad_alloc& source) noexcept : exception(source) {}

static_assert(sizeof(Message) == 8 && sizeof(exception) == 12 && sizeof(bad_alloc) == 12, "x86 only");
} // namespace std

// Placement construction uses the host allocator when available.
inline void operator delete(void*, void*) noexcept {}
inline void* operator new(unsigned, void* storage) noexcept { return storage; }

void* operator new(unsigned size) {
    if (avs::services.allocator) return avs::services.allocator->allocate(size);
    void* result = avs::malloc(size);
    if (result) return result;
    throw std::bad_alloc();
}

namespace AVS { namespace KeyBuffer {
Logger* logService;

extern "C" __declspec(dllimport) long __stdcall GetWindowLongA(void*, int);
extern "C" __declspec(dllimport) long __stdcall SetWindowLongA(void*, int, long);

// /EHsc assumes C entry points cannot throw. The observed failure path
// nevertheless throws bad_alloc. Keep C4297 visible in the build log.
extern "C" int __stdcall avs_initialize_instance(Unknown* host) {
    // Only the fallback allocator throws on failure.
    if (host->query(labels.allocId, (void**)&services.allocator) < 0 ||
        host->query(labels.registryId, (void**)&services.registry) < 0 ||
        host->query(labels.logId, (void**)&logService) < 0)
        return 0x80004005;
    Api* api;
    if (services.allocator) {
        api = static_cast<Api*>(services.allocator->allocate(sizeof(Api)));
    } else {
        api = static_cast<Api*>(malloc(sizeof(Api)));
        if (!api) throw std::bad_alloc();
    }
    if (api) {
        instance = new (api) Api;
    } else {
        instance = nullptr;
        if (logService) logService->error(labels.format, labels.module, labels.allocationError);
        return 0x80004005;
    }
    services.registry->add(instance);
    // This ABI relies on query writing a null result when the service is absent.
    WindowService* window;
    host->query(labels.windowId, (void**)&window);
    if (window) {
        void* handle = window->handle();
        previousProc = GetWindowLongA(handle, -4);
        SetWindowLongA(handle, -4, reinterpret_cast<long>(windowProc));
        window->release();
    }

    if (host->query(labels.scriptId, (void**)&services.script) < 0) {
        if (logService) logService->warn(labels.format, labels.module, labels.noScript);
    } else if (bindScript() < 0) {
        if (logService) logService->error(labels.format, labels.module, labels.initError);
    }
    if (logService) logService->info(labels.format, labels.module, labels.ready);
    return 0;
}

template<class T> void drop(T*& p) {
    if (p) { p->release(); p = nullptr; }
}

extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (services.registry) services.registry->remove(instance);
        if (instance->release() && logService)
            logService->warn(labels.format, labels.module, labels.refError);
    }
    // The instance pointer is not cleared by this entry point.
    drop(services.script);
    drop(services.registry);
    drop(services.allocator);
    if (logService) logService->info(labels.format, labels.module, labels.stopped);
    drop(logService);
    return 0;
}
} } // namespace AVS::KeyBuffer

extern "C" void __cdecl free(void*);
extern "C" int __cdecl memcmp(const void*, const void*, unsigned);
extern "C" long _InterlockedIncrement(volatile long*);
extern "C" long _InterlockedDecrement(volatile long*);
#pragma intrinsic(memcmp, _InterlockedIncrement, _InterlockedDecrement)

void __cdecl operator delete(void* storage) noexcept {
    if (avs::services.allocator) avs::services.allocator->deallocate(storage);
    else free(storage);
}

namespace AVS { namespace KeyBuffer {

static int queryFor(Unknown* object, const Id& key, const Id& id, void** out) {
    if (!out) return 0x80070057;
    if (memcmp(&id, &key, sizeof(Id))) return 0x80004002;
    *out = object;
    object->retain();
    return 0;
}

int __stdcall Api::query(const Id& id, void** out) { return queryFor(this, labels.apiId, id, out); }
unsigned __stdcall Api::retain() {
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
} } // namespace AVS::KeyBuffer
