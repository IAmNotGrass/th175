#include "vm.hpp"
#include "class_object.hpp"

void __cdecl operator delete(void *) noexcept;
extern "C" long _InterlockedDecrement(volatile long *);
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange, _InterlockedDecrement)
// Service names from RTTI. Method and field names are inferred.
extern "C" long _InterlockedIncrement(volatile long *);
#pragma intrinsic(_InterlockedIncrement)
namespace AVS {
namespace ABI {
struct Id {
    unsigned words[4];
};
class SquirrelAPI {
  public:
    SquirrelAPI();
    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int setState(int);
    virtual int getState();
    virtual SquirrelAPI *dispose(unsigned);
    void (__cdecl *slots[152])();
    template<class Function>
    __forceinline Function entry(unsigned slot) const {
        return reinterpret_cast<Function>(slots[slot]);
    }
    volatile long references;
    int vmHandle;
};
extern "C" SquirrelAPI *sqApi;

int __stdcall SquirrelAPI::query(const Id &id, void **out) {
    constexpr Id iid = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
    if (__builtin_expect(__builtin_memcmp(&id, &iid, sizeof(id)) != 0, 1))
        return -1;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall SquirrelAPI::release() {
    if (references == 1) {
        _InterlockedExchange(&references, 0);
        dispose(1);
        return 0;
    }
    return _InterlockedDecrement(&references);
}
unsigned __stdcall SquirrelAPI::retain() {
    return static_cast<unsigned>(_InterlockedIncrement(&references));
}
int SquirrelAPI::setState(int value) {
    vmHandle = value;
    return 0;
}
int SquirrelAPI::getState() {
    return vmHandle;
}

static __forceinline void releaseValue(unsigned type, unsigned bits) {
    if (type & 0x08000000) {
        Ref *ref = decodePayload<Ref *>(bits);
        if (__builtin_expect(ref != nullptr, 1) && --ref->references == 0)
            ref->release();
    }
}
static __forceinline void resetValue(Value &value) {
    // Keep the old tag as a separate 32-bit read before clearing the payload.
    unsigned oldType = *static_cast<volatile unsigned *>(&value.type);
    unsigned oldBits = value.bits;
    value.type = 0x01000001;
    value.bits = 0;
    releaseValue(oldType, oldBits);
}
__declspec(noinline) void Vm::pop() { resetValue(values[--top]); }
__declspec(noinline) void Vm::pushNull() { resetValue(values[top++]); }
Value *Vm::last() { return values + top - 1; }
__declspec(noinline) Value *Vm::relative(int i) {
    unsigned address = reinterpret_cast<unsigned>(values);
    return reinterpret_cast<Value *>(address + (top + i) * sizeof(Value));
}
__declspec(noinline) Value *Vm::absolute(int i) { return values + i; }
extern "C" int __cdecl openFile(Vm *, const char *);
class SquirrelUtil {
  public:
    SquirrelUtil();
    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int readInteger(Vm *, int, int *);
    virtual int readFloat(Vm *, int, float *);
    virtual int readBool(Vm *, int, int *);
    virtual int readText(Vm *, int, const char **, int);
    virtual unsigned type(const Value &);
    virtual int asInteger(const Value &);
    virtual float asFloat(const Value &);
    virtual int open(Vm *, const char *);
    virtual void slot11();
    virtual void slot12();
    virtual void slot13();
    virtual void slot14();
    virtual int slot15(Vm *, int);
    virtual void slot16();
    virtual SquirrelUtil *dispose(unsigned);
    volatile long references;
};
int __stdcall SquirrelUtil::query(const Id &id, void **out) {
    constexpr Id iid = {{0x2f0c5e2e, 0x4c29be76, 0x2a17ebb, 0x598138a6}};
    if (__builtin_expect(__builtin_memcmp(&id, &iid, sizeof(id)) != 0, 1))
        return -1;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall SquirrelUtil::release() {
    if (references == 1) {
        _InterlockedExchange(&references, 0);
        dispose(1);
        return 0;
    }
    return _InterlockedDecrement(&references);
}
unsigned __stdcall SquirrelUtil::retain() {
    return static_cast<unsigned>(_InterlockedIncrement(&references));
}

// The input is a one-based API argument index into the current stack frame.
// Compute the byte address at x86 width, as in Vm::relative.
static __forceinline const Value &stackArgument(const Vm *vm, int index) {
    unsigned slot = static_cast<unsigned>(index) - 1u + vm->base;
    unsigned address = reinterpret_cast<unsigned>(vm->values);
    return *reinterpret_cast<const Value *>(address + slot * sizeof(Value));
}

__attribute__((minsize)) int SquirrelUtil::readInteger(Vm *vm, int i, int *out) {
    alignas(8) Value v = stackArgument(vm, i);
    *out = asInteger(v);
    return 0;
}
__attribute__((minsize)) int SquirrelUtil::readFloat(Vm *vm, int i, float *out) {
    alignas(8) Value v = stackArgument(vm, i);
    *out = asFloat(v);
    return 0;
}
int SquirrelUtil::readBool(Vm *vm, int i, int *out) {
    *out = stackArgument(vm, i).payloadAs<int>() == 1;
    return 0;
}
int SquirrelUtil::readText(Vm *vm, int i, const char **out, int) {
    *out = stackArgument(vm, i).payloadAs<String *>()->text;
    return 0;
}
unsigned SquirrelUtil::type(const Value &v) {
    return v.type;
}
__attribute__((minsize)) int SquirrelUtil::asInteger(const Value &v) {
    return type(v) == 0x5000004 ? int(v.payloadAs<float>()) : v.payloadAs<int>();
}
float SquirrelUtil::asFloat(const Value &v) {
    return type(v) == 0x5000002 ? float(v.payloadAs<int>()) : v.payloadAs<float>();
}
int SquirrelUtil::open(Vm *vm, const char *name) {
    return openFile(vm, name);
}

static __forceinline bool allowed(Value value) {
    return value.type == 0x01000001 || value.type == 0x08000200 || value.type == 0x08000100;
}
static __forceinline void assign(Value &destination, Value source) {
    unsigned oldType = destination.type;
    unsigned oldBits = destination.bits;
    destination.bits = source.bits;
    destination.type = source.type;
    if (source.type & 0x08000000)
        ++source.payloadAs<Ref *>()->references;
    releaseValue(oldType, oldBits);
}
extern "C" void __cdecl sq_fn_06830(Vm *vm) {
    Value value = *vm->relative(-1);
    if (!allowed(value))
        return;
    assign(vm->first, value);
    vm->pop();
}
extern "C" void __cdecl sq_fn_068a0(Vm *vm, void *pointer) {
    vm->pointer = pointer;
    resetValue(vm->second);
    vm->enabled = pointer != nullptr;
}
extern "C" void __cdecl sq_fn_068f0(Vm *vm) {
    Value value = *vm->relative(-1);
    if (!allowed(value))
        return;
    assign(vm->second, value);
    vm->pointer = nullptr;
    vm->enabled = value.type != 0x01000001;
    vm->pop();
}

extern "C" {
void *__cdecl sq_alloc_impl(unsigned);
void __cdecl _free_base(void *pointer);
__declspec(noinline) void __cdecl heapRelease(void *pointer) {
    _free_base(pointer);
}
void *__cdecl sq_realloc_impl(void *, unsigned, unsigned);
void __cdecl sq_free_impl(void *, unsigned);

int __cdecl sq_fn_06810(Vm *vm) {
    if (vm->state)
        return 2;
    return vm->marker != nullptr;
}
void __cdecl sq_fn_06970(Vm *vm) {
    Shared *state = vm->shared;
    state->owner->release();
    state->destroy();
    sq_free_impl(state, sizeof(Shared));
}
int __cdecl sq_fn_069a0() { return 0x136; }

void __cdecl sq_fn_093b0(Vm *vm) { vm->push(&vm->root); }
void __cdecl sq_fn_093d0(Vm *vm) { vm->push(&vm->shared->registry); }
void __cdecl sq_fn_093f0(Vm *vm) { vm->push(&vm->shared->constants); }
void __cdecl sq_fn_0a090(Vm *vm, int count) {
    int delta = vm->top - vm->base - count;
    if (delta > 0)
        vm->popMany(delta);
    else
        while (delta++ < 0)
            vm->pushNull();
}
void __cdecl sq_fn_0a0d0(Vm *vm, int n) { vm->popMany(n); }
void __cdecl sq_fn_0a0e0(Vm *vm) { vm->pop(); }
void __cdecl sq_fn_0a0f0(Vm *vm, int n) { vm->remove(n); }
int __cdecl sq_fn_0a100(Vm *vm) {
    Value *first = vm->relative(-2);
    Value *second = vm->relative(-1);
    int result;
    vm->compare(second, first, &result);
    return result;
}

struct BufferReader {
    const char *buffer;
    int position;
    int length;
};
int __cdecl sq_fn_0d160(BufferReader *reader) {
    if (reader->length <= reader->position)
        return 0;
    return reader->buffer[reader->position++];
}
int __cdecl sq_fn_069b0(Vm *, int (__cdecl *)(BufferReader *), BufferReader *, const char *, int);
int __cdecl sq_fn_0d180(Vm *vm, const char *buffer, int length, const char *source, int raiseError) {
    BufferReader reader = {buffer, 0, length};
    return sq_fn_069b0(vm, sq_fn_0d160, &reader, source, raiseError);
}
void __cdecl sq_fn_0d1e0(Vm *destination, Vm *source, int index) {
    Value *value = index >= 0 ? source->absolute(source->base + index - 1) : source->relative(index);
    destination->push(value);
}
void __cdecl sq_fn_0d220(Vm *vm, int first, int second) {
    vm->shared->first = first;
    vm->shared->second = second;
}
int __cdecl sq_fn_0d250(Vm *vm) { return vm->shared->first; }
int __cdecl sq_fn_0d270(Vm *vm) { return vm->shared->second; }
void *__cdecl sq_fn_0d290(unsigned size) { return sq_alloc_impl(size); }
void *__cdecl sq_fn_0d2a0(void *pointer, unsigned oldSize, unsigned newSize) {
    return sq_realloc_impl(pointer, oldSize, newSize);
}
__declspec(noinline) void __cdecl sq_fn_0d2b0(void *pointer, unsigned size) { sq_free_impl(pointer, size); }
}

extern "C" {
void __thiscall sq_dep_2d310(void *, Value *);
int __thiscall sq_dep_2d590(void *, Value *);
int __thiscall sq_dep_2d5d0(void *, Value *);

void __cdecl sq_fn_06ca0(Vm *vm, int enabled) {
    vm->shared->flagA = enabled != 0;
}
void __cdecl sq_fn_06cc0(Vm *vm, int enabled) {
    vm->shared->flagB = enabled != 0;
}
void __cdecl sq_fn_06ce0(Vm *vm, Value *object) {
    if (object->type & 0x08000000)
        sq_dep_2d310(reinterpret_cast<char *>(vm->shared) + 0x18, object);
}
int __cdecl sq_fn_06d00(Vm *vm, Value *object) {
    if (!(object->type & 0x08000000))
        return 0;
    return sq_dep_2d590(reinterpret_cast<char *>(vm->shared) + 0x18, object);
}
int __cdecl sq_fn_06d30(Vm *vm, Value *object) {
    if (!(object->type & 0x08000000))
        return 1;
    return sq_dep_2d5d0(reinterpret_cast<char *>(vm->shared) + 0x18, object);
}
int __cdecl sq_fn_06d60(Vm *, Value *object) {
    if (object->type & 0x08000000)
        return object->payloadAs<Ref *>()->references;
    return 0;
}
void *__cdecl sq_fn_06d80(Value *object) {
    if (object->type == 0x08000010)
        return static_cast<char *>(object->payloadAs<void *>()) + 0x1c;
    return nullptr;
}
int __cdecl sq_fn_06da0(Value *object) {
    if (object->type & 0x04000000) {
        if (object->type == 0x05000004)
            return static_cast<int>(object->payloadAs<float>());
        return object->payloadAs<int>();
    }
    return 0;
}
float __cdecl sq_fn_06dd0(Value *object) {
    if (object->type & 0x04000000) {
        if (object->type == 0x05000002)
            return static_cast<float>(object->payloadAs<int>());
        return object->payloadAs<float>();
    }
    return 0.0f;
}
int __cdecl sq_fn_06e10(Value *object) {
    if (object->type == 0x01000008)
        return object->payloadAs<int>();
    return 0;
}
void *__cdecl sq_fn_06e30(Value *object) {
    if (object->type == 0x800)
        return object->payloadAs<void *>();
    return nullptr;
}
void __cdecl sq_fn_06e50(Vm *vm) {
    vm->pushNull();
}
}

extern "C" {
void __cdecl sq_fn_09560(Vm *v, void *p) { v->foreign = p; }
void *__cdecl sq_fn_09570(Vm *v) { return v->foreign; }
void __cdecl sq_fn_09580(Vm *v, void *p) { v->shared->foreign2 = p; }
void *__cdecl sq_fn_095a0(Vm *v) { return v->shared->foreign2; }
void __cdecl sq_fn_095c0(Vm *v, void *p) { v->hook = p; }
void *__cdecl sq_fn_095d0(Vm *v) { return v->hook; }
void __cdecl sq_fn_095e0(Vm *v, void *p) { v->shared->hook = p; }
void *__cdecl sq_fn_09600(Vm *v) { return v->shared->hook; }
void __cdecl sq_fn_09620(Vm *v, int index) {
    Value *value;
    if (index >= 0)
        value = v->absolute(index + v->base - 1);
    else
        value = v->relative(index);
    v->push(value);
}
unsigned __cdecl sq_fn_09660(Vm *v, int index) {
    Value *value;
    if (index >= 0)
        value = v->absolute(index + v->base - 1);
    else
        value = v->relative(index);
    return value->type;
}
}

extern "C" void __cdecl sq_fn_0b200(Value *value) {
    value->bits = 0;
    value->type = 0x01000001;
}
extern "C" int __cdecl sq_fn_0b220(Vm *vm) {
    Value *source = vm->relative(-1);
    unsigned oldType = vm->lastError.type;
    unsigned oldBits = vm->lastError.bits;
    vm->lastError.bits = source->bits;
    vm->lastError.type = source->type;
    if (source->type & 0x08000000)
        ++vm->lastError.payloadAs<Ref *>()->references;
    releaseValue(oldType, oldBits);
    vm->pop();
    return -1;
}
extern "C" void __cdecl sq_fn_0b280(Vm *vm) {
    resetValue(vm->lastError);
}
extern "C" void __cdecl sq_fn_0b2b0(Vm *vm) {
    vm->push(&vm->lastError);
}
extern "C" int __cdecl sq_fn_0b710(Vm *vm) {
    return vm->validate();
}
extern "C" void __cdecl sq_fn_0baa0(Vm *vm, void *pointer) {
    vm->shared->foreign = pointer;
}
extern "C" void __cdecl sq_fn_0bd00(Vm *vm, int limit) {
    vm->shared->setLimit(limit);
}
extern "C" int __cdecl sq_fn_0bd20(Vm *vm) {
    vm->shared->clear(vm);
    return 0;
}
extern "C" int __cdecl sq_fn_0bd40(Vm *vm) {
    return vm->shared->process(vm);
}

__declspec(noinline) void Vm::push(const Value *value) {
    Value &slot = values[top++];
    unsigned oldType = slot.type;
    unsigned oldBits = slot.bits;
    slot.bits = value->bits;
    unsigned type = value->type;
    slot.type = type;
    if (type & 0x08000000)
        ++slot.payloadAs<Ref *>()->references;
    releaseValue(oldType, oldBits);
}

extern "C" bool __cdecl sq_dep_33330(Value *);
extern "C" bool __thiscall sq_dep_37980(Vm *, Value *, Value *);
extern "C" void __cdecl sq_fn_098b0(Vm *vm, int index, int *out) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    *out = !sq_dep_33330(value);
}
extern "C" int __cdecl sq_fn_09950(Vm *vm, int index, float *out) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    if (!(value->type & 0x04000000))
        return -1;
    int bits = value->payloadAs<int>();
    *out = value->type == 0x05000002 ? static_cast<float>(bits) : __builtin_bit_cast(float, bits);
    return 0;
}
extern "C" int __cdecl sq_fn_099b0(Vm *vm, int index, int *out) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    if (value->type != 0x01000008)
        return -1;
    *out = value->payloadAs<int>();
    return 0;
}
extern "C" int __cdecl sq_fn_09ab0(Vm *vm, int index) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    vm->pushNull();
    Value *other = vm->relative(-1);
    if (!sq_dep_37980(vm, value, other)) {
        vm->pop();
        return -1;
    }
    return 0;
}
extern "C" int __cdecl sq_fn_09bc0(Vm *vm, int index) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    switch (value->type) {
    case 0x01000008:
    case 0x05000002:
        return value->payloadAs<int>();
    case 0x05000004:
        return int(value->payloadAs<float>());
    case 0x08000010:
        return decodePayload<int>(value->payloadAs<String *>()->reserved18[0]);
    default:
        return value->payloadAs<int>() >> 3;
    }
}
#pragma STDC FENV_ACCESS ON
extern "C" int __cdecl sq_fn_098f0(Vm *vm, int index, int *out) {
    Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    if (!(value->type & 0x04000000))
        return -1;
    *out = value->type == 0x05000004 ? static_cast<int>(value->payloadAs<float>()) : value->payloadAs<int>();
    return 0;
}
#pragma STDC FENV_ACCESS OFF

