#pragma once
#include "reference.hpp"
namespace AVS {
namespace Composition {
struct CanvasAllocation;
using Canvas = CanvasAllocation;
// The common drawing protocol has no storage or independent vtable.
// Slot 16 tests the concrete interface ID, including the character sprite ID.
struct __declspec(novtable) CanvasCommandSource : CompositionReferenceBase {
    virtual int finalize() = 0;
    virtual int slot5(float, float, float, float, float, float) = 0;
    virtual int slot6(float, float, float) = 0;
    virtual int slot7(int, float) = 0;
    virtual int slot8(float, float, float) = 0;
    virtual int slot9(float, float, float) = 0;
    virtual int slot10(float, float, float) = 0;
    virtual int slot11(float, float, float) = 0;
    virtual int slot12() = 0;
    virtual int readDimensions(float *, float *, float *) = 0;
    virtual int slot14(void *, unsigned) = 0;
    virtual int slot15(const void *) = 0;
    virtual unsigned char slot16(const Id &) = 0;
};
static_assert(sizeof(CanvasCommandSource) == sizeof(CompositionReferenceBase), "source prefix");

struct __declspec(novtable) CachedResource : CanvasCommandSource {
    virtual int slot17(int) = 0;
    virtual int slot18() = 0;
    virtual unsigned char ready() = 0;
};
static_assert(sizeof(CachedResource) == sizeof(CanvasCommandSource), "image prefix");

struct ResourceCache : IUnknown {
    virtual int slot0c(void *, void *) = 0;
    virtual int remove(IUnknown *, bool) = 0;
    virtual int clear() = 0;
    virtual CachedResource *lookup(const char *) = 0;
    virtual int hold() = 0;
    virtual int unhold() = 0;
};
extern long long cacheAllocationCount;
// Cache allocation precedes the sentinel reset.

struct CacheNode {
    static CacheNode *create();
    CacheNode();
    CacheNode *next;
    CachedResource *value;
    const char *name;
};
struct InitCacheNode {
    InitCacheNode() {
        ++cacheAllocationCount;
        nil = nullptr;
        unused = nullptr;
        first = nullptr;
    }
    CacheNode *first;
    void *unused, *nil, *tail;
    unsigned char hold;
};

// The concrete cache and its std::mutex live in the standard-library unit.
constexpr unsigned resourceCacheSize = 0x3c;
ResourceCache *constructResourceCache(void *);
} // namespace Composition
} // namespace AVS
