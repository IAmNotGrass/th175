#include "class_object.hpp"

inline void *operator new(unsigned, unsigned char *storage) {
    return storage;
}

extern "C" void *__cdecl sq_alloc_impl(unsigned);

namespace AVS {
namespace ABI {
struct PushValue {
    Value value;
    __forceinline ~PushValue() {
        if ((value.type & 0x08000000) && value.payloadAs<Ref *>() &&
                --value.payloadAs<Ref *>()->references == 0)
            value.payloadAs<Ref *>()->release();
    }
};

extern "C" void __cdecl sq_fn_06f50(Vm *vm, int number) {
    PushValue value;
    value.value.type = 0x05000002;
    // Vm::push copies the raw payload through Value::bits.
    value.value.bits = static_cast<unsigned>(number);
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_07020(Vm *vm, int enabled) {
    PushValue value;
    value.value.type = 0x01000008;
    value.value.bits = static_cast<unsigned>(enabled != 0);
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_070f0(Vm *vm, float number) {
    PushValue value;
    value.value.type = 0x05000004;
    value.value.setPayload(number);
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_071c0(Vm *vm, void *pointer) {
    PushValue value;
    value.value.type = 0x00000800;
    value.value.setPayload(pointer);
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_07290(Vm *vm, Vm *thread) {
    PushValue value;
    value.value.type = 0x08001000;
    Ref *reference = thread;
    value.value.setPayload(reference);
    ++reference->references;
    vm->push(&value.value);
}

// Legacy placement construction does not recover null storage or free the outer block on a thrown constructor.
extern "C" void __cdecl sq_fn_074c0(Vm *vm) {
    Shared *shared = vm->shared;
    auto storage = static_cast<unsigned char *>(sq_alloc_impl(sizeof(TableObject)));
    auto object = new (storage) TableObject(shared, 0);
    object->delegate = nullptr;
    // The constructed temporary owns an ordinary reference until Vm::push copies the value.
    PushValue value;
    value.value.type = 0x0a000020;
    Ref *reference = object;
    value.value.setPayload(reference);
    ++reference->references;
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_075b0(Vm *vm, int count) {
    Shared *shared = vm->shared;
    auto storage = static_cast<unsigned char *>(sq_alloc_impl(sizeof(TableObject)));
    auto object = new (storage) TableObject(shared, count);
    object->delegate = nullptr;
    PushValue value;
    value.value.type = 0x0a000020;
    Ref *reference = object;
    value.value.setPayload(reference);
    ++reference->references;
    vm->push(&value.value);
}

extern "C" void __cdecl sq_fn_076a0(Vm *vm, int count) {
    Shared *shared = vm->shared;
    auto storage = static_cast<unsigned char *>(sq_alloc_impl(sizeof(ArrayObject)));
    auto object = new (storage) ArrayObject(shared, count);
    PushValue value;
    value.value.type = 0x08000040;
    Ref *reference = object;
    value.value.setPayload(reference);
    ++reference->references;
    vm->push(&value.value);
}

}
}
