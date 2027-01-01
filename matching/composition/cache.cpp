#include <algorithm>
#include <cstdio>
#include <cstring>
#include <list>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "cache.hpp"
#include "api.hpp"
#include "canvas_impl.hpp"
#include "textbox.hpp"
#include "frames.hpp"
#include "resource.hpp"

extern "C" bool enabled;
namespace AVS {
namespace Composition {
static_assert(sizeof(ApiMutex) == sizeof(std::recursive_mutex), "x86 recursive mutex size");
static_assert(alignof(ApiMutex) == alignof(std::recursive_mutex), "x86 recursive mutex alignment");
ApiMutex::ApiMutex() noexcept {
    ::new (storage) std::recursive_mutex;
}
static __forceinline std::recursive_mutex &apiLock(ApiMutex &slot) noexcept {
    return *static_cast<std::recursive_mutex *>(static_cast<void *>(slot.storage));
}
ApiMutex::~ApiMutex() noexcept {
    apiLock(*this).~recursive_mutex();
}

using CanvasPointers = std::vector<void *>;
static_assert(sizeof(CanvasPointers) == sizeof(ApiPointers), "pointer vector size");
static_assert(alignof(CanvasPointers) == alignof(ApiPointers), "pointer vector alignment");
ApiPointers::ApiPointers() noexcept {
    ::new (storage) CanvasPointers;
}
static __forceinline CanvasPointers &canvasPointers(ApiPointers &slot) noexcept {
    return *static_cast<CanvasPointers *>(static_cast<void *>(slot.storage));
}
ApiPointers::~ApiPointers() noexcept {
    canvasPointers(*this).~CanvasPointers();
}

static_assert(sizeof(SpriteMutex) == sizeof(std::mutex), "x86 sprite mutex size");
static_assert(alignof(SpriteMutex) == alignof(std::mutex), "x86 sprite mutex alignment");
SpriteMutex::SpriteMutex() noexcept {
    ::new (storage) std::mutex;
}
SpriteMutex::~SpriteMutex() noexcept {
    static_cast<std::mutex *>(static_cast<void *>(storage))->~mutex();
}

static __forceinline std::mutex &textboxLock(SpriteMutex &slot) noexcept {
    return *static_cast<std::mutex *>(static_cast<void *>(slot.storage));
}

struct GlyphOffset {
    unsigned code;
    int length;
    float x, y;
};
static_assert(sizeof(GlyphOffset) == 16, "character offset record");
using OffsetMap = std::map<unsigned, GlyphOffset>;
static_assert(sizeof(TextOffsets) == sizeof(OffsetMap), "x86 character map size");
static_assert(alignof(TextOffsets) == alignof(OffsetMap), "x86 character map alignment");
TextOffsets::TextOffsets() {
    ::new (storage) OffsetMap;
}
static __forceinline OffsetMap &offsetMap(TextOffsets &slot) noexcept {
    return *static_cast<OffsetMap *>(static_cast<void *>(slot.storage));
}
TextOffsets::~TextOffsets() noexcept {
    offsetMap(*this).~OffsetMap();
}

using GlyphQueue = std::list<TextGlyph *>;
static_assert(sizeof(TextQueue) == sizeof(GlyphQueue), "x86 text queue size");
static_assert(alignof(TextQueue) == alignof(GlyphQueue), "x86 text queue alignment");
TextQueue::TextQueue() {
    ::new (storage) GlyphQueue;
}
static __forceinline GlyphQueue &glyphs(TextQueue &queue) noexcept {
    return *static_cast<GlyphQueue *>(static_cast<void *>(queue.storage));
}
TextQueue::~TextQueue() noexcept {
    glyphs(*this).~GlyphQueue();
}

int Textbox::slot5(float, float, float, float width, float height, float) {
    const float oldWidth = state->wrapWidth;
    const float oldHeight = state->wrapHeight;
    state->wrapWidth = width;
    state->wrapHeight = height;
    state->currentWidth = state->wrapWidth;
    state->currentHeight = state->wrapHeight;
    if ((oldWidth != width || oldHeight != height) && !glyphs(state->queue).empty())
        layoutText(glyphs(state->queue).front());
    return 0;
}

int Textbox::setText(const char *value) {
    if (value && *value) {
        TextGlyph *text = parseText(value, nullptr);
        if (!text)
            return 0x80004005;
        layoutText(text);
        std::lock_guard<std::mutex> guard(textboxLock(lock));
        while (glyphs(state->queue).size() >= 2) {
            TextGlyph *old = glyphs(state->queue).front();
            glyphs(state->queue).pop_front();
            freeText(old);
        }
        glyphs(state->queue).push_back(text);
    } else {
        clearText();
    }
    return 0;
}

int Textbox::appendText(const char *value) {
    if (glyphs(state->queue).empty())
        return setText(value);
    TextGlyph *added = parseText(value, nullptr);
    if (!added)
        return 0x80004005;
    std::lock_guard<std::mutex> guard(textboxLock(lock));
    TextGlyph *first = glyphs(state->queue).back();
    TextGlyph *last = first;
    while (last) {
        if (!last->next)
            break;
        last = last->next;
    }
    if (last)
        last->next = added;
    layoutText(first);
    return 0;
}

int Textbox::clearText() {
    if (!glyphs(state->queue).empty()) {
        std::lock_guard<std::mutex> guard(textboxLock(lock));
        for (auto it = glyphs(state->queue).begin(); it != glyphs(state->queue).end(); ++it)
            freeText(*it);
        glyphs(state->queue).clear();
        state->measuredWidth = 0.0f;
        state->measuredHeight = 0.0f;
    }
    return 0;
}

extern "C" {
std::vector<Textbox *> staticPointers;
}
long long textboxCount;
__declspec(noinline) Textbox::~Textbox() {
    clearText();
    if (state) {
        if (state->shader)
            state->shader = nullptr;
        delete state;
    }
    --textboxCount;
    auto item = std::find(staticPointers.begin(), staticPointers.end(), this);
    if (item != staticPointers.end())
        staticPointers.erase(item);
}

void *CompositionAPI::getCanvas(int size) {
    auto *canvas = new CanvasAllocation(size);
    // The erased pointer remains available by reference if the vector grows.
    const auto append = [&](void *const &value) {
        std::lock_guard<std::recursive_mutex> lock(apiLock(mutex));
        canvasPointers(values).push_back(value);
    };
    auto *handle = static_cast<IUnknown *>(canvas);
    append(handle);
    return handle;
}

extern const Id resourceCacheId;
struct InitResourceCache : ResourceCache {
    volatile long references;
    InitCacheNode *head;
    std::mutex mutex;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int slot0c(void *, void *) override;
    int remove(IUnknown *, bool) override;
    int clear() override;
    CachedResource *lookup(const char *) override;
    int hold() override;
    int unhold() override;
    virtual ~InitResourceCache();
    __forceinline InitResourceCache();
};
static_assert(sizeof(InitResourceCache) == resourceCacheSize, "cache size");
__forceinline InitResourceCache::InitResourceCache() : references(1) {
    ++allocationCount;
    void *memory;
    if (allocator)
        memory = allocator->allocate(sizeof(InitCacheNode));
    else {
        memory = malloc(sizeof(InitCacheNode));
        if (!memory)
            throw std::bad_alloc();
    }
    // The original constructor requires a successful sentinel allocation.
    head = memory ? new (memory) InitCacheNode : nullptr;
    memset(head, 0, sizeof(*head));
    head->tail = head;
}
static_assert(sizeof(InitCacheNode) == 20, "cache node size");
ResourceCache *constructResourceCache(void *memory) {
    return ::new (memory) InitResourceCache;
}
int __stdcall InitResourceCache::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &resourceCacheId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall InitResourceCache::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall InitResourceCache::release() {
    long refs = _InterlockedDecrement(&references);
    if (!refs) {
        delete this;
        return 0;
    }
    return references;
}
int InitResourceCache::hold() {
    return 0x80004005;
}
int InitResourceCache::unhold() {
    return 0x80004005;
}

extern long long cacheNameCount;

extern "C" int __cdecl strcmp(const char *, const char *);
#pragma intrinsic(strcmp, strlen)
static __forceinline char *allocateResourceBuffer(unsigned bytes);
int InitResourceCache::slot0c(void *object, void *key) {
    auto *value = static_cast<CachedResource *>(object);
    if (!value)
        return 0x80070057;
    auto *name = static_cast<const char *>(key);
    if (!name || !*name)
        return 0x80070057;
    if (!head)
        return 0x80004005;
    std::lock_guard<std::mutex> guard(mutex);
    auto *existing = head->first;
    while (existing) {
        if (existing->name && !strcmp(name, existing->name))
            break;
        existing = existing->next;
    }
    if (!existing) {
        auto *node = CacheNode::create();
        if (node) {
            std::memset(node, 0, sizeof(*node));
            node->value = value;
            if (head->hold == 1)
                node->value->retain();
            char *storage = allocateResourceBuffer(static_cast<unsigned>(strlen(name)) + 1);
            node->name = storage;
            if (storage) {
                while ((*storage++ = *name++) != 0) {
                }
                // The first link occupies the same slot in the sentinel and in each node.
                std::memcpy(head->tail, &node, sizeof(node));
                head->tail = node;
                return 0;
            }
            --cacheAllocationCount;
            delete node;
        }
    }
    return 0x80004005;
}
CachedResource *InitResourceCache::lookup(const char *name) {
    if (!enabled)
        return nullptr;
    std::lock_guard<std::mutex> guard(mutex);
    for (CacheNode *node = head->first; node; node = node->next) {
        if (node->name && !strcmp(name, node->name)) {
            node->value->retain();
            return node->value;
        }
    }
    return nullptr;
}
int InitResourceCache::clear() {
    std::lock_guard<std::mutex> guard(mutex);
    CacheNode *node = head->first;
    while (node) {
        CacheNode *next = node->next;
        if (head->hold == 1) {
            node->value->release();
            node->value = nullptr;
        }
        if (node->name) {
            --cacheNameCount;
            if (allocator)
                allocator->deallocate(const_cast<char *>(node->name));
            else
                free(const_cast<char *>(node->name));
            node->name = nullptr;
        }
        --cacheAllocationCount;
        delete node;
        node = next;
    }
    head->hold = 0;
    head->first = nullptr;
    head->tail = head;
    return 0;
}
InitResourceCache::~InitResourceCache() {
    {
        std::lock_guard<std::mutex> guard(mutex);
        CacheNode *node = head->first;
        while (node) {
            CacheNode *next = node->next;
            if (head->hold == 1) {
                node->value->release();
                node->value = nullptr;
            }
            if (node->name) {
                --cacheNameCount;
                if (allocator)
                    allocator->deallocate(const_cast<char *>(node->name));
                else
                    free(const_cast<char *>(node->name));
                node->name = nullptr;
            }
            --cacheAllocationCount;
            delete node;
            node = next;
        }
        head->hold = 0;
        head->first = nullptr;
        head->tail = head;
    }
    InitCacheNode *node = head;
    if (node) {
        --cacheAllocationCount;
        if (node->nil) {
            --cacheNameCount;
            if (allocator)
                allocator->deallocate(node->nil);
            else
                free(node->nil);
            node->nil = nullptr;
        }
        delete node;
    }
}
int InitResourceCache::remove(IUnknown *value, bool skipRelease) {
    std::lock_guard<std::mutex> guard(mutex);
    // Both the sentinel and each real node start with a CacheNode pointer.
    void *previous = head;
    CacheNode *node = head->first;
    while (node) {
        CacheNode *next = node->next;
        if (node->value == value) {
            std::memcpy(previous, &next, sizeof(next));
            if (head->hold == 1) {
                if (!skipRelease)
                    node->value->release();
                node->value = nullptr;
            }
            if (node->name) {
                --cacheNameCount;
                if (allocator)
                    allocator->deallocate(const_cast<char *>(node->name));
                else
                    free(const_cast<char *>(node->name));
                node->name = nullptr;
            }
            --cacheAllocationCount;
            delete node;
            if (head->tail == node)
                head->tail = previous;
        } else
            previous = node;
        node = next;
    }
    return 0;
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
extern const Id timeLineId = {{0x5488a85c, 0x486d785d, 0x6e4714b2, 0x3e6aa68e}};
// Slots without a definition here are resolved only in the probe support unit.
struct TimeLine : KeyframeCollection {
    struct Frame : KeyframeValue {};
    struct State : IndexedScriptTarget {};
    volatile long references;
    std::vector<Frame> frames;
    std::vector<State> data;
    int time;
    bool loop;
    unsigned char pad[3];
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int clear() override;
    int slot04(void *) override;
    int slot05(const char *) override;
    int getTime() override;
    int setTime(int) override;
    int frameCount() override;
    int findFrame(int) override;
    int getFrame(int, KeyframeValue **) override;
    int copyFrame(int, IndexedScriptTarget **) override;
    int setLoop(bool) override;
    bool getLoop() override;
    int slot14(int, int) override;
    int slot15(int) override;
    int insertFrame(IUnknown *, int, bool) override;
    virtual __forceinline ~TimeLine();
    __forceinline void releaseFrames();
    TimeLine();
    static void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto *memory = malloc(size))
            return memory;
        throw std::bad_alloc();
    }
};
TimeLine::TimeLine() : references(1) {
    loop = false;
    time = 0;
}
void *CompositionAPI::slot34() {
    return static_cast<KeyframeCollection *>(new TimeLine);
}
static_assert(sizeof(TimeLine::Frame) == 12, "timeline frame");
static_assert(sizeof(TimeLine::State) == 0x190, "timeline state");
static_assert(sizeof(TimeLine) == 0x28, "timeline layout");
int TimeLine::findFrame(int value) {
    const Frame *entries = frames.data();
    int count = TimeLine::frameCount();
    if (!count)
        return -1;
    int offset = 0;
    if (!loop && value >= time)
        return count - 1;
    if (time > 0)
        offset = value % time + 1;
    int index = 0;
    while (offset > entries[index].duration) {
        offset -= entries[index].duration;
        index = (static_cast<unsigned>(index) + 1) % static_cast<unsigned>(count);
    }
    return index;
}

unsigned __stdcall TimeLine::retain() {
    unsigned n = _InterlockedIncrement(&references);
    return n - 1;
}
} // namespace Composition
} // namespace AVS
#if defined(_MSC_VER) && !defined(__clang__)
template __declspec(noinline) void std::vector<AVS::Composition::TimeLine::State>::resize(unsigned);
// The frame insertion paths at 0x13439 and 0x136c0 grow the state vector by one entry.
template void std::vector<AVS::Composition::TimeLine::State>::push_back(
    const AVS::Composition::TimeLine::State &);
