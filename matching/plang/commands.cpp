#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <list>
#include <mutex>
#include <map>
#include <string>
// Preserve the string and tree helper boundaries of the fixed x86 library.
#if defined(_MSC_VER) && !defined(__clang__)

template __forceinline std::basic_string<char>::basic_string(const char *const);
template __declspec(noinline) std::basic_string<char>::basic_string(const std::string &);
template __forceinline std::map<std::string, std::string>::iterator
std::map<std::string, std::string>::_Mybase::find(const std::string &);
using AliasTable = std::map<std::string, std::string>;
template __forceinline AliasTable::_Nodeptr
AliasTable::_Mybase::_Find<std::string>(const std::string &) const;
template __forceinline std::string &std::string::assign(const char *const);
template __declspec(noinline) std::string &std::string::assign(const char *const, const unsigned);
#endif
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#ifdef AVS_PLANG_LINK
#include "constants.hpp"
#endif
extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
#include "script.hpp"
#ifdef AVS_PLANG_LINK
// The function probe keeps its registered symbol names. Use the mapped class name for RTTI.
#define Instance PLangVM
#endif

namespace AVS {
// The base reference count is independent of the one used by the VM.
#ifdef AVS_PLANG_LINK
class RefCounted : public IUnknown {
  public:
#else
struct RefCounted : IUnknown {
#endif
    volatile long references;
    RefCounted() : references(0) {
        _InterlockedExchange(&references, 0);
        initialized = 1;
        _InterlockedExchange(&references, 1);
    }
    unsigned char initialized;
    unsigned char padding[3];
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual ~RefCounted() {}
};
#ifndef AVS_PLANG_HANDLER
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

#endif
#ifdef AVS_PLANG_LINK
struct IPLangClosure : IUnknown {
    virtual int execute() = 0;
};
namespace Composition {
struct IResource : RefCounted {};
} // namespace Composition
#endif
namespace PLangEx {
extern void *vmObject;
extern IUnknown *service2;
extern Logger *logger;
#ifndef AVS_PLANG_LINK
extern const char messageFormat[];
extern const char moduleName[];
#endif

struct MessageStyle {
    unsigned flags;
    IUnknown *first;
    IUnknown *background;
    unsigned anchorX, anchorY, left, top, width;
    unsigned height, border, alignment, verticalAlignment, wordWrap;
    struct TailOptions {
        int image, x, y, alignment;
    } tailOptions;
    unsigned fontSize;
    std::string text;
    __declspec(noinline) MessageStyle &operator=(const MessageStyle &);
};
#ifndef AVS_PLANG_HANDLER
MessageStyle &MessageStyle::operator=(const MessageStyle &) = default;
#endif
static_assert(sizeof(MessageStyle) == 0x60, "style size");

// Only the virtual calls are modeled. Image resources are supplied by the host.
struct ImageView : IUnknown {
    virtual void reserved3() = 0;
    virtual int reset() = 0;
    virtual int region(float, float, float, float, float, float) = 0;
    virtual int color(float, float, float) = 0;
    virtual int blend(int, float) = 0;
    virtual int pivot(float, float, float) = 0;
    virtual int rotate(float, float, float) = 0;
    virtual int scale(float, float, float) = 0;
    virtual int move(float, float, float) = 0;
    virtual int draw() = 0;
    virtual int getSize(float *, float *, float *) = 0;
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual void reserved16() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual bool ready() = 0;
};
struct MessageView : ImageView {
    virtual void reserved20() = 0;
    virtual void setText(const char *) = 0;
    virtual void addText(const char *) = 0;
    virtual void reserved23() = 0;
    virtual void slot24(const char *) = 0;
    virtual void reserved25() = 0;
    virtual void setState(void *) = 0;
    virtual void reserved27() = 0;
    virtual void slot28(int) = 0;
    virtual void reserved29() = 0;
    virtual void slot30(int) = 0;
    virtual void reserved31() = 0;
    virtual void slot32(unsigned) = 0;
    virtual void reserved33() = 0;
    virtual void slot34(int) = 0;
    virtual void reserved35() = 0;
    virtual void reserved36() = 0;
    virtual void reserved37() = 0;
    virtual void slot38(unsigned) = 0;
    virtual void reserved39() = 0;
    virtual void slot40(unsigned) = 0;
    virtual void reserved41() = 0;
    virtual void reserved42() = 0;
    virtual void reserved43() = 0;
    virtual void slot44(int) = 0;
    virtual void reserved45() = 0;
    virtual void slot46(int) = 0;
    virtual void reserved47() = 0;
    virtual void slot48(int) = 0;
};
struct MessageSource : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual IUnknown *loadResource(const char *) = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void reserved12() = 0;
    virtual void measure(float *, float *, int) = 0;
};

// Both interface references are released before the list nodes are destroyed.
struct BalloonEntry {
    MessageStyle style;
    unsigned char pad60[4]; // No store to this word before the list copy.
    unsigned field64;
    MessageView *second;
    unsigned generation;
};
static_assert(sizeof(BalloonEntry) == 0x70, "balloon payload");
} // namespace PLangEx
} // namespace AVS
#if defined(_MSC_VER) && !defined(__clang__)
using BalloonNode = std::_List_node<AVS::PLangEx::BalloonEntry, void *>;
template __declspec(noinline) void BalloonNode::_Free_non_head(std::allocator<BalloonNode> &,
                                                               BalloonNode *) noexcept;
#endif
namespace AVS {
namespace PLangEx {

struct PositionNode {
    std::string name;
    int x, y;
    int secondX, secondY;
    struct Resource {
        IUnknown *object;
        unsigned field2c, field30, field34;
    } resource;
    int field38;
    bool reversed;
    bool enabled;
    bool preferReversed;
    float alpha;
    std::string text;
    struct Offset {
        float x, y, z;
    } offset;
    bool smoothOffset;
    std::list<BalloonEntry> entries;
    PositionNode() = default;
    __declspec(noinline) PositionNode(const PositionNode &) = default;
    __declspec(noinline) ~PositionNode() = default;
};
static_assert(sizeof(PositionNode) == 0x74, "position payload");

// Only fields accessed by the current set of methods are named.
struct AliasValue {
    std::string text;
    int fields[4];
};
} // namespace PLangEx
} // namespace AVS

// Keep the vector, pair and tree cleanup paths separately visible to LTCG.
#if defined(_MSC_VER) && !defined(__clang__)
template __declspec(noinline) void
std::_Destroy_range<std::allocator<std::string>>(std::string *, std::string *const,
                                                 std::allocator<std::string> &) noexcept;
using VmSettings = std::map<std::string, AVS::PLangEx::AliasValue>;
using VmStyles = std::map<std::string, AVS::PLangEx::MessageStyle>;
template __declspec(noinline) std::_Tree_find_result<VmSettings::_Nodeptr>
VmSettings::_Mybase::_Find_lower_bound<std::string>(const std::string &) const;
template __forceinline VmSettings::iterator VmSettings::_Mybase::find(const std::string &);
template __forceinline VmSettings::_Nodeptr
VmSettings::_Mybase::_Find<std::string>(const std::string &) const;
template __forceinline std::string &std::string::append(const std::string &);
template __declspec(noinline) std::string &std::string::append(const char *const, const unsigned);
template __declspec(noinline) VmSettings::value_type::~pair();
template __declspec(noinline) AliasTable::value_type::~pair();
template __forceinline VmStyles::iterator VmStyles::_Mybase::find(const std::string &);
template __forceinline VmStyles::_Nodeptr VmStyles::_Mybase::_Find<std::string>(const std::string &) const;
template __declspec(noinline) std::_Tree_find_result<VmStyles::_Nodeptr>
VmStyles::_Mybase::_Find_lower_bound<std::string>(const std::string &) const;
template __declspec(noinline) VmStyles::value_type::~pair();
using LinePair = std::pair<std::string, std::string>;
template __declspec(noinline) LinePair::~pair();
// Keep line insertion available independently of the pending parser.
template __declspec(noinline) void std::list<LinePair>::push_back(LinePair &&);
template __declspec(noinline) VmSettings::_Mybase::~_Tree();
template __declspec(noinline) AliasTable::_Mybase::~_Tree();
template __declspec(noinline) VmStyles::_Mybase::~_Tree();
#endif

