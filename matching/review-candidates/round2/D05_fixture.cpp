#include <new>
#include <cstdio>
struct FakeAllocator {
    long long *counter;
    int *result;
    bool throws;
    unsigned seen = 0;
    long long seenCount = -1;
    constexpr void *allocate(unsigned bytes) {
        seen = bytes;
        seenCount = *counter;
        if (throws)
            throw std::bad_alloc();
        return result;
    }
};
struct Environment {
    long long bufferAllocationCount = 7;
    FakeAllocator *allocator = nullptr;
    int *fallback = nullptr;
    unsigned seen = 0;
    long long seenCount = -1;
    constexpr void *malloc(unsigned bytes) {
        seen = bytes;
        seenCount = bufferAllocationCount;
        return fallback;
    }
    constexpr void *baseline(unsigned bytes) {
        ++bufferAllocationCount;
        void *p;
        if (allocator)
            p = allocator->allocate(bytes);
        else if (!(p = malloc(bytes)))
            throw std::bad_alloc();
        return p;
    }
    constexpr void *allocateBuffer(unsigned bytes) {
        ++bufferAllocationCount;
        if (allocator)
            return allocator->allocate(bytes);
        if (auto p = malloc(bytes))
            return p;
        throw std::bad_alloc();
    }
};
constexpr bool normal(bool candidate, bool host, bool nullHost) {
    Environment env{};
    int storage = 0;
    FakeAllocator fake{&env.bufferAllocationCount, nullHost ? nullptr : &storage, false};
    env.allocator = host ? &fake : nullptr;
    env.fallback = &storage;
    void *result = candidate ? env.allocateBuffer(17) : env.baseline(17);
    if (env.bufferAllocationCount != 8 || result != (host && nullHost ? nullptr : &storage))
        return false;
    if (host)
        return fake.seen == 17 && fake.seenCount == 8 && env.seenCount == -1;
    return env.seen == 17 && env.seenCount == 8 && fake.seenCount == -1;
}
static_assert(normal(false,true,false));
static_assert(normal(true,true,false));
static_assert(normal(false,true,true));
static_assert(normal(true,true,true));
static_assert(normal(false,false,false));
static_assert(normal(true,false,false));
bool failing(bool candidate, bool host) {
    Environment env{};
    int before = 0;
    void *target = &before;
    FakeAllocator fake{&env.bufferAllocationCount,nullptr,true};
    env.allocator = host ? &fake : nullptr;
    bool threw = false;
    try {
        target = candidate ? env.allocateBuffer(23) : env.baseline(23);
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    if (!threw || target != &before || env.bufferAllocationCount != 8)
        return false;
    if (host)
        return fake.seen == 23 && fake.seenCount == 8 && env.seenCount == -1;
    return env.seen == 23 && env.seenCount == 8 && fake.seenCount == -1;
}
int main() {
    bool baselineHostThrow = failing(false,true);
    bool candidateHostThrow = failing(true,true);
    bool baselineMallocFail = failing(false,false);
    bool candidateMallocFail = failing(true,false);
    std::printf("host_throw=%d/%d malloc_fail=%d/%d\n", baselineHostThrow, candidateHostThrow, baselineMallocFail, candidateMallocFail);
    return baselineHostThrow && candidateHostThrow && baselineMallocFail && candidateMallocFail ? 0 : 1;
}