template __forceinline void std::vector<AVS::Composition::TimeLine::State>::_Tidy() noexcept;
template __forceinline void std::vector<AVS::Composition::TimeLine::State>::_Change_array(
    AVS::Composition::TimeLine::State *const, unsigned, unsigned);
template __forceinline void std::vector<AVS::Composition::TimeLine::Frame>::_Tidy() noexcept;
template __forceinline std::vector<AVS::Composition::TimeLine::State>::~vector();
template __forceinline std::vector<AVS::Composition::TimeLine::Frame>::~vector();
#endif
namespace AVS {
namespace Composition {
__forceinline void TimeLine::releaseFrames() {
    for (auto p = frames.begin(); p != frames.end(); ++p) {
        if (p->object) {
            p->object->release();
            p->object = 0;
        }
    }
    frames.clear();
}
__forceinline TimeLine::~TimeLine() { releaseFrames(); }
int TimeLine::copyFrame(int index, IndexedScriptTarget **out) {
    if (!out)
        return 0x80070057;
    int count = static_cast<int>(data.size());
    if (count == 0)
        return 0x80004005;
    State *value;
    if (index >= 0 && index < count) {
        value = &data[index];
        if (!value->useLocal) {
            *value = data[0];
            data[index].useLocal = 1;
            *out = &data[index];
            return 0;
        }
    } else {
        value = data.data();
    }
    *out = value;
    return 0;
}
int TimeLine::insertFrame(IUnknown *object, int duration, bool extend) {
    Frame item;
    item.duration = duration;
    item.timestamp = time;
    if (TimeLine::frameCount() == 0)
        time = duration;
    else
        time += duration;
    item.object = object;
    if (object)
        object->retain();
    frames.push_back(item);
    if (extend == true) {
        unsigned count = frames.size();
        unsigned start = data.size();
        if (start < count) {
            data.resize(count);
            for (; start < data.size(); ++start) {
                std::memset(&data[start], 0, sizeof(State));
                if (!start)
                    data[start].useLocal = 1;
            }
        }
    }
    // The stored frame keeps the old timestamp. The final increment also runs without state growth.
    time += duration;
    return 0;
}

int __stdcall TimeLine::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &timeLineId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall TimeLine::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
int TimeLine::clear() {
    releaseFrames();
    data.clear();
    loop = false;
    time = 0;
    return 0;
}
int TimeLine::getTime() { return time; }
int TimeLine::frameCount() { return static_cast<int>(frames.size()); }
int TimeLine::setTime(int value) {
    if (value < 0)
        return 0x80004005;
    time = value;
    for (int i = 0; i < TimeLine::frameCount() - 1; ++i)
        frames[i].duration = frames[i + 1].timestamp - frames[i].timestamp;
    if (TimeLine::frameCount() == 0) {
        insertFrame(0, value, true);
        return 0;
    }
    frames.back().duration = value - frames.back().timestamp;
    return 0;
}
int TimeLine::getFrame(int index, KeyframeValue **out) {
    if (index < 0)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    int count = TimeLine::frameCount();
    if (count == 0)
        return 0x80004005;
    Frame *p = frames.data();
    if (index < count)
        p += index;
    *out = p;
    return 0;
}
int TimeLine::setLoop(bool value) {
    loop = value;
    return 0;
}
bool TimeLine::getLoop() { return loop; }
} // namespace Composition
} // namespace AVS

