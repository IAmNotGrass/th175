#pragma once
#define AVS_MESSAGES_HEADER "constants.hpp"
// Names describe the observed x86 interfaces. Some method names remain provisional.
#include "avs_abi.hpp"
extern "C" int __cdecl strcmp(const char *, const char *);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
extern "C" void *__cdecl memset(void *, int, unsigned);
#pragma intrinsic(strcmp, memcpy, memset)
extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
extern "C" int _Mtx_lock(void *);
extern "C" void _Mtx_init_in_situ(void *, int);
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange)
extern "C" void _Mtx_destroy_in_situ(void *);
extern "C" int _Mtx_unlock(void *);
extern "C" __declspec(noreturn) void mutexError(int);
void *operator new(unsigned size);

extern const char badArrayLength[], vectorTooLong[];
namespace std {
__declspec(noreturn) void __cdecl _Xlength_error(const char *);
__declspec(noreturn) void failVector();

class bad_array_new_length : public bad_alloc {
  public:
    __declspec(noinline) bad_array_new_length() noexcept : bad_alloc(badArrayLength) {
    }
    bad_array_new_length(const bad_array_new_length &other) noexcept : bad_alloc(other) {
    }
};
__declspec(noinline) __declspec(noreturn) inline void _Throw_bad_array_new_length() {
    throw bad_array_new_length();
}
} // namespace std