namespace AVS {
namespace PLangEx {
// The mapped RTTI names this class PLangVM. This probe checks the
// vtable slots. RTTI is outside the scope of the /GR- function probe.
#ifdef AVS_PLANG_LINK
class PLangVM : public Composition::IResource {
  public:
#else
struct Instance : RefCounted {
#endif
    volatile long instanceReferences;
    void *vm;
    unsigned char released;
    unsigned char pad15[3];
    std::list<PositionNode> positions;
    std::list<PositionNode> previousPositions;
    PositionNode *current;
    std::map<std::string, AliasValue> settings;
    std::map<std::string, std::string> aliases;
    std::map<std::string, MessageStyle> messages;
    std::string text44;
    std::string text5c;
    int value74, value78, value7c, value80, value84;
    int value88, value8c, value90, value94, value98;
    std::string text9c;
    int valueb4;
    std::mutex mutex;
    void *state;
    unsigned unknownEc;
    std::vector<std::string> routines;
    char language[32];
    int index;
    unsigned char active;
    unsigned char pad121[3];
    PositionNode::Offset focus[2];

    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~Instance() override;
    virtual int update();
    // The short methods preserve the observed argument widths. Their
    // parameter types and the semantics of individual slots remain open.
    virtual int zero18(void *, void *, void *, void *, void *, void *);
    virtual int zero12a(void *, void *, void *);
    virtual int zero8a(void *, void *);
    virtual int zero12b(void *, void *, void *);
    virtual int zero12c(void *, void *, void *);
    virtual int zero12d(void *, void *, void *);
    virtual int zero12e(void *, void *, void *);
    virtual int render();
    virtual int fail12(void *, void *, void *);
    virtual int fail8a(void *, void *);
    virtual int fail4(void *);
    virtual bool false4(void *);
    virtual int zero4(void *);
    virtual int fail();
    virtual bool trueValue();
    virtual int zero8b(void *, void *);
    virtual int fail8b(void *, void *);
    virtual void releaseTarget();
    __declspec(noinline) explicit Instance(void *);
    __declspec(noinline) PositionNode *positionFor(const char *);
    __declspec(noinline) int focusText(const char *);
    int applyMessage(const char *, const char *, int, int, int, int);
    int loadLocaleTable(bool);
    int setLocale(const char *);
    int setAlias(const char *, const char *);
    int defineImage(const char *, const char *, int, int, int, int);
    __forceinline int selectBalloon(const char *, const char *);
    __forceinline void setFontSize(int v) {
        if (v < 1)
            v = 1;
        value74 = v;
    }
    __forceinline void setFontWeight(int v) {
        if (v < 0)
            v = 0;
        value84 = v;
    }
    __forceinline void setRubySize(int v) {
        if (v < 1)
            v = 1;
        valueb4 = v;
    }
    int setBalloonStyle(const char *const *);
    int showMessage(const char *, void *);
    __declspec(noinline) int clearBalloon();
};
static_assert(sizeof(Instance) == 0x13c, "VM size");
#ifdef AVS_PLANG_HANDLER
extern int instanceCount;
#else

#ifndef AVS_PLANG_LINK
extern const Id vmQueryId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
#endif
int __stdcall Instance::query(const Id &id, void **out) {
    if (!out)
        return static_cast<int>(0x80070057u);
    if (std::memcmp(&id, &vmQueryId, sizeof(id)) != 0)
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}

unsigned __stdcall Instance::retain() {
    _InterlockedIncrement(&instanceReferences);
    return instanceReferences;
}

unsigned __stdcall Instance::release() {
    long n = _InterlockedDecrement(&instanceReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return instanceReferences;
}

int Instance::zero18(void *, void *, void *, void *, void *, void *) {
    return 0;
}
int Instance::zero12a(void *, void *, void *) {
    return 0;
}
int Instance::zero8a(void *, void *) {
    return 0;
}
int Instance::zero12b(void *, void *, void *) {
    return 0;
}
int Instance::zero12c(void *, void *, void *) {
    return 0;
}
int Instance::zero12d(void *, void *, void *) {
    return 0;
}
int Instance::zero12e(void *, void *, void *) {
    return 0;
}
int Instance::fail12(void *, void *, void *) {
    return static_cast<int>(0x80004005u);
}
int Instance::fail8a(void *, void *) {
    return static_cast<int>(0x80004005u);
}
int Instance::fail4(void *) {
    return static_cast<int>(0x80004005u);
}
bool Instance::false4(void *) {
    return false;
}
int Instance::zero4(void *) {
    return 0;
}
int Instance::fail() {
    return static_cast<int>(0x80004005u);
}
bool Instance::trueValue() {
    return true;
}
int Instance::zero8b(void *, void *) {
    return 0;
}
int Instance::fail8b(void *, void *) {
    return static_cast<int>(0x80004005u);
}
void Instance::releaseTarget() {
    delete this;
}

// The two default font names occupy distinct addresses in the literal pool.
#ifndef AVS_PLANG_LINK
extern const char defaultLanguage[] = "ja";
extern const char defaultColor[] = "white";
extern const char defaultNameB[] = "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e";
extern const char defaultNameA[] = "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e";
#endif
extern int instanceCount;

Instance::Instance(void *context) : instanceReferences(1) {
    ++instanceCount;
    vm = context;
    released = 0;
    current = nullptr;
    state = script->getContext(context);
    text5c.assign(defaultNameA, 13);
    value74 = 16;
    text9c.assign(defaultNameB, 13);
    valueb4 = 8;
    value78 = 0;
    value7c = 0;
    value80 = 0;
    value88 = 255;
    value8c = 255;
    value90 = 255;
    value94 = 0;
    value98 = 0;
    text44.assign(defaultColor, 5);
    strcpy_s(language, sizeof(language), defaultLanguage);
    index = -1;
    active = 0;
    // The fixed compiler emits one four-float store followed by a two-float store.
    const float zero[4] = {};
    std::memcpy(focus, zero, sizeof(zero));
    std::memset(reinterpret_cast<unsigned char *>(focus) + 4 * sizeof(float), 0, 2 * sizeof(float));
    focus[0].z = 1.0f;
    focus[1].z = 0.5f;
    value84 = 400;
}

Instance::~Instance() {
    --instanceCount;
    released = 1;
    if (vm) {
        if (script)
            script->unregisterVM(vm);
        vm = nullptr;
    }
    {
        std::lock_guard<std::mutex> guard(mutex);
        for (auto it = previousPositions.begin(); it != previousPositions.end(); ++it) {
            const auto &position = *it;
            // The original copies the position before releasing its resource.
            PositionNode copy(position);
            if (copy.resource.object) {
                copy.resource.object->release();
                copy.resource.object = nullptr;
            }
        }
        previousPositions.clear();
        for (auto it = positions.begin(); it != positions.end(); ++it) {
            auto &position = *it;
            if (position.resource.object) {
                position.resource.object->release();
                position.resource.object = nullptr;
            }
            for (auto jt = position.entries.begin(); jt != position.entries.end(); ++jt) {
                auto &entry = *jt;
                if (entry.second) {
                    entry.second->release();
                    entry.second = nullptr;
                }
            }
            position.entries.clear();
        }
        positions.clear();
        for (auto it = messages.begin(); it != messages.end(); ++it) {
            auto &value = it->second;
            if (value.first) {
                value.first->release();
                value.first = nullptr;
            }
            if (value.background) {
                value.background->release();
                value.background = nullptr;
            }
        }
        messages.clear();
    }
}

int Instance::update() {
    if (released == 1)
        return static_cast<int>(0x80004005u);
    std::lock_guard<std::mutex> guard(mutex);
    for (auto it = positions.begin(); it != positions.end(); ++it) {
        auto &position = *it;
        // The focused and unfocused positions use separate triples. Keep
        // the arithmetic in each branch to preserve evaluation order.
        if (position.smoothOffset == 1) {
            if (current == &position) {
                if (std::fabs(static_cast<double>(position.offset.x - focus[0].x)) >= 0.9)
                    position.offset.x = static_cast<float>(static_cast<double>(focus[0].x) * 0.25 +
                                                           static_cast<double>(position.offset.x) * 0.75);
                else
                    position.offset.x = focus[0].x;
                if (std::fabs(static_cast<double>(position.offset.y - focus[0].y)) >= 0.9)
                    position.offset.y = static_cast<float>(static_cast<double>(focus[0].y) * 0.25 +
                                                           static_cast<double>(position.offset.y) * 0.75);
                else
                    position.offset.y = focus[0].y;
                position.offset.z = (focus[0].z + position.offset.z) * 0.5f;
            } else {
                if (std::fabs(static_cast<double>(position.offset.x - focus[1].x)) >= 0.9)
                    position.offset.x = static_cast<float>(static_cast<double>(focus[1].x) * 0.25 +
                                                           static_cast<double>(position.offset.x) * 0.75);
                else
                    position.offset.x = focus[1].x;
                if (std::fabs(static_cast<double>(position.offset.y - focus[1].y)) >= 0.9)
                    position.offset.y = static_cast<float>(static_cast<double>(focus[1].y) * 0.25 +
                                                           static_cast<double>(position.offset.y) * 0.75);
                else
                    position.offset.y = focus[1].y;
                position.offset.z = (focus[1].z + position.offset.z) * 0.5f;
            }
        } else {
            std::memcpy(&position.offset, focus, sizeof(position.offset));
        }
        // Retain the objects in the copy and advance the original entries.
        PositionNode snapshot(position);
        if (snapshot.resource.object)
            snapshot.resource.object->retain();
        auto original = position.entries.begin();
        for (auto jt = snapshot.entries.begin(); jt != snapshot.entries.end(); ++jt) {
            auto &entry = *jt;
            if (entry.second)
                entry.second->retain();
            ++original->generation;
            ++original;
        }
        previousPositions.push_back(snapshot);
    }
    return 0;
}

int Instance::setLocale(const char *locale) {
    if (std::strlen(locale) >= sizeof(language))
        return static_cast<int>(0x80004005u);
    strcpy_s(language, sizeof(language), locale);
    return 0;
}

int Instance::setAlias(const char *name, const char *alias) {
    if (released == 1 || !name || !alias)
        return static_cast<int>(0x80004005u);
    std::string key(alias);
    std::string &value = aliases[std::move(key)];
    value.assign(name, std::strlen(name));
    return 0;
}

int Instance::defineImage(const char *name, const char *path, int x, int y, int secondX, int secondY) {
    if (released == 1)
        return static_cast<int>(0x80004005u);
    if (!name || !path)
        return static_cast<int>(0x80070057u);

    AliasValue value;
    value.text = path;
    value.fields[0] = x;
    value.fields[1] = y;
    value.fields[2] = secondX;
    value.fields[3] = secondY;
    settings[std::string(name)] = value;
    return 0;
}

struct VmService : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual IUnknown *loadResource(const char *) = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void reserved12() = 0;
    virtual void reserved13() = 0;
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual MessageView *createMessage() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual void reserved19() = 0;
    virtual void viewport(int *, int *) = 0;
    virtual void reserved21() = 0;
    virtual void reserved22() = 0;
    virtual void reserved23() = 0;
    virtual void dispose(Instance *) = 0;
};

extern IUnknown *service3;
extern IUnknown *service4;
#ifndef AVS_PLANG_LINK
extern const Id textureId = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
#endif

struct ShaderParameters : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reset() = 0;
    virtual void append(const void *, unsigned) = 0;
};
struct TextureBindings : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void bind(int, IUnknown *) = 0;
};
struct ShaderBindings : IUnknown {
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
    virtual void reserved13() = 0;
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual void reserved16() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual void reserved19() = 0;
    virtual void bind(void *) = 0;
};

// The outline draws the eight edge and corner regions in black.
// Only the centered pass includes the interior of the frame.
template <bool outline>
__forceinline void drawPanel(ImageView *panel, const MessageStyle &style, float x, float y, const float &w,
                             const float &h, float size, const float &width, int tail, int alignment, float r,
                             float g, float b) {
    panel->reset();
    panel->region(0, 0, 0, size, size, 0);
    panel->move(x - size, y - size, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(size, 0, 0, size, size, 0);
    panel->move(x, y - size, 0);
    panel->scale(w / size, 1, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(size * 2, 0, 0, size, size, 0);
    panel->move(x + w, y - size, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(0, size, 0, size, size, 0);
    panel->move(x - size, y, 0);
    panel->scale(1, h / size, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(size * 2, size, 0, size, size, 0);
    panel->move(x + w, y, 0);
    panel->scale(1, h / size, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(0, size * 2, 0, size, size, 0);
    panel->move(x - size, y + h, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(size, size * 2, 0, size, size, 0);
    panel->move(x, y + h, 0);
    panel->scale(w / size, 1, 0);
    panel->color(r, g, b);
    panel->draw();

    panel->reset();
    panel->region(size * 2, size * 2, 0, size, size, 0);
    panel->move(x + w, y + h, 0);
    panel->color(r, g, b);
    panel->draw();

    if (!outline) {
        panel->reset();
        panel->region(size, size, 0, size, size, 0);
        panel->move(x, y, 0);
        panel->scale(w / size, h / size, 0);
        panel->color(r, g, b);
        panel->draw();
    }

    if (style.tailOptions.image >= 0) {
        panel->reset();
        panel->region(0, (tail + 3) * size, 0, width, size, 0);
        float left = x;
        switch (alignment) {
        case 0:
            left += size;
            break;
        case 1:
            left = x + w * 0.5f - size * 1.5f;
            break;
        case 2:
            left = x + w + size - size * 2;
            break;
        }
        panel->move(left + style.tailOptions.x, y + h + size + style.tailOptions.y, 0);
        panel->color(r, g, b);
        panel->draw();
    }
}

int Instance::render() {
    if (released == 1)
        return 0x80004005;
    std::lock_guard<std::mutex> guard(mutex);
    retain();
    int screenWidth, screenHeight;
    static_cast<VmService *>(service2)->viewport(&screenWidth, &screenHeight);
    static_cast<ShaderParameters *>(vmObject)->reset();
    {
        float viewportWidth = static_cast<float>(screenWidth);
        static_cast<ShaderParameters *>(vmObject)->append(&viewportWidth, sizeof(float));
    }
    {
        float viewportHeight = static_cast<float>(screenHeight);
        static_cast<ShaderParameters *>(vmObject)->append(&viewportHeight, sizeof(float));
    }
    for (auto it = previousPositions.begin(); it != previousPositions.end(); ++it) {
        auto &position = *it;
        if (position.enabled != 1)
            continue;
        auto image = static_cast<ImageView *>(position.resource.object);
        if (image && image->ready() == 1) {
            image->reset();
            float x = (int(position.resource.field2c) + position.offset.x + position.secondX) *
                          (position.reversed ? -1 : 1) +
                      position.x;
            float y = position.y + position.secondY + int(position.resource.field30) + position.offset.y;
            if (position.preferReversed == position.reversed)
                image->move(x, y, 0);
            else {
                image->move(screenWidth - x, y, 0);
                image->scale(-1, 1, 0);
            }
            image->blend(1, position.alpha);
            image->color(position.offset.z, position.offset.z, position.offset.z);
            image->draw();
        }
        for (auto jt = position.entries.begin(); jt != position.entries.end(); ++jt) {
            const auto &textX = position.resource.field34;
            auto &entry = *jt;
            auto &style = entry.style;
            MessageView *text = entry.second;
            if (!style.background)
                static_cast<ShaderBindings *>(service4)->bind(nullptr);
            else {
                static_cast<ShaderBindings *>(service4)->bind(vmObject);
                IUnknown *texture = nullptr;
                style.background->query(textureId, reinterpret_cast<void **>(&texture));
                static_cast<TextureBindings *>(service3)->bind(1, texture);
                texture->release();
            }
            if (text) {
                float baseX = position.secondX + int(position.resource.field2c) + int(textX) + position.x +
                              position.offset.x;
                float baseY = position.secondY + position.field38 + int(position.resource.field30) +
                              position.y + position.offset.y;
                float x = baseX + int(style.left) - int(style.anchorX);
                float y = baseY + int(style.top) - int(style.anchorY);
                if (!entry.generation)
                    y = x = baseY = baseX = -65535.0f;
                float w = 0, h = 0;
                text->getSize(&w, &h, nullptr);
                auto panel = static_cast<ImageView *>(style.first);
                if (panel) {
                    const float r = value88 / 255.0f;
                    const float g = value8c / 255.0f;
                    const float b = value90 / 255.0f;
                    if (!style.flags) {
                        panel->reset();
                        panel->color(r, g, b);
                        if (!position.preferReversed)
                            panel->move(baseX - int(style.anchorX), baseY - int(style.anchorY), 0);
                        else {
                            x = screenWidth - (baseX + int(style.left) - int(style.anchorX)) -
                                int(style.width);
                            panel->move(screenWidth - baseX + int(style.anchorX), baseY - int(style.anchorY),
                                        0);
                            panel->scale(-1, 1, 0);
                        }
                        panel->draw();
                    } else {
                        x = int(position.resource.field2c) + int(textX) + position.x + position.offset.x;
                        y = position.field38 + int(position.resource.field30) + position.y +
                            position.offset.y;
                        if (!entry.generation)
                            y = x = -65535.0f;
                        float width = 0, height = 0, depth = 0;
                        panel->getSize(&width, &height, &depth);
                        const float size = static_cast<float>(static_cast<int>(width / 3.0f));
                        int tail = style.tailOptions.image;
                        int alignment = style.tailOptions.alignment;
                        if (tail >= 0) {
                            switch (alignment) {
                            case 0:
                                y -= h;
                                x += size;
                                break;
                            case 1:
                                y -= h;
                                x -= w * 0.5f;
                                break;
                            case 2:
                                y -= h;
                                x -= w + size;
                                break;
                            }
                        } else {
                            x -= w * 0.5f;
                            y -= h - size;
                        }
                        y -= size;
                        if (position.preferReversed == 1) {
                            x = screenWidth - x - w;
                            if (alignment == 0)
                                alignment = 2;
                            else if (alignment == 2)
                                alignment = 0;
                            if (tail == 0)
                                tail = 2;
                            else if (tail == 2)
                                tail = 0;
                        }
                        int extent = static_cast<int>(std::sqrt(static_cast<double>(int(style.border)))) + 1;
                        for (int dy = -extent; dy <= extent; ++dy) {
                            for (int dx = -extent; dx <= extent; ++dx) {
                                if (!dx && !dy)
                                    continue;
                                if (dx * dx + dy * dy > int(style.border))
                                    continue;
                                const float px = float(int(x + int(style.left))) + dx;
                                const float py = float(int(y + int(style.top))) + dy;
                                drawPanel<true>(panel, style, px, py, w, h, size, width, tail, alignment, 0,
                                                0, 0);
                            }
                        }
                        const float px = float(int(x + int(style.left)));
                        const float py = float(int(y + int(style.top)));
                        drawPanel<false>(panel, style, px, py, w, h, size, width, tail, alignment, r, g, b);
                    }
                }
                text->slot32(2);
                text->reset();
                text->move(x, y, 0);
                text->color(value78 / 255.0f, value7c / 255.0f, value80 / 255.0f);
                text->draw();
                static_cast<ShaderBindings *>(service4)->bind(nullptr);
            }
            static_cast<ShaderBindings *>(service4)->bind(nullptr);
            static_cast<TextureBindings *>(service3)->bind(1, nullptr);
            ++entry.generation;
        }
    }
    for (auto it = previousPositions.begin(); it != previousPositions.end(); ++it) {
        if (it->resource.object)
            it->resource.object->release();
        for (auto jt = it->entries.begin(); jt != it->entries.end(); ++jt)
            if (jt->second)
                jt->second->release();
    }
    previousPositions.clear();
    release();
    return 0;
}

int Instance::applyMessage(const char *name, const char *resourceName, int a, int b, int c, int d) {
    if (released == 1)
        return 0x80004005;
    PositionNode *position = positionFor(name);
    if (!position)
        return 0x80004005;
    if (position->resource.object) {
        position->resource.object->release();
        position->resource.object = nullptr;
    }

    auto it = settings.find(resourceName);
    if (it != settings.end()) {
        position->resource.field2c = it->second.fields[0];
        position->resource.field30 = it->second.fields[1];
        position->resource.field34 = it->second.fields[2];
        position->field38 = it->second.fields[3];
        resourceName = it->second.text.c_str();
    } else {
        position->resource.field2c = a;
        position->resource.field30 = b;
        position->resource.field34 = c;
        position->field38 = d;
    }

    std::string variant(resourceName);
    auto dot = variant.rfind('.');
    if (dot != std::string::npos) {
        std::string prefix = variant.substr(0, dot);
        std::string suffix = variant.substr(dot);
        variant = prefix + "_r" + suffix;
    }

    // Update the orientation only after a successful load.
    if (position->preferReversed == 1) {
        position->resource.object = static_cast<VmService *>(service2)->loadResource(variant.c_str());
        if (position->resource.object) {
            position->reversed = true;
            return 0;
        }
        position->resource.object = static_cast<VmService *>(service2)->loadResource(resourceName);
        if (position->resource.object) {
            position->reversed = false;
            return 0;
        }
    } else {
        position->resource.object = static_cast<VmService *>(service2)->loadResource(resourceName);
        if (position->resource.object) {
            position->reversed = false;
            return 0;
        }
        position->resource.object = static_cast<VmService *>(service2)->loadResource(variant.c_str());
        if (position->resource.object)
            position->reversed = true;
    }
    return 0;
}

#ifndef AVS_PLANG_LINK
extern const char blankMessageA[] = "";
extern const char blankMessageB[] = "";
#endif

int Instance::showMessage(const char *message, void *arguments) {
    const int failed = static_cast<int>(0x80004005u);
    auto args = static_cast<const char *const *>(arguments);
    if (released == 1)
        return failed;
    if (*message == '@') {
        focusText(message + 1);
        if (args && args[0] && *args[0]) {
            text44 = args[0];
            if (args[1] && *args[1] && current)
                applyMessage(current->name.c_str(), args[1], 0, 0, 0, 0);
        }
        return 0;
    }
    if (!current)
        return failed;
    std::string key(text44);
    if (current->text != blankMessageA)
        key = current->text;
    if (args && args[0] && *args[0])
        key = args[0];
    auto it = messages.find(key);
    if (it == messages.end())
        return failed;

    {
        std::lock_guard<std::mutex> guard(mutex);
        if (!current->entries.empty()) {
            current->entries.back().second->addText(message);
            ++index;
            active = 1;
            return 0;
        }
    }

    // Construction and view setup take place outside the two lock scopes.
    BalloonEntry entry;
    entry.generation = 0;
    entry.field64 = 0x3f800000;
    auto &style = entry.style;
    style = it->second;
    style.first->retain();
    entry.second = static_cast<VmService *>(service2)->createMessage();
    entry.second->setState(state);
    entry.second->slot24(text5c.c_str());
    entry.second->slot28(value74);
    entry.second->slot30(value84);
    entry.second->slot44(value98);
    entry.second->slot46(value94);
    if (!style.flags) {
        float x, y;
        static_cast<MessageSource *>(style.first)->measure(&x, &y, 0);
        if (static_cast<int>(style.width) >= 0)
            x = static_cast<float>(static_cast<int>(style.width));
        if (static_cast<int>(style.height) >= 0)
            y = static_cast<float>(static_cast<int>(style.height));
        entry.second->slot34(static_cast<int>(x));
        entry.second->slot48(static_cast<int>(y));
        entry.second->slot32(style.wordWrap);
        entry.second->slot38(style.alignment);
        entry.second->slot40(style.verticalAlignment);
    }
    if (style.text != blankMessageB)
        entry.second->slot24(style.text.c_str());
    if (static_cast<int>(style.fontSize) > 0)
        entry.second->slot28(style.fontSize);
    entry.second->setText(message);
    ++index;
    active = 1;
    {
        std::lock_guard<std::mutex> guard(mutex);
        current->entries.push_back(entry);
    }
    return 0;
}

void __fastcall parseBalloonOptions(MessageStyle *, const char *const *);
#ifndef AVS_PLANG_LINK
extern const char balloonEmpty[] = "";
extern const char balloonDynamic[] = "BALLOON_TYPE_DYNAMIC";
extern const char balloonStatic[] = "BALLOON_TYPE_STATIC";
#endif

int Instance::setBalloonStyle(const char *const *args) {
    if (released == 1)
        return static_cast<int>(0x80004005u);

    std::string name(args[0]);
    std::string type(args[1]);
    MessageStyle style;
    style.first = static_cast<VmService *>(service2)->loadResource(args[2]);
    // Clear the background handle and the four position fields.
    constexpr size_t start = offsetof(MessageStyle, background);
    std::memset(reinterpret_cast<unsigned char *>(&style) + start, 0, offsetof(MessageStyle, width) - start);
    style.width = ~0u;
    style.height = ~0u;
    style.alignment = 1;
    style.verticalAlignment = 1;
    style.wordWrap = 0;
    style.border = 0;
    style.flags = 1;
    style.fontSize = ~0u;
    style.text.assign(balloonEmpty, 0);
    std::memset(&style.tailOptions, 0, sizeof(style.tailOptions));

    if (std::_Traits_equal<std::char_traits<char>>(type.data(), type.size(),
                                                    balloonDynamic, sizeof(balloonDynamic) - 1)) {
        style.flags = 1;
        style.tailOptions.image = -1;
    } else if (std::_Traits_equal<std::char_traits<char>>(type.data(), type.size(),
                                                    balloonStatic, sizeof(balloonStatic) - 1)) {
        style.flags = 0;
    } else {
        return static_cast<int>(0x80004005u);
    }
    parseBalloonOptions(&style, args + 3);
    messages[name] = style;
    return 0;
}

void __fastcall parseBalloonTail(MessageStyle *, const char *);
void __fastcall parseBalloonTextBox(MessageStyle *, const char *);

void __fastcall parseBalloonOptions(MessageStyle *style, const char *const *args) {
    // Both textbox and anchor tests compare only their first five bytes.
    for (; args && *args && **args; ++args) {
        const char *p = *args;
        if (!std::memcmp(p, "tail{", 5) || !std::memcmp(p, "tail=", 5)) {
            parseBalloonTail(style, p);
        } else if (!std::memcmp(p, "textbox{", 5) || !std::memcmp(p, "textbox=", 5)) {
            parseBalloonTextBox(style, p);
        } else if (!std::memcmp(p, "anchor{", 5) || !std::memcmp(p, "anchor=", 5)) {
            for (; *p; ++p) {
                if (!std::memcmp(p, "x=", 2) || !std::memcmp(p, "x:", 2)) {
                    p += 2;
                    while (*p && *p == ' ')
                        ++p;
                    style->anchorX = std::atoi(p);
                } else if (!std::memcmp(p, "y=", 2) || !std::memcmp(p, "y:", 2)) {
                    p += 2;
                    while (*p && *p == ' ')
                        ++p;
                    style->anchorY = std::atoi(p);
                }
            }
        } else if (!std::memcmp(p, "style[", 6) || !std::memcmp(p, "style=", 6)) {
            for (; *p; ++p) {
                if (!std::memcmp(p, "border=", 7) || !std::memcmp(p, "border:", 7)) {
                    p += 7;
                    while (*p && *p == ' ')
                        ++p;
                    style->border = std::atoi(p);
                }
            }
        }
    }
}

void __fastcall parseBalloonTail(MessageStyle *style, const char *p) {
    for (; *p; ++p) {
        if (!std::memcmp(p, "image=", 6) || !std::memcmp(p, "image:", 6)) {
            p += 6;
            while (*p && *p == ' ')
                ++p;
            style->tailOptions.image = std::atoi(p);
        } else if (!std::memcmp(p, "align=", 6) || !std::memcmp(p, "align:", 6)) {
            p += 6;
            while (*p && *p == ' ')
                ++p;
            style->tailOptions.alignment = 0;
            if (!std::memcmp(p, "left", 4))
                style->tailOptions.alignment = 0;
            else if (!std::memcmp(p, "right", 5))
                style->tailOptions.alignment = 2;
            else if (!std::memcmp(p, "center", 6))
                style->tailOptions.alignment = 1;
        } else if (!std::memcmp(p, "x=", 2) || !std::memcmp(p, "x:", 2)) {
            p += 2;
            while (*p && *p == ' ')
                ++p;
            style->tailOptions.x = std::atoi(p);
        } else if (!std::memcmp(p, "y=", 2) || !std::memcmp(p, "y:", 2)) {
            p += 2;
            while (*p && *p == ' ')
                ++p;
            style->tailOptions.y = std::atoi(p);
        }
    }
}

void __fastcall parseBalloonTextBox(MessageStyle *style, const char *p) {
    for (; *p; ++p) {
        if (!std::memcmp(p, "left=", 5) || !std::memcmp(p, "left:", 5)) {
            p += 5;
            while (*p && *p == ' ')
                ++p;
            style->left = std::atoi(p);
        } else if (!std::memcmp(p, "top=", 4) || !std::memcmp(p, "top:", 4)) {
            p += 4;
            while (*p && *p == ' ')
                ++p;
            style->top = std::atoi(p);
        } else if (!std::memcmp(p, "width=", 6) || !std::memcmp(p, "width:", 6)) {
            p += 6;
            while (*p && *p == ' ')
                ++p;
            style->width = std::atoi(p);
        } else if (!std::memcmp(p, "height=", 7) || !std::memcmp(p, "height:", 7)) {
            p += 7;
            while (*p && *p == ' ')
                ++p;
            style->height = std::atoi(p);
        } else if (!std::memcmp(p, "align=", 6) || !std::memcmp(p, "align:", 6)) {
            p += 6;
            while (*p && *p == ' ')
                ++p;
            if (!std::memcmp(p, "left", 4))
                style->alignment = 0;
            else if (!std::memcmp(p, "right", 5))
                style->alignment = 2;
            else if (!std::memcmp(p, "center", 6) || !std::memcmp(p, "middle", 6))
                style->alignment = 1;
        } else if (!std::memcmp(p, "valign=", 7) || !std::memcmp(p, "valign:", 7)) {
            p += 7;
            while (*p && *p == ' ')
                ++p;
            if (!std::memcmp(p, "top", 3))
                style->verticalAlignment = 0;
            else if (!std::memcmp(p, "bottom", 6))
                style->verticalAlignment = 2;
            else if (!std::memcmp(p, "center", 6) || !std::memcmp(p, "middle", 6))
                style->verticalAlignment = 1;
        } else if (!std::memcmp(p, "wordwrap=", 9) || !std::memcmp(p, "wordwrap:", 9)) {
            p += 9;
            while (*p && *p == ' ')
                ++p;
            if (!std::memcmp(p, "none", 4))
                style->wordWrap = 0;
            else if (!std::memcmp(p, "trim", 4))
                style->wordWrap = 1;
            else if (!std::memcmp(p, "break", 5))
                style->wordWrap = 2;
        } else if (!std::memcmp(p, "background-image=", 17) || !std::memcmp(p, "background-image:", 17)) {
            p += 17;
            while (*p && *p == ' ')
                ++p;
            std::string image(p);
            auto end = image.find(';');
            if (end != std::string::npos)
                image = image.substr(0, end);
            style->background = static_cast<VmService *>(service2)->loadResource(image.c_str());
        } else if (!std::memcmp(p, "font-size=", 10) || !std::memcmp(p, "font-size:", 10)) {
            p += 10;
            while (*p && *p == ' ')
                ++p;
            style->fontSize = std::atoi(p);
        } else if (!std::memcmp(p, "font-family=", 12) || !std::memcmp(p, "font-family:", 12)) {
            p += 12;
            while (*p && *p == ' ')
                ++p;
            std::size_t n = 0;
            const char *token = p;
            while (*token && *token != ' ' && *token != ';' && *token != '"' && *token != '\t' &&
                   *token != '\r' && *token != '\n') {
                ++token;
                ++n;
            }
            std::string family(p);
            style->text = family.substr(0, n);
        }
    }
}

extern IUnknown *service1;
extern "C" int __cdecl formatText(char *, const char *, ...);
#ifndef AVS_PLANG_LINK
extern const Id localeReaderId = {{0xfc873c85, 0x41f23343, 0x41ef2c9d, 0x83136220}};
extern const char localeNumberFormat[] = "%010u";
extern const char localePrefix[] = "locale/";
extern const char localeSeparator[] = "/";
extern const char localeSuffix[] = ".txt";
extern const char localeOpenFailure[] = "failed to open -> ";
#endif

struct LocaleRows : IUnknown {
    virtual int count() = 0;
    virtual void reserved4() = 0;
    virtual const char *at(int, int) = 0;
};
struct LocaleFileSystem : IUnknown {
    virtual int open(const char *, LocaleRows **) = 0;
};
struct LocaleFactory : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual LocaleFileSystem *acquire(const Id &) = 0;
};

int Instance::loadLocaleTable(bool load) {
    if (released == 1)
        return static_cast<int>(0x80004005u);
    routines.clear();
    index = -1;
    if (!load)
        return 0;

    char source[0x209];
    if (script->tableName(vm, source, sizeof(source)) < 0)
        return static_cast<int>(0x80004005u);
    // The fixed x86 library uses a 32-bit hash for the locale filename.
    const unsigned hash = std::hash<std::string>{}(source);
    char number[128] = {};
    formatText(number, localeNumberFormat, hash);
    auto files = static_cast<LocaleFactory *>(service1)->acquire(localeReaderId);
    if (!files)
        return static_cast<int>(0x80004005u);
    std::string path(localePrefix, sizeof(localePrefix) - 1);
    path.append(language);
    path.append(localeSeparator, sizeof(localeSeparator) - 1);
    path.append(number);
    path.append(localeSuffix, sizeof(localeSuffix) - 1);

    LocaleRows *rows = nullptr;
    files->open(path.c_str(), &rows);
    files->release();
    if (!rows) {
        std::string message(localeOpenFailure, sizeof(localeOpenFailure) - 1);
        message.append(path);
        const char *reason = message.c_str();
        if (logger)
            logger->debug(messageFormat, moduleName, reason);
        return static_cast<int>(0x80004005u);
    }
    for (int i = 0; i < rows->count(); ++i) {
        std::string value(rows->at(0, i));
        routines.push_back(std::move(value));
    }
    rows->release();
    return 0;
}

#endif // AVS_PLANG_HANDLER

__forceinline void setCoordinates(Instance *instance, const char *name, int x, int y) {
    auto node = instance->positionFor(name);
    if (node) {
        node->x = x;
        node->y = y;
    }
}

#ifndef AVS_PLANG_HANDLER
int __cdecl createVM(void *);
int __cdecl loadStringTable(void *);
int __cdecl getStringLiteral(void *);
int __cdecl setPixelShader(void *);
int __cdecl interactive(void *);
int __cdecl getState(void *);
int __cdecl setEvent(void *);
int __cdecl getEvent(void *);
int __cdecl resetEvent(void *);
int __cdecl setPosition(void *);
int __cdecl goTo(void *);
int __cdecl goSub(void *);
int __cdecl focus(void *);
int __cdecl message(void *);
int __cdecl clearBalloon(void *);
int __cdecl waitInput(void *);
int __cdecl setValue(void *);
int __cdecl exec(void *);
int __cdecl getSub(void *);
int __cdecl getRoutineName(void *);

#ifndef AVS_PLANG_LINK
extern const char createVMName[] = "_plang_createvm";
extern const char loadStringTableName[] = "_plang_load_stringtable";
extern const char getStringLiteralName[] = "_plang_get_stringliteral";
extern const char setPixelShaderName[] = "_plang_set_pixelshader";
extern const char interactiveName[] = "interactive";
extern const char getStateName[] = "getstate";
extern const char setEventName[] = "setevent";
extern const char getEventName[] = "getevent";
extern const char resetEventName[] = "resetevent";
extern const char setPositionName[] = "setposition";
extern const char goToName[] = "goto";
extern const char goSubName[] = "gosub";
extern const char focusName[] = "focus";
extern const char messageName[] = "message";
extern const char clearBalloonName[] = "clear_balloon";
extern const char waitInputName[] = "wait_input";
extern const char setValueName[] = "set";
extern const char execName[] = "exec";
extern const char getSubName[] = "getsub";
extern const char getRoutineNameName[] = "getroutinename";
extern const char nameVMSTATE_ERROR[] = "PLANG_VMSTATE_ERROR";
extern const char nameVMSTATE_RUNNING[] = "PLANG_VMSTATE_RUNNING";
extern const char nameVMSTATE_DEAD[] = "PLANG_VMSTATE_DEAD";
extern const char nameVMSTATE_SUSPEND[] = "PLANG_VMSTATE_SUSPEND";
extern const char nameEVENT_USERINPUT[] = "PLANG_EVENT_USERINPUT";
extern const char nameSTAGE_BALLOON[] = "PLANG_STAGE_BALLOON";
extern const char loadArgs[] = "invalid arguments (USAGE: _plang_load_stringtable(_vm, _st_filepath))";
extern const char loadInstance[] = "invalid instance";
extern const char literalArgs[] = "invalid arguments (USAGE: _plang_get_stringliteral(_vm, _index))";
extern const char literalInstance[] = "invalid instance";
extern const char shaderArgs[] =
    "invalid arguments (USAGE: _plang_set_balloonshader(_stage, _shader_instance))";
extern const char invalidStage[] = "_plang_set_balloonshader: invalid stage";
extern const char invalidInteractive[] = "invalid instance";
extern const char nullVm[] = "VM is null";
extern const char invalidState[] = "invalid instance";
extern const char invalidSetEvent[] = "invalid instance";
extern const char invalidGetEvent[] = "invalid instance";
extern const char invalidResetEvent[] = "invalid instance";
extern const char emptyPath[] = "";
extern const char createVmArgs[] = "invalid arguments (USAGE: _plang_createvm(_st_filepath))";
extern const char setCommand[] = "Set";
extern const char invalidPosition[] = "invalid instance";
extern const char focusInvalid[] = "invalid instance";
extern const char messageInvalid[] = "invalid instance";
extern const char clearInvalid[] = "invalid instance";
extern const char invalidInstanceSet[] = "invalid instance";
extern const char invalidInstanceSub[] = "invalid instance";
extern const char invalidInstanceName[] = "invalid instance";
extern const char invalidGoto[] = "invalid instance";
extern const char invalidGosub[] = "invalid instance";
extern const char invalidWait[] = "invalid instance";
extern const char invalidExec[] = "invalid instance";
extern const char gotoCommand[] = "GoTo";
extern const char gosubCommand[] = "GoSub";
extern const char waitCommand[] = "WaitInput";
extern const char invalidArguments[] = "invalid arguments";
extern const char executeFailed[] = "command execute failed";
#endif
// The command arguments refer to separate NUL bytes in the literal pool.
#ifndef AVS_PLANG_LINK
extern const char gotoArg0[] = "";
extern const char gotoArg1[] = "";
extern const char gotoArg2[] = "";
extern const char gosubArg0[] = "";
extern const char gosubArg1[] = "";
extern const char gosubArg2[] = "";
extern const char waitArg0[] = "";
extern const char waitArg1[] = "";
extern const char waitArg2[] = "";
extern const char waitArg3[] = "";
extern const char emptyArg0[] = "";
#endif

__declspec(noinline) int __cdecl registerVM(void *vm) {
    sq()->newClass(vm, 0);
    bind(vm, interactiveName, interactive);
    bind(vm, getStateName, getState);
    bind(vm, setEventName, setEvent);
    bind(vm, getEventName, getEvent);
    bind(vm, resetEventName, resetEvent);
    bind(vm, setPositionName, setPosition);
    bind(vm, goToName, goTo);
    bind(vm, goSubName, goSub);
    bind(vm, focusName, focus);
    bind(vm, messageName, message);
    bind(vm, clearBalloonName, clearBalloon);
    bind(vm, waitInputName, waitInput);
    bind(vm, setValueName, setValue);
    bind(vm, execName, exec);
    bind(vm, getSubName, getSub);
    bind(vm, getRoutineNameName, getRoutineName);
    sq()->getObject(vm, -1, &vmClass);
    sq()->addRef(vm, &vmClass);
    sq()->pop(vm, 1);
    return 0;
}

int initializeScripts() {
    void *vm = sq()->getVm();
    sq()->pushRoot(vm);
    bind(vm, createVMName, createVM);
    bind(vm, loadStringTableName, loadStringTable);
    bind(vm, getStringLiteralName, getStringLiteral);
    bind(vm, setPixelShaderName, setPixelShader);
    sq()->pop(vm, 1);
    registerVM(vm);
    constant(vm, nameVMSTATE_ERROR, 0);
    constant(vm, nameVMSTATE_RUNNING, 1);
    constant(vm, nameVMSTATE_DEAD, 2);
    constant(vm, nameVMSTATE_SUSPEND, 3);
    constant(vm, nameEVENT_USERINPUT, 1);
    constant(vm, nameSTAGE_BALLOON, 0);
    return 0;
}

int __cdecl loadStringTable(void *vm) {
    if (sq()->getTop(vm) - 1 != 2)
        return sq()->error(vm, loadArgs);
    void *instance = nullptr;
    sq()->getInstance(vm, 2, &instance, nullptr);
    if (!instance)
        return sq()->error(vm, loadInstance);
    const char *path = nullptr;
    sq()->getString(vm, 3, &path);
    if (!path) {
        sq()->pushBool(vm, 0);
        return 1;
    }
    if (script->load(static_cast<Instance *>(instance)->vm, path) < 0) {
        sq()->pushBool(vm, 0);
        return 1;
    }
    sq()->pushBool(vm, 1);
    return 1;
}

int __cdecl getStringLiteral(void *vm) {
    if (sq()->getTop(vm) - 1 != 2)
        return sq()->error(vm, literalArgs);
    void *instance = nullptr;
    sq()->getInstance(vm, 2, &instance, nullptr);
    if (!instance)
        return sq()->error(vm, literalInstance);
    int index = 0;
    sq()->getInteger(vm, 3, &index);
    const char *value = script->literal(static_cast<Instance *>(instance)->vm, index);
    if (value) {
        sq()->pushString(vm, value, -1);
        return 1;
    }
    return 0;
}

int __cdecl setPixelShader(void *vm) {
    if (sq()->getTop(vm) - 1 != 2)
        return sq()->error(vm, shaderArgs);
    int stage = 0;
    sq()->getInteger(vm, 2, &stage);
    void *instance = nullptr;
    sq()->getInstance(vm, 3, &instance, nullptr);
    if (!instance)
        sq()->pushBool(vm, 0);
    else if (stage != 0) {
        if (logger)
            logger->warn(messageFormat, moduleName, invalidStage);
        sq()->pushBool(vm, 0);
    } else {
        static_cast<IUnknown *>(instance)->retain();
        vmObject = instance;
        sq()->pushBool(vm, 1);
    }
    return 1;
}

int __cdecl interactive(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidInteractive);
    if (!instance->vm)
        return sq()->error(vm, nullVm);
    script->interactive(instance->vm);
    return 0;
}

int __cdecl getState(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidState);
    if (!instance->vm) {
        sq()->pushInteger(vm, 2);
    } else {
        int result = script->getState(instance->vm);
        sq()->pushInteger(vm, result);
    }
    return 1;
}

int __cdecl setEvent(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidSetEvent);
    int event = 0;
    sq()->getInteger(vm, 2, &event);
    script->setEvent(instance->vm, event);
    return 0;
}

int __cdecl getEvent(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidGetEvent);
    int event = 0;
    sq()->getInteger(vm, 2, &event);
    bool value = script->getEvent(instance->vm, event);
    sq()->pushBool(vm, value ? 1 : 0);
    return 1;
}

int __cdecl resetEvent(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidResetEvent);
    int event = 0;
    sq()->getInteger(vm, 2, &event);
    script->resetEvent(instance->vm, event);
    return 0;
}

int __cdecl releaseHook(void *value, int) {
    auto *vm = static_cast<Instance *>(value);
    vm->released = true;
    static_cast<VmService *>(service2)->dispose(vm);
    return 0;
}

int __cdecl createVM(void *vm) {
    if (sq()->getTop(vm) - 1 != 1)
        return sq()->error(vm, createVmArgs);
    const char *path = emptyPath;
    sq()->getString(vm, 2, &path);
    void *context = script->loadContext(path);
    auto *handler = new Instance(context);
    script->registerVM(context, handler);
    sq()->pushObject(vm, vmClass);
    sq()->createInstance(vm, -1);
    sq()->remove(vm, -2);
    sq()->setInstance(vm, -1, handler);
    sq()->setReleaseHook(vm, -1, releaseHook);
    return 1;
}

int __cdecl setPosition(void *vm) {
    void *instance = nullptr;
    sq()->getInstance(vm, 1, &instance, nullptr);
    if (!instance) {
        return sq()->error(vm, invalidPosition);
    }
    const char *name;
    sq()->getString(vm, 2, &name);
    int x = 0;
    sq()->getInteger(vm, 3, &x);
    int y = 0;
    sq()->getInteger(vm, 4, &y);
    setCoordinates(static_cast<Instance *>(instance), name, x, y);
    return 0;
}

int __cdecl focus(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, focusInvalid);
    const char *text;
    sq()->getString(vm, 2, &text);
    instance->focusText(text);
    return 0;
}