extern "C" int __cdecl sq_fn_07a00(Vm *vm) {
    return vm->top - vm->base;
}

// The original 0x6580 caller stores this interned string in the error object.
extern "C" __declspec(noinline) Ref *__cdecl sq_error_string(Shared *shared, const char *text, int length) {
    return shared->strings->add(text, length);
}

unsigned translateIndex(const Value &position) {
    return position.type == 0x05000002u ? position.bits : 0;
}

bool Delegable::getMetaMethod(Vm *vm, int method, Value &out) {
    if (!delegate)
        return false;
    return delegate->get(vm->shared->metaMethods->items[method], out);
}

extern "C" int __cdecl sq_fn_06580(Vm *vm, const char *message) {
    Ref *result = sq_error_string(vm->shared, message, -1);
    unsigned oldType = vm->lastError.type;
    unsigned oldBits = vm->lastError.bits;
    vm->lastError.type = 0x08000010;
    vm->lastError.setPayload(result);
    ++result->references;
    releaseValue(oldType, oldBits);
    return -1;
}

extern "C" int __cdecl sq_fn_0a430(Vm *vm, int index) {
    Value *object = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    Value *value = vm->relative(-1);
    Value *key = vm->relative(-2);
    if (!vm->assignSlot(object, key, value, 666))
        return -1;
    vm->popMany(2);
    return 0;
}
extern "C" int __cdecl sq_fn_0ad00(Vm *vm, int index) {
    Value *object = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    Value *key = vm->relative(-1);
    if (vm->lookupSlot(object, key, key, 0, 666))
        return 0;
    vm->pop();
    return -1;
}
extern "C" int __cdecl sqFormatBuffer(char *, unsigned, const char *, ...);
extern "C" const char *__cdecl sqTypeName(unsigned);
extern "C" __declspec(selectany) const char unexpectedSizeType[] = "unexpected type %s";

