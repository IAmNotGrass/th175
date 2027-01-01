inline void operator delete(void *, void *) noexcept {}
inline void *operator new(unsigned, void *p) noexcept {
    return p;
}
#include "avs_abi.hpp"
extern const char badArrayLength[] = "bad array new length";
namespace std {

class bad_array_new_length : public bad_alloc {
  public:
    __declspec(noinline) bad_array_new_length() noexcept : bad_alloc(badArrayLength) {}
    bad_array_new_length(const bad_array_new_length &other) noexcept : bad_alloc(other) {}
};
__declspec(noinline) __declspec(noreturn) inline void _Throw_bad_array_new_length() {
    throw bad_array_new_length();
}
} // namespace std

extern "C" void *__cdecl memmove(void *, const void *, unsigned);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
namespace std {
__declspec(noreturn) void __cdecl _Xlength_error(const char *);
__declspec(noinline) __declspec(noreturn) void failVector() {
    _Xlength_error("vector too long");
}

struct _Default_allocate_traits;
template <unsigned Alignment, int = 0> __forceinline void _Deallocate(void *data, unsigned bytes) {
    if (bytes >= 4096) {
        bytes += 35;
        unsigned raw = static_cast<unsigned *>(data)[-1];
        unsigned offset = reinterpret_cast<unsigned>(data) - raw;
        if (offset < 4 || offset > 35)
            _invalid_parameter_noinfo_noreturn();
        data = reinterpret_cast<void *>(raw);
    }
    ::operator delete(data, bytes);
}
template <unsigned Alignment, class Traits = _Default_allocate_traits, int = 0>
__declspec(noinline) void *__fastcall _Allocate(unsigned size) {
    if (size >= 4096) {
        unsigned expanded = size + 35;
        if (expanded <= size)
            std::_Throw_bad_array_new_length();
        void *data = allocateStorage(expanded);
        if (!data)
            _invalid_parameter_noinfo_noreturn();
        auto buffer = reinterpret_cast<char *>((reinterpret_cast<unsigned>(data) + 35) & ~31u);
        reinterpret_cast<void **>(buffer)[-1] = data;
        return buffer;
    }
    return size ? static_cast<char *>(allocateStorage(size)) : nullptr;
}
} // namespace std