int __cdecl message(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, messageInvalid);
    const char *text;
    sq()->getString(vm, 2, &text);
    instance->showMessage(text, nullptr);
    return 0;
}

int __cdecl clearBalloon(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, clearInvalid);
    instance->clearBalloon();
    return 0;
}

int __cdecl setValue(void *vm) {
    void *instance = nullptr;
    sq()->getInstance(vm, 1, &instance, nullptr);
    if (!instance)
        return sq()->error(vm, invalidInstanceSet);
    // The set command takes the instance pointer directly.
    const char *a, *b;
    sq()->getString(vm, 2, &a);
    sq()->getString(vm, 3, &b);
    const char *args[] = {setCommand, a, b};
    script->dispatch(instance, args);
    return 0;
}

int __cdecl getSub(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidInstanceSub);
    if (instance->released == 1)
        return 0;
    int index = instance->index;
    int count = static_cast<int>(instance->routines.size());
    if (index < 0 || index >= count || !instance->active)
        return 0;
    const char *name = instance->routines[index].data();
    if (!name)
        return 0;
    sq()->pushString(vm, name, -1);
    return 1;
}

int __cdecl getRoutineName(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidInstanceName);
    char name[1000] = {};
    if (script->routineName(instance->vm, name, sizeof(name)) < 0)
        return 0;
    sq()->pushString(vm, name, -1);
    return 1;
}