extern "C" __declspec(noinline) int __cdecl sqBadSizeType(Vm *vm, unsigned type) {
    const char *name = sqTypeName(type);
    char *buffer = vm->shared->setLimit(100);
    sqFormatBuffer(buffer, 100, unexpectedSizeType, name);
    return sq_fn_06580(vm, vm->shared->setLimit(-1));
}
extern "C" int __cdecl sq_fn_0b030(Vm *vm, int index, Value *out) {
    Value *value = index >= 0 ? vm->absolute(vm->base + index - 1) : vm->relative(index);
    *out = *value;
    return 0;
}

struct ClosureObject {
    virtual unsigned type() const;
};
unsigned ClosureObject::type() const {
    return 0x08000100;
}
struct UserDataObject : Delegable {
    unsigned type() const override;
    int size;
};
unsigned UserDataObject::type() const {
    return 0x0a000080;
}
unsigned ArrayObject::type() const {
    return 0x08000040;
}
struct NativeClosureObject {
    virtual unsigned type() const;
};
unsigned NativeClosureObject::type() const {
    return 0x08000200;
}
unsigned ClassObject::type() const {
    return 0x08004000;
}
struct InstanceObject {
    virtual unsigned type() const;
    char reserved04[0x18];
    ClassObject *classObject;
};
unsigned InstanceObject::type() const {
    return 0x0a008000;
}
struct FunctionProtoObject {
    virtual unsigned type() const;
};
unsigned FunctionProtoObject::type() const {
    return 0x08002000;
}
unsigned TableObject::type() const {
    return 0x0a000020;
}
__attribute__((minsize)) int SquirrelUtil::slot15(Vm *vm, int index) {
    Value value;
    sqApi->entry<decltype(&sq_fn_0b030)>(122)(vm, index, &value);
    if (value.type != 0x0a000020)
        return 0x80004005;
    auto table = value.payloadAs<TableObject *>();
    return static_cast<int>(table->revision * table->size);
}