namespace std {
__declspec(noreturn) void _Xlen_string();
} // namespace std
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange)
#include "probe_types.hpp"
void *__cdecl operator new(unsigned size) {
    return allocateStorage(size);
}
namespace AVS {

unsigned __stdcall RefCounted::retain() {
    return _InterlockedIncrement(&references);
}
unsigned __stdcall RefCounted::release() {
    long n = _InterlockedDecrement(&references);
    if (n <= 0) {
        delete this;
        return 0;
    }
    return n;
}
RefCounted::~RefCounted() {}

namespace CGS {

template <class T> __forceinline T *ListStorage<T>::grow(T *position, T *source) {
    const unsigned offset = position - first, count = last - first;
    if (count == maxCount)
        std::failVector();
    const unsigned requested = count + 1;
    const unsigned newLimit = nextCapacity(requested);
    if (newLimit > maxCount)
        std::_Throw_bad_array_new_length();
    auto fresh = reinterpret_cast<T *>(std::_Allocate<8>(newLimit * sizeof(T)));
    // Save the start of the suffix before copying the inserted element.
    T *after = fresh + offset + 1;
    fresh[offset] = *source;
    if (position == last) {
        memmove(fresh, first, reinterpret_cast<char *>(last) - reinterpret_cast<char *>(first));
    } else {
        memmove(fresh, first, reinterpret_cast<char *>(position) - reinterpret_cast<char *>(first));
        memmove(after, position, reinterpret_cast<char *>(last) - reinterpret_cast<char *>(position));
    }
    if (first)
        std::_Deallocate<8>(first, (limit - first) * sizeof(T));
    first = fresh;
    last = fresh + requested;
    limit = fresh + newLimit;
    return fresh + offset;
}

unsigned *DepthList::insert(unsigned *position, unsigned *source) {
    return grow(position, source);
}

Entry **PointerList::insert(Entry **position, Entry **source) {
    return grow(position, source);
}

template <class T> __forceinline void releaseList(T *&first, T *&last, T *&limit) {
    if (first) {
        unsigned bytes = unsigned(limit - first) * sizeof(T);
        void *data = first;
        if (bytes >= 4096) {
            bytes += 35;
            unsigned raw = reinterpret_cast<unsigned *>(first)[-1];
            unsigned offset = reinterpret_cast<unsigned>(first) - raw;
            if (offset < 4 || offset > 35)
                _invalid_parameter_noinfo_noreturn();
            data = reinterpret_cast<void *>(raw);
        }
        ::operator delete(data, bytes);
        first = nullptr;
        last = nullptr;
        limit = nullptr;
    }
}
void PointerList::reset() noexcept {
    auto storage = this;
    auto &begin = storage->first;
    auto &end = storage->last;
    auto &capacity = storage->limit;
    releaseList(begin, end, capacity);
}

struct Thread : IUnknown {
    virtual int status() = 0;
    virtual int resume() = 0;
    virtual void prepare() = 0;
    virtual void slot18() = 0;
    virtual void setOption(int) = 0;
    virtual void restoreOption(int) = 0;
};
static_assert(sizeof(API) == 12, "API layout");
extern API *api;
API::~API() {
    api = nullptr;
}
int __stdcall API::query(const Id &, void **) {
    return 0x80004002;
}
int API::wakeup(Thread *thread) {
    if (!thread)
        return 0x80004005;
    if (thread->status() == 1000)
        thread->prepare();
    return thread->resume();
}
int API::slot8(int) {
    return 0x80004005;
}
int API::slot9(int) {
    return 0x80004005;
}
extern const Id secondaryId = {{0x2fc4bbce, 0x49fb2e5f, 0x1db4cab4, 0xee25adc2}};
extern const Id resolverId = {{0xd23a50f2, 0x4557b398, 0x3cb792bf, 0x2a40317a}};
extern const Id scriptId = {{0xd23a50f2, 0x4557b398, 0x3cb792bf, 0x2a40317a}};

class Resolver : public IUnknown {
  public:
    long references = 1;

    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int slot3(int);
    virtual int slot4(int, int, int);
    virtual int slot5(int, int);
    virtual int slot6(int, int);
    virtual int slot7(int, int);
    virtual ~Resolver() {}
};
static_assert(sizeof(Resolver) == 8, "x86");
int __stdcall Resolver::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &resolverId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (memcmp(&id, &secondaryId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall Resolver::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall Resolver::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
extern "C" int __cdecl strcmp(const char *, const char *);
#pragma intrinsic(strcmp)
extern "C" void *__cdecl memset(void *, int, unsigned);
#pragma intrinsic(memset)
struct Text {
    union {
        char *ptr;
        char local[16];
    };
    unsigned size, capacity;
    Text() noexcept : ptr(nullptr), size(0), capacity(15) {
        static_cast<volatile char &>(local[0]) = 0;
    }
    Text &assign(const char *, unsigned);
    __forceinline ~Text() noexcept {
        if (capacity >= 16) {
            unsigned bytes = capacity + 1;
            void *data = ptr;
            if (bytes >= 4096) {
                bytes += 35;
                unsigned raw = static_cast<unsigned *>(data)[-1];
                unsigned offset = reinterpret_cast<unsigned>(data) - raw;
                if (offset < 4 || offset > 35)
                    _invalid_parameter_noinfo_noreturn();
                data = reinterpret_cast<void *>(raw);
            }
            ::operator delete(data, bytes);
        }
        size = 0;
        capacity = 15;
        local[0] = 0;
    }
};

struct NamedEntry {
    Text name;
    int index, flags;
};
template <class T> __declspec(noinline) void __cdecl destroyRange(T *first, T *last, void *) {
    for (; first != last; ++first)
        first->~T();
}
template <class T> __forceinline void dropBuffer(T *&first, T *&last, T *&limit) noexcept {
    if (first) {
        std::_Deallocate<8>(first, static_cast<unsigned>(limit - first) * sizeof(T));
        first = nullptr;
        last = nullptr;
        limit = nullptr;
    }
}
template <class T> struct Buffer {
    T *first, *last, *limit;
    __declspec(noinline) void reset() {
        auto &v = *this;
        auto &p = v.first;
        auto &e = v.last;
        auto &l = v.limit;
        dropBuffer(p, e, l);
    }
};
template <class T> __forceinline void releaseElements(Buffer<T> &v) {
    auto &p = v.first;
    auto &e = v.last;
    auto &l = v.limit;
    if (p) {
        destroyRange(p, e, &v);
        std::_Deallocate<8>(p, static_cast<unsigned>(l - p) * sizeof(*p));
        p = nullptr;
        e = nullptr;
        l = nullptr;
    }
}
template <> __declspec(noinline) void Buffer<Text>::reset() {
    releaseElements(*this);
}
struct Program {
    // The VM calls through this declaration. The linker resolves it to destroy,
    // keeping the callee opaque when compiling the VM cleanup paths.
    Program *dispose(Program *);
    Buffer<Instruction> code;
    Buffer<Label> labels;
    Buffer<Record> records;
    Buffer<Text> strings;
    Buffer<NamedEntry> names;
    Binding *begin, *end, *limit;
    __declspec(noinline) Program *destroy(Program *) noexcept;
};
static_assert(sizeof(Program) == 0x48, "program size");
extern const Id vmId = {{0x396730aa, 0x49f5f0e0, 0x7fa6e7a4, 0xf54d30c}};

static_assert(sizeof(VM) == 0x5df8, "VM size");
int __stdcall VM::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &vmId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall VM::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall VM::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}

VM::~VM() {
    if (auto program = context)
        program->dispose(program);
    context = nullptr;
    releaseList(listeners.first, listeners.last, listeners.limit);
    releaseList(pending.first, pending.last, pending.limit);
}
int VM::enterFrame(unsigned index, unsigned supplied) {
    Frame item;
    memset(&item, 0, sizeof(item));
    Binding &binding = context->begin[index];
    Frame *oldBase = base;
    Frame *oldTop = top;
    base = oldTop - supplied;
    top = oldTop + (binding.offset - supplied);
    ++pending.last[-1];
    context->begin[index].frame = base;
    memset(oldTop, 0, (binding.offset - supplied) * sizeof(Frame));
    item.pointer = oldTop;
    push(item);
    item.pointer = oldBase;
    push(item);
    item.index = index;
    push(item);
    return 0;
}
int VM::leaveFrame() {
    Frame item = pop();
    context->begin[item.index].frame = nullptr;
    item = pop();
    base = item.pointer;
    item = pop();
    top = item.pointer;
    return 0;
}
int VM::slot5() {
    if (!context)
        return 0x80004005;
    memset(stack, 0, sizeof(stack));
    selected = 0;
    base = stack;
    top = stack;
    if (static_cast<unsigned>(context->end - context->begin) >= 1)
        top = base + context->begin->offset;
    auto &list = pending;
    list.last = list.first;
    list.append(0);
    for (auto p = context->begin; p != context->end; ++p)
        p->frame = stack;
    context->begin->frame = stack;
    return 0;
}
int VM::slot6(const char *name, int, int, int) {
    slot5();
    pending.last = pending.first;
    selected = findName(name);
    slot4();
    return 0x80004005;
}
int VM::findName(const char *name) {
    for (auto p = context->labels.first; p != context->labels.last; ++p)
        if (!strcmp(p->name, name))
            return p->target;
    return -1;
}
int VM::slot7(IUnknown *value) {
    slot8(value);
    listeners.append(value);
    value->retain();
    return 0;
}
int VM::slot8(IUnknown *value) {
    auto it = listeners.first;
    auto last = listeners.last;
    while (it != last && *it != value)
        ++it;
    if (it == last)
        return 0x80004005;
    (*it)->release();
    last = listeners.last;
    memmove(it, it + 1, reinterpret_cast<char *>(last) - reinterpret_cast<char *>(it + 1));
    --listeners.last;
    return 0;
}

struct ScriptObject {
    int type;
    union {
        int value;
        float number;
    };
};
class SqResolver : public IUnknown {
  public:
    long references = 1;
    ScriptObject object;
    int index;
    void *vm;
    SqResolver(void *context, ScriptObject value) noexcept : vm(context) {
        object = value;
        index = -1;
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual void *open(const char *);
    virtual ~SqResolver() {}
};
static_assert(sizeof(SqResolver) == 24, "x86");
int __stdcall SqResolver::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &scriptId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall SqResolver::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall SqResolver::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
int Resolver::slot3(int) {
    return 0;
}
int Resolver::slot4(int, int, int) {
    return 0;
}
int Resolver::slot5(int, int) {
    return 0;
}
int Resolver::slot6(int, int) {
    return 0;
}
int Resolver::slot7(int, int) {
    return 0;
}
// Both resolver allocation paths save the raw pointer before the null check.
// The volatile local preserves that store independently of placement new.
Resolver *API::createResolver() {
    void *p = allocateStorage(sizeof(Resolver));
    void *volatile storage = p;
    return p ? ::new (p) Resolver : nullptr;
}
using Callback = int(__cdecl *)(void *);
struct Squirrel : IUnknown {
    virtual void reserved() = 0;
    virtual void *getVm() = 0;
    unsigned char pad4[0x64];
    void(__cdecl *pop)(void *, int);
    unsigned char pad6c[0x8];
    int(__cdecl *getTop)(void *);
    void(__cdecl *setTop)(void *, int);
    unsigned char pad7c[0x1c];
    void(__cdecl *newClosure)(void *, Callback, int);
    unsigned char pad9c[0x10];
    void(__cdecl *pushString)(void *, const char *, int);
    unsigned char padb0[0xc];
    void(__cdecl *pushInteger)(void *, int);
    unsigned char padc0[0x28];
    int(__cdecl *getString)(void *, int, const char **);
    unsigned char padec[0x10];
    int(__cdecl *getInteger)(void *, int, int *);
    unsigned char pad100[0x5c];
    void(__cdecl *pushRoot)(void *);
    unsigned char pad160[0x10];
    int(__cdecl *newSlot)(void *, int, int);
    unsigned char pad174[0x68];
    int(__cdecl *error)(void *, const char *);
    unsigned char pad1e0[0xc];
    int(__cdecl *getObject)(void *, int, void *);
    void(__cdecl *pushObject)(void *, ScriptObject);
    unsigned char pad1f4[0xc];
    void(__cdecl *initObject)(void *);
};
extern Squirrel *g_squirrel;
extern int g_callbackCount;
extern "C" unsigned __cdecl strlen(const char *);
#pragma intrinsic(strlen)
struct ValueService;
extern ValueService *service78;
extern const Id valueId = {{0x85b006fa, 0x44172a61, 0x657adf86, 0xae34f65e}};

void *allocateStringStorage(unsigned);
__declspec(noinline) Text &Text::assign(const char *input, unsigned length) {
    const unsigned old = capacity;
    if (length <= old) {
        auto buffer = old < 16 ? local : ptr;
        size = length;
        memmove(buffer, input, length);
        buffer[length] = 0;
        return *this;
    }
    const unsigned maxSize = 0x7fffffff;
    if (length > maxSize)
        std::_Xlen_string();
    unsigned next = length | 15;
    if (next > maxSize)
        next = maxSize;
    else if (old > maxSize - old / 2)
        next = maxSize;
    else {
        unsigned growth = old + old / 2;
        next = next < growth ? growth : next;
    }
    auto buffer = static_cast<char *>(allocateStringStorage(next + 1));
    size = length;
    capacity = next;
    memcpy(buffer, input, length);
    buffer[length] = 0;
    if (old >= 16)
        std::_Deallocate<8>(ptr, old + 1);
    ptr = buffer;
    return *this;
}
struct ValueService : IUnknown {
    virtual void f3() = 0;
    virtual void f4() = 0;
    virtual void f5() = 0;
    virtual void f6() = 0;
    virtual void f7() = 0;
    virtual void f8() = 0;
    virtual void f9() = 0;
    virtual void f10() = 0;
    virtual void f11() = 0;
    virtual void f12() = 0;
    virtual void f13() = 0;
    virtual void setObject(void *, int, void *) = 0;
    virtual int type(void *, int) = 0;
};
class SqRefValue : public IUnknown {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int type();
    virtual int empty0() {
        return 0;
    }
    virtual int getInt();
    virtual void setInt(int);
    virtual int empty1() {
        return 0;
    }
    virtual double getFloat();
    virtual void setFloat(double);
    virtual int empty2() {
        return 0;
    }
    virtual void empty3(int);
    virtual int empty4(int) {
        return 0;
    }
    virtual ~SqRefValue() {}
    SqRefValue(void *context, ScriptObject obj, const char *key) : references(1) {
        vm = context;
        source = obj;
        name.assign(key, strlen(key));
        value = nullptr;
        cachedType = -1;
        generation = -1;
    }
    __declspec(noinline) void update();
    long references;
    void *vm;
    ScriptObject source;
    ScriptObject *value;
    int cachedType;
    Text name;
    int generation;
};
static_assert(sizeof(SqRefValue) == 0x38, "x86");
void SqRefValue::empty3(int) {}
void SqRefValue::update() {
    int current = g_callbackCount;
    if (current == generation)
        return;
    generation = current;
    int top = g_squirrel->getTop(vm);
    value = nullptr;
    auto destination = &value;
    g_squirrel->pushObject(vm, source);
    int typeNow = service78->type(vm, -1);
    if (cachedType != typeNow) {
        const char *text = name.capacity < 16 ? name.local : name.ptr;
        g_squirrel->pushString(vm, text, -1);
        service78->setObject(vm, -2, destination);
        g_squirrel->pop(vm, 1);
    }
    g_squirrel->setTop(vm, top);
}
int SqRefValue::type() {
    update();
    if (!value)
        return 0;
    switch (value->type) {
    case 0x5000002:
        return 1;
    case 0x5000004:
        return 2;
    case 0x8000010:
        return 4;
    case 0x8000040:
        return 0x40;
    default:
        return 0;
    }
}
int SqRefValue::getInt() {
    update();
    if (!value)
        return 0;
    if (value->type == 0x5000002)
        return value->value;
    if (value->type == 0x5000004) {
        return static_cast<int>(value->number);
    }
    return 0;
}
void SqRefValue::setInt(int n) {
    update();
    if (value) {
        value->value = n;
        value->type = 0x5000002;
    }
}
double SqRefValue::getFloat() {
    update();
    if (!value)
        return 0;
    if (value->type == 0x5000002)
        return static_cast<double>(value->value);
    if (value->type == 0x5000004) {
        return value->number;
    }
    return 0;
}
void SqRefValue::setFloat(double n) {
    update();
    if (value) {
        value->number = static_cast<float>(n);
        value->type = 0x5000004;
    }
}
int __stdcall SqRefValue::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &valueId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall SqRefValue::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall SqRefValue::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
void *SqResolver::open(const char *key) {
    return new SqRefValue(vm, object, key);
}
extern const char nameArgs[] = "invalid arguments";
extern const char nameError[] = "CGS: compile error";
extern const char idArgs[] = "invalid arguments";
extern const char idError[] = "CGS: compile error";
extern const char removeArgs[] = "invalid arguments";
extern const char releaseArgs[] = "invalid arguments";
int __cdecl compileCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, nameArgs);
    const char *name;
    g_squirrel->getString(vm, 2, &name);
    int result = api->compile(name);
    if (!result)
        return g_squirrel->error(vm, nameError);
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl compileFileCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, idArgs);
    const char *name;
    g_squirrel->getString(vm, 2, &name);
    int result = api->compileFile(name);
    if (!result)
        return g_squirrel->error(vm, idError);
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl wakeupVmCallback(void *vm) {
    ++g_callbackCount;
    int count = g_squirrel->getTop(vm) - 1;
    if (count != 1 && count != 2)
        return g_squirrel->error(vm, removeArgs);
    Thread *object = nullptr;
    g_squirrel->getInteger(vm, 2, reinterpret_cast<int *>(&object));
    int option = 0;
    if (count == 2)
        g_squirrel->getInteger(vm, 3, &option);
    if (object) {
        if (option)
            object->setOption(option);
        api->wakeup(object);
        if (option)
            object->restoreOption(option);
    }
    return 0;
}
int __cdecl destroyResolverCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, releaseArgs);
    int object = 0;
    g_squirrel->getInteger(vm, 2, &object);
    if (object)
        reinterpret_cast<IUnknown *>(object)->release();
    return 0;
}