int __cdecl goTo(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidGoto);
    const char *name;
    sq()->getString(vm, 2, &name);
    Instance *owner = instance;
    const char *destination = name;
    if (owner->released != 1) {
        std::vector<const char *> args;
        args.push_back(gotoCommand);
        args.push_back(destination);
        args.push_back(gotoArg0);
        args.push_back(gotoArg1);
        args.push_back(gotoArg2);
        script->goTo(owner->vm, args.data());
    }
    return 0;
}

int __cdecl goSub(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidGosub);
    const char *name;
    sq()->getString(vm, 2, &name);
    Instance *owner = instance;
    const char *destination = name;
    if (owner->released != 1) {
        std::vector<const char *> args;
        args.push_back(gosubCommand);
        args.push_back(destination);
        args.push_back(gosubArg0);
        args.push_back(gosubArg1);
        args.push_back(gosubArg2);
        script->goSub(owner->vm, args.data());
    }
    return 0;
}

int __cdecl waitInput(void *vm) {
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    Instance *owner = instance;
    if (!owner)
        return sq()->error(vm, invalidWait);
    if (owner->released == 1)
        return 0;
    std::vector<const char *> args;
    args.push_back(waitCommand);
    args.push_back(waitArg0);
    args.push_back(waitArg1);
    args.push_back(waitArg2);
    args.push_back(waitArg3);
    script->dispatch(owner->vm, args.data());
    return 0;
}

