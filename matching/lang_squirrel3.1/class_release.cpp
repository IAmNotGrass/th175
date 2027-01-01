#include "class_object.hpp"

extern "C" void __cdecl sq_free_impl(void *, unsigned);

namespace AVS {
namespace ABI {
__declspec(noinline) void ClassObject::release() {
    if (releaseHook)
        releaseHook(userPointer, 0);

    void *block = this;
    this->~ClassObject();
    sq_free_impl(block, sizeof(ClassObject));
}

struct WeakRef : Ref {
    ~WeakRef() override;
    void release() override;
    Value target;
};
static_assert(sizeof(WeakRef) == 0x14, "x86 weak reference allocation");

void WeakRef::release() {
    if (target.type & 0x08000000)
        target.payloadAs<Ref *>()->weakReference = nullptr;
    void *storage = this;
    this->~WeakRef();
    sq_free_impl(storage, sizeof(WeakRef));
}
} // namespace ABI
} // namespace AVS