int __cdecl createResolverCallback(void *vm) {
    ScriptObject object;
    g_squirrel->initObject(&object);
    g_squirrel->getObject(vm, 2, &object);
    if (object.type != 0x1000001) {
        auto *p = allocateStorage(sizeof(SqResolver));
        void *volatile storage = p; // Same allocation spill as API::createResolver.
        auto *result = p ? ::new (p) SqResolver(vm, object) : nullptr;
        g_squirrel->pushInteger(vm, reinterpret_cast<int>(result));
        return 1;
    }
    return 0;
}

extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id registryId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id service78Id = {{0x2f0c5e2e, 0x4c29be76, 0x2a17ebb, 0x598138a6}};
extern const Id squirrelId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
extern const Id service7cId = {{0xad62f783, 0x44c6d739, 0xb72f9383, 0x419da61f}};
extern const char moduleName[] = "lang_cgs";
extern const char messageFormat[] = "%s: %s";
extern const char missingSquirrel[] = "Squirrel not found.";
extern const char initialized[] = "initialized.";
extern const char invalidCount[] = "composition returned invalid refcount";
extern const char releaseName[] = "lang_cgs";
extern const char releaseFormat[] = "%s: %s";
extern const char released[] = "released.";
extern const char compileName[] = "_cgs_compile";
extern const char compileFileName[] = "_cgs_compile_file";
extern const char wakeupName[] = "_cgs_wakeup_vm";
extern const char createName[] = "_cgs_create_resolver";
extern const char destroyName[] = "_cgs_destroy_resolver";
extern Registry *registry;
extern Logger *logger;
extern "C" char *__cdecl strcat(char *, const char *);