// The map stores pairs of a name and an interface pointer.
#if defined(_MSC_VER) && !defined(__clang__)
using MapEntry = std::pair<std::string, void *>;
using NameTable = std::map<std::string, void *>;
using NameTreeValue = std::_Tree_val<std::_Tree_simple_types<NameTable::value_type>>;
template __declspec(noinline) void *&NameTable::operator[](std::string &&);
template __declspec(noinline) bool std::less<std::string>::operator()(const std::string &, const std::string &) const;
template __declspec(noinline) NameTreeValue::_Nodeptr NameTreeValue::_Insert_node(
    std::_Tree_id<NameTreeValue::_Nodeptr>, NameTreeValue::_Nodeptr) noexcept;
template NameTreeValue::_Nodeptr NameTreeValue::_Extract(
    NameTreeValue::_Unchecked_const_iterator) noexcept;
template void std::vector<MapEntry>::push_back(const MapEntry &);
template __declspec(noinline) void std::_Destroy_range<std::allocator<MapEntry>>(
    MapEntry *, MapEntry *const, std::allocator<MapEntry> &) noexcept;
template __declspec(noinline) void std::_Default_allocator_traits<std::allocator<MapEntry>>::construct<MapEntry, const MapEntry &>(
    std::allocator<MapEntry> &, MapEntry *, const MapEntry &);