extern "C" int __cdecl sq_fn_09b10(Vm *vm, int index) {
    const Value *value = index >= 0 ? vm->absolute(index + vm->base - 1) : vm->relative(index);
    const unsigned type = value->type;
    switch (type) {
    case 0x08000010:
        return value->payloadAs<String *>()->length;
    case 0x08000040:
        return static_cast<ArrayObject *>(value->payloadAs<void *>())->size;
    case 0x08004000:
        return static_cast<ClassObject *>(value->payloadAs<void *>())->size;
    case 0x0a000020:
        return static_cast<TableObject *>(value->payloadAs<void *>())->size;
    case 0x0a000080:
        return static_cast<UserDataObject *>(value->payloadAs<void *>())->size;
    case 0x0a008000:
        return static_cast<InstanceObject *>(value->payloadAs<void *>())->classObject->size;
    default:
        sqBadSizeType(vm, type);
        return -1;
    }
}

// Remaining entries are only used as addresses by the constructor.
extern "C" void __cdecl sq_fn_065d0();
extern "C" void __cdecl sq_fn_06670();
extern "C" void __cdecl sq_fn_0b720();

extern "C" void __cdecl sq_fn_0b2d0();
extern "C" void __cdecl sq_fn_07360();
extern "C" void __cdecl sq_fn_074c0(Vm *);
extern "C" void __cdecl sq_fn_075b0(Vm *, int);
extern "C" void __cdecl sq_fn_076a0(Vm *, int);
extern "C" void __cdecl sq_fn_08530();
extern "C" void __cdecl sq_fn_08860();
extern "C" void __cdecl sq_fn_08ac0();
extern "C" void __cdecl sq_fn_090e0();
extern "C" void __cdecl sq_fn_091c0();
extern "C" void __cdecl sq_fn_06e60(Vm *, const char *, int);
extern "C" void __cdecl sq_fn_070f0(Vm *, float);
extern "C" void __cdecl sq_fn_06f50(Vm *, int);
extern "C" void __cdecl sq_fn_07020(Vm *, int);
extern "C" void __cdecl sq_fn_071c0(Vm *, void *);
extern "C" void __cdecl sq_fn_07290(Vm *, Vm *);
extern "C" void __cdecl sq_fn_09690();
extern "C" void __cdecl sq_fn_0c7e0();
extern "C" void __cdecl sq_fn_078e0();
extern "C" void __cdecl sq_fn_097a0();
extern "C" void __cdecl sq_fn_099f0();
extern "C" void __cdecl sq_fn_09a50();
extern "C" void __cdecl sq_fn_09e40();
extern "C" void __cdecl sq_fn_09c30();
extern "C" void __cdecl sq_fn_09ca0();
extern "C" void __cdecl sq_fn_09d90();
extern "C" void __cdecl sq_fn_0b9d0();
extern "C" void __cdecl sq_fn_0ba30();
extern "C" void __cdecl sq_fn_1cb10();
extern "C" void __cdecl sq_fn_086f0();
extern "C" void __cdecl sq_fn_09030();
extern "C" void __cdecl sq_fn_087a0();
extern "C" void __cdecl sq_fn_09ea0();
extern "C" void __cdecl sq_fn_09fd0();
extern "C" void __cdecl sq_fn_09f30();
extern "C" void __cdecl sq_fn_07780();
extern "C" void __cdecl sq_fn_0c9f0();
extern "C" void __cdecl sq_fn_0bfb0();
extern "C" void __cdecl sq_fn_0c1e0();
extern "C" void __cdecl sq_fn_0c8f0();
extern "C" void __cdecl sq_fn_0caf0();
extern "C" void __cdecl sq_fn_0cdc0();
extern "C" void __cdecl sq_fn_0c390();
extern "C" void __cdecl sq_fn_0c520();
extern "C" void __cdecl sq_fn_0c6d0();
extern "C" void __cdecl sq_fn_09410();
extern "C" void __cdecl sq_fn_094c0();
extern "C" int __cdecl sq_fn_0a150(Vm *, int, int);
extern "C" void __cdecl sq_fn_0a250();
extern "C" void __cdecl sq_fn_0ad60();
extern "C" void __cdecl sq_fn_0a4a0();
extern "C" void __cdecl sq_fn_0aa20();
extern "C" void __cdecl sq_fn_0a750();
extern "C" void __cdecl sq_fn_0a830();
extern "C" void __cdecl sq_fn_07970();
extern "C" void __cdecl sq_fn_07c50();
extern "C" void __cdecl sq_fn_07dd0();
extern "C" void __cdecl sq_fn_07fa0();
extern "C" void __cdecl sq_fn_081d0();
extern "C" void __cdecl sq_fn_08360();
extern "C" void __cdecl sq_fn_0a910();
extern "C" void __cdecl sq_fn_0aba0();
extern "C" void __cdecl sq_fn_0be60();
extern "C" void __cdecl sq_fn_0cee0();
extern "C" void __cdecl sq_fn_0cc70();
extern "C" void __cdecl sq_fn_09310();
extern "C" int __cdecl sq_fn_0b5d0(Vm *, int, unsigned, unsigned);
extern "C" void __cdecl sq_fn_0b510();
extern "C" void __cdecl sq_fn_0b070();
extern "C" void __cdecl sq_fn_0bd60();
extern "C" void __cdecl sq_fn_0bdd0();
extern "C" void __cdecl sq_fn_0b130();
extern "C" void __cdecl sq_fn_09d40();
extern "C" void __cdecl sq_fn_0bac0();
extern "C" void __cdecl sq_fn_0bba0();
extern "C" void __cdecl sq_fn_1cb90();
struct NativeRegistration {
    const char *name;
    int (__cdecl *function)(Vm *);
    int parameterCount;
    const char *typeMask;
};
static_assert(sizeof(NativeRegistration) == 16, "x86 native registration layout");
extern "C" {
extern const NativeRegistration sqBlobFunctions[], sqBlobMethods[];
__declspec(selectany) extern const char sqBlobName[] = "blob";
__declspec(selectany) extern const char sqBlobLibrary[] = "std_blob";
int __cdecl sqRegisterClass(Vm *, const char *name, unsigned typeTag, const char *library,
                            const NativeRegistration *methods, const NativeRegistration *functions);
}
extern "C" int __cdecl sq_fn_011a0(Vm *vm) {
    return sqRegisterClass(vm, sqBlobName, 0x80000002u, sqBlobLibrary,
                           sqBlobMethods, sqBlobFunctions);
}
extern "C" int __cdecl sqBlobTypeOf(Vm *vm) {
    sq_fn_06e60(vm, sqBlobName, -1);
    return 1;
}

