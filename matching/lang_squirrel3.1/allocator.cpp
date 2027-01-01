// A circular cache supplies blocks for requests up to 512 bytes.
extern "C" {
extern unsigned liveBytes, liveBlocks;
extern unsigned cacheWrite, cacheRead;
extern void *cacheBlocks[65536];
void *__cdecl heapAllocate(unsigned);
void *__cdecl heapResize(void *, unsigned);
void __cdecl heapRelease(void *);
}
static __forceinline void *takeBlock(unsigned size) {
    if (size > 512 || cacheWrite == cacheRead)
        return heapAllocate(size);
    void *result = cacheBlocks[static_cast<unsigned short>(cacheRead)];
    cacheRead = static_cast<unsigned short>(cacheRead + 1);
    return result;
}
extern "C" __declspec(noinline) void *__cdecl sq_alloc_impl(unsigned size) {
    ++liveBlocks;
    liveBytes += size;
    return takeBlock(size);
}
extern "C" __declspec(noinline) void *__cdecl sq_realloc_impl(void *block, unsigned oldSize, unsigned newSize) {
    if (block && __builtin_expect(oldSize != 0, 1)) {
        if (oldSize == newSize)
            return block;
        liveBytes += newSize - oldSize;
        return heapResize(block, newSize);
    }
    liveBytes += newSize;
    ++liveBlocks;
    return takeBlock(newSize);
}
extern "C" __declspec(noinline) void __cdecl sq_free_impl(void *block, unsigned size) {
    --liveBlocks;
    liveBytes -= size;
    if (size - 512 <= 0x4000) {
        unsigned next = static_cast<unsigned short>(cacheWrite + 1);
        if (next != cacheRead) {
            cacheBlocks[static_cast<unsigned short>(cacheWrite)] = block;
            cacheWrite = next;
            return;
        }
    }
    heapRelease(block);
}
