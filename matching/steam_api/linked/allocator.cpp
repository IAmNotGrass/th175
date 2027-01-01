#include "interfaces.hpp"
#include <cstdlib>
#include <new>
void *operator new(unsigned size) {
    auto *allocator = AVS::Steam::services.allocator;
    if (allocator)
        return allocator->allocate(size);
    if (auto result = std::malloc(size))
        return result;
    throw std::bad_alloc();
}
void operator delete(void *p) noexcept {
    auto *allocator = AVS::Steam::services.allocator;
    if (allocator)
        allocator->deallocate(p);
    else
        std::free(p);
}
