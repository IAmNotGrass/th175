// Static diagnostic model of the mapped graphics plugin. Never load the probe DLL.
extern "C" unsigned vertexShaderCount, pixelShaderCount;
extern "C" long _InterlockedExchange(volatile long *, long);
extern "C" void *__cdecl memset(void *, int, unsigned);
#pragma intrinsic(_InterlockedExchange)
#pragma function(memset)
extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
#include "avs_abi.hpp"
extern const char badArrayLength[] = "bad array new length";
namespace std {
__declspec(noreturn) void __cdecl _Xlength_error(const char *);

class bad_array_new_length : public bad_alloc {
  public:
    __declspec(noinline) bad_array_new_length() noexcept : bad_alloc(badArrayLength) {}
    bad_array_new_length(const bad_array_new_length &other) noexcept : bad_alloc(other) {}
};
__declspec(noinline) __declspec(noreturn) void _Throw_bad_array_new_length() {
    throw bad_array_new_length();
}
} // namespace std

inline void *operator new(unsigned, void *address) noexcept {
    return address;
}
namespace AVS {
namespace GraphicsDX11 {
struct ScriptRegistry : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void reserved12() = 0;
    virtual int __cdecl logMessage(const char *, const char *, const char *) = 0;
    virtual int __cdecl unregisterScripts(const char *, const char *, const char *) = 0;
};
extern IUnknown *instance;
extern Registry *registry;
extern ScriptRegistry *scripts;
extern IUnknown *service9afc, *service9b34, *service9b2c, *service9aec, *service9af4, *service9ae0;
extern IUnknown *service9af8, *service9b20, *service9b14, *service9ad8, *service9ae4, *service9af0;
extern const char releaseMessage[] = "released.";
extern const char moduleName[] = "graphics_dx11";
extern const char messageFormat[] = "%s: %s";
extern const char createRenderTargetViewFailed[] = "CreateRenderTargetView failed.";
} // namespace GraphicsDX11
} // namespace AVS
using namespace AVS::GraphicsDX11;
extern "C" int __stdcall avs_release_instance() {
    if (instance)
        registry->remove(instance);
    drop(instance);
    drop(service9afc);
    drop(service9b34);
    drop(service9b2c);
    drop(service9aec);
    drop(service9af4);
    drop(service9ae0);
    drop(service9af8);
    drop(service9b20);
    drop(service9b14);
    drop(service9ad8);
    drop(service9ae4);
    drop(service9af0);
    drop(registry);
    drop(allocator);
    if (scripts) {
        scripts->unregisterScripts(messageFormat, moduleName, releaseMessage);
        drop(scripts);
    }
    return 0;
}
extern "C" unsigned renderCount;
extern "C" int __stdcall avs_render() {
    ++renderCount;
    return 0;
}
namespace AVS {
namespace GraphicsDX11 {
extern "C" char _InterlockedExchange8(volatile char *, char);
#pragma intrinsic(_InterlockedExchange8)
struct BufferBase : IUnknown {
    volatile long references;
    volatile bool enabled;
    __forceinline BufferBase() {
        references = 0;
        _InterlockedExchange(&references, 0);
        enabled = true;
        _InterlockedExchange(&references, 1);
    }

    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual ~BufferBase();
};

unsigned __stdcall BufferBase::retain() {
    return _InterlockedIncrement(&references);
}
unsigned __stdcall BufferBase::release() {
    long n = _InterlockedDecrement(&references);
    if (n <= 0) {
        delete this;
        return 0;
    }
    return n;
}
BufferBase::~BufferBase() {}

struct BufferDesc {
    unsigned bytes, usage, bind, cpuAccess, misc, stride;
};
struct BufferDevice : IUnknown {
    virtual int __stdcall createBuffer(const BufferDesc *, const void *, IUnknown **) = 0;
    virtual void __stdcall method4() = 0;
    virtual void __stdcall method5() = 0;
    virtual void __stdcall method6() = 0;
    virtual void __stdcall method7() = 0;
    virtual void __stdcall method8() = 0;
    virtual void __stdcall method9() = 0;
    virtual void __stdcall method10() = 0;
    virtual void __stdcall method11() = 0;
    virtual void __stdcall method12() = 0;
    virtual void __stdcall method13() = 0;
    virtual void __stdcall method14() = 0;
    virtual int __stdcall createPixelShader(unsigned, unsigned, void *, IUnknown **) = 0;
};
extern BufferDevice *bufferDevice;
extern "C" int (__stdcall *createShaderResourceViewFromMemory)(
    BufferDevice *, const void *, unsigned, const void *, void *, IUnknown **, int *);
extern long long bufferAllocationCount;
struct BufferState {
    unsigned size;
    IUnknown *resource;
    void *data;
    // The stored length is one byte; write accepts unsigned sizes and upload compares this byte to size.
    // No caller-side size limit has been established.
    unsigned char length, dirty;
};
struct Buffer : BufferBase {
    __forceinline Buffer();
    BufferState *state;
    int __stdcall query(const Id &, void **) override;
    ~Buffer() override;
    virtual int resize(unsigned, unsigned);
    virtual int clearData();
    virtual int write(const void *, unsigned);
    virtual int upload(unsigned);
    virtual IUnknown *resource();
    virtual unsigned size();
};
__forceinline Buffer::Buffer() {
    state = static_cast<BufferState *>(allocateStorage(sizeof(BufferState)));
    if (state) {
        state->size = 0;
        state->resource = nullptr;
        state->data = nullptr;
        state->length = 0;
        state->dirty = 0;
    }
}

int __stdcall Buffer::query(const Id &, void **) {
    return 0x80004002;
}
IUnknown *Buffer::resource() {
    return state->resource;
}
unsigned Buffer::size() {
    return state->size;
}
__forceinline int Buffer::clearData() {
    if (state->resource) {
        state->resource->release();
        state->resource = nullptr;
    }
    if (state->data) {
        --bufferAllocationCount;
        if (allocator)
            allocator->deallocate(state->data);
        else
            free(state->data);
    }
    // The historical cleanup releases data but does not clear its pointer, length, or dirty flag.
    // Repeated cleanup or reuse cannot be assumed safe.
    state->size = 0;
    return 0;
}
Buffer::~Buffer() {
    clearData();
    if (state)
        delete state;
}
// Pending: descriptor store scheduling differs.
int Buffer::resize(unsigned bytes, unsigned) {
    if (state->resource && state->size == bytes)
        return 0;
    clearData();
    state->size = bytes;
    BufferDesc desc = {};
    desc.bind = 4;
    desc.bytes = bytes < 256 ? 256 : bytes;
    desc.usage = 0;
    desc.cpuAccess = 0;
    return bufferDevice->createBuffer(&desc, nullptr, &state->resource);
}
// Shader declarations
__forceinline void *allocateUncounted(unsigned size) {
    if (allocator)
        return allocator->allocate(size);
    void *p = malloc(size);
    if (!p)
        throw std::bad_alloc();
    return p;
}

struct VertexShaderState {
    IUnknown *shader, *layout;
    char pixels[0x90];
    int first, second, third, fourth;
};
struct VertexShader : BufferBase {
    volatile long shaderReferences;
    VertexShaderState *state;
    __forceinline VertexShader() {
        ++vertexShaderCount;
        ++allocationCount;
        shaderReferences = 1;
        _ReadWriteBarrier();
        state = static_cast<VertexShaderState *>(allocateUncounted(sizeof(VertexShaderState)));
        if (state) {
            state->shader = 0;
            state->layout = 0;
            memset(state->pixels, 0, sizeof(state->pixels));
            state->first = 0;
            state->second = 0;
            state->third = 0;
            state->fourth = 0;
        }
    }

    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~VertexShader() override;
    virtual int slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
    virtual int slot5(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
    virtual int slot6(void *, unsigned);
    virtual int getFirst();
    virtual int getSecond();
    virtual int getFourth(int *);
};
extern const Id VertexShaderId = {{0xedd22f57, 0x4089ddb7, 0xbc7edfb8, 0x16a9bc23}};
extern const Id VertexShaderInterfaceId = {{0x514e8e6d, 0x4e9a4a22, 0x1e3fa09e, 0x43ce5d07}};
int __stdcall VertexShader::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &VertexShaderId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &VertexShaderInterfaceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall VertexShader::retain() {
    _InterlockedIncrement(&shaderReferences);
    return shaderReferences;
}
unsigned __stdcall VertexShader::release() {
    long n = _InterlockedDecrement(&shaderReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return shaderReferences;
}
VertexShader::~VertexShader() {
    --vertexShaderCount;
    if (state) {
        if (state->layout) {
            state->layout->release();
            state->layout = nullptr;
        }
        if (state->shader) {
            state->shader->release();
            state->shader = nullptr;
        }
        delete state;
        state = nullptr;
    }
}

extern "C" void __cdecl _Mtx_init_in_situ(void *, int);
extern "C" void __cdecl _Mtx_destroy_in_situ(void *);
inline void releaseBlock(void *, unsigned) noexcept;
struct ShaderBytes {
    char *first, *last, *limit;
    char *grow(char *, const char &);
    __forceinline void append(const char &value) {
        char *end = last;
        if (end != limit) {
            *end = value;
            ++last;
        } else {
            grow(end, value);
        }
    }
};
struct PixelShaderState {
    ~PixelShaderState() {
        _Mtx_destroy_in_situ(mutex);
        if (bytes.first) {
            releaseBlock(bytes.first, bytes.limit - bytes.first);
            bytes.first = nullptr;
            bytes.last = nullptr;
            bytes.limit = nullptr;
        }
    }
    IUnknown *shader;
    ShaderBytes bytes;
    Buffer *fifth;
    bool enabled;
    alignas(4) char mutex[48];
};
struct PixelShader : BufferBase {
    volatile long shaderReferences;
    PixelShaderState *state;
    __forceinline PixelShader() {
        ++pixelShaderCount;
        ++allocationCount;
        shaderReferences = 1;
        _ReadWriteBarrier();
        PixelShaderState *p = static_cast<PixelShaderState *>(allocateUncounted(sizeof(PixelShaderState)));
        if (p) {
            p->bytes.first = 0;
            p->bytes.last = 0;
            p->bytes.limit = 0;
            _Mtx_init_in_situ(p->mutex, 2);
            state = p;
            p->shader = 0;
            state->enabled = true;
            state->fifth = 0;
        } else {
            state = nullptr;
        }
    }

    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~PixelShader() override;
    virtual int slot4(unsigned, unsigned, unsigned, unsigned);
    virtual int slot5(unsigned, unsigned, unsigned, unsigned);
    virtual int slot6();
    virtual int slot7(const char *, int);
    virtual int slot8(unsigned, const char *, int);
    virtual int slot9();
    virtual int slot10();
};
extern const Id PixelShaderId = {{0x528599b9, 0x496638ec, 0x7079058e, 0xfed6736e}};
extern const Id PixelShaderInterfaceId = {{0x9feea800, 0x4ec49961, 0xa7c095a8, 0x63cfe9fb}};
int __stdcall PixelShader::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &PixelShaderId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &PixelShaderInterfaceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall PixelShader::retain() {
    _InterlockedIncrement(&shaderReferences);
    return shaderReferences;
}
unsigned __stdcall PixelShader::release() {
    long n = _InterlockedDecrement(&shaderReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return shaderReferences;
}

extern "C" int __cdecl _Mtx_lock(void *);
extern "C" int __cdecl _Mtx_unlock(void *);
extern "C" __declspec(noreturn) void __cdecl mutexError(int);
struct ShaderBlob : IUnknown {
    virtual void *__stdcall data() = 0;
    virtual unsigned __stdcall size() = 0;
};
extern "C" int (__stdcall *dxCompile)(
    const void *, unsigned, const char *, const void *, void *,
    const char *, const char *, unsigned, unsigned, void *,
    ShaderBlob **, ShaderBlob **, int *);
extern "C" void (__stdcall *dxDebug)(const char *);

int PixelShader::slot5(unsigned source, unsigned length, unsigned entry, unsigned profile) {
    ShaderBlob *code = nullptr;
    ShaderBlob *errors = nullptr;
    int result = dxCompile(
        reinterpret_cast<const void *>(source), length, nullptr, nullptr, nullptr,
        reinterpret_cast<const char *>(entry), reinterpret_cast<const char *>(profile),
        0x800, 0, nullptr, &code, &errors, nullptr);
    if (result < 0) {
        if (errors)
            dxDebug(static_cast<const char *>(errors->data()));
        return (int)0x80004005;
    }
    if (code)
        return bufferDevice->createPixelShader(
            reinterpret_cast<unsigned>(code->data()), code->size(), nullptr, &state->shader);
    return result;
}

extern const char vertexSourceName[] = "";
int VertexShader::slot5(unsigned source, unsigned length, unsigned a,
                        unsigned b, unsigned c, unsigned entry, unsigned profile) {
    ShaderBlob *compiled = nullptr;
    ShaderBlob *diagnostics = nullptr;
    int hr = dxCompile(
        reinterpret_cast<const void *>(source), length, vertexSourceName,
        nullptr, nullptr, reinterpret_cast<const char *>(entry),
        reinterpret_cast<const char *>(profile), 0x800, 0, nullptr,
        &compiled, &diagnostics, nullptr);
    if (hr < 0) {
        if (diagnostics)
            dxDebug(static_cast<const char *>(diagnostics->data()));
        return static_cast<int>(0x80004005);
    }
    // The mapped code obtains the size from the second output and the
    // pointer from the first output.
    return slot4(reinterpret_cast<unsigned>(compiled->data()), diagnostics->size(), a, b, c, entry, profile);
}

struct PixelShaderMutexGuard {
    void *mutex;
    explicit PixelShaderMutexGuard(void *p) : mutex(p) {
        if (int error = _Mtx_lock(mutex))
            mutexError(error);
    }
    ~PixelShaderMutexGuard() { _Mtx_unlock(mutex); }
};

// Pending: local array layout and cleanup offsets differ.
int PixelShader::slot9() {
    if (!state->enabled && state->fifth)
        return 1;

    PixelShaderMutexGuard lock(state->mutex);
    IUnknown *previous = state->fifth;
    unsigned length = state->bytes.last - state->bytes.first;
    const void *data = length ? state->bytes.first : nullptr;
    unsigned char local[256];
    if (length < sizeof(local)) {
        data = local;
        if (length)
            memcpy(local, state->bytes.first, length);
        else
            memset(local, 0, sizeof(local));
    }

    // The historical call sequence publishes the new buffer before resize/write, without checking either status.
    Buffer *buffer = new Buffer();
    state->fifth = buffer;
    state->fifth->resize(state->bytes.last - state->bytes.first, 0);
    state->fifth->write(data, state->bytes.last - state->bytes.first);
    state->enabled = false;
    if (previous)
        previous->release();
    return 0;
}

int PixelShader::slot10() {
    int status = slot9();
    PixelShaderState *p = state;
    if (status == 1) {
        if (p->fifth) {
            p->fifth->retain();
            p = state;
        }
        return reinterpret_cast<int>(p->fifth);
    }

    PixelShaderMutexGuard guard(p->mutex);
    p = state;
    if (p->fifth) {
        p->fifth->retain();
        p = state;
    }
    return reinterpret_cast<int>(p->fifth);
}

int PixelShader::slot6() {
    PixelShaderState *local = state;
    if (!local)
        return 0x80004005;
    PixelShaderMutexGuard guard(local->mutex);
    state->bytes.last = state->bytes.first;
    state->enabled = true;
    return 0;
}
int PixelShader::slot7(const char *data, int length) {
    if (!state)
        return 0x80004005;
    const char *source = data;
    if (length > 0) {
        do {
            state->bytes.append(*source);
            ++source;
        } while (--length);
    }
    state->enabled = true;
    return 0;
}
// Pending: the zero-fill loop uses a different stack slot.
int PixelShader::slot8(unsigned offset, const char *data, int length) {
    unsigned required = offset + length;
    if (static_cast<unsigned>(state->bytes.last - state->bytes.first) < required) {
        char zero = 0;
        do {
            state->bytes.append(zero);
        } while (static_cast<unsigned>(state->bytes.last - state->bytes.first) < required);
    }
    for (int i = 0; i < length; ++i)
        state->bytes.first[offset + i] = data[i];
    state->enabled = true;
    return 0;
}

int VertexShader::slot6(void *out, unsigned length) {
    memcpy(out, state->pixels, length > sizeof(state->pixels) ? sizeof(state->pixels) : length);
    return 0;
}
int VertexShader::getFirst() {
    return state->first;
}
int VertexShader::getSecond() {
    return state->second;
}
int VertexShader::getFourth(int *out) {
    *out = state->fourth;
    return 0;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
extern "C" int __cdecl atexit(void(__cdecl *)());

inline void releaseBlock(void *p, unsigned bytes) noexcept {
    if (bytes >= 4096) {
        bytes += 35;
        auto base = static_cast<void **>(p)[-1];
        unsigned offset = reinterpret_cast<unsigned>(p) - reinterpret_cast<unsigned>(base);
        if (offset < 4 || offset > 35)
            _invalid_parameter_noinfo_noreturn();
        p = base;
    }
    operator delete(p, bytes);
}
extern const char shaderLengthMessage[] = "vector too long";
__declspec(noinline) __declspec(noreturn) void shaderLengthError() {
    std::_Xlength_error(shaderLengthMessage);
}

__declspec(noinline) char *allocateShaderBytes(unsigned size) {
    if (size >= 4096) {
        unsigned total = size + 35;
        if (total <= size)
            std::_Throw_bad_array_new_length();
        void *block = allocateStorage(total);
        if (!block)
            _invalid_parameter_noinfo_noreturn();
        auto data = reinterpret_cast<char *>((reinterpret_cast<unsigned>(block) + 35) & ~31u);
        reinterpret_cast<void **>(data)[-1] = block;
        return data;
    }
    return size ? static_cast<char *>(allocateStorage(size)) : nullptr;
}

__declspec(noinline) char *ShaderBytes::grow(char *position, const char &value) {
    unsigned offset = position - first;
    unsigned oldSize = last - first;
    if (oldSize == 0x7fffffff)
        shaderLengthError();
    unsigned required = oldSize + 1;
    unsigned capacity = limit - first;
    unsigned next;
    if (capacity > 0x7fffffff - capacity / 2)
        next = 0x7fffffff;
    else {
        next = capacity + capacity / 2;
        if (next < required)
            next = required;
    }
    char *storage = allocateShaderBytes(next);
    storage[offset] = value;
    char *finish = last;
    if (position == finish) {
        memcpy(storage, first, finish - first);
    } else {
        memcpy(storage, first, position - first);
        memcpy(storage + offset + 1, position, last - position);
    }
    if (first)
        releaseBlock(first, limit - first);
    // Publish the three pointers in field order.
    volatile ShaderBytes *dest = this;
    dest->first = storage;
    dest->last = storage + required;
    dest->limit = storage + next;
    return storage + offset;
}

template <unsigned Size> struct Tree {
    struct Node {
        Node *left, *parent, *right;
        unsigned char color, nil;
        unsigned short pad;
        char payload[Size - 16];
    };
    Node *head;
    unsigned size;
    void initialize() {
        auto node = static_cast<Node *>(allocateStorage(sizeof(Node)));
        node->left = node;
        node->parent = node;
        node->right = node;
        node->color = node->nil = 1;
        head = node;
    }
    void erase(Tree &owner, Node *node) noexcept {
        while (!node->nil) {
            erase(owner, node->right);
            auto old = node;
            node = node->left;

            operator delete(old, sizeof(Node));
        }
    }
    void destroy() {
        erase(*this, head->parent);
        operator delete(head, sizeof(Node));
    }
};
extern "C" {
Tree<32> staticTreeA;
void destroyTreeA() {
    staticTreeA.destroy();
}
void initializeTreeA() {
    staticTreeA.initialize();
    atexit(destroyTreeA);
}
}
extern "C" {
Tree<24> staticTreeB;
void destroyTreeB() {
    staticTreeB.destroy();
}
void initializeTreeB() {
    staticTreeB.initialize();
    atexit(destroyTreeB);
}
}
struct Entry {
    unsigned fields[4];
};
struct Entries {
    Entry *first, *last, *end;
};
extern "C" {
Entries staticEntriesA;
void destroyEntriesA() {
    if (staticEntriesA.first) {
        releaseBlock(staticEntriesA.first, (staticEntriesA.end - staticEntriesA.first) * sizeof(Entry));
        staticEntriesA.first = nullptr;
        staticEntriesA.last = nullptr;
        staticEntriesA.end = nullptr;
    }
}
void initializeEntriesA() {
    atexit(destroyEntriesA);
}
}
extern "C" {
Entries staticEntriesB;
void destroyEntriesB() {
    if (staticEntriesB.first) {
        releaseBlock(staticEntriesB.first, (staticEntriesB.end - staticEntriesB.first) * sizeof(Entry));
        staticEntriesB.first = nullptr;
        staticEntriesB.last = nullptr;
        staticEntriesB.end = nullptr;
    }
}
void initializeEntriesB() {
    atexit(destroyEntriesB);
}
}
} // namespace GraphicsDX11
} // namespace AVS
extern "C" char __cdecl _InterlockedExchange8(volatile char *, char);
#pragma intrinsic(_InterlockedExchange8)
namespace AVS {
namespace GraphicsDX11 {
extern const Id graphicsId = {{0xeef6eac0, 0x4aa73836, 0xdbff1c99, 0x26af3239}};
extern const Id graphicsResourceId = {{0xfc1c8518, 0x41ee1932, 0xed733682, 0x6766132b}};
extern const Id graphicsDeviceId = {{0xd8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
extern volatile char enabled;
volatile char enabled;
struct Context : IUnknown {
    virtual void __stdcall s3() = 0;
    virtual void __stdcall s4() = 0;
    virtual void __stdcall s5() = 0;
    virtual void __stdcall s6() = 0;
    virtual void __stdcall s7() = 0;
    virtual void __stdcall s8() = 0;
    virtual void __stdcall s9() = 0;
    virtual void __stdcall s10(unsigned, unsigned, void *) = 0;
    virtual void __stdcall bind(void *, unsigned, unsigned) = 0;
    virtual void __stdcall s12() = 0;
    virtual void __stdcall s13() = 0;
    virtual void __stdcall s14() = 0;
    virtual void __stdcall s15() = 0;
    virtual void __stdcall s16() = 0;
    virtual void __stdcall offset(unsigned) = 0;
    virtual void __stdcall s18() = 0;
    virtual void __stdcall s19() = 0;
    virtual void __stdcall s20() = 0;
    virtual void __stdcall s21() = 0;
    virtual void __stdcall s22() = 0;
    virtual void __stdcall s23() = 0;
    virtual void __stdcall s24() = 0;
    virtual void __stdcall s25() = 0;
    virtual void __stdcall s26() = 0;
    virtual void __stdcall s27() = 0;
    virtual void __stdcall s28() = 0;
    virtual void __stdcall s29() = 0;
    virtual void __stdcall s30() = 0;
    virtual void __stdcall s31() = 0;
    virtual void __stdcall s32() = 0;
    virtual void __stdcall targets(unsigned, IUnknown *const *, IUnknown *) = 0;
    virtual void __stdcall s34() = 0;
    virtual void __stdcall s35(IUnknown *, unsigned, unsigned) = 0;
    virtual void __stdcall s36(IUnknown *, unsigned) = 0;
    virtual void __stdcall s37() = 0;
    virtual void __stdcall s38() = 0;
    virtual void __stdcall s39() = 0;
    virtual void __stdcall s40() = 0;
    virtual void __stdcall s41() = 0;
    virtual void __stdcall s42() = 0;
    virtual void __stdcall s43(IUnknown *) = 0;
    virtual void __stdcall s44() = 0;
    virtual void __stdcall s45(unsigned, void *) = 0;
    virtual void __stdcall s46() = 0;
    virtual void __stdcall s47() = 0;
    virtual void __stdcall update(IUnknown *, unsigned, void *, const void *, unsigned, unsigned) = 0;
};
extern Context *context;
extern IUnknown *defaultView, *currentView;
extern const Id viewId = {{0xdfdba067, 0x48650b8d, 0xb4d75b87, 0x64c16c51}};
extern const Id vertexResourceId = {{0x514e8e6d, 0x4e9a4a22, 0x1e3fa09e, 0x43ce5d07}};
struct VertexBinding {
    void *buffer;
    unsigned offset;
};
struct VertexResource : IUnknown {
    unsigned reserved[3];
    VertexBinding *binding;
};
struct GraphicsState {
    IUnknown *target, *vertex, *texture, *pixel, *buffer;
};
struct Graphics : IUnknown {
    volatile long references;
    GraphicsState *state;
    IUnknown *vertex, *target;
    IUnknown *textures[4];
    IUnknown *pixel;
    unsigned reserved28;
    void *event;
    IUnknown *extra, *device;
    unsigned width, height;
    __forceinline ~Graphics() {
        if (state) {
            if (extra) {
                extra->release();
                extra = 0;
            }
            if (state->target) {
                state->target->release();
                state->target = 0;
            }
            if (state->vertex) {
                state->vertex->release();
                state->vertex = 0;
            }
            if (state->texture) {
                state->texture->release();
                state->texture = 0;
            }
            if (state->pixel) {
                state->pixel->release();
                state->pixel = 0;
            }
            if (state->buffer) {
                state->buffer->release();
                state->buffer = 0;
            }
            operator delete(state, 0x1bc);
            state = 0;
        }
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int slot0c();
    virtual int slot10();
    virtual int slot14(void *, void *, void *);
    virtual int configure(bool, unsigned, unsigned);
    virtual int setVertex(IUnknown *);
    virtual int setTarget(IUnknown *);
    virtual int setTexture(unsigned, IUnknown *);
    virtual int setView(unsigned, IUnknown *);
    virtual int setPixel(IUnknown *);
};
int __stdcall Graphics::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &graphicsId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &graphicsResourceId, sizeof(Id))) {
        *out = extra;
        extra->retain();
        return 0;
    }
    if (!memcmp(&id, &graphicsDeviceId, sizeof(Id))) {
        *out = device;
        device->retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall Graphics::retain() {
    _InterlockedIncrement(&references);
    return references;
}
int Graphics::slot0c() {
    return 0;
}
int Graphics::slot10() {
    return 0;
}
int Graphics::configure(bool flag, unsigned w, unsigned h) {
    _InterlockedExchange8(&enabled, flag);
    width = w;
    height = h;
    return 0;
}
int Graphics::setVertex(IUnknown *value) {
    if (vertex != value) {
        if (vertex)
            vertex->release();
        if (!value)
            vertex = state->vertex;
        else
            vertex = value;
        if (vertex)
            vertex->retain();
    }
    if (vertex) {
        VertexResource *resource = nullptr;
        if (value->query(vertexResourceId, reinterpret_cast<void **>(&resource)) >= 0) {
            auto *shader = resource;
            VertexBinding *binding = shader->binding;
            if (binding && binding->buffer && binding->offset && context) {
                context->bind(binding->buffer, 0, 0);
                context->offset(shader->binding->offset);
            }
            resource->release();
        }
    }
    return 0;
}
int Graphics::setTarget(IUnknown *value) {
    if (target != value) {
        if (target)
            target->release();
        if (!value)
            target = state->target;
        else
            target = value;
        if (target)
            target->retain();
    }
    return 0;
}
// Pending: register allocation differs in the default texture path.
int Graphics::setTexture(unsigned index, IUnknown *value) {
    if (index < 4) {
        if (textures[index] != value) {
            if (textures[index])
                textures[index]->release();
            if (!value)
                textures[index] = state->texture;
            else
                textures[index] = value;
            if (textures[index])
                textures[index]->retain();
        }
        return 0;
    }
    return 0x80004005;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
int Graphics::setView(unsigned, IUnknown *value) {
    if (!value) {
        context->targets(1, &defaultView, nullptr);
        currentView = defaultView;
        return 0x80004005;
    }
    IUnknown *view = nullptr;
    value->query(viewId, reinterpret_cast<void **>(&view));
    if (!view) {
        context->targets(1, &defaultView, nullptr);
        currentView = defaultView;
    } else {
        context->targets(1, &view, nullptr);
        currentView = view;
    }
    return 0x80004005;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
extern const Id factoryId = {{0xd8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
struct ResourcePairState {
    IUnknown *buffers[4];
    void *data[4];
    int vertexCount, vertexCapacity, vertexStride;
    int indexCount, indexCapacity, indexStride;
    int constantBytes[2];
    IUnknown *auxiliary[2];
};
static_assert(sizeof(ResourcePairState) == 0x48, "resource pair storage");
struct ResourcePair : BufferBase {
    volatile long resourceReferences;
    ResourcePairState *state;
    virtual int slot4(int, int);
    virtual int slot5(int *, int *);
    virtual int slot6(int *, int *);
    virtual int slot7(int *);
    virtual int slot8(int *);
    virtual int slot9();
    __declspec(noinline) ~ResourcePair() override;
    __declspec(noinline) ResourcePair(void *, void *);
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
};
static_assert(sizeof(ResourcePair) == 0x14, "factory allocation size");
extern int resourcePairCount;
ResourcePair::~ResourcePair() {
    --resourcePairCount;
    if (state) {
        if (state->auxiliary[0]) {
            state->auxiliary[0]->release();
            state->auxiliary[0] = 0;
        }
        if (state->auxiliary[1]) {
            state->auxiliary[1]->release();
            state->auxiliary[1] = 0;
        }
        if (state->buffers[0]) {
            state->buffers[0]->release();
            state->buffers[0] = 0;
        }
        if (state->buffers[1]) {
            state->buffers[1]->release();
            state->buffers[1] = 0;
        }
        if (state->buffers[2]) {
            state->buffers[2]->release();
            state->buffers[2] = 0;
        }
        if (state->buffers[3]) {
            state->buffers[3]->release();
            state->buffers[3] = 0;
        }
        if (state->data[0]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[0]);
            else
                free(state->data[0]);
            state->data[0] = 0;
        }
        if (state->data[1]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[1]);
            else
                free(state->data[1]);
            state->data[1] = 0;
        }
        if (state->data[2]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[2]);
            else
                free(state->data[2]);
            state->data[2] = 0;
        }
        if (state->data[3]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[3]);
            else
                free(state->data[3]);
            state->data[3] = 0;
        }
        operator delete(state, sizeof(*state));
        state = nullptr;
    }
}
int ResourcePair::slot5(int *first, int *second) {
    auto slot = reinterpret_cast<ResourcePairState *volatile *>(&state);
    auto p = *slot;
    if (!p)
        return 0x80004005;
    if (!first)
        return 0x80070057;
    *first = reinterpret_cast<int>(p->data[0]);
    if (second)
        *second = (*slot)->vertexCount;
    return 0;
}
int ResourcePair::slot6(int *first, int *second) {
    auto slot = reinterpret_cast<ResourcePairState *volatile *>(&state);
    auto p = *slot;
    if (!p)
        return 0x80004005;
    if (!first)
        return 0x80070057;
    *first = reinterpret_cast<int>(p->data[1]);
    if (second)
        *second = (*slot)->indexCount;
    return 0;
}
int ResourcePair::slot7(int *out) {
    auto p = state;
    if (!p)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    if (!p->constantBytes[1])
        return 0x80004005;
    *out = reinterpret_cast<int>(p->data[3]);
    return 0;
}
int ResourcePair::slot8(int *out) {
    auto p = state;
    if (!p)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    if (!p->constantBytes[0])
        return 0x80004005;
    *out = reinterpret_cast<int>(p->data[2]);
    return 0;
}
inline void *allocateBuffer(unsigned bytes);
// The historical constructor unwinds its base only; it has no separate rollback for acquired state or shader references.
ResourcePair::ResourcePair(void *first, void *second) {
    ++resourcePairCount;
    resourceReferences = 1;
    ++allocationCount;
    void *storage = allocateUncounted(sizeof(ResourcePairState));
    state = static_cast<ResourcePairState *>(storage);
    if (state) {
        ::new (state) ResourcePairState;
        state->buffers[0] = nullptr;
        state->buffers[1] = nullptr;
        state->buffers[2] = nullptr;
        state->buffers[3] = nullptr;
        state->data[0] = nullptr;
        state->data[1] = nullptr;
        state->data[2] = nullptr;
        state->data[3] = nullptr;
        state->vertexCount = 0;
        state->vertexCapacity = 0;
        state->vertexStride = 0;
        state->indexCount = 0;
        state->indexCapacity = 0;
        state->indexStride = 0;
        state->constantBytes[0] = 0;
        state->constantBytes[1] = 0;
        auto pixel = static_cast<IUnknown *>(first);
        state->auxiliary[0] = pixel;
        if (pixel) {
            pixel->retain();
            // Preserve the reread after the virtual retain, despite the earlier zero initialization.
            // No provider contract proves this field cannot change across that call.
            if (state->constantBytes[1] >= 1) {
                const unsigned bytes = state->constantBytes[1];
                ++bufferAllocationCount;
                void *p;
                if (allocator)
                    p = allocator->allocate(bytes);
                else if (!(p = malloc(bytes)))
                    throw std::bad_alloc();
                state->data[3] = p;
            }
        }
        auto vertex = static_cast<VertexShader *>(second);
        state->auxiliary[1] = vertex;
        if (vertex) {
            vertex->retain();
            state->vertexStride = vertex->getFirst();
            state->indexStride = 2;
            state->constantBytes[0] = vertex->getSecond();
            if (state->vertexStride >= 1) {
                const unsigned bytes = state->constantBytes[0];
                state->data[2] = allocateBuffer(bytes);
            }
        }
    }
}
int ResourcePair::slot4(int vertices, int indices) {
    if (!state)
        return 0x80004005;
    if (vertices < 0 || indices < 0)
        return 0x80070057;
    if (state->vertexCapacity < vertices) {
        if (state->buffers[0]) {
            state->buffers[0]->release();
            state->buffers[0] = nullptr;
        }
        if (state->data[0]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[0]);
            else
                free(state->data[0]);
            state->data[0] = nullptr;
        }
        if (vertices >= 1) {
            state->vertexCapacity = vertices + 2048u;
            state->data[0] = allocateBuffer(unsigned(state->vertexCapacity) * state->vertexStride);
        }
    }
    state->vertexCount = vertices;
    if (state->indexCapacity < indices) {
        if (state->buffers[1]) {
            state->buffers[1]->release();
            state->buffers[1] = nullptr;
        }
        if (state->data[1]) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data[1]);
            else
                free(state->data[1]);
            state->data[1] = nullptr;
        }
        if (indices >= 1) {
            state->indexCapacity = indices + 2048u;
            state->data[1] = allocateBuffer(unsigned(state->indexCapacity) * state->indexStride);
        }
    }
    state->indexCount = indices;
    return 0;
}
extern const Id resourcePairId = {{0x0b42631f, 0x4f4690c0, 0x72d14aaa, 0xe1df1a5a}};
extern const Id resourcePairInterfaceId = {{0xc33273ee, 0x4d37f784, 0x120cce9e, 0xb3b4d723}};
extern const Id setPixelResourcePairInterfaceId = {{0xc33273ee, 0x4d37f784, 0x120cce9e, 0xb3b4d723}};
int __stdcall ResourcePair::query(const Id &id, void **out) {
    if (!out) return 0x80070057;
    if (!memcmp(&id, &resourcePairId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &resourcePairInterfaceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall ResourcePair::retain() {
    _InterlockedIncrement(&resourceReferences);
    return resourceReferences;
}
unsigned __stdcall ResourcePair::release() {
    long n = _InterlockedDecrement(&resourceReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return resourceReferences;
}
struct SmallResourceState {
    IUnknown *buffers[4];
    unsigned data[8];
    unsigned char flag;
};
extern unsigned char boundStateFlag;
struct SmallResource : BufferBase {
    volatile long resourceReferences;
    SmallResourceState *state;
    __declspec(noinline) int bind();
    __declspec(noinline) SmallResource();
    ~SmallResource() override;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
};
static_assert(sizeof(SmallResource) == 0x14, "factory allocation size");
extern const Id smallResourceId = {{0x3f0e5339, 0x4a1b2b16, 0x08c8c283, 0xa1a7d953}};
extern const Id smallResourceInterfaceId = {{0x081b0008, 0x4d2c3cee, 0xb64236b4, 0xce66f13e}};
static_assert(sizeof(SmallResourceState) == 0x34, "small resource storage");
extern long long smallResourceCount;
extern "C" long dxDefaultClipRight, dxDefaultClipBottom;
SmallResource::SmallResource() {
    ++smallResourceCount;
    resourceReferences = 1;
    state = new SmallResourceState;
    if (state) {
        state->buffers[0] = nullptr;
        state->buffers[1] = nullptr;
        state->buffers[2] = nullptr;
        state->buffers[3] = nullptr;
        state->data[0] = 0;
        state->data[2] = dxDefaultClipRight;
        state->data[1] = 0;
        state->data[3] = dxDefaultClipBottom;
        state->flag = 0;
    }
}
SmallResource::~SmallResource() {
    --smallResourceCount;
    if (state) {
        if (state->buffers[0]) {
            state->buffers[0]->release();
            state->buffers[0] = nullptr;
        }
        if (state->buffers[1]) {
            state->buffers[1]->release();
            state->buffers[1] = nullptr;
        }
        if (state->buffers[2]) {
            state->buffers[2]->release();
            state->buffers[2] = nullptr;
        }
        if (state->buffers[3]) {
            state->buffers[3]->release();
            state->buffers[3] = nullptr;
        }
        operator delete(state, sizeof(*state));
        state = nullptr;
    }
}
int SmallResource::bind() {
    if (!state) return 0;
    if (state->buffers[0])
        context->s10(0, 1, state);
    if (auto *buffer = state->buffers[1])
        context->s35(buffer, 0, ~0u);
    if (auto *buffer = state->buffers[2]) {
        if (boundStateFlag != state->flag)
            boundStateFlag = state->flag;
        context->s43(buffer);
    }
    if (auto *buffer = state->buffers[3])
        context->s36(buffer, 0);
    if (boundStateFlag == 1)
        context->s45(1, &state->data[4]);
    return 0;
}
int __stdcall SmallResource::query(const Id &id, void **out) {
    if (!out) return 0x80070057;
    if (!memcmp(&id, &smallResourceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &smallResourceInterfaceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall SmallResource::retain() {
    _InterlockedIncrement(&resourceReferences);
    return resourceReferences;
}
unsigned __stdcall SmallResource::release() {
    long n = _InterlockedDecrement(&resourceReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return resourceReferences;
}
struct MutexState {
    alignas(4) char storage[48];
    __forceinline MutexState() { _Mtx_init_in_situ(storage, 2); }
    __forceinline ~MutexState() { _Mtx_destroy_in_situ(storage); }
};
struct LargeResourceState {
    int width, height, depth, format;
    int optional, next, optionalNext, last;
    // The constructor leaves +0x20 untouched. The lifetime represented by this
    // model requires slot 4 to supply the size before the destructor uses it.
    unsigned bytes;
    IUnknown *first, *second, *third, *view;
    unsigned reserved34;
    void *allocation;
    volatile char enabled3c;
    char pad3d[3];
    unsigned reserved40;
    MutexState mutex;
    LargeResourceState() noexcept : enabled3c(0) {}
};
static_assert(sizeof(LargeResourceState) == 0x74, "large resource state size");
extern int largeResourceCount;
extern unsigned largeResourceBytes;
struct ResourceStatistics {
    virtual void slot0() = 0;
    virtual void slot1() = 0;
    virtual void slot2() = 0;
    virtual void update(unsigned) = 0;
};
struct LargeResource : BufferBase {
    volatile long resourceReferences;
    LargeResourceState *state;
    IUnknown *source;
    MutexState mutex;
    __declspec(noinline) LargeResource();
    __forceinline ~LargeResource() override {
        --largeResourceCount;
        if (state) {
            unsigned remaining = largeResourceBytes - state->bytes;
            largeResourceBytes = remaining;
            if (service9afc)
                reinterpret_cast<ResourceStatistics *>(service9afc)->update(remaining);
            if (state->first) {
                state->first->release();
                state->first = nullptr;
            }
            if (state->second) {
                state->second->release();
                state->second = nullptr;
            }
            if (state->view) {
                state->view->release();
                state->view = nullptr;
            }
            if (state->third) {
                state->third->release();
                state->third = nullptr;
            }
            if (state->allocation) {
                --bufferAllocationCount;
                if (allocator)
                    allocator->deallocate(state->allocation);
                else
                    free(state->allocation);
                state->allocation = nullptr;
            }
            if (auto *p = state) {
                delete p;
            }
            state = nullptr;
        }
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    // Slot 4 has a mapped target but its body is not yet modeled.
    virtual int slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
    virtual int slot5(void *, unsigned, unsigned);
    virtual int slot6(void **out, unsigned, unsigned, unsigned, unsigned *pitchOut);
    virtual int stop();
    virtual int getValue28(int *);
    virtual int getWidth();
    virtual int getHeight();
    virtual int getDepth();
    virtual int getFormat();
    virtual int getStateValue();
    virtual int getStateNext();
    virtual int getStateOptional();
    virtual int getStateLast();
    virtual int slot17(IUnknown *);
};
static_assert(sizeof(LargeResource) == 0x48, "factory allocation size");
extern const Id largeResourceId = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
extern const Id largeResourceInterfaceId = {{0x814e684e, 0x4a37459f, 0x21e766bd, 0x31589381}};
int __stdcall LargeResource::query(const Id &id, void **out) {
    if (!out) return 0x80070057;
    if (!memcmp(&id, &viewId, sizeof(Id))) {
        IUnknown *p = state->view;
        if (!p) return 0x80004005;
        *out = p;
        state->view->retain();
        return 0;
    }
    if (!memcmp(&id, &largeResourceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &largeResourceInterfaceId, sizeof(Id))) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
int LargeResource::stop() {
    LargeResourceState *volatile *slot = &state;
    char enabled = (*slot)->enabled3c;
    _ReadWriteBarrier();
    if (!enabled)
        return 0x80004005;
    _InterlockedExchange8(&(*slot)->enabled3c, 0);
    return 0;
}
int LargeResource::getValue28(int *out) {
    auto p = state;
    if (!p)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    *out = reinterpret_cast<int>(p->second);
    return 0;
}
int LargeResource::getWidth() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->width;
}
int LargeResource::getHeight() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->height;
}
int LargeResource::getDepth() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->depth;
}
int LargeResource::getFormat() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->format;
}
int LargeResource::getStateValue() {
    auto p = state;
    if (!p)
        return (int)p;
    return p->optional;
}
int LargeResource::getStateNext() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->next;
}
int LargeResource::getStateOptional() {
    auto p = state;
    if (!p)
        return (int)p;
    return p->optionalNext;
}
int LargeResource::getStateLast() {
    auto p = state;
    if (!p)
        return (int)0x80004005;
    return p->last;
}
extern const Id texture2dId = {{0x6f15aaf2, 0x4e89d208, 0x9548b49a, 0x9c4fd335}};
struct Texture2DDesc {
    unsigned width, height, mipLevels, arraySize;
    int format;
    unsigned sampleCount, sampleQuality;
    int usage;
    unsigned bindFlags;
    unsigned cpuAccessFlags, miscFlags;
};
static_assert(sizeof(Texture2DDesc) == 44, "texture descriptor size");
struct ShaderResourceView : IUnknown {
    virtual void __stdcall reserved3() = 0;
    virtual void __stdcall reserved4() = 0;
    virtual void __stdcall reserved5() = 0;
    virtual void __stdcall reserved6() = 0;
    virtual void __stdcall getResource(IUnknown **) = 0;
};
struct Texture2D : IUnknown {
    virtual void __stdcall reserved3() = 0;
    virtual void __stdcall reserved4() = 0;
    virtual void __stdcall reserved5() = 0;
    virtual void __stdcall reserved6() = 0;
    virtual void __stdcall reserved7() = 0;
    virtual void __stdcall reserved8() = 0;
    virtual void __stdcall reserved9() = 0;
    virtual void __stdcall getDesc(Texture2DDesc *) = 0;
};
int LargeResource::slot5(void *data, unsigned size, unsigned) {
    if (!state)
        return (int)0x80004005;
    if (state->third) {
        state->third->release();
        state->third = nullptr;
    }
    createShaderResourceViewFromMemory(bufferDevice, data, size, nullptr, nullptr,
                                      &state->second, nullptr);
    IUnknown *view = state->second;
    if (!view)
        return (int)0x80004005;
    IUnknown *resource = nullptr;
    static_cast<ShaderResourceView *>(view)->getResource(&resource);
    if (resource) {
        if (resource->query(texture2dId, reinterpret_cast<void **>(&state->third)) >= 0) {
            Texture2DDesc desc;
            static_cast<Texture2D *>(state->third)->getDesc(&desc);
            state->depth = desc.width;
            state->width = desc.width;
            state->format = desc.height;
            state->height = desc.height;
            if (desc.format != 0x57)
                state->optional = 10;
            else
                state->optional = 20;
            state->optionalNext = desc.usage != 0 ? 10 : 20;
        }
        resource->release();
    }
    return 0;
}
LargeResource::LargeResource() : resourceReferences(1) {
    state = new LargeResourceState;
    if (state) {
        state->width = 0;
        state->height = 0;
        state->depth = 0;
        state->format = 0;
        state->optional = 0;
        state->next = 0;
        state->optionalNext = 0;
        state->last = 0;
        state->first = nullptr;
        state->second = nullptr;
        state->third = nullptr;
        state->view = nullptr;
        state->reserved34 = 0;
        state->allocation = nullptr;
        _InterlockedExchange8(&state->enabled3c, 0);
        state->reserved40 = 1;
    }
    ++largeResourceCount;
    source = nullptr;
}
unsigned __stdcall LargeResource::retain() {
    _InterlockedIncrement(&resourceReferences);
    return resourceReferences;
}
unsigned __stdcall LargeResource::release() {
    long n = _InterlockedDecrement(&resourceReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return resourceReferences;
}
int LargeResource::slot17(IUnknown *input) {
    if (!input)
        return 0x80070057;
    IUnknown *replacement = nullptr;
    input->query(largeResourceInterfaceId, reinterpret_cast<void **>(&replacement));
    if (!replacement)
        return 0x80004005;
    PixelShaderMutexGuard guard(mutex.storage);
    if (source)
        source->release();
    source = replacement;
    auto *other = static_cast<LargeResource *>(replacement);
    LargeResourceState *old = state;
    LargeResourceState *incoming = other->state;
    other->state = old;
    state = incoming;
    return 0;
}
struct ResourceFactory : IUnknown {
    volatile long references;
    IUnknown *service;
    __forceinline ~ResourceFactory() {
        if (service) {
            service->release();
            service = nullptr;
        }
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual void *slot3();
    virtual void *slot4();
    virtual void *slot5();
    virtual void *slot6();
    virtual void *createPair(void *, void *);
    virtual int slot8(void *, void *, void *);
};
int ResourceFactory::slot8(void *, void *, void *) {
    return 0;
}
int __stdcall ResourceFactory::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &factoryId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall ResourceFactory::retain() {
    _InterlockedIncrement(&references);
    return references;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
unsigned __stdcall ResourceFactory::release() {
    long result = _InterlockedDecrement(&references);
    if (!result) {
        delete this;
        return 0;
    }
    return references;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
inline void *allocateBuffer(unsigned bytes) {
    // The host path can return null; this counter changes before allocation succeeds.
    ++bufferAllocationCount;
    if (allocator)
        return allocator->allocate(bytes);
    if (auto p = malloc(bytes))
        return p;
    throw std::bad_alloc();
}
int LargeResource::slot6(void **out, unsigned, unsigned, unsigned, unsigned *pitchOut) {
    PixelShaderMutexGuard guard(state->mutex.storage);
    const char enabled = state->enabled3c;
    _ReadWriteBarrier();
    if (enabled == 1)
        return 0x80004005;
    _InterlockedExchange8(&state->enabled3c, 1);
    const unsigned pitch = state->reserved40 * state->width;
    if (state->allocation) {
        --bufferAllocationCount;
        if (allocator)
            allocator->deallocate(state->allocation);
        else
            free(state->allocation);
    }
    state->allocation = allocateBuffer(state->height * pitch);
    *out = state->allocation;
    *pitchOut = pitch;
    return 0;
}
int Buffer::write(const void *data, unsigned bytes) {
    if (state->data) {
        if (state->length != bytes) {
            --bufferAllocationCount;
            if (allocator)
                allocator->deallocate(state->data);
            else
                free(state->data);
            // The old pointer remains in state until allocation returns; a throw can leave it stale.
            state->data = allocateBuffer(bytes);
            state->length = (unsigned char)bytes;
        }
    } else {
        state->data = allocateBuffer(bytes);
        state->length = (unsigned char)bytes;
    }
    memcpy(state->data, data, bytes);
    state->dirty = 1;
    return 0;
}
int Buffer::upload(unsigned) {
    if (!state->resource || !state->data || state->size != state->length)
        return 0x80004005;
    if (state->dirty) {
        unsigned char local[256];
        memcpy(local, state->data, state->length);
        context->update(state->resource, 0, nullptr, local, 0, 0);
        state->dirty = 0;
    }
    return 0;
}
} // namespace GraphicsDX11
} // namespace AVS
void *__cdecl operator new(unsigned size) {
    return allocateStorage(size);
}
namespace AVS {
namespace GraphicsDX11 {
void *ResourceFactory::createPair(void *first, void *second) {
    return new ResourcePair(second, first);
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
void *ResourceFactory::slot3() {
    return new SmallResource();
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
void *ResourceFactory::slot6() {
    return new LargeResource();
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
unsigned __stdcall Graphics::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return n;
    }
    return references;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
extern const Id plotterId = {{0xfc1c8518, 0x41ee1932, 0xed733682, 0x6766132b}};
extern const char vertexOverflow[] = "Vertex buffer is over flow.\n";
struct Color {
    float r, g, b, a;
};
struct Vertex {
    float x, y, z;
    Color color;
    float u, v;
};

struct Rect {
    long left, top, right, bottom;
};
struct CommandData {
    unsigned entries[9];
};
struct DrawCommand {
    unsigned first;
    Rect area;
    unsigned third, fourth;
    float scale;
    unsigned last;
};
struct CopyCommand {
    Rect first, second;
    unsigned third;
    CommandData data;
    unsigned last;
};
struct CommandRecord {
    unsigned type;
    union {
        DrawCommand draw;
        CopyCommand copy;
        IUnknown *resource;
        unsigned payload[33];
    };
};
static_assert(sizeof(CommandRecord) == 136, "command record size");
// Also referenced by the render-target view error path at 0x7d10.
extern const char commandModuleName[] = "graphics_dx11";
extern const char commandMessageFormat[] = "%s: %s";
extern const char commandOverflow[] = "CommandBuffer is full";

extern "C" {
__declspec(dllimport) int __stdcall CopyRect(Rect *, const Rect *);
extern CommandRecord *dxActiveCommand;
extern unsigned dxCommandWrite, dxPendingCopies;
CommandRecord dxCommandRecords[262144];
extern int(__stdcall *dxSetEvent)(void *);
__declspec(dllimport) void __stdcall Sleep(unsigned);
extern void(__stdcall *dxDebug)(const char *);
extern unsigned dxSubmitted, dxRead, dxWrite;
extern volatile unsigned dxCompleted;
extern Color dxColor;
extern float dxU, dxV;
extern IUnknown *dxCurrent, *dxOther;
Vertex dxVertices[262144];
}
struct Plotter : IUnknown {
    volatile long references;
    Graphics *state;
    __forceinline ~Plotter() {
        if (dxOther) {
            dxOther->release();
            dxOther = nullptr;
        }
        drop(dxCurrent);
        drop(state);
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int begin(unsigned);
    virtual int end();
    virtual void signal();
    virtual void wait();
    virtual void rgb8(unsigned char, unsigned char, unsigned char);
    virtual void rgb(float, float, float);
    virtual void rgba8(unsigned char, unsigned char, unsigned char, unsigned char);
    virtual void rgba(float, float, float, float);
    virtual void xy(float, float);
    virtual void xyz(float, float, float);
    virtual void uv(float, float);
    virtual int slot14(unsigned, const Rect *, unsigned, unsigned, float, unsigned);
    virtual int slot15(const Rect *, const Rect *, unsigned, const CommandData *, unsigned);
    virtual int slot16(IUnknown *);
    virtual int slot17(IUnknown *, unsigned);
    virtual int forward(unsigned, unsigned, unsigned);
    virtual int slot19(IUnknown *);
    virtual int bind(IUnknown *);
};
int __stdcall Plotter::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &plotterId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall Plotter::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall Plotter::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
void Plotter::signal() {
    dxSetEvent(state->event);
}
void Plotter::wait() {
    signal();
    for (;;) {
        auto c = dxCompleted;
        if (dxSubmitted == c)
            break;
        Sleep(0);
    }
}
void Plotter::rgb8(unsigned char r, unsigned char g, unsigned char b) {
    rgba(r / 255.0f, g / 255.0f, b / 255.0f, 1);
}
void Plotter::rgb(float r, float g, float b) {
    rgba(r, g, b, 1);
}
void Plotter::rgba8(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    rgba(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}
void Plotter::rgba(float r, float g, float b, float a) {
    dxColor.r = r;
    dxColor.g = g;
    dxColor.b = b;
    dxColor.a = a;
}
void Plotter::xy(float x, float y) {
    xyz(x, y, 0);
}
void Plotter::xyz(float x, float y, float) {
    auto next = (dxWrite + 1) & 0x3ffff;
    if (next == dxRead) {
        dxDebug(vertexOverflow);
        return;
    }
    auto &v = dxVertices[dxWrite];
    v.x = x;
    v.y = y;
    v.z = 0;
    v.color = dxColor;
    v.u = dxU;
    v.v = dxV;
    dxWrite = next;
}
void Plotter::uv(float u, float v) {
    dxU = u;
    dxV = v;
}
int Plotter::slot14(unsigned first, const Rect *area, unsigned third, unsigned fourth, float scale, unsigned last) {
    if (dxActiveCommand)
        return 0x80004005;
    const auto completed = dxCompleted;
    auto write = dxCommandWrite;
    if (((write + 1) & 0x3ffff) == completed)
        return 0x80004005;
    auto *command = dxActiveCommand = &dxCommandRecords[write];
    memset(command, 0, sizeof(*command));
    command->type = 0;
    new (&command->draw) DrawCommand;
    if (area) {
        CopyRect(&command->draw.area, area);
        command = dxActiveCommand;
        write = dxCommandWrite;
    }
    command->draw.first = first;
    command->draw.third = third;
    command->draw.fourth = fourth;
    command->draw.scale = scale;
    command->draw.last = last;
    dxSubmitted = dxCommandWrite = (write + 1) & 0x3ffff;
    dxActiveCommand = nullptr;
    return 0;
}
int Plotter::slot15(const Rect *first, const Rect *second, unsigned third, const CommandData *data, unsigned last) {
    if (dxActiveCommand)
        return 0x80004005;
    const volatile unsigned &write = dxCommandWrite;
    const auto completed = dxCompleted;
    if (((write + 1) & 0x3ffff) == completed)
        return 0x80004005;
    if (dxPendingCopies)
        wait();
    auto *command = dxActiveCommand = &dxCommandRecords[write];
    memset(command, 0, sizeof(*command));
    command->type = 1;
    new (&command->copy) CopyCommand;
    if (first) {
        CopyRect(&command->copy.first, first);
        command = dxActiveCommand;
    }
    if (second) {
        CopyRect(&command->copy.second, second);
        command = dxActiveCommand;
    }
    command->copy.third = third;
    command->copy.last = last;
    if (data)
        command->copy.data = *data;
    const auto next = (write + 1) & 0x3ffff;
    ++dxPendingCopies;
    dxActiveCommand = nullptr;
    dxSubmitted = dxCommandWrite = next;
    dxSetEvent(state->event);
    return 0;
}
int Plotter::slot16(IUnknown *resource) {
    if (dxActiveCommand)
        return 0x80004005;
    const auto completed = dxCompleted;
    const auto write = dxCommandWrite;
    if (((write + 1) & 0x3ffff) == completed)
        return 0x80004005;
    auto *command = dxActiveCommand = &dxCommandRecords[write];
    memset(command, 0, sizeof(*command));
    command->type = 2;
    command->resource = resource;
    resource->retain();
    const auto next = (dxCommandWrite + 1) & 0x3ffff;
    dxActiveCommand = nullptr;
    dxSubmitted = dxCommandWrite = next;
    dxSetEvent(state->event);
    return 0;
}
int Plotter::slot17(IUnknown *resource, unsigned) {
    if (dxActiveCommand)
        return 0x80004005;
    const auto completed = dxCompleted;
    auto write = dxCommandWrite;
    if (((write + 1) & 0x3ffff) == completed) {
        if (scripts)
            scripts->logMessage(commandMessageFormat, commandModuleName, commandOverflow);
        return 0x80004005;
    }
    auto *command = dxActiveCommand = &dxCommandRecords[write];
    memset(command, 0, sizeof(*command));
    command->type = 4;
    command->resource = resource;
    if (resource) {
        resource->retain();
        write = dxCommandWrite;
    }
    const auto next = (write + 1) & 0x3ffff;
    dxActiveCommand = nullptr;
    dxSubmitted = dxCommandWrite = next;
    dxSetEvent(state->event);
    return 0;
}
int Plotter::forward(unsigned a, unsigned b, unsigned c) {
    state->slot14((void *)a, (void *)b, (void *)c);
    return 0;
}
int Plotter::slot19(IUnknown *value) {
    if (!value && dxOther == state->vertex)
        return 0;
    if (dxOther)
        dxOther->release();
    dxOther = value;
    if (!value)
        dxOther = state->vertex;
    dxOther->retain();
    return 0;
}
int Plotter::bind(IUnknown *value) {
    if (!value && dxCurrent == state->target)
        return 0;
    if (dxCurrent)
        dxCurrent->release();
    dxCurrent = value;
    if (!value)
        dxCurrent = state->target;
    dxCurrent->retain();
    return 0;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
void *ResourceFactory::slot4() {
    return new VertexShader();
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
void *ResourceFactory::slot5() {
    return new PixelShader();
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
int PixelShader::slot4(unsigned bytes, unsigned length, unsigned, unsigned) {
    return bufferDevice->createPixelShader(bytes, length, nullptr, &state->shader);
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
// Pending: stack adjustment scheduled before the first vector reset.
PixelShader::~PixelShader() {
    --pixelShaderCount;
    if (state) {
        if (state->shader) {
            state->shader->release();
            state->shader = nullptr;
        }
        if (state->fifth) {
            state->fifth->release();
            state->fifth = nullptr;
        }
        if (state)
            delete state;
        state = nullptr;
    }
}
} // namespace GraphicsDX11
} // namespace AVS

extern "C" __declspec(noinline) unsigned long long *__cdecl __local_stdio_printf_options() {
    static unsigned long long _OptionsStorage;
    return &_OptionsStorage;
}
namespace AVS {
namespace GraphicsDX11 {
struct SmallAllocation {
    void *data;
    __declspec(noinline) ~SmallAllocation();
};
SmallAllocation::~SmallAllocation() {
    if (data)
        operator delete(data, 8);
}
} // namespace GraphicsDX11
} // namespace AVS