int __cdecl exec(void *vm) {
    int count = sq()->getTop(vm) - 1;
    if (count <= 0)
        return sq()->error(vm, invalidArguments);
    Instance *instance = nullptr;
    sq()->getInstance(vm, 1, reinterpret_cast<void **>(&instance), nullptr);
    if (!instance)
        return sq()->error(vm, invalidExec);
    std::vector<const char *> args;
    for (int i = 0; i < count; ++i) {
        const char *value;
        sq()->getString(vm, i + 2, &value);
        const char *argument = value;
        args.push_back(argument);
    }
    for (int i = 0; i < 10; ++i)
        args.push_back(emptyArg0);
    if (script->dispatch(instance->vm, args.data()) < 0)
        return sq()->error(vm, executeFailed);
    return 0;
}

PositionNode *Instance::positionFor(const char *name) {
    if (released == 1)
        return nullptr;
    auto entry = aliases.find(name);
    if (entry != aliases.end())
        name = entry->second.c_str();
    for (auto it = positions.begin(); it != positions.end(); ++it) {
        if (it->name == name)
            return &*it;
    }
    return nullptr;
}

int Instance::focusText(const char *name) {
    if (released == 1)
        return 0x80004005;
    active = 0;
    auto entry = aliases.find(name);
    if (entry != aliases.end())
        name = entry->second.c_str();
    for (auto it = positions.begin(); it != positions.end(); ++it) {
        if (it->name == name) {
            current = &*it;
            positions.splice(positions.end(), positions, it);
            return 0;
        }
    }
    return 0x80004005;
}