// VM diagnostics are literals or a 35-character prefix followed by a Label::name.
int __stdcall scriptError(const char *summary) {
    char text[1000] = "script error";
    if (summary) {
        strcat(text, "\n\tsummary: ");
        strcat(text, summary);
    }
    if (logger)
        logger->error(messageFormat, moduleName, text);
    return 0;
}

extern IUnknown *service7c;

__forceinline void bind(void *vm, const char *name, Callback callback) {
    g_squirrel->pushString(vm, name, -1);
    g_squirrel->newClosure(vm, callback, 0);
    g_squirrel->newSlot(vm, -3, 0);
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (host->query(registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(loggerId, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    if (host->query(service7cId, reinterpret_cast<void **>(&service7c)) < 0)
        return 0x80004005;
    api = new API;
    if (!api)
        return 0x80004005;
    registry->add(api);
    if (host->query(squirrelId, reinterpret_cast<void **>(&g_squirrel)) < 0) {
        if (logger)
            logger->warn(messageFormat, moduleName, missingSquirrel);
    } else {
        host->query(service78Id, reinterpret_cast<void **>(&service78));
        void *vm = g_squirrel->getVm();
        g_squirrel->pushRoot(vm);
        bind(vm, compileName, compileCallback);
        bind(vm, compileFileName, compileFileCallback);
        bind(vm, wakeupName, wakeupVmCallback);
        bind(vm, createName, createResolverCallback);
        bind(vm, destroyName, destroyResolverCallback);
        g_squirrel->pop(vm, 1);
    }
    if (logger)
        logger->info(messageFormat, moduleName, initialized);
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (api) {
        if (registry)
            registry->remove(api);
        if (api->release() && logger)
            logger->warn(releaseFormat, releaseName, invalidCount);
    }
    drop(service78);
    drop(g_squirrel);
    drop(registry);
    drop(allocator);
    drop(service7c);
    if (logger) {
        logger->info(messageFormat, moduleName, released);
        drop(logger);
    }
    return 0;
}

} // namespace CGS
} // namespace AVS

namespace AVS {
namespace CGS {
__declspec(noinline) Program *Program::destroy(Program *) noexcept {
    dropBuffer(begin, end, limit);
    releaseElements(names);
    strings.reset();
    records.reset();
    labels.reset();
    code.reset();
    // The deleting entry returns the allocation address. Callers ignore it.
    Program *storage = this;
    ::operator delete(storage, sizeof(Program));
    return storage;
}
} // namespace CGS
} // namespace AVS

namespace AVS {
namespace CGS {
extern "C" int __fastcall cgsPeek(Lexical *);

#pragma pack(push, 4)
struct Operation {
    Operation() {
        field44 = 0;
        previous = next = nullptr;
        parent = child = nullptr;
    }
    virtual ~Operation();
    unsigned field04;
    int opcode, operand, target;
    unsigned field14;
    double number;
    Text text;
    int index;
    Operation *next, *previous;
    unsigned field44;
    Operation *child, *parent;
    __declspec(noinline) void unlink();
    void destroyChain();
};
#pragma pack(pop)
static_assert(sizeof(Operation) == 0x50, "x86 compiler operation");

void Operation::unlink() {
    if (parent && parent->child == this) {
        if (next) {
            parent->child = next;
            parent->child->parent = parent;
        } else if (previous) {
            parent->child = previous;
            parent->child->parent = parent;
        } else {
            parent->child = nullptr;
        }
    }
    if (next)
        next->previous = previous;
    if (previous)
        previous->next = next;
    next = previous = nullptr;
}

void Operation::destroyChain() {
    if (next)
        next->destroyChain();
    delete this;
}

Operation::~Operation() {
    unlink();
    if (Operation *head = child) {
        while (head->previous)
            head = head->previous;
        head->destroyChain();
        child = nullptr;
    }
}

class Lexical {
  public:
    virtual ~Lexical() {
        reset(nullptr);
    }
    __declspec(noinline) int reset(const char *);
    unsigned field04;
    char *source, *cursor;
    char **positions;
    int length, field18, field1c;
    unsigned field20;
    int token;
    char name[0x100];
    unsigned fields128[4];
    char *buffer;
    unsigned bufferLength;
    unsigned tail140;
    const IdentifierData *identifier;
    void rewindToken() {
        if (source && length && cursor >= source && cursor <= source + length) {
            cgsPeek(this);
            if (field18 <= 0)
                cursor = source;
            else
                cursor = positions[--field18];
        }
    }

    int copyString(char *out, unsigned size);
    int copyName(char *out, unsigned size);
    void consume() {
        if (source && length && cursor >= source && cursor <= source + length && *cursor) {
            cgsPeek(this);
            cursor += field1c;
            if (field1c > 0)
                positions[++field18] = cursor;
        }
    }
};
static_assert(sizeof(Lexical) == 0x148, "x86 lexical state");
struct CompilerEntries : ListStorage<Operation *> {
    __declspec(noinline) Operation **insert(Operation **position, Operation **source);
    int size() const { return int(last - first); }
    void append(Operation *&value) {
        if (last != limit)
            *last++ = value;
        else
            insert(last, &value);
    }
    ~CompilerEntries() noexcept {
        auto &begin = first;
        auto &end = last;
        auto &capacity = limit;
        if (begin) {
            auto count = capacity - begin;
            std::_Deallocate<8>(begin, unsigned(count) * sizeof(Operation *));
            capacity = end = begin = nullptr;
        }
    }
};
class Compiler : public ParserCalls {
  public:
    __declspec(noinline) virtual ~Compiler();
    unsigned char header[0x10];
    Label label;
    unsigned char fields[8];
    Lexical lexical;
    bool assignable;
    unsigned char tail[11];
    CompilerEntries entries;
    __declspec(noinline) Operation *reference(Operation *);
    __declspec(noinline) Operation *expression(Operation *);
    __declspec(noinline) Operation *logicalAnd(Operation *);
    __declspec(noinline) Operation *equality(Operation *);
    __declspec(noinline) Operation *comparison(Operation *);
    __declspec(noinline) Operation *sum(Operation *);
    __declspec(noinline) Operation *product(Operation *);
    __declspec(noinline) Operation *unary(Operation *);
};
static_assert(sizeof(Compiler) == 0x390, "x86 compiler");
Compiler::~Compiler() {}

Operation **CompilerEntries::insert(Operation **position, Operation **source) {
    return grow(position, source);
}

// Called on a Compiler with a live insertion node. A registered allocator
// must return valid, aligned storage or throw. The original path does not
// recover from a null custom allocation before it writes the node.
Operation *ParserCalls::emit(Operation *before, int opcode, int operand, int target, double number) {
    Operation *value = new (allocateStorage(sizeof(Operation))) Operation();
    static_cast<Compiler *>(this)->entries.append(value);
    Operation *node = static_cast<Compiler *>(this)->entries.last[-1];
    node->opcode = opcode;
    node->operand = operand;
    node->target = target;
    node->number = 0;
    node->index = static_cast<Compiler *>(this)->entries.size() - 1;
    if (opcode == 8 && operand == 5)
        node->number = number;

    Operation *after = before->next;
    before->next = node;
    node->previous = before;
    Operation *last, *cursor = node;
    do {
        last = cursor;
        cursor = cursor->next;
    } while (cursor);
    last->next = after;
    if (after)
        after->previous = node;
    return node;
}

// Root the two parser entries called by primary (0x4854, 0x4aca).
Operation *primaryProbe(Compiler *compiler, Operation *node, bool identifier) {
    if (identifier)
        return compiler->reference(node);
    return compiler->expression(node);
}

Operation *Compiler::reference(Operation *node) {
    int token = lexical.token;
    Lexical &lexer = lexical;
    if (token == 7 || token == 3) {
        if (const IdentifierData *id = lexical.identifier) {
            if (id->flags & 0x60) {
                lexer.consume();
                if (cgsPeek(&lexical) != 0x17) {
                    lexical.rewindToken();
                    node = emit(node, 8, 4);
                } else {
                    lexical.consume();
                    node = expression(node);
                    if (cgsPeek(&lexical) == 0x18)
                        lexical.consume();
                }
            }
            return emit(node, 6, id->index, id->flags);
        }
    }
    return node;
}

// Pending expression level (0x4280), retained as the target of reference
// and the caller of logicalAnd. Its own stack alignment is still unmatched.
Operation *Compiler::expression(Operation *node) {
    assignable = true;
    node = logicalAnd(node);
    while (cgsPeek(&lexical) == 0x26) {
        Operation *branch = emit(node, 13, 1);
        node = logicalAnd(branch);
        node = emit(node, 20);
        branch->target = node->index;
        assignable = false;
    }
    if (cgsPeek(&lexical) == 0x1d) {
        lexical.consume();
        if (assignable && node->opcode == 6) {
            node->opcode = 7;
            node = expression(node);
            node = emit(node, 10);
            assignable = false;
        }
    }
    return node;
}

Operation *Compiler::logicalAnd(Operation *node) {
    node = equality(node);
    while (cgsPeek(&lexical) == 0x24) {
        Operation *branch = emit(node, 12, 1);
        node = equality(branch);
        node = emit(node, 20);
        branch->target = node->index;
        assignable = false;
    }
    return node;
}

Operation *Compiler::equality(Operation *node) {
    node = comparison(node);
    for (;;) {
        int token = cgsPeek(&lexical);
        switch (token) {
        case 0x1e:
        case 0x1f:
            lexical.consume();
            node = comparison(node);
            node = emit(node, 17, token);
            assignable = false;
            break;
        default:
            return node;
        }
    }
}

Operation *Compiler::comparison(Operation *node) {
    node = sum(node);
    for (;;) {
        int token = cgsPeek(&lexical);
        switch (token) {
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
            node = sum(node);
            node = emit(node, token);
            assignable = false;
            break;
        default:
            return node;
        }
    }
}

Operation *Compiler::sum(Operation *node) {
    node = product(node);
    for (;;) {
        int opcode;
        switch (cgsPeek(&lexical)) {
        case 0x12:
            opcode = 0;
            break;
        case 0x13:
            opcode = 1;
            break;
        default:
            return node;
        }
        lexical.consume();
        node = product(node);
        node = emit(node, opcode);
        assignable = false;
    }
}

Operation *Compiler::product(Operation *node) {
    node = unary(node);
    for (;;) {
        int opcode;
        switch (cgsPeek(&lexical)) {
        case 0x14:
            opcode = 2;
            break;
        case 0x15:
            opcode = 3;
            break;
        case 0x16:
            opcode = 4;
            break;
        default:
            return node;
        }
        lexical.consume();
        node = unary(node);
        node = emit(node, opcode);
        assignable = false;
    }
}

Operation *Compiler::unary(Operation *node) {
    if (cgsPeek(&lexical) == 0x13) {
        lexical.consume();
        node = unary(node);
        node = emit(node, 5);
        assignable = false;
        return node;
    }
    return primary(node);
}

} // namespace CGS
} // namespace AVS

// The allocator tracks array and scalar allocations separately.
extern long long arrayAllocationCount;
void *__cdecl operator new[](unsigned bytes) {
    ++arrayAllocationCount;
    if (allocator)
        return allocator->allocate(bytes);
    if (auto result = malloc(bytes))
        return result;
    throw std::bad_alloc();
}
void __cdecl operator delete[](void *p) noexcept {
    --arrayAllocationCount;
    if (allocator)
        allocator->deallocate(p);
    else
        free(p);
}
extern "C" char *__cdecl strcpy(char *, const char *);
#pragma intrinsic(strcpy)
namespace AVS {
namespace CGS {
template <class T> static inline void releaseLexicalArray(T *&storage) noexcept {
    if (storage) {
        delete[] storage;
        storage = nullptr;
    }
}
int Lexical::reset(const char *text) {
    releaseLexicalArray(source);
    releaseLexicalArray(buffer);
    releaseLexicalArray(positions);
    cursor = nullptr;
    length = 0;
    field18 = 0;
    field1c = 0;
    if (text && *text) {
        length = int(strlen(text));
        source = new char[length + 1];
        if (!source)
            return 0x80004005;
        strcpy(source, text);
        cursor = source;
        // Original callers ignore failure; source/cursor stay published if positions is missing.
        positions = new char *[length + 1];
        if (!positions)
            return 0x80004005;
        for (int i = 0; i < length + 1; ++i)
            positions[i] = nullptr;
    }
    return 0;
}

// Buffer released during compiler file-input cleanup.
struct SourceBuffer {
    char *data;
    ~SourceBuffer() noexcept;
};
SourceBuffer::~SourceBuffer() noexcept {
    if (data) {
        --arrayAllocationCount;
        AllocationService *service = allocator;
        if (service)
            service->deallocate(data);
        else
            free(data);
    }
}
} // namespace CGS
} // namespace AVS

namespace AVS {
namespace CGS {
int Lexical::copyString(char *out, unsigned size) {
    if (!out)
        return token == 6 && buffer ? bufferLength + 1 : 0;
    if (token != 6 || size < bufferLength + 1)
        return 0x80004005;
    strcpy(out, buffer);
    return 0;
}
int Lexical::copyName(char *out, unsigned size) {
    // The query form accepts token 1 only, while the copy form accepts both.
    if (!out)
        return token == 1 ? strlen(name) + 1 : 0;
    if (token == 1 || token == 2) {
        if (size >= strlen(name) + 1) {
            strcpy(out, name);
            return 0;
        }
    }
    return 0x80004005;
}
} // namespace CGS
} // namespace AVS