// The x86 string constructor calls the out-of-line counted assign overload.
template __declspec(noinline) std::string &std::string::assign(const char *const, std::string::size_type);
template __declspec(noinline) std::string &std::string::append(const char *const, std::string::size_type);
#endif

namespace AVS {
namespace Composition {
using NameTable = std::map<std::string, void *>;
static_assert(sizeof(NameTable) == sizeof(ApiTree), "x86 name tree");
static_assert(alignof(NameTable) == alignof(ApiTree), "x86 name alignment");
// MSVC emits both dynamic initialization and atexit registration for this object.
extern "C" {
NameTable staticTreeD;
}
static inline NameTable &nameTable(ApiTree &tree) noexcept {
    return *reinterpret_cast<NameTable *>(tree.storage);
}
ApiTree::ApiTree() {
    ::new (storage) NameTable;
}
ApiTree::~ApiTree() noexcept {
    nameTable(*this).~NameTable();
}

static_assert(sizeof(NameTable::value_type) == sizeof(KeyValue), "x86 name entry");
#pragma intrinsic(strlen)
int CompositionAPI::slot0c(const char *name, void *value) {
    {
        std::string key(name);
        auto &names = nameTable(tree);
        names[std::move(key)] = value;
    }
    int length = static_cast<int>(strlen(name));
    if (length > map.longest)
        map.longest = length;
    return 0;
}
using MapEntries = std::vector<std::pair<std::string, void *>>;
static_assert(sizeof(MapEntries) == sizeof(Map::entriesStorage), "x86 name vector representation");
static_assert(alignof(MapEntries) == alignof(Map), "x86 name vector alignment");
static_assert(sizeof(MapEntries::value_type) == sizeof(KeyValue), "x86 name entry");
static inline MapEntries &mapEntries(Map &map) noexcept {
    return *reinterpret_cast<MapEntries *>(map.entriesStorage);
}
Map::Map() noexcept {
    ::new (entriesStorage) MapEntries;
}
Map::~Map() noexcept {
    mapEntries(*this).~MapEntries();
}
int CompositionAPI::slot10(const char *name, void *value) {
    MapEntries::value_type entry(name, value);
    mapEntries(map).push_back(entry);
    return 0;
}

struct ResourceFile : IUnknown {
    virtual void read(char *, int) = 0;
    virtual void reserved10() = 0;
    virtual void reserved14() = 0;
    virtual void close() = 0;
    // The same file-service IID and +0x1c method are used by transcoder_icu.
    virtual unsigned long long size() = 0;
};
struct ResourceFileService : IUnknown {
    virtual void reserved0c() = 0;
    virtual ResourceFile *open(const char *, unsigned) = 0;
};

extern "C" __declspec(dllimport) unsigned __stdcall timeGetTime();
#pragma intrinsic(memcmp, strcmp, strlen)
extern IUnknown *fileService;
extern ResourceCache *resourceCache;
extern Logger *logger;
using Decoder = int (__cdecl *)(const char *, int, const char *, IUnknown **);
extern const char prefixFormatName[] = "composition";
extern const char prefixFormat[] = "%s: load -> %s (%dms)";
extern const char suffixDot[] = ".";
extern const char suffixFormatName[] = "composition";
extern const char suffixFormat[] = "%s: load -> %s (%dms)";
extern const char loadFailureName[] = "composition";
extern const char loadFailureFormat[] = "%s: load failed -> %s";
extern const char memoryImageDecoderPath[] = "";
extern const char memoryImageDataPath[] = "##on memory image data##";
extern const char memoryImageLogName[] = "composition";
extern const char memoryImageLogFormat[] = "%s: load -> %s (%dms)";

__declspec(nothrow) __forceinline void releaseResourceBuffer(char *data) {
    if (data) {
        --cacheNameCount;
        if (allocator)
            static_cast<AllocationService *>(allocator)->deallocate(data);
        else
            free(data);
    }
}
struct ResourceBuffer {
    char *data;

