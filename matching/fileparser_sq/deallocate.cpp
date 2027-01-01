// The host exposes separate counters for scalar and array storage.
struct Allocator {
    virtual void slot0();
    virtual void slot1();
    virtual void slot2();
    virtual void *allocate(unsigned);
    virtual void slot4();
    virtual void deallocate(void *) noexcept;
};
extern "C" {
extern Allocator *allocator;
extern long long scalarCount, arrayCount;
void __cdecl free(void *);
}

void __cdecl operator delete(void *storage) noexcept {
    --scalarCount;
    if (allocator)
        allocator->deallocate(storage);
    else
        free(storage);
}

void __cdecl operator delete[](void *storage) noexcept {
    --arrayCount;
    if (allocator)
        allocator->deallocate(storage);
    else
        free(storage);
}
