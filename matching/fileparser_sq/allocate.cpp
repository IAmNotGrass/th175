#include <vcruntime_exception.h>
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
void * __cdecl malloc(unsigned);
}
void *__cdecl operator new(unsigned size) {
    ++scalarCount;
    if (allocator)
        return allocator->allocate(size);
    void *storage = malloc(size);
    return storage ? storage : throw std::bad_alloc();
}
void *__cdecl operator new[](unsigned size) {
    ++arrayCount;
    if (allocator)
        return allocator->allocate(size);
    void *storage = malloc(size);
    return storage ? storage : throw std::bad_alloc();
}
