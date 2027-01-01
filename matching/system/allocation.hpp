#pragma once

void *__cdecl operator new(unsigned size) {
    if (allocator)
        return allocator->allocate(size);
    if (auto p = malloc(size))
        return p;
    throw std::bad_alloc();
}
void __cdecl operator delete(void *data) noexcept {
    if (allocator)
        allocator->deallocate(data);
    else
        free(data);
}