extern "C" void __cdecl sq_fn_05530();
extern "C" void __cdecl sq_fn_06050();
extern "C" void __cdecl sq_fn_023e0();
extern "C" void __cdecl sq_fn_02800();

static_assert(sizeof(SquirrelAPI) == 0x26c && sizeof(SquirrelUtil) == 8, "x86 service layout");

SquirrelAPI::SquirrelAPI() {
    references = 1;
    vmHandle = 0;
    slots[0] = &sq_fn_065d0;
    slots[1] = &sq_fn_06670;
    slots[2] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06830);
    slots[3] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06970);
    slots[4] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09560);
    slots[5] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09570);
    slots[6] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09580);
    slots[7] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_095a0);
    slots[8] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_095c0);
    slots[9] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_095d0);
    slots[10] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_095e0);
    slots[11] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09600);
    slots[12] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d220);
    slots[13] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d250);
    slots[14] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d270);
    slots[15] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b710);
    slots[16] = &sq_fn_0b720;
    slots[17] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06810);
    slots[18] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_069a0);
    slots[19] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_069b0);
    slots[20] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d180);
    slots[21] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06ca0);
    slots[22] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06cc0);
    slots[23] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0baa0);
    slots[24] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09620);
    slots[25] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a0d0);
    slots[26] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a0e0);
    slots[27] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a0f0);
    slots[28] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_07a00);
    slots[29] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a090);
    slots[30] = &sq_fn_0b2d0;
    slots[31] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a100);
    slots[32] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d1e0);
    slots[33] = &sq_fn_07360;
    slots[34] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_074c0);
    slots[35] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_075b0);
    slots[36] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_076a0);
    slots[37] = &sq_fn_08530;
    slots[38] = &sq_fn_08860;
    slots[39] = &sq_fn_08ac0;
    slots[40] = &sq_fn_090e0;
    slots[41] = &sq_fn_091c0;
    slots[42] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06e60);
    slots[43] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_070f0);
    slots[44] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06f50);
    slots[45] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_07020);
    slots[46] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_071c0);
    slots[47] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06e50);
    slots[48] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_07290);
    slots[49] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09660);
    slots[50] = &sq_fn_09690;
    slots[51] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09b10);
    slots[52] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09bc0);
    slots[53] = &sq_fn_0c7e0;
    slots[54] = &sq_fn_078e0;
    slots[55] = &sq_fn_097a0;
    slots[56] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_098b0);
    slots[57] = &sq_fn_099f0;
    slots[58] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_098f0);
    slots[59] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09950);
    slots[60] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_099b0);
    slots[61] = &sq_fn_09a50;
    slots[62] = &sq_fn_09e40;
    slots[63] = &sq_fn_09c30;
    slots[64] = &sq_fn_09ca0;
    slots[65] = &sq_fn_09d90;
    slots[66] = &sq_fn_0b9d0;
    slots[67] = &sq_fn_0ba30;
    slots[68] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0bd00);
    slots[69] = &sq_fn_1cb10;
    slots[70] = &sq_fn_086f0;
    slots[71] = &sq_fn_09030;
    slots[72] = &sq_fn_087a0;
    slots[73] = &sq_fn_09ea0;
    slots[74] = &sq_fn_09fd0;
    slots[75] = &sq_fn_09f30;
    slots[76] = &sq_fn_07780;
    slots[77] = &sq_fn_0c9f0;
    slots[78] = &sq_fn_0bfb0;
    slots[79] = &sq_fn_0c1e0;
    slots[80] = &sq_fn_0c8f0;
    slots[81] = &sq_fn_0caf0;
    slots[82] = &sq_fn_0cdc0;
    slots[83] = &sq_fn_0c390;
    slots[84] = &sq_fn_0c520;
    slots[85] = &sq_fn_0c6d0;
    slots[86] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_093b0);
    slots[87] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_093d0);
    slots[88] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_093f0);
    slots[89] = &sq_fn_09410;
    slots[90] = &sq_fn_094c0;
    slots[91] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a150);
    slots[92] = &sq_fn_0a250;
    slots[93] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0a430);
    slots[94] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0ad00);
    slots[95] = &sq_fn_0ad60;
    slots[96] = &sq_fn_0a4a0;
    slots[97] = &sq_fn_0aa20;
    slots[98] = &sq_fn_0a750;
    slots[99] = &sq_fn_0a830;
    slots[100] = &sq_fn_07970;
    slots[101] = &sq_fn_07c50;
    slots[102] = &sq_fn_07dd0;
    slots[103] = &sq_fn_07fa0;
    slots[104] = &sq_fn_081d0;
    slots[105] = &sq_fn_08360;
    slots[106] = &sq_fn_0a910;
    slots[107] = &sq_fn_0aba0;
    slots[108] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_09ab0);
    slots[109] = &sq_fn_0be60;
    slots[110] = &sq_fn_0cee0;
    slots[111] = &sq_fn_0cc70;
    slots[112] = &sq_fn_09310;
    slots[113] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b5d0);
    slots[114] = &sq_fn_0b510;
    slots[115] = &sq_fn_0b070;
    slots[116] = &sq_fn_0bd60;
    slots[117] = &sq_fn_0bdd0;
    slots[118] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06580);
    slots[119] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b220);
    slots[120] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b280);
    slots[121] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b2b0);
    slots[122] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b030);
    slots[123] = &sq_fn_0b130;
    slots[124] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06ce0);
    slots[125] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06d30);
    slots[126] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06d00);
    slots[127] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0b200);
    slots[128] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06d80);
    slots[129] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06e10);
    slots[130] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06da0);
    slots[131] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06dd0);
    slots[132] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06e30);
    slots[133] = &sq_fn_09d40;
    slots[134] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_06d60);
    slots[135] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0bd40);
    slots[136] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0bd20);
    slots[137] = &sq_fn_0bac0;
    slots[138] = &sq_fn_0bba0;
    slots[139] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d290);
    slots[140] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d2a0);
    slots[141] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_0d2b0);
    slots[142] = &sq_fn_1cb90;
    slots[143] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_068f0);
    slots[144] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_068a0);
    slots[145] = reinterpret_cast<void (__cdecl *)()>(&sq_fn_011a0);
    slots[146] = &sq_fn_05530;
    slots[147] = &sq_fn_06050;
    slots[148] = &sq_fn_023e0;
    slots[149] = &sq_fn_02800;
    slots[150] = nullptr;
    slots[151] = nullptr;
}