    explicit ResourceBuffer(char *source) noexcept : data(source) {}
    ~ResourceBuffer() noexcept {
        releaseResourceBuffer(data);
    }
};

static __forceinline char *allocateResourceBuffer(unsigned bytes) {
    ++cacheNameCount;
    if (allocator)
        return static_cast<char *>(allocator->allocate(bytes));
    if (auto *buffer = static_cast<char *>(malloc(bytes)))
        return buffer;
    throw std::bad_alloc();
}

IUnknown *CompositionAPI::getResource(const char *path) {
    const unsigned start = timeGetTime();
    if (enabled == 1 && resourceCache) {
        if (auto *cached = resourceCache->lookup(path))
            return cached;
    }
    auto *file = static_cast<ResourceFileService *>(fileService)->open(path, 0);
    if (!file)
        return nullptr;
    const int size = static_cast<int>(file->size());
    auto *data = allocateResourceBuffer(size + 1u + map.longest);
    ResourceBuffer buffer(data);
    if (!data) {
        file->release();
        return nullptr;
    }
    memset(data, 0, size + 1u + map.longest);
    file->read(data, size);
    file->release();

    auto &decoders = nameTable(tree);
    for (auto it = decoders.begin(); it != decoders.end(); ++it) {
        if (size >= static_cast<int>(it->first.size())
            && !memcmp(data, it->first.data(), it->first.size())) {
            IUnknown *result = nullptr;
            const int status = reinterpret_cast<Decoder>(it->second)(data, size, path, &result);
            if (result) {
                if (status >= 0) {
                    logger->debug(prefixFormat, prefixFormatName, path, timeGetTime() - start);
                    return result;
                }
                result->release();
            }
        }
    }

    const unsigned length = strlen(path);
    auto &entries = mapEntries(map);
    for (auto decoder = entries.begin(); decoder != entries.end(); ++decoder) {
        char suffix[260] = {};
        {
            std::string prefix(suffixDot, 1);
            std::string text(std::move(prefix.append(decoder->first.data(), decoder->first.size())));
            strcpy_s(suffix, sizeof(suffix), text.c_str());
        }
        const unsigned suffixLength = strlen(suffix);
        if (length >= suffixLength && !strcmp(path + length - suffixLength, suffix)) {
            IUnknown *result = nullptr;
            const int status = reinterpret_cast<Decoder>(decoder->second)(data, size, path, &result);
            if (result) {
                if (status >= 0) {
                    logger->debug(suffixFormat, suffixFormatName, path, timeGetTime() - start);
                    return result;
                }
                result->release();
            }
        }
    }
    logger->warn(loadFailureFormat, loadFailureName, path);
    return nullptr;
}

void *CompositionAPI::slot24(void *dataValue, void *sizeValue) {
    const unsigned start = timeGetTime();
    const char *data = static_cast<const char *>(dataValue);
    const int size = static_cast<int>(reinterpret_cast<unsigned>(sizeValue));
    auto &decoders = nameTable(tree);
    for (auto it = decoders.begin(); it != decoders.end(); ++it) {
        if (size >= static_cast<int>(it->first.size())
            && !memcmp(data, it->first.data(), it->first.size())) {
            IUnknown *result = nullptr;
            const int status = reinterpret_cast<Decoder>(it->second)(
                data, size, memoryImageDecoderPath, &result);
            if (result) {
                if (status >= 0) {
                    logger->info(memoryImageLogFormat, memoryImageLogName, memoryImageDataPath,
                                  timeGetTime() - start);
                    return result;
                }
                result->release();
            }
        }
    }
    return nullptr;
}
} // namespace Composition
} // namespace AVS

