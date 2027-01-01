#pragma once

// On the pinned C++14 compiler throw() preserves the observed unwind state
// of the inlined array release inside the standard library facet destructor.
void __cdecl operator delete[](void *data) throw() {
    if (allocator)
        static_cast<AllocationService *>(allocator)->deallocate(data);
    else
        free(data);
}