SquirrelUtil::SquirrelUtil() : references(1) {}

SquirrelAPI *SquirrelAPI::dispose(unsigned flags) {
    if (flags)
        ::operator delete(this);
    return this;
}
SquirrelUtil *SquirrelUtil::dispose(unsigned flags) {
    if (flags)
        ::operator delete(this);
    return this;
}
} // namespace ABI
namespace PLangEx {
struct Id;
class ClosureSqFunction {
  public:
    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int invoke();
    virtual ClosureSqFunction *dispose(unsigned);
    volatile long references;
};
int __stdcall ClosureSqFunction::query(const Id &, void **) {
    return 0x80004002;
}
__attribute__((minsize)) unsigned __stdcall ClosureSqFunction::release() {
    // Keep the x86 counter address separate from the subsequent volatile read.
    auto counter = reinterpret_cast<volatile long *>(reinterpret_cast<unsigned>(this) + sizeof(void *));
    if (_InterlockedDecrement(counter))
        return references;
    ClosureSqFunction *self = this;
    if (self)
        self->dispose(1);
    return 0;
}
unsigned __stdcall ClosureSqFunction::retain() {
    _InterlockedIncrement(&references);
    return static_cast<unsigned>(references);
}
} // namespace PLangEx
} // namespace AVS

struct SQStream {
    virtual int read(void *, int) = 0;
    virtual int write(const void *, int) = 0;
    virtual int flush() = 0;
    virtual int position() = 0;
    virtual int length() = 0;
    virtual int seek(int, int) = 0;
    virtual bool valid() = 0;
    virtual bool atEnd() = 0;
    virtual ~SQStream();
};
struct SQBlob : SQStream {
    int read(void *, int) override;
    int write(const void *, int) override;
    int flush() override;
    int position() override;
    int length() override;
    int seek(int, int) override;
    bool valid() override;
    bool atEnd() override;
    ~SQBlob() override;