namespace AVS {
namespace TileMap {
extern long long scratchAllocationCount;
} // namespace TileMap
} // namespace AVS
namespace AVS {
class RefCounted : public IUnknown {
  public:
    RefCounted() noexcept : references(0) {
        _InterlockedExchange(&references, 0);
        active = 1;
        _InterlockedExchange(&references, 1);
    }
    virtual ~RefCounted();
    long references;
    unsigned char active, reserved[3];
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
};
namespace TileMap {
struct ChipIdentity {
    virtual bool acceptsId(const Id &);
};
} // namespace TileMap
namespace Composition {
struct IResource : RefCounted {
    virtual ~IResource() {}
};
} // namespace Composition
namespace TileMap {
struct Resource : Composition::IResource {
    virtual int m4() = 0;
    virtual int m5(float, float, float, float, float, float) = 0;
    virtual int m6(float, float, float) = 0;
    virtual int m7(int, float) = 0;
    virtual int m8(float, float, float) = 0;
    virtual int m9(float, float, float) = 0;
    virtual int m10(float, float, float) = 0;
    virtual int m11(float, float, float) = 0;
    virtual int m12() = 0;
    virtual int m13(int) = 0;
    virtual int serialize(void *, unsigned) = 0;
};
struct Chip {
    unsigned char active, reserved[3];
    Resource *object;
    int group;
    unsigned rest[26];
    IUnknown *other;
};
static_assert(sizeof(Chip) == 120, "observed chip stride");
struct ChipIndex {
    unsigned prefix[18];
    Chip *chips;
    unsigned count, capacity;
    unsigned short lookup[65536];
};
struct ChipImage : IUnknown {
    virtual void imageReserved3() = 0;
    virtual void imageReserved4() = 0;
    virtual void imageReserved5() = 0;
    virtual void imageReserved6() = 0;
    virtual void imageReserved7() = 0;
    virtual void imageReserved8() = 0;
    virtual void imageReserved9() = 0;
    virtual void imageReserved10() = 0;
    virtual void imageReserved11() = 0;
    virtual void imageReserved12() = 0;
    virtual void imageReserved13() = 0;
    virtual void imageReserved14() = 0;
    virtual void imageReserved15() = 0;
    virtual void imageReserved16() = 0;
    virtual void imageReserved17() = 0;
    virtual void imageReserved18() = 0;
    virtual void imageReserved19() = 0;
    virtual void imageReserved20() = 0;
    virtual void imageReserved21() = 0;
    virtual int getName(char *, unsigned) = 0;
};
struct ChipRegion : IUnknown {
    virtual void regionReserved3() = 0;
    virtual void regionReserved4() = 0;
    virtual void regionReserved5() = 0;
    virtual void regionReserved6() = 0;
    virtual void regionReserved7() = 0;
    virtual void regionReserved8() = 0;
    virtual void regionReserved9() = 0;
    virtual void regionReserved10() = 0;
    virtual void regionReserved11() = 0;
    virtual void regionReserved12() = 0;
    virtual void regionReserved13() = 0;
    virtual void regionReserved14() = 0;
    virtual void regionReserved15() = 0;
    virtual void regionReserved16() = 0;
    virtual void regionReserved17() = 0;
    virtual void regionReserved18() = 0;
    virtual void regionReserved19() = 0;
    virtual void regionReserved20() = 0;
    virtual int setRegion(ChipImage *, float, float, float, float, float, float) = 0;
};

extern long long chipResourceCount;
class ChipResource : public Composition::IResource {
  public:
    static __forceinline void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto p = malloc(size))
            return p;
        throw std::bad_alloc();
    }
    ChipResource() : references(1) { ++chipResourceCount; }
    long references;
    ChipIndex *context;
    unsigned index;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int __stdcall query(const Id &, void **) override;
    virtual int m4();
    virtual int m5(float, float, float, float, float, float);
    virtual int m6(float, float, float);
    virtual int m7(int, float);
    virtual int m8(float, float, float);
    virtual int m9(float, float, float);
    virtual int m10(float, float, float);
    virtual int m11(float, float, float);
    virtual int m12();
    virtual int m13(int);
    virtual int serialize(void *, unsigned);
    virtual int unknown15(int);
    virtual bool unknown16(const Id &);
    virtual int unknown17(int);
    virtual int unknown18();
    virtual bool unknown19();
    virtual int unknown20(int, int);
    virtual int setGroup(int);
    virtual int getGroup();
    // Extended chip-resource entry points, beyond the common resource slots.
    virtual int setBounds(int, int, int, int);
    virtual int getBounds(int *, int *, int *, int *);
    virtual int setField1(int);
    virtual int getField1();
    virtual int setField2(int);
    virtual int getField2();
    virtual int setIndexed1(int which, int value);
    virtual int getIndexed1(int which);
    virtual int setIndexed2(int which, int value);
    virtual int getIndexed2(int which);
    virtual int getName(char *, unsigned);
    virtual void destroy();
    ~ChipResource() override;
    __forceinline Chip *chip(unsigned key) {
        if (key <= 65534) {
            unsigned short n = context->lookup[key];
            if (n != 65535)
                return context->chips + n;
        }
        return nullptr;
    }
    Chip *chip() {
        if (index <= 65534) {
            unsigned short n = context->lookup[index];
            if (n != 65535)
                return context->chips + n;
        }
        return nullptr;
    }
};
struct MapView;
struct ITileMapAPI : IUnknown {};
class TileMapAPI : public ITileMapAPI {
  public:
    TileMapAPI() : references(1) {
    }
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual MapView *slot3(int, int, int, int);
    virtual int slot4(struct MapView *);
    virtual int slot5(struct MapView *, int *, int *, int *);
    virtual int slot6(MapView *, int);
    virtual int layerCount(struct MapView *);
    virtual int slot8(struct MapView *);
    virtual int slot9(MapView *, unsigned short, IUnknown *);
    virtual int slot10(MapView *, unsigned short);
    virtual int slot11(MapView *, const char *, const char *);
    virtual MapView *slot12(const char *, const char *, bool);
    virtual int slot13(struct MapView *, int, int, int, int);
    virtual int slot14(MapView *, const char *);
    __forceinline int importChips(MapView *, const unsigned char *);
    virtual ~TileMapAPI() {
    }
    long references;
};
struct Prefix {
    unsigned reserved;
};
struct Context;
class Layer;
struct IChipRef {
    virtual void *get(unsigned) = 0;
};
class ChipRef : public IChipRef {
  public:
    explicit ChipRef(Context *map) noexcept : owner(map) {}
    Context *owner;
    void *get(unsigned) override;
    virtual ~ChipRef();
};
struct ILayerRef {
    virtual void *get(int) = 0;
};
class LayerRef : public ILayerRef {
  public:
    explicit LayerRef(Context *map) noexcept : owner(map) {}
    Context *owner;
    void *get(int) override;
    virtual ~LayerRef();
};
struct MapView {
    ChipRef *table;
    LayerRef *layerGetter;
    int width, height, depth;
    unsigned layerTotal;
    void *scratch;
};
} // namespace TileMap
} // namespace AVS
namespace std {
struct _Default_allocate_traits;
template <unsigned Alignment, int = 0>
__forceinline void _Deallocate(void *data, unsigned bytes) {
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
__declspec(noinline) void *__cdecl _Allocate(unsigned size) {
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
namespace AVS {
namespace TileMap {
template <class T> struct OwnedRange {
    static constexpr unsigned maxCount = ~0u / sizeof(T);
    unsigned nextCapacity(unsigned need) const noexcept {
        const unsigned old = capacity - begin;
        if (old > maxCount - old / 2)
            return maxCount;
        const unsigned next = old + old / 2;
        if (next < need)
            return need;
        return next;
    }

    T *begin, *end, *capacity;
    OwnedRange() noexcept : begin(nullptr), end(nullptr), capacity(nullptr) {}
    __declspec(noinline) T *grow(T *, const T &);
    __forceinline void pushRef(const T &value) {
        auto last = end;
        if (last != capacity) {
            *last = value;
            ++end;
        } else {
            grow(last, value);
        }
    }
    __forceinline void push_back(T value) {
        pushRef(value);
    }
    ~OwnedRange() noexcept {
        if (begin) {
            auto &first = begin;
            auto &last = end;
            auto &limit = capacity;
            auto data = first;
            unsigned bytes = unsigned(limit - data) * sizeof(T);
            std::_Deallocate<8>(data, bytes);
            first = nullptr;
            last = nullptr;
            limit = nullptr;
        }
    }
};
// Both map arrays use the same growth policy. Copy the new element before
// moving either range, since value can refer to an element of this array.
template <class T> T *OwnedRange<T>::grow(T *position, const T &value) {
    const unsigned offset = position - begin, count = end - begin;
    if (count == maxCount)
        std::failVector();
    const unsigned requested = count + 1;
    const unsigned limit = nextCapacity(requested);
    if (limit > maxCount)
        std::_Throw_bad_array_new_length();
    auto fresh = reinterpret_cast<T *>(std::_Allocate<8>(limit * sizeof(T)));
    T *result = fresh + offset;
    *result = value;
    if (position == end) {
        memcpy(fresh, begin, reinterpret_cast<char *>(end) - reinterpret_cast<char *>(begin));
    } else {
        memcpy(fresh, begin, reinterpret_cast<char *>(position) - reinterpret_cast<char *>(begin));
        memcpy(result + 1, position, reinterpret_cast<char *>(end) - reinterpret_cast<char *>(position));
    }
    if (begin)
        std::_Deallocate<8>(begin, (capacity - begin) * sizeof(T));
    begin = fresh;
    end = fresh + requested;
    capacity = fresh + limit;
    return result;
}
struct Context {
    Prefix prefix;
    MapView view;
    static Context *from(MapView *view) {
        return view ? reinterpret_cast<Context *>(reinterpret_cast<unsigned>(view) - 8) : nullptr;
    }
    int left, right, top, bottom;
    LayerRef layerAccess;
    ChipRef chipAccess;
    TileMapAPI *owner;
    OwnedRange<Chip> chips;
    unsigned short lookup[65536];
    OwnedRange<Layer *> layers;
    // Publish the accessor addresses after the bases are initialized. The
    // accessors can then record their owner without observing a partial view.
    Context(TileMapAPI *api, int w, int h, int d, int n)
        : layerAccess((view.table = &chipAccess, view.layerGetter = &layerAccess, this)), chipAccess(this) {
        owner = api;
        if (owner)
            owner->retain();
        view.width = w;
        view.height = h;
        view.depth = d;
        view.layerTotal = n;
        // The reference constructor does not write top (+0x2c).
        // Its initial value remains unspecified until set through slot13.
        left = 0;
        right = 1920;
        bottom = 1080;
        owner->slot8(&view);
    }
    virtual ~Context();
};
static_assert(sizeof(MapView) == 0x1c, "map subobject");
static_assert(sizeof(Context) == 0x20060, "observed full map storage");
struct LayerMutex {
    unsigned char bytes[48];
    LayerMutex() noexcept {
        _Mtx_init_in_situ(this, 2);
    }
    ~LayerMutex() noexcept {
        _Mtx_destroy_in_situ(this);
    }
};
extern long long layerCount;
struct Cell {
    unsigned short id, reserved;
    unsigned fields[5];
};
static_assert(sizeof(Cell) == 24, "map cell stride");
struct ILayer : Composition::IResource {
};
class Layer : public ILayer {
  public:
    static __forceinline void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto p = malloc(size))
            return p;
        throw std::bad_alloc();
    }

    Layer() : layerReferences(1) {
        ++layerCount;
        map = nullptr;
        cells = nullptr;
        closing = 0;
    }
    virtual ~Layer();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    long layerReferences;
    LayerMutex mutex;
    unsigned char closing, reserved41[3];
    Context *map;
    Cell *cells;
    float x, y, width, height, offsetX, offsetY, scaleX, scaleY, scaleZ, clipX, clipY;
    bool clipped;
    virtual int m4();
    virtual int m5(float, float, float, float, float, float);
    virtual int m6(float, float, float);
    virtual int unsupportedTwo7(int, int);
    virtual int m7(float, float, float);
    virtual int unused9(float, float, float);
    virtual int m8(float, float, float);
    virtual int m9(float, float, float);
    virtual int update();
    virtual int unused13(float, float, float);
    virtual int unsupported2(int, int);
    virtual int unsupported1(int);
    virtual bool acceptsId(const Id &);
    virtual int unsupported17(int);
    virtual int unsupported0();
    virtual bool alwaysTrue();
    virtual int unknown20(int, int);
    virtual int reset();
    virtual int setCell(int, int, unsigned short);
    virtual unsigned short getCell(int, int);
    virtual int draw(IUnknown *);
    virtual int enqueue(IUnknown *);
    virtual void destroy();
    OwnedRange<IUnknown *> queued;
};
static_assert(sizeof(Layer) == 0x88, "observed full layer size");
struct LayerLock {
    void *mutex;
    explicit LayerLock(void *m) : mutex(m) {
        int result = _Mtx_lock(mutex);
        if (result)
            mutexError(result);
    }
    ~LayerLock() { _Mtx_unlock(mutex); }
};
} // namespace TileMap
} // namespace AVS
