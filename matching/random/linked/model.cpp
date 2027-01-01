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

namespace AVS { namespace Random {

Api* instance;

// /EHsc assumes C entry points cannot throw. The observed failure path
// nevertheless throws bad_alloc. Keep C4297 visible in the build log.
extern "C" int __stdcall avs_initialize_instance(Unknown* host) {
    // Only the fallback allocator throws on failure.
    host->query(labels.allocId, (void**)&services.allocator);
    if (host->query(labels.registryId, (void**)&services.registry) < 0 ||
        host->query(labels.logId, (void**)&services.logService) < 0)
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
        if (services.logService) services.logService->error(labels.format, labels.module, labels.allocationError);
        return 0x80004005;
    }
    services.registry->add(instance);
    // Script registration errors are logged but do not undo registration.
    if (host->query(labels.scriptId, (void**)&script) < 0) {
        if (services.logService) services.logService->warn(labels.format, labels.module, labels.noScript);
    } else if (bindScript() < 0) {
        if (services.logService) services.logService->error(labels.format, labels.module, labels.initError);
    }
    if (services.logService) services.logService->info(labels.format, labels.module, labels.ready);
    return 0;
}

template<class T> void drop(T*& p) {
    if (p) { p->release(); p = nullptr; }
}

extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (services.registry) services.registry->remove(instance);
        if (instance->release() && services.logService)
            services.logService->warn(labels.format, labels.module, labels.refError);
    }
    // The instance pointer is not cleared by this entry point.
    drop(script);
    drop(services.registry);
    drop(services.allocator);
    if (services.logService) services.logService->info(labels.format, labels.module, labels.stopped);
    drop(services.logService);
    return 0;
}
} } // namespace AVS::Random

extern "C" void __cdecl free(void*);
extern "C" int __cdecl memcmp(const void*, const void*, unsigned);
extern "C" long _InterlockedIncrement(volatile long*);
extern "C" long _InterlockedDecrement(volatile long*);
#pragma intrinsic(memcmp, _InterlockedIncrement, _InterlockedDecrement)

void __cdecl operator delete(void* storage) noexcept {
    if (avs::services.allocator) avs::services.allocator->deallocate(storage);
    else free(storage);
}

namespace AVS { namespace Random {

static int queryFor(Unknown* object, const Id& key, const Id& id, void** out) {
    if (!out) return 0x80070057;
    if (memcmp(&id, &key, sizeof(Id))) return 0x80004002;
    *out = object;
    object->retain();
    return 0;
}

int __stdcall Api::query(const Id& id, void** out) { return queryFor(this, labels.apiId, id, out); }
int __stdcall Mt::query(const Id& id, void** out) { return queryFor(this, labels.mtId, id, out); }
int __stdcall Lcg::query(const Id& id, void** out) { return queryFor(this, labels.lcgId, id, out); }

unsigned __stdcall Api::retain() {
    _InterlockedIncrement(&references);
    return references;
}

unsigned __stdcall Generator::retain() {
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

void MtEngine::seed(unsigned value) {
    // Writing state before updating previous matters to x86 register allocation.
    unsigned previous = state[0] = value;
    for (unsigned i = 1; i < 624; ++i) {
        previous = state[i] = i + 1812433253u * (previous ^ (previous >> 30));
    }
    index = 624;
}

int Mt::seed(unsigned value) {
    engine.seed(value);
    return 0;
}

unsigned Mt::next() {
    return engine.generate() & 0x7fffffu;
}

// Each refill reads the previous 624 words and produces the other half.
unsigned MtEngine::generate() {
    const unsigned n = 624, m = 397;
    if (index == n) {
        for (unsigned i = n; i < 2 * n; ++i) {
            unsigned y = (state[i - n] & 0x80000000u) | (state[i - n + 1] & 0x7fffffffu);
            state[i] = (y >> 1) ^ ((y & 1) ? 0x9908b0dfu : 0) ^ state[i - n + m];
        }
    } else if (index >= 2 * n) {
        unsigned i;
        for (i = 0; i < n - m; ++i) {
            unsigned y = (state[i + n] & 0x80000000u) | (state[i + n + 1] & 0x7fffffffu);
            state[i] = state[i + n + m] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        }
        for (; i < n - 1; ++i) {
            unsigned y = (state[i + n] & 0x80000000u) | (state[i + n + 1] & 0x7fffffffu);
            state[i] = state[i - (n - m)] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        }
        unsigned y = (state[2 * n - 1] & 0x80000000u) | (state[0] & 0x7fffffffu);
        state[n - 1] = state[m - 1] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        index = 0;
    }
    unsigned y = state[index++];
    y ^= (y >> 11) & mask;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    return y ^ (y >> 18);
}

int Lcg::seed(unsigned value) {
    state = value % 2147483647u;
    if (!state) state = 1;
    return 0;
}

unsigned Lcg::next() {
    const unsigned long long product = 48271ull * state;
    state = static_cast<unsigned>(product - (product / 2147483647u) * 2147483647u);
    return state;
}

Generator* Api::create(unsigned type) {
    switch (type) {
    case 1: return new Mt;
    default: return new Lcg;
    }
}
} } // namespace AVS::Random