    int size;
    int capacity;
    int offset;
    unsigned char *data;
    bool owned;
};
static_assert(sizeof(SQStream) == 4 && sizeof(SQBlob) == 0x18, "x86 blob and stream layout");

int SQBlob::flush() { return 0; }
int SQBlob::position() { return offset; }
int SQBlob::length() { return size; }
bool SQBlob::valid() { return data != nullptr; }
bool SQBlob::atEnd() { return offset == size; }

extern "C" int __cdecl sqReleaseBlob(SQBlob *blob, int) {
    blob->~SQBlob();
    AVS::ABI::sq_fn_0d2b0(blob, sizeof(SQBlob));
    return 1;
}

struct SqFileHandle;
extern "C" unsigned __cdecl fwrite(const void *, unsigned, unsigned, SqFileHandle *);
extern "C" int __cdecl sqFileWriteCallback(SqFileHandle *file, const void *data, int count) {
    return static_cast<int>(fwrite(data, 1, static_cast<unsigned>(count), file));
}

extern "C" {
unsigned __cdecl fread(void *, unsigned, unsigned, SqFileHandle *);
int __cdecl fflush(SqFileHandle *);
long __cdecl ftell(SqFileHandle *);
int __cdecl fseek(SqFileHandle *, long, int);
__declspec(selectany) extern const int sqSeekOrigins[] = {1, 2, 0};
}