extern "C" void __cdecl formatIndexError(char *message, const char *format, const char *key) {
    std::sprintf(message, format, key);
}

extern "C" void __cdecl formatFrameIndexError(char *message, const char *format, int index) {
    std::sprintf(message, format, index);
}

namespace AVS {
namespace Composition {
// As in the Sprite reader, the caller supplies a complete serialized record.
int Resource::slot15(const void *in) {
    const auto *bytes = static_cast<const unsigned char *>(in);
    if (!bytes)
        return 0x80070057;
    constexpr unsigned headerSize = sizeof(unsigned) + sizeof(Id);
    if (bytes[headerSize + 4] <= 1 && bytes[headerSize + 5] == 0) {
        const auto *name = reinterpret_cast<const char *>(bytes + headerSize + sizeof(ResourceData::Record));
        auto *file = static_cast<ResourceFileService *>(fileService)->open(name, 0);
        if (!file)
            return 0x80004005;
        const int size = static_cast<int>(file->size());
        char *data = allocateResourceBuffer(size);
        if (data) {
            file->read(data, size);
            file->close();
            file->release();
            state->loading = 1;
            if (loadBitmapData(data, size, name) < 0) {
                releaseResourceBuffer(data);
                return 0x80004005;
            }
            releaseResourceBuffer(data);
            return 0;
        } else {
            file->close();
            file->release();
        }
    }
    return 0x80004005;
}

int FrameSet::slot15(const void *in) {
    if (!in)
        return 0x80070057;
    // A complete serialized record contains a 20-byte outer header, the
    // 12-byte frame-set header and a terminated name.
    const auto *header = static_cast<const unsigned char *>(in) + sizeof(unsigned) + sizeof(Id);
    auto *name = reinterpret_cast<const char *>(header + 12);
    if (header[4] > 1 || header[5] != 0)
        return 0x80004005;
    auto *file = static_cast<ResourceFileService *>(fileService)->open(name, 0);
    if (!file)
        return 0x80004005;
    int size = static_cast<int>(file->size());
    auto *data = allocateResourceBuffer(size);
    ResourceBuffer buffer(data);
    if (!data) {
        file->close();
        file->release();
        return 0x80004005;
    }
    file->read(data, size);
    file->close();
    file->release();
    if (loadGifData(data, size, name) < 0)
        return 0x80004005;
    return 0;
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
static __forceinline int loadFrameSetFile(FrameSet *value, const char *name) {
    auto *file = static_cast<ResourceFileService *>(fileService)->open(name, 0);
    if (!file)
        return 0x80004005;
    const int size = static_cast<int>(file->size());
    auto *data = allocateResourceBuffer(size + 1u);
    ResourceBuffer buffer(data);
    if (!data) {
        file->release();
        return 0x80004005;
    }
    memset(data, 0, size + 1u);
    file->read(data, size);
    file->release();
    return value->loadGifData(data, size, name);
}
// The caller at 0x9879 supplies an entire serialized record. This path
// requires the host allocator to supply storage for the new frame set.
IUnknown *__fastcall readFrameSet(const void *in) {
    if (!in)
        return nullptr;
    const auto *header = static_cast<const unsigned char *>(in) + sizeof(unsigned) + sizeof(Id);
    const auto *name = reinterpret_cast<const char *>(header + 12);
    if (header[4] > 1 || header[5] != 0)
        return nullptr;
    if (resourceCache) {
        if (auto *cached = resourceCache->lookup(name))
            return cached;
    }
    auto *value = new FrameSet;
    value->loaded = 0;
    if (loadFrameSetFile(value, name) >= 0)
        return value;
    value->release();
    return nullptr;
}
} // namespace Composition
} // namespace AVS

extern "C" volatile long statTotal, statActive, statFinished;
namespace AVS {
namespace Composition {
#include "sprite.hpp"
extern CompositionAPI *instance;
extern IUnknown *syncService, *service84, *service74;
extern bool g_framesetCombine;
extern const Id frameResourceId;
extern "C" const char gifTimeLineSuffix[] = ".timeline";
extern "C" const char gifIniSuffix[] = ".ini";
extern "C" const Id gifDotId = {{0x0d8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
extern "C" const Id gifSpriteId = {{0x7b0724c1, 0x4f69d3f6, 0x7db77aa2, 0x08d77db0}};

namespace Gif {
extern "C" Animation *__fastcall gifOpen(const Byte *, unsigned);
extern "C" int __cdecl gifDecode(Animation *, Byte *, Byte);
extern "C" int __fastcall gifNextImage(Animation *);
extern "C" int __fastcall gifClose(File *, int *);
extern "C" volatile long gifCount;

// 0xd45f allocates the job as an object. The worker at 0xe03a returns
// its trivial storage through the buffer path, including that counter.
struct Job {
    static void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto *storage = malloc(size))
            return storage;
        throw std::bad_alloc();
    }
    char *bytes;
    int length;
    FrameSetState *state;
    char name[520];
    bool combine;
    unsigned char *loaded;
};
static_assert(sizeof(Job) == 0x21c, "GIF load job");
void __stdcall gifWorker(Job *);
extern "C" void __stdcall gifCallback(Job *job) {
    gifWorker(job);
}
struct Queue : IUnknown {
    virtual void slot3() = 0;
    virtual void submit(void (__stdcall *)(Job *), Job *) = 0;
};
}

// Valid callers supply a complete GIF, a name fitting the job, the
// queried services, and storage for all objects. FrameSet, state and
// loaded must outlive the submitted job. The original descriptor walk
// keeps its own open animation separate from the worker's copy.
__declspec(noinline) int FrameSet::loadGifData(const char *data, int length, const char *path) {
    if (!state || !state->frames)
        return 0x80004005;
    strcpy_s(state->name, sizeof(state->name), path);
    auto *job = new Gif::Job;
    job->length = length;
    job->bytes = allocateResourceBuffer(length);
    std::memmove(job->bytes, data, length);
    job->state = state;
    job->combine = g_framesetCombine;
    job->loaded = &loaded;
    strcpy_s(job->name, sizeof(job->name), path);
    state->frames->clear();
    if (state->frames->slot04(const_cast<char *>((std::string(path) + gifTimeLineSuffix).c_str())) < 0) {
        if (state->frames->slot04(const_cast<char *>((std::string(path) + gifIniSuffix).c_str())) < 0)
            active = 1;
    }
    auto *gif = Gif::gifOpen(reinterpret_cast<const Gif::Byte *>(data), length);
    int time = 0;
    if (gif) {
        do {
            if (!time)
                state->frames->setLoop(gif->loop != 0);
            Gif::gifDecode(gif, nullptr, 1);
            void *service = nullptr;
            if (syncService->query(gifDotId, &service) >= 0) {
                auto *source = static_cast<IUnknown *>(instance->slot28(
                    const_cast<Id *>(&frameResourceId), static_cast<ResourceSource *>(service74),
                    const_cast<char *>(path)));
                void *object = nullptr;
                if (source->query(frameResourceId, &object) >= 0) {
                    auto *resource = static_cast<Resource *>(object);
                    resource->slot23(path);
                    static_cast<Resource *>(object)->release();
                    object = nullptr;
                }
                IndexedScriptTarget *offset = nullptr;
                state->frames->copyFrame(state->frames->frameCount(), &offset);
                auto *sprite = static_cast<IUnknown *>(instance->createSprite(source, 0, 0,
                    static_cast<float>(gif->width), static_cast<float>(gif->height), 0, 0));
                int millis = gif->delay * 10;
                int duration = millis * 60 / 1000;
                duration += millis != duration * 1000 / 60;
                state->frames->slot14(time, duration);
                KeyframeValue *record = nullptr;
                if (state->frames->getFrame(state->frames->findFrame(time), &record) >= 0 &&
                    record->timestamp == time) {
                    record->object = sprite;
                    sprite->retain();
                }
                time += duration;
                sprite->release();
                source->release();
                static_cast<DotService *>(service)->release();
            }
        } while (Gif::gifNextImage(gif) >= 0);
    }
    state->frames->setTime(time);
    if (resourceCache)
        resourceCache->slot0c(static_cast<CachedResource *>(this), const_cast<char *>(path));
    if (!service84) {
        Gif::gifWorker(job);
    } else {
        static_cast<Gif::Queue *>(service84)->submit(Gif::gifCallback, job);
        _InterlockedIncrement(&statTotal);
        _InterlockedIncrement(&statActive);
    }
    return 0;
}
namespace Gif {
static __forceinline void freeGifStorage(void *ptr) {
    --cacheNameCount;
    if (allocator)
        allocator->deallocate(ptr);
    else
        free(ptr);
}
static __forceinline ResourceSource *newSurface() {
    void *service = nullptr;
    if (syncService->query(gifDotId, &service) < 0)
        return nullptr;
    auto *factory = static_cast<DotService *>(service);
    auto *surface = factory->getFactory();
    factory->release();
    return surface;
}
static __forceinline void useSurface(KeyframeValue *key, ResourceSource *surface,
                                      FrameSetState *state, Animation *gif, int y) {
    void *result = nullptr;
    if (key->object && key->object->query(gifSpriteId, &result) >= 0) {
        auto *sprite = static_cast<Sprite *>(result);
        auto *resource = static_cast<IUnknown *>(instance->slot28(
            const_cast<Id *>(&frameResourceId), surface, state->name));
        sprite->initialize(resource, 0, static_cast<float>(y), static_cast<float>(gif->width),
            static_cast<float>(gif->height), 0, 0);
        sprite->release();
        resource->release();
    }
}
// As in the image, this requires valid key records and a surface from
// getFactory. Each read must fit the allocated GIF buffer. In particular
// the combined path clamps pitch to the byte count of a whole frame.
// All byte counts, row offsets and timestamps must be representable.
__declspec(noinline) void __stdcall gifWorker(Job *job) {
    FrameSetState *state = job->state;
    KeyframeCollection *frames = state->frames;
    auto *gif = gifOpen(reinterpret_cast<const Byte *>(job->bytes), job->length);
    std::vector<void *> pixels;
    int n = 0;
    if (gif) {
        while (gif && n < frames->frameCount()) {
            state->frames->setLoop(gif->loop != 0);
            void *const buffer = allocateResourceBuffer(gif->width * static_cast<unsigned>(gif->height) * 4 + 2048);
            pixels.push_back(buffer);
            gifDecode(gif, static_cast<Byte *>(buffer), 0);
            auto *current = gif;
            gif = gifNextImage(gif) >= 0 ? gif : nullptr;
            if (!gif)
                gif = current;
            ++n;
        }
        int i = 0;
        if (!job->combine) {
            frames->frameCount();
            for (void *&buffer : pixels) {
                KeyframeValue *key = nullptr;
                frames->getFrame(i, &key);
                auto *surface = newSurface();
                if (i >= frames->frameCount())
                    break;
                int *storage = nullptr;
                int pitch = 0;
                if (surface->initialize(gif->width, gif->height, 20, 40, 0, 1, job->name) >= 0 &&
                    surface->create(&storage, 0, 0, 0, &pitch) >= 0) {
                    unsigned count = (std::min)(static_cast<unsigned>(pitch), gif->width * 4u);
                    unsigned offset = 0;
                    for (int row = 0; row < gif->height; ++row) {
                        std::memmove(reinterpret_cast<Byte *>(storage) + row * pitch,
                            static_cast<Byte *>(buffer) + offset, count);
                        offset += count;
                    }
                    freeGifStorage(buffer);
                    surface->finish();
                    useSurface(key, surface, state, gif, 0);
                }
                surface->release();
                ++i;
            }
        } else {
            auto *surface = newSurface();
            int *storage = nullptr;
            int pitch = 0;
            frames->frameCount();
            if (surface->initialize(gif->width, gif->height * pixels.size(), 20, 40, 0, 1, job->name) >= 0 &&
                surface->create(&storage, 0, 0, 0, &pitch) >= 0) {
                unsigned count = (std::min)(static_cast<unsigned>(pitch), gif->width * 4u * gif->height);
                int row = 0;
                for (void *&buffer : pixels) {
                    KeyframeValue *key = nullptr;
                    frames->getFrame(i, &key);
                    unsigned offset = 0;
                    for (int line = 0; line < gif->height; ++line) {
                        std::memmove(reinterpret_cast<Byte *>(storage) + row++ * pitch,
                            static_cast<Byte *>(buffer) + offset, count);
                        offset += count;
                    }
                    useSurface(key, surface, state, gif, gif->height * i);
                    freeGifStorage(buffer);
                    ++i;
                }
                surface->finish();
            }
            surface->release();
        }
        gifClose(gif->file, &gif->error);
        delete gif;
        _InterlockedDecrement(&gifCount);
    }
    *job->loaded = 1;
    if (job->bytes)
        freeGifStorage(job->bytes);
    job->~Job();
    freeGifStorage(job);
    _InterlockedDecrement(&statActive);
    _InterlockedIncrement(&statFinished);
}
} // namespace Gif
} // namespace Composition
} // namespace AVS