int Instance::clearBalloon() {
    if (released == 1)
        return 0x80004005;
    std::lock_guard<std::mutex> guard(mutex);
    for (auto it = positions.begin(); it != positions.end(); ++it) {
        auto &group = *it;
        for (auto item = group.entries.begin(); item != group.entries.end(); ++item) {
            auto &entry = *item;
            if (entry.second) {
                entry.second->release();
                entry.second = nullptr;
            }
            if (entry.style.first) {
                entry.style.first->release();
                entry.style.first = nullptr;
            }
        }
        group.entries.clear();
    }
    return 0;
}

#endif // AVS_PLANG_HANDLER
#if !defined(AVS_PLANG_LINK) || defined(AVS_PLANG_HANDLER)
#ifdef AVS_PLANG_LINK
class CommandHandler : public IPLangClosure {
#else
class CommandHandler : public IUnknown {
#endif
  public:
    long references;
    void *target;
    int mode;
    std::list<std::pair<std::string, std::string>> lines;
    struct {
        PositionNode *node;
        int elapsed, duration;
        int startX, startY, endX, endY;
    } state;
    __declspec(noinline) explicit CommandHandler(void *);
    int __stdcall query(const Id &, void **) override {
        return 0x80004002;
    }
    unsigned __stdcall retain() override {
        _InterlockedIncrement(&references);
        return references;
    }
    unsigned __stdcall release() override {
        long remaining = _InterlockedDecrement(&references);
        if (!remaining) {
            delete this;
            return 0;
        }
        return references;
    }
    template <bool Showing> __forceinline bool fade() {
        auto &v = state;
        ++v.elapsed;
        if (Showing)
            v.node->enabled = true;
        if (v.duration <= 0)
            v.node->alpha = Showing ? 1.0f : 0.0f;
        else {
            float t = float(v.elapsed) / float(v.duration);
            v.node->alpha = Showing ? t : 1.0f - t;
        }
        if (v.elapsed >= v.duration) {
            v.node->alpha = Showing ? 1.0f : 0.0f;
            if (!Showing)
                v.node->enabled = false;
            return true;
        }
        return false;
    }
    virtual int execute();
    virtual ~CommandHandler() {
        // Keep the first list read after the destructor installs the vtable.
        _ReadWriteBarrier();
    }
    __declspec(noinline) int compile(Context *, void *, int *);
    int process(const char *, const char *const *);
    __declspec(noinline) int clearMessages(const char *, int);
};
static_assert(sizeof(CommandHandler) == 52, "handler stride");

CommandHandler::CommandHandler(void *value) : references(1) {
    target = value;
}

#ifndef AVS_PLANG_LINK
extern const char keyDefineObject[] = "DefineObject";
extern const char compileEmpty[] = "";
extern const char keyObject[] = "Object";
extern const char keyNewObject[] = "NewObject";
extern const char trueDefine[] = "true";
extern const char keyImageFile[] = "ImageFile";
extern const char keyLoadImage[] = "LoadImage";
extern const char keySetImage[] = "SetImage";
extern const char keyDefineImage[] = "DefineImage";
extern const char keySetDefaultBalloon[] = "SetDefaultBalloon";
extern const char keyDefaultBalloon[] = "DefaultBalloon";
extern const char keyMove[] = "Move";
extern const char keySetPosition[] = "SetPosition";
extern const char keyMoveImage[] = "MoveImage";
extern const char keySetFocus[] = "SetFocus";
extern const char keyWaitInput[] = "WaitInput";
extern const char keyShow[] = "Show";
extern const char keyHide[] = "Hide";
extern const char keySelectBalloon[] = "SelectBalloon";
extern const char keyClearBalloon[] = "ClearBalloon";
extern const char keyBlankLineSkip[] = "BlankLineSkip";
extern const char trueBlank[] = "true";
extern const char keyFontFace[] = "FontFace";
extern const char keyFontSize[] = "FontSize";
extern const char keyFontWeight[] = "FontWeight";
extern const char keyRubyFontFace[] = "RubyFontFace";
extern const char keyRubyFontSize[] = "RubyFontSize";
extern const char keyTextColor[] = "TextColor";
extern const char keyBalloon[] = "Balloon";
extern const char keyBalloonColor[] = "BalloonColor";
extern const char keyFontSpacing[] = "FontSpacing";
extern const char keySetLocale[] = "SetLocale";
extern const char keyEnableSub[] = "EnableSub";
extern const char trueSub[] = "true";
extern const char keyAlias[] = "Alias";
extern const char keySetFocusOffset[] = "SetFocusOffset";
extern const char keySetFocusBrightness[] = "SetFocusBrightness";
extern const char keyEnableFocusStyle[] = "EnableFocusStyle";
extern const char trueFocus[] = "true";
extern const char fontDefaultA[] = "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e";
extern const char fontDefaultB[] = "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e";
#endif

__forceinline int Instance::selectBalloon(const char *name, const char *text) {
    if (released == 1)
        return 0x80004005;
    if (auto node = positionFor(name)) {
        if (!text)
            node->text.assign(compileEmpty, 0);
        else
            node->text = text;
    }
    return 0;
}

int CommandHandler::compile(Context *, void *, int *result) {
    const auto words = reinterpret_cast<const char *const *>(result);
    const auto number = [](const char *word) { return *word == 0 ? 0 : std::atoi(word); };
    const auto optionalNumber = [](const char *word) { return word && *word ? std::atoi(word) : 0; };
    const int failure = static_cast<int>(0x80004005u);
    const int pending = 0x10f0;

    if (std::strcmp(words[0], keyDefineObject) == 0 || std::strcmp(words[0], keyObject) == 0 ||
        std::strcmp(words[0], keyNewObject) == 0) {
        const char *name = words[1];
        int x = number(words[2]);
        int y = number(words[3]);
        bool reversed = std::strcmp(words[4], trueDefine) == 0;
        auto owner = static_cast<Instance *>(target);
        if (owner->released == 1)
            return failure;

        PositionNode node;
        node.name.assign(name, std::strlen(name));
        node.x = x;
        node.y = y;
        node.resource = {};
        node.reversed = false;
        node.enabled = false;
        node.preferReversed = reversed;
        node.secondX = 0;
        node.secondY = 0;
        node.alpha = 1.0f;
        node.field38 = 0;
        node.offset = owner->focus[1];
        node.offset.z = 1.0f;
        node.smoothOffset = true;
        owner->positions.push_back(node);
        return 0;
    } else if (std::strcmp(words[0], keyImageFile) == 0 || std::strcmp(words[0], keyLoadImage) == 0 ||
               std::strcmp(words[0], keySetImage) == 0) {
        const char *name = words[1];
        const char *path = words[2];
        int x = optionalNumber(words[3]);
        int y = optionalNumber(words[4]);
        int first = optionalNumber(words[5]);
        int second = optionalNumber(words[6]);
        return static_cast<Instance *>(target)->applyMessage(name, path, x, y, first, second);
    } else if (std::strcmp(words[0], keyDefineImage) == 0) {
        const char *name = words[1];
        const char *path = words[2];
        int x = number(words[3]);
        int y = number(words[4]);
        int first = number(words[5]);
        int second = number(words[6]);
        return static_cast<Instance *>(target)->defineImage(name, path, x, y, first, second);
    } else if (std::strcmp(words[0], keySetDefaultBalloon) == 0 ||
               std::strcmp(words[0], keyDefaultBalloon) == 0) {
        const char *name = words[1];
        if (!name)
            return static_cast<int>(0x80070057u);
        static_cast<Instance *>(target)->text44.assign(name, std::strlen(name));
        return 0;
    } else if (std::strcmp(words[0], keyMove) == 0) {
        const char *name = words[1];
        int duration = number(words[2]);
        int x = number(words[3]);
        int y = number(words[4]);
        auto node = static_cast<Instance *>(target)->positionFor(name);
        if (!node) {
            // Keep the shared failure exit at Move when MSVC lays out the command branches.
            _ReadWriteBarrier();
            return failure;
        }
        mode = 1;
        state.duration = duration;
        state.node = node;
        state.elapsed = 0;
        // Read coordinates after installing the movement state.
        _ReadWriteBarrier();
        state.startX = node->x;
        state.startY = node->y;
        state.endX = node->x + x;
        state.endY = node->y + y;
        if (execute() == pending) {
            script->schedule(static_cast<Instance *>(target)->vm, this);
            return pending;
        }
        return 0;
    } else if (std::strcmp(words[0], keySetPosition) == 0) {
        int x = number(words[2]);
        int y = number(words[3]);
        auto node = static_cast<Instance *>(target)->positionFor(words[1]);
        if (!node)
            return failure;
        node->x = x;
        node->y = y;
        return 0;
    } else if (std::strcmp(words[0], keyMoveImage) == 0) {
        const char *name = words[1];
        int duration = number(words[2]);
        int x = number(words[3]);
        int y = number(words[4]);
        auto node = static_cast<Instance *>(target)->positionFor(name);
        if (!node)
            return failure;
        mode = 2;
        state.duration = duration;
        state.node = node;
        state.elapsed = 0;
        // Read coordinates after installing the movement state.
        _ReadWriteBarrier();
        state.startX = node->secondX;
        state.startY = node->secondY;
        state.endX = node->secondX + x;
        state.endY = node->secondY + y;
        if (execute() == pending) {
            script->schedule(static_cast<Instance *>(target)->vm, this);
            return pending;
        }
        return 0;
    } else if (std::strcmp(words[0], keySetFocus) == 0)
        return static_cast<Instance *>(target)->focusText(words[1]);
    else if (std::strcmp(words[0], keyWaitInput) == 0) {
        script->resetEvent(static_cast<Instance *>(target)->vm, 1);
        mode = 7;
        if (execute() == pending) {
            script->schedule(static_cast<Instance *>(target)->vm, this);
            return pending;
        }
        return 0;
    } else if (std::strcmp(words[0], keyShow) == 0) {
        const char *name = words[1];
        int duration = number(words[2]);
        auto node = static_cast<Instance *>(target)->positionFor(name);
        if (!node)
            return failure;
        mode = 3;
        state.node = node;
        state.elapsed = 0;
        state.duration = duration;
        if (execute() == pending) {
            script->schedule(static_cast<Instance *>(target)->vm, this);
            return pending;
        }
        return 0;
    } else if (std::strcmp(words[0], keyHide) == 0) {
        const char *name = words[1];
        int duration = number(words[2]);
        auto node = static_cast<Instance *>(target)->positionFor(name);
        if (!node)
            return failure;
        mode = 4;
        state.node = node;
        state.elapsed = 0;
        state.duration = duration;
        if (execute() == pending) {
            script->schedule(static_cast<Instance *>(target)->vm, this);
            return pending;
        }
        return 0;
    } else if (std::strcmp(words[0], keySelectBalloon) == 0)
        return static_cast<Instance *>(target)->selectBalloon(words[1], words[2]);
    else if (std::strcmp(words[0], keyClearBalloon) == 0) {
        const char *name = words[1];
        int flags = number(words[2]);
        return clearMessages(name, flags);
    } else if (std::strcmp(words[0], keyBlankLineSkip) == 0) {
        bool enabled = std::strcmp(words[1], trueBlank) == 0;
        script->setBlankLineSkip(static_cast<Instance *>(target)->vm, enabled);
        return 0;
    } else if (std::strcmp(words[0], keyFontFace) == 0) {
        const char *face = words[1];
        auto owner = static_cast<Instance *>(target);
        if (face && *face) {
            owner->text5c = face;
            return 0;
        }
        owner->text5c.assign(fontDefaultA, 13);
        return 0;
    } else if (std::strcmp(words[0], keyFontSize) == 0) {
        static_cast<Instance *>(target)->setFontSize(std::atoi(words[1]));
        return 0;
    } else if (std::strcmp(words[0], keyFontWeight) == 0) {
        static_cast<Instance *>(target)->setFontWeight(std::atoi(words[1]));
        return 0;
    } else if (std::strcmp(words[0], keyRubyFontFace) == 0) {
        const char *face = words[1];
        auto owner = static_cast<Instance *>(target);
        if (face && *face) {
            owner->text9c = face;
            return 0;
        }
        owner->text9c.assign(fontDefaultB, 13);
        return 0;
    } else if (std::strcmp(words[0], keyRubyFontSize) == 0) {
        static_cast<Instance *>(target)->setRubySize(std::atoi(words[1]));
        return 0;
    } else if (std::strcmp(words[0], keyTextColor) == 0) {
        int blue = std::atoi(words[3]);
        int green = std::atoi(words[2]);
        int red = std::atoi(words[1]);
        auto owner = static_cast<Instance *>(target);
        owner->value78 = red;
        owner->value7c = green;
        owner->value80 = blue;
        return 0;
    } else if (std::strcmp(words[0], keyBalloon) == 0) {
        static_cast<Instance *>(target)->setBalloonStyle(words + 1);
        return 0;
    } else if (std::strcmp(words[0], keyBalloonColor) == 0) {
        int blue = std::atoi(words[3]);
        int green = std::atoi(words[2]);
        int red = std::atoi(words[1]);
        auto owner = static_cast<Instance *>(target);
        owner->value88 = red;
        if (red < 0)
            owner->value88 = 0;
        else if (red > 255)
            owner->value88 = 255;
        owner->value8c = green;
        if (green < 0)
            owner->value8c = 0;
        else if (green > 255)
            owner->value8c = 255;
        owner->value90 = blue;
        if (blue < 0)
            owner->value90 = 0;
        else if (blue > 255)
            owner->value90 = 255;
        return 0;
    } else if (std::strcmp(words[0], keyFontSpacing) == 0) {
        int vertical = std::atoi(words[2]);
        int horizontal = std::atoi(words[1]);
        auto owner = static_cast<Instance *>(target);
        owner->value94 = horizontal;
        owner->value98 = vertical;
        return 0;
    } else if (std::strcmp(words[0], keySetLocale) == 0) {
        static_cast<Instance *>(target)->setLocale(words[1]);
        return 0;
    } else if (std::strcmp(words[0], keyEnableSub) == 0) {
        bool enabled = std::strcmp(words[1], trueSub) == 0;
        static_cast<Instance *>(target)->loadLocaleTable(enabled);
        return 0;
    } else if (std::strcmp(words[0], keyAlias) == 0) {
        static_cast<Instance *>(target)->setAlias(words[1], words[2]);
        return 0;
    } else if (std::strcmp(words[0], keySetFocusOffset) == 0) {
        int fourth = std::atoi(words[4]);
        int third = std::atoi(words[3]);
        int second = std::atoi(words[2]);
        int first = std::atoi(words[1]);
        auto owner = static_cast<Instance *>(target);
        owner->focus[0].x = static_cast<float>(first);
        owner->focus[0].y = static_cast<float>(second);
        owner->focus[1].x = static_cast<float>(third);
        owner->focus[1].y = static_cast<float>(fourth);
        return 0;
    } else if (std::strcmp(words[0], keySetFocusBrightness) == 0) {
        int second = std::atoi(words[2]);
        int first = std::atoi(words[1]);
        auto owner = static_cast<Instance *>(target);
        owner->focus[0].z = static_cast<float>(first) / 100.0f;
        owner->focus[1].z = static_cast<float>(second) / 100.0f;
        return 0;
    } else if (std::strcmp(words[0], keyEnableFocusStyle) == 0) {
        bool enabled = std::strcmp(words[2], trueFocus) == 0;
        auto owner = static_cast<Instance *>(target);
        if (owner->released != 1)
            if (auto node = owner->positionFor(words[1]))
                node->smoothOffset = enabled;
        return 0;
    }
    return 1;
}

int __stdcall firstCallback(Context *context, void *arg, int *result) {
    if (!*result)
        return 1;
    void *value = context->resolve(arg);
    if (!value)
        return 1;
    CommandHandler *worker = new CommandHandler(value);
    int status = worker->compile(context, arg, result);
    worker->release();
    return status;
}
int __stdcall secondCallback(Context *context, void *arg, void *text, int rawArgs) {
    void *value = context->resolve(arg);
    if (!value)
        return 1;
    CommandHandler *worker = new CommandHandler(value);
    int status =
        worker->process(static_cast<const char *>(text), reinterpret_cast<const char *const *>(rawArgs));
    worker->release();
    return status;
}

#ifndef AVS_PLANG_LINK
extern const char lineBlank[] = "";
extern const char lineBlankB[] = "";
extern const char lineWait[] = "@";
extern const char lineClear[] = "\\@";
#endif

extern long long bufferCount;
char *allocateBuffer(unsigned);
__forceinline char *copyMessage(const char *text) {
    unsigned size = static_cast<unsigned>(std::strlen(text)) + 1;
    char *buffer = allocateBuffer(size);
    strcpy_s(buffer, size, text);
    return buffer;
}
int CommandHandler::process(const char *text, const char *const *args) {
    if (!text || !*text) {
        static_cast<Instance *>(target)->clearBalloon();
        return 0;
    }
    // As in the callback, nonempty messages require an argument array.
    if (*text == '@') {
        const char *name = text + 1;
        int result = static_cast<Instance *>(target)->focusText(name);
        if (args && args[0]) {
            const char *value = args[0];
            if (*value) {
                auto owner = static_cast<Instance *>(target);
                if (owner->released != 1) {
                    PositionNode *node = owner->positionFor(name);
                    auto label = node ? &node->text : nullptr;
                    if (node) {
                        *label = value;
                        // Finish the label update before rereading the argument array.
                        _ReadWriteBarrier();
                    }
                }
            }
        }
        if (args[0] && args[1] && *args[1])
            static_cast<Instance *>(target)->applyMessage(name, args[1], 0, 0, 0, 0);
        return result;
    }
    char *buffer = copyMessage(text);
    char *start = buffer;
    char *p = start;
    std::string value(args[0]);
    for (; *p; ++p) {
        if (*p == '@') {
            *p = 0;
            lines.push_back({start, value});
            lines.push_back({std::piecewise_construct,
                             std::forward_as_tuple(lineWait, 1u),
                             std::forward_as_tuple(lineBlank, 0u)});
            start = p + 1;
        }
        if (*p == '\\' && (p[1] == '\r' || p[1] == '\n')) {
            *p = 0;
            lines.push_back({start, value});
            lines.push_back({std::piecewise_construct,
                             std::forward_as_tuple(lineClear, 2u),
                             std::forward_as_tuple(lineBlankB, 0u)});
            if (p[1] == '\r' && p[2] == '\n')
                p += 2;
            else
                ++p;
            start = p + 1;
        }
    }
    if (*start)
        lines.push_back({start, value});
    --bufferCount;
    if (allocator)
        allocator->deallocate(buffer);
    else
        std::free(buffer);
    script->resetEvent(static_cast<Instance *>(target)->vm, 1);
    mode = 8;
    int status;
    if (execute() == 0x10f0) {
        script->schedule(static_cast<Instance *>(target)->vm, this);
        status = 0x10f0;
    } else
        status = 0;
    return status;
}

int CommandHandler::clearMessages(const char *name, int) {
    auto owner = static_cast<Instance *>(target);
    if (!owner)
        return 0x80004005;
    if (!name || !*name) {
        owner->clearBalloon();
        return 0;
    }
    auto node = owner->positionFor(name);
    if (!node)
        return 0x80004005;
    for (auto it = node->entries.begin(); it != node->entries.end(); ++it) {
        if (it->second) {
            it->second->release();
            it->second = nullptr;
            it->style.first->release();
            it->style.first = nullptr;
        }
    }
    node->entries.clear();
    return 0;
}

#ifndef AVS_PLANG_LINK
extern const char blankA[] = "";
extern const char blankB[] = "";
extern const char blankC[] = "";
#endif
__forceinline bool equals(const std::string &key, const char *text) {
    return std::_Traits_equal<std::char_traits<char>>(key.data(), key.size(), text,
                                                      std::char_traits<char>::length(text));
}

int CommandHandler::execute() {
    const int pending = 0x10f0;
    auto &v = state;
    switch (mode) {
    case 1:
        ++v.elapsed;
        if (v.duration <= 0) {
            v.node->x = v.endX;
            v.node->y = v.endY;
        } else {
            v.node->x = ((v.duration - v.elapsed) * v.startX + v.endX * v.elapsed) / v.duration;
            v.node->y = ((v.duration - v.elapsed) * v.startY + v.endY * v.elapsed) / v.duration;
        }
        if (v.elapsed >= v.duration)
            return 0;
        break;
    case 2:
        ++v.elapsed;
        if (v.duration <= 0) {
            v.node->secondX = v.endX;
            v.node->secondY = v.endY;
        } else {
            v.node->secondX = ((v.duration - v.elapsed) * v.startX + v.endX * v.elapsed) / v.duration;
            v.node->secondY = ((v.duration - v.elapsed) * v.startY + v.endY * v.elapsed) / v.duration;
        }
        if (v.elapsed >= v.duration)
            return 0;
        break;
    case 3:
        if (fade<true>())
            return 0;
        break;
    case 4:
        if (fade<false>())
            return 0;
        break;
    case 7:
        if (script->getEvent(static_cast<Instance *>(target)->vm, 1) == true)
            return 0;
        break;
    case 8: {
        // Both wait commands consume event 1. Only the escaped form also
        // clears the balloon when more lines remain.
        if (!lines.size())
            return 0;
        auto &line = lines.front();
        if (equals(line.first, "@")) {
            if (script->getEvent(static_cast<Instance *>(target)->vm, 1) == true) {
                lines.pop_front();
                if (!lines.size()) {
                    if (target)
                        static_cast<Instance *>(target)->clearBalloon();
                    return 0;
                }
                script->resetEvent(static_cast<Instance *>(target)->vm, 1);
            }
        } else if (equals(line.first, "\\@")) {
            if (script->getEvent(static_cast<Instance *>(target)->vm, 1) == true) {
                lines.pop_front();
                if (!lines.size()) {
                    if (target)
                        static_cast<Instance *>(target)->clearBalloon();
                    return 0;
                }
                script->resetEvent(static_cast<Instance *>(target)->vm, 1);
                static_cast<Instance *>(target)->clearBalloon();
            }
        } else {
            struct Args {
                const char *value, *first, *second, *third, *end;
            };
            Args args = {line.second.data(), blankA, blankB, blankC, nullptr};
            static_cast<Instance *>(target)->showMessage(line.first.data(), &args);
            lines.pop_front();
        }
        break;
    }
    default:
        return 0x80004005;
    }
    return pending;
}
#endif // command interpreter
} // namespace PLangEx
} // namespace AVS

#ifdef AVS_PLANG_LINK
#undef Instance
#endif