struct SQFile : SQStream {
    int read(void *, int) override;
    int write(const void *, int) override;
    int flush() override;
    int position() override;
    int length() override;
    int seek(int, int) override;
    bool valid() override;
    bool atEnd() override;
    ~SQFile() override;

    SqFileHandle *file;
    bool owned;
};
static_assert(sizeof(SQFile) == 0xc, "x86 file layout");

int SQFile::read(void *buffer, int count) {
    return static_cast<int>(fread(buffer, 1, static_cast<unsigned>(count), file));
}
int SQFile::write(const void *buffer, int count) {
    return static_cast<int>(fwrite(buffer, 1, static_cast<unsigned>(count), file));
}
int SQFile::flush() { return fflush(file); }
int SQFile::position() { return ftell(file); }
int SQFile::seek(int distance, int origin) {
    const unsigned index = static_cast<unsigned>(origin);
    if (__builtin_expect(index < sizeof(sqSeekOrigins) / sizeof(sqSeekOrigins[0]), 1))
        return fseek(file, distance, sqSeekOrigins[index]);
    return -1;
}
bool SQFile::valid() { return file != nullptr; }

extern "C" int __cdecl sqReleaseFile(SQFile *file, int) {
    file->~SQFile();
    AVS::ABI::sq_fn_0d2b0(file, sizeof(SQFile));
    return 1;
}

extern "C" unsigned long long sqPrintfOptions;
extern "C" unsigned long long *__cdecl __local_stdio_printf_options() {
    return &sqPrintfOptions;
}

namespace AVS {
namespace Squirrel {
using ABI::sqApi;
struct App {
    virtual void slot0();
    virtual void slot1();
    virtual void slot2();
    virtual void slot3();
    virtual void slot4();
    virtual void slot5();
    virtual void slot6();
    virtual void slot7();
    virtual void slot8();
    virtual void slot9();
    virtual void slot10();
    virtual void slot11();
    virtual void slot12();
    virtual void slot13();
    virtual void slot14();
    virtual void slot15();
    virtual void slot16();
    virtual void slot17();
    virtual void slot18();
    virtual void slot19();
    virtual void slot20();
    virtual void slot21();
    virtual bool skip();
};
extern "C" {
extern App *sqApp;
extern ABI::Vm *sqVm;
extern long long sqCurrent, sqPeak, sqCount;
__declspec(selectany) extern const char sqSkip[] = "is_skipframe";
}
extern "C" int __stdcall avs_pre_interactive() {
    auto current = sqCurrent;
    if (sqPeak < current)
        sqPeak = current;
    sqCurrent = 0;
    sqCount = 0;
    if (sqApp) {
        if (!sqApi)
            return 0;
        sqApi->entry<decltype(&ABI::sq_fn_093b0)>(86)(sqVm);
        sqApi->entry<decltype(&ABI::sq_fn_06e60)>(42)(sqVm, sqSkip, -1);
        sqApi->entry<decltype(&ABI::sq_fn_07020)>(45)(sqVm, sqApp->skip());
        sqApi->entry<decltype(&ABI::sq_fn_0a150)>(91)(sqVm, -3, 0);
        sqApi->entry<decltype(&ABI::sq_fn_0a0d0)>(25)(sqVm, 1);
    }
    return 0;
}
} // namespace Squirrel
} // namespace AVS

extern "C" {
__declspec(selectany) extern const char sqVectorTooLong[] = "vector<T> too long";
__declspec(selectany) extern const char sqInvalidStringPosition[] = "invalid string position";
__declspec(selectany) extern const char sqStringTooLong[] = "string too long";
__declspec(noreturn) void __cdecl sqThrowLength(const char *);
__declspec(noreturn) void __cdecl sqThrowRange(const char *);
__declspec(noreturn) __attribute__((disable_tail_calls)) void __cdecl sqVectorLengthFailure() {
    sqThrowLength(sqVectorTooLong);
}
__declspec(noreturn) __attribute__((disable_tail_calls)) void __cdecl sqStringPositionFailure() {
    sqThrowRange(sqInvalidStringPosition);
}
__declspec(noreturn) __attribute__((disable_tail_calls)) void __cdecl sqStringLengthFailure() {
    sqThrowLength(sqStringTooLong);
}
}

namespace {
constexpr unsigned kNumericValueMask = 0x04000000u;
constexpr unsigned kIntegerValueType = 0x05000002u;

inline float valueAsFloat(const AVS::ABI::Value &value) {
    if (value.type == kIntegerValueType)
        return static_cast<float>(value.payloadAs<int>());
    return value.payloadAs<float>();
}
} // namespace

struct SQVM {
    static bool IsEqual(const AVS::ABI::Value &, const AVS::ABI::Value &, bool &);
};

bool SQVM::IsEqual(const AVS::ABI::Value &left, const AVS::ABI::Value &right, bool &result) {
    if (left.type == right.type) {
        result = left.bits == right.bits;
    } else if ((left.type & right.type & kNumericValueMask) != 0) {
        result = valueAsFloat(left) == valueAsFloat(right);
    } else {
        result = false;
    }
    return true;
}


extern "C" __declspec(selectany) const char compareInconsistent[] = "inconsistent compare function";
extern "C" __declspec(selectany) const char compareFailed[] = "compare func failed";
extern "C" __declspec(selectany) const char compareNumeric[] = "numeric value expected as return value of the compare function";
