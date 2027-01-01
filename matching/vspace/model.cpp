#include "avs_abi.hpp"
#include "ranges.hpp"
extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
extern "C" void *__cdecl memset(void *, int, unsigned);
#pragma intrinsic(memset)
extern const char badArrayLength[] = "bad array new length";
namespace std {

class bad_array_new_length : public bad_alloc {
  public:
    __declspec(noinline) bad_array_new_length() noexcept : bad_alloc(badArrayLength) {}
    bad_array_new_length(const bad_array_new_length &other) noexcept : bad_alloc(other) {}
};
__declspec(noinline) __declspec(noreturn) void _Throw_bad_array_new_length() {
    throw bad_array_new_length();
}
} // namespace std

extern "C" unsigned long long printfFlags;
extern "C" __declspec(noinline) inline unsigned long long *__cdecl __local_stdio_printf_options() {
    return &printfFlags;
}
extern "C" int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *, void *,
                                               char *);
// x86 cdecl places the variable arguments after the last pointer-sized parameter.
extern "C" int __cdecl formatText(char *out, const char *format, ...) {
    int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, out, ~0u, format, nullptr,
                                         reinterpret_cast<char *>(&format) + sizeof(format));
    return result < 0 ? -1 : result;
}

extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
extern const char vectorTooLong[] = "vector too long";
// MSVC x86 large blocks reserve one native pointer followed by alignment slack.
namespace {
constexpr unsigned largeAllocation = 4096;
constexpr unsigned blockAlignment = 32;
constexpr unsigned blockOverhead = sizeof(void *) + blockAlignment - 1;
}
namespace std {
__declspec(noreturn) void __cdecl _Xlength_error(const char *);
__declspec(noinline) __declspec(noreturn) void failVector() {
    _Xlength_error(vectorTooLong);
}

struct _Default_allocate_traits;
template <unsigned Alignment, int = 0> inline void _Deallocate(void *data, unsigned bytes) {
    if (bytes >= largeAllocation) {
        bytes += blockOverhead;
        void *base = static_cast<void **>(data)[-1];
        const unsigned offset = reinterpret_cast<unsigned>(data) - reinterpret_cast<unsigned>(base);
        if (offset < sizeof(void *) || offset > blockOverhead)
            _invalid_parameter_noinfo_noreturn();
        data = base;
    }
    ::operator delete(data, bytes);
}
template <unsigned Alignment, class Traits = _Default_allocate_traits, int = 0>
__declspec(noinline) void *__fastcall _Allocate(unsigned size) {
    if (size >= largeAllocation) {
        unsigned expanded = size + blockOverhead;
        if (expanded <= size)
            std::_Throw_bad_array_new_length();
        void *data = allocateStorage(expanded);
        if (!data)
            _invalid_parameter_noinfo_noreturn();
        const unsigned address = reinterpret_cast<unsigned>(data);
        const unsigned aligned = (address + blockOverhead) & ~(blockAlignment - 1);
        auto *buffer = reinterpret_cast<void **>(aligned);
        buffer[-1] = data;
        return buffer;
    }
    return size ? allocateStorage(size) : nullptr;
}
} // namespace std

extern long long bufferAllocationCount;
namespace AVS {
namespace VSpace {
constexpr int invalidArgument = 0x80070057;
constexpr int failure = 0x80004005;
constexpr int noInterface = 0x80004002;
constexpr unsigned maxChildren = 16;

struct Parent {
    char pad[16];
    int count;
};
struct Node {
    void *owner;
    int x, y, z;
    Node *next, *previous;
    char pad18[0x10];
    bool offscreen;
    char pad29[3];
    int count, unused;
    Parent *parent;
    int generation, pad3c;
};
using Bucket = Node;
static_assert(sizeof(Node) == 64, "node stride");

// Interleave the two grid coordinates to form a quadtree cell index.
using CellIndex = unsigned long long;
inline CellIndex splitBits(CellIndex v) {
    v = (v | (v << 8)) & 0x00ff00ff00ff00ffULL;
    v = (v | (v << 4)) & 0x0f0f0f0f0f0f0f0fULL;
    v = (v | (v << 2)) & 0x3333333333333333ULL;
    v = (v | (v << 1)) & 0x5555555555555555ULL;
    return v;
}
extern "C" __declspec(noinline) CellIndex __stdcall mortonIndex(CellIndex x, CellIndex y) {
    return splitBits(x) | (splitBits(y) << 1);
}

#pragma pack(push, 4)
class QuadTree {
  public:
    __declspec(noinline) virtual ~QuadTree();
    int resize(int, int, int, int);
    unsigned field04, w, h, level, flags, span, capacity;
    int left, top, width, height;
    Bucket *nodes;
    __declspec(noinline) int detach(Node *);
    unsigned field34, first, last, offsets[24], live, fielda4;
    unsigned long long changes;
    void *entries;
    unsigned count;
    QuadTree() {
        w = 0;
        h = 0;
        capacity = 256;
        level = 0;
        flags = 0;
        span = 0;
        nodes = nullptr;
        first = 0;
        last = 0;
        live = 0;
        entries = nullptr;
        left = 0;
        top = 0;
        width = 1920;
        height = 1080;
        changes = 0;
        resize(1024, 1024, 6, 0);
    }
};
#pragma pack(pop)
static_assert(sizeof(QuadTree) == 0xb8, "quad tree storage");
inline void releaseTreeBuffer(void *address) {
    if (address) {
        --bufferAllocationCount;
        // Preserve the potentially throwing declaration at this call site (x86 EH).
        AllocationService *service = allocator;
        if (service)
            service->deallocate(address);
        else
            free(address);
    }
}

QuadTree::~QuadTree() {
    releaseTreeBuffer(nodes);
    releaseTreeBuffer(entries);
}
} // namespace VSpace
} // namespace AVS

void *operator new[](unsigned size) {
    ++bufferAllocationCount;
    if (allocator)
        return allocator->allocate(size);
    if (auto result = malloc(size))
        return result;
    throw std::bad_alloc();
}

void *operator new(unsigned size) {
    return allocateStorage(size);
}
namespace AVS {
namespace VSpace {
int QuadTree::detach(Node *node) {
    if (!node)
        return failure;
    const int x = node->x;
    if (x != -1) {
        Bucket *bucket = &nodes[offsets[x] + node->y];
        if (bucket->count) {
            if (bucket->parent)
                --bucket->parent->count;
            bucket->count = 0;
            bucket->unused = 0;
        }
        Node *previous = node->previous;
        Node *next = node->next;
        if (previous)
            previous->next = next;
        if (next)
            next->previous = previous;
        node->previous = nullptr;
        node->next = nullptr;
        node->x = -1;
        node->y = -1;
        node->z = -1;
        ++changes;
    }
    return 0;
}

extern const Id vspaceId;
class VSpace;

struct Entity;
extern int entityCount;
struct EntityIterator {
    Entity **ptr;
    Entity *&operator*() const {
        return *ptr;
    }
    EntityIterator &operator++() {
        ++ptr;
        return *this;
    }
    bool operator!=(const EntityIterator &other) const {
        return ptr != other.ptr;
    }
};
struct EntityList {
    EntityList() : first(nullptr), last(nullptr), limit(nullptr) {}
    Entity **first, **last, **limit;
    EntityIterator begin() {
        return {first};
    }
    EntityIterator end() {
        return {last};
    }
    Entity **data() {
        return first;
    }
    int size() {
        return entityDistance(first, last);
    }
    void clear() {
        last = first;
    }

    static constexpr unsigned maxCount = ~0u / sizeof(Entity *);
    unsigned nextCapacity(unsigned need) const noexcept {
        const unsigned old = entityDistance(first, limit);
        if (old > maxCount - old / 2)
            return maxCount;
        const unsigned next = old + old / 2;
        if (next < need)
            return need;
        return next;
    }

    void reset() noexcept;
    __declspec(noinline) void replaceStorage(unsigned);
    __declspec(noinline) Entity **insert(Entity **, Entity **);
    void appendRemoved(Entity *&src, Entity *e) {
        if (last != limit) {
            --entityCount;
            *last++ = e;
        } else {
            insert(last, &src);
            --entityCount;
        }
    }
    void push(Entity *&e) {
        if (last != limit)
            *last++ = e;
        else
            insert(last, &e);
    }
};

Entity **EntityList::insert(Entity **position, Entity **source) {
    const unsigned offset = entityDistance(first, position);
    const unsigned count = size();
    if (count == maxCount)
        std::failVector();
    const unsigned requested = count + 1;
    const unsigned newLimit = nextCapacity(requested);
    if (newLimit > maxCount)
        std::_Throw_bad_array_new_length();
    auto fresh = static_cast<Entity **>(std::_Allocate<8>(newLimit * sizeof(Entity *)));
    // Save the start of the suffix before copying the inserted pointer.
    Entity **after = fresh + offset + 1;
    uninitializedCopyEntities(source, source + 1, fresh + offset);
    if (position == last) {
        uninitializedCopyEntities(first, last, fresh);
    } else {
        uninitializedCopyEntities(first, position, fresh);
        uninitializedCopyEntities(position, last, after);
    }
    if (first)
        std::_Deallocate<8>(first, entityDistance(first, limit) * sizeof(Entity *));
    first = fresh;
    last = fresh + requested;
    limit = fresh + newLimit;
    return fresh + offset;
}

struct GeometryState {
    int x, y, left, top, width, height, shape;
    float angle, scaleX, scaleY;
    struct Shape {
        int x[4], y[4], left, right, top, bottom;
    } geometry;
    bool dirty;
    unsigned char fields59[3];
    int dx, dy;
    struct Extents {
        int x0, x1, y0, y1;
    } initialBounds;

    void translate(int deltaX, int deltaY) {
        initialBounds.x1 += deltaX;
        initialBounds.y1 += deltaY;
        initialBounds.x0 += deltaX;
        initialBounds.y0 += deltaY;
        x += deltaX;
        y += deltaY;
    }
};
static_assert(sizeof(GeometryState) == 0x74, "entity shape state");

// The third create argument is forwarded by value, but this implementation
// never interprets it. Preserve the bytes without evaluating a pointer.
struct SpaceArgument {
    unsigned char bytes[sizeof(int)];
};
static_assert(sizeof(SpaceArgument) == 4, "x86 creation argument");
static_assert(__is_trivially_copyable(SpaceArgument), "bytewise creation argument");

struct Entity : GeometryState {
    unsigned storageSize;
    // Ordinary creation leaves this slot indeterminate. Never decode it as an ID.
    alignas(int) SpaceArgument spaceArgument;
    GeometryState initial, previousState;
    unsigned flags, mask, group;
    VSpace *owner;
    void *userData;
    EntityList contacts, other;
    Entity *next, *previous;
    Node *node;
    QuadTree *tree;
    unsigned childCount;
    Entity *children[maxChildren];
    Entity *parent;
    int childId;
    unsigned char field1ec;
    unsigned char fields1ed[3];
    IUnknown *resource;
    bool offscreen;
    unsigned char fields1f5[3];
    Entity **links, **linkEnd, **linkLimit;
    unsigned char fields204[12];
    Entity() noexcept : contacts{}, other{}, links(nullptr), linkEnd(nullptr), linkLimit(nullptr) {}
    __declspec(noinline) Entity *dispose(Entity *storage);
};
static_assert(sizeof(Entity) == 0x210, "space entity");
static_assert(__is_trivially_copyable(Entity), "the root is zeroed as raw storage");
class VSpace : public IUnknown {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int setWorldMetrics(int, int, int, int);
    virtual int setViewport(int, int, int, int);
    virtual Entity *create(void *, int, SpaceArgument);
    virtual int unregisterEntity(Entity *);
    virtual void lookupCollisions(int, int, int);
    // Unresolved slot declarations preserve only the observed table order.
    virtual int getContactList(Entity *, Entity ***, int *, int);
    virtual int contactCount(Entity *entity);
    virtual int getUserData(Entity *entity, void **out);
    virtual int setPosition(Entity *, int, int);
    virtual int getPosition(Entity *entity, int *x, int *y);
    virtual int shiftPosition(int, int, int);
    virtual int setBounds(Entity *, int, int, int, int);
    virtual int getBounds(Entity *entity, int *left, int *top, int *width, int *height);
    virtual int setShape(Entity *, int);
    virtual int getShape(Entity *entity, int *out);
    virtual int setFlags(Entity *entity, unsigned value);
    virtual int getFlags(Entity *entity, unsigned *out);
    virtual int setAngle(Entity *, float);
    virtual int getAngle(Entity *entity, float *out);
    virtual int setMask(Entity *entity, unsigned value);
    virtual int getMask(Entity *entity, unsigned *out);
    virtual int setGroup(Entity *entity, unsigned value);
    virtual int getGroup(Entity *entity, unsigned *out);
    virtual int setScale(Entity *, float, float);
    virtual int getScale(Entity *entity, float *x, float *y);
    virtual int feedbackDelta(Entity *, int *, int *, int);
    virtual void directionTest(int, int, int, int, int, int *);
    virtual bool overlaps(Entity *, Entity *);
    virtual Entity *addChild(Entity *, int);
    virtual int removeChild(Entity *, int);
    virtual Entity *findChild(Entity *entity, int id);
    virtual int clearChildren(Entity *entity);
    virtual int setOffscreen(Entity *entity, bool enabled);
    virtual int reserved36(Entity *, int);
    virtual ~VSpace();
    VSpace() : references(1), pendingRemoval{}, retired{} {}
    // Storage preceding the reference count has no verified field map yet.
    char padding[0x320];
    long references;
    Entity *entry, *last;
    QuadTree tree;
    EntityList pendingRemoval, retired;

  private:
    void updateChildren(Entity *);
};
static_assert(sizeof(VSpace) == 0x400, "space storage");
int __stdcall VSpace::query(const Id &id, void **out) {
    if (!out)
        return invalidArgument;
    if (memcmp(&id, &vspaceId, sizeof(Id)))
        return noInterface;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall VSpace::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall VSpace::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
int VSpace::setViewport(int x, int y, int w, int h) {
    tree.left = x / 64 * 64;
    tree.top = y / 64 * 64;
    tree.width = w;
    tree.height = h;
    return 0;
}
inline Entity **findUnchecked(Entity **first, Entity **const last, Entity *const &value) {
    for (; first != last; ++first) {
        if (*first == value)
            return first;
    }
    return first;
}
inline EntityIterator findContact(EntityIterator first, const EntityIterator last,
                                  Entity *const &value) {
    Entity **firstPtr = first.ptr;
    Entity **lastPtr = last.ptr;
    first.ptr = findUnchecked(firstPtr, lastPtr, value);
    return first;
}
int VSpace::getContactList(Entity *entity, Entity ***out, int *count, int mode) {
    if (!count)
        return failure;
    *count = 0;
    if (!out)
        return failure;
    *out = nullptr;
    if (!entity)
        return failure;
    Entity *const owner = entity;
    for (auto it = owner->contacts.begin(); it != owner->contacts.end(); ++it) {
        Entity *value = *it;
        auto q = pendingRemoval.begin();
        for (; q != pendingRemoval.end(); ++q)
            if (*q == value)
                break;
        if (q != pendingRemoval.end())
            *it = nullptr;
    }
    if (!mode) {
        *count = owner->contacts.size();
        if (*count >= 1)
            *out = owner->contacts.data();
        return 0;
    }
    owner->other.clear();
    for (auto it = owner->contacts.begin(); it != owner->contacts.end(); ++it) {
        Entity *contact = *it;
        if (!contact)
            continue;
        auto found = findContact(owner->other.begin(), owner->other.end(), contact);
        if (found != owner->other.end())
            continue;
        if (contact->parent && !(contact->childId & mode))
            continue;
        Entity *value = contact;
        owner->other.push(value);
    }
    auto &result = owner->other;
    *count = result.size();
    if (*count >= 1)
        *out = result.data();
    return 0;
}
int VSpace::contactCount(Entity *entity) {
    if (!entity)
        return 0;
    return entity->contacts.size();
}

int VSpace::getUserData(Entity *entity, void **out) {
    if (!entity || !out)
        return invalidArgument;
    *out = entity->userData;
    return 0;
}

int VSpace::getPosition(Entity *entity, int *x, int *y) {
    if (!entity)
        return failure;
    if (!x || !y)
        return invalidArgument;
    *x = entity->x;
    *y = entity->y;
    return 0;
}

int VSpace::getScale(Entity *entity, float *x, float *y) {
    if (!entity)
        return failure;
    if (!x || !y)
        return invalidArgument;
    *x = entity->scaleX;
    *y = entity->scaleY;
    return 0;
}

int VSpace::getShape(Entity *entity, int *out) {
    if (!entity)
        return failure;
    if (!out)
        return invalidArgument;
    *out = entity->shape;
    return 0;
}

int VSpace::getFlags(Entity *entity, unsigned *out) {
    if (!entity)
        return failure;
    if (!out)
        return invalidArgument;
    *out = entity->flags;
    return 0;
}

int VSpace::setFlags(Entity *entity, unsigned value) {
    if (!entity)
        return failure;
    entity->flags = value;
    entity->dirty = true;
    return 0;
}

int VSpace::getAngle(Entity *entity, float *out) {
    if (!entity)
        return failure;
    if (!out)
        return invalidArgument;
    *out = entity->angle;
    return 0;
}

int VSpace::getMask(Entity *entity, unsigned *out) {
    if (!entity)
        return failure;
    if (!out)
        return invalidArgument;
    *out = entity->mask;
    return 0;
}

int VSpace::setMask(Entity *entity, unsigned value) {
    if (!entity)
        return failure;
    entity->mask = value;
    return 0;
}

int VSpace::getGroup(Entity *entity, unsigned *out) {
    if (!entity)
        return failure;
    if (!out)
        return invalidArgument;
    *out = entity->group;
    return 0;
}

int VSpace::setGroup(Entity *entity, unsigned value) {
    if (!entity)
        return failure;
    entity->group = value;
    return 0;
}

int VSpace::getBounds(Entity *entity, int *left, int *top, int *width, int *height) {
    if (!left || !top || !width || !height || !entity)
        return failure;
    *left = entity->left;
    *top = entity->top;
    *width = entity->width;
    *height = entity->height;
    return 0;
}

Entity *VSpace::findChild(Entity *entity, int id) {
    if (!entity || !entity->childCount)
        return nullptr;
    for (unsigned i = 0; i < maxChildren; i++) {
        auto p = entity->children[i];
        if (p && p->childId == id)
            return p;
    }
    return nullptr;
}

int VSpace::clearChildren(Entity *entity) {
    if (!entity)
        return failure;
    if (entity->childCount) {
        for (int i = 0; i < static_cast<int>(entity->childCount); i++) {
            unregisterEntity(entity->children[i]);
            entity->children[i] = nullptr;
        }
        entity->childCount = 0;
    }
    return 0;
}

int VSpace::setOffscreen(Entity *entity, bool enabled) {
    if (!entity)
        return failure;
    entity->offscreen = enabled;
    if (entity->node)
        entity->node->offscreen = enabled;
    return 0;
}

int VSpace::reserved36(Entity *, int) {
    return 0;
}

extern const Id vspaceId = {{0xa8041389, 0x491301ae, 0x7ae111b1, 0x23947b61}};

inline void releaseList(Entity **&first, Entity **&last, Entity **&limit) {
    if (first) {
        std::_Deallocate<8>(first, entityDistance(first, limit) * sizeof(Entity *));
        first = nullptr;
        last = nullptr;
        limit = nullptr;
    }
}
void EntityList::reset() noexcept {
    // Direct forwarding changes nine bytes in the v142 reset path.
    auto &endOfRange = last;
    releaseList(first, endOfRange, limit);
}
void EntityList::replaceStorage(unsigned size) {
    if (size > maxCount)
        std::failVector();
    const unsigned newLimit = nextCapacity(size);
    releaseList(first, last, limit);
    if (newLimit > maxCount)
        std::_Throw_bad_array_new_length();
    auto data = static_cast<Entity **>(std::_Allocate<8>(newLimit * sizeof(Entity *)));
    first = data;
    last = data;
    limit = data + newLimit;
}

Entity *Entity::dispose(Entity *storage) {
    releaseList(links, linkEnd, linkLimit);
    other.reset();
    contacts.reset();
    ::operator delete(this, sizeof(Entity));
    return this;
}
VSpace::~VSpace() {
    if (entry)
        entry->dispose(entry);
    retired.reset();
    pendingRemoval.reset();
}
int VSpace::setWorldMetrics(int w, int h, int level, int flags) {
    return tree.resize(w, h, level, flags);
}

inline void attachRoot(QuadTree *t, Entity *e) {
    Node *node = e->node;
    if (node && node->x) {
        t->detach(node);
        Node *first = t->nodes->next;
        t->nodes->next = node;
        node->previous = t->nodes;
        node->next = first;
        if (first)
            first->previous = node;
        node->x = 0;
        node->y = 0;
        node->z = 0;
        ++t->changes;
    }
}

inline void changed(QuadTree *t, Entity *e) {
    if (!e->shape)
        t->detach(e->node);
    else
        attachRoot(t, e);
}
__forceinline void VSpace::updateChildren(Entity *e) {
    for (int i = 0; i < static_cast<int>(e->childCount); ++i) {
        auto *child = e->children[i];
        if (!child->shape) {
            // Compiler ordering only. Keep the node load after the shape test.
            _ReadWriteBarrier();
            tree.detach(child->node);
        } else
            attachRoot(&tree, child);
        e->children[i]->dirty = true;
    }
}
int VSpace::setPosition(Entity *e, int x, int y) {
    if (!e)
        return failure;
    if (e->x != x || e->y != y)
        changed(&tree, e);
    e->dx = x - e->x;
    e->dy = y - e->y;
    e->x = x;
    e->y = y;
    updateChildren(e);
    e->dirty = true;
    return 0;
}

int VSpace::setAngle(Entity *e, float angle) {
    if (!e)
        return failure;
    if (e->angle != angle)
        changed(&tree, e);
    e->angle = angle;
    e->dirty = true;
    return 0;
}

int VSpace::setScale(Entity *e, float x, float y) {
    if (!e)
        return failure;
    if (e->scaleX != x || e->scaleY != y)
        changed(&tree, e);
    e->scaleX = x;
    e->scaleY = y;
    updateChildren(e);
    e->dirty = true;
    return 0;
}

int VSpace::setBounds(Entity *e, int left, int top, int width, int height) {
    if (!e)
        return failure;
    if (e->left != left || e->top != top || e->width != width || e->height != height)
        changed(&tree, e);
    e->left = left;
    e->top = top;
    e->width = width;
    e->height = height;
    e->dirty = true;
    return 0;
}

int VSpace::setShape(Entity *e, int shape) {
    if (!e)
        return failure;
    if (e->shape != shape)
        changed(&tree, e);
    bool unlinked = !e->previous;
    e->shape = shape;
    if (unlinked) {
        if (!shape) {
            e->previous = last;
            last = e->previous;
        } else if (!e->next) {
            e->previous = last;
            last->next = e;
            last = e;
        }
    }
    e->dirty = true;
    return 0;
}

// Pending dispatcher. The public wrapper is checked separately.
// Shape preparation and the pairwise geometry tests use the internal register ABI.
bool __fastcall prepareShape(Entity *, GeometryState *);
__declspec(noinline) bool __fastcall pointPolygon(GeometryState *point, GeometryState *polygon) {
    const auto &p = point->geometry;
    const auto &q = polygon->geometry;
    if (p.x[3] < q.left || p.x[2] > q.right ||
        p.y[1] < q.top || p.y[0] > q.bottom)
        return false;

    const double x = p.x[0];
    int i = 0;
    const double y = p.x[1];
    for (; i < 4; ++i) {
        const int a = i % 4;
        const double ax = q.x[a], ay = q.y[a];
        const int b = (i + 1) % 4;
        const double bx = q.x[b], by = q.y[b];
        const double normalX = -(by - ay);
        const double normalY = bx - ax;
        double projection = normalX * (x - ax);
        projection += normalY * (y - ay);
        if (0.0 > projection)
            return false;
    }
    return true;
}
bool __fastcall circlePolygon(GeometryState *, GeometryState *);
bool __fastcall boxPolygon(GeometryState *, GeometryState *);
bool __fastcall polygonPolygon(GeometryState *, GeometryState *);
extern unsigned overlapQueries;
__declspec(noinline) bool overlapShapes(Entity *a, GeometryState *shapeA, Entity *b, GeometryState *shapeB) {
    if (!a || !b || a == b)
        return false;
    auto parentA = a->parent;
    auto parentB = b->parent;
    if (parentA == b || parentB == a || parentA == a || parentB == b)
        return false;
    if (!a->shape || !b->shape || !prepareShape(a, shapeA) || !prepareShape(b, shapeB))
        return false;
    ++overlapQueries;

    if (a->shape == 1) {
        if (b->shape == 1)
            return shapeA->geometry.x[0] == shapeB->geometry.x[0] &&
                   shapeA->geometry.x[1] == shapeB->geometry.x[1];
        if (b->shape == 2) {
            long long dx = shapeA->geometry.x[0] - shapeB->geometry.x[0],
                      dy = shapeA->geometry.x[1] - shapeB->geometry.x[1];
            return static_cast<int>(dy * dy + dx * dx) <= shapeB->geometry.x[2] * shapeB->geometry.x[2];
        }
        if (b->shape == 3)
            return shapeA->geometry.x[0] >= shapeB->geometry.x[0] &&
                   shapeA->geometry.x[0] <= shapeB->geometry.x[2] &&
                   shapeA->geometry.x[1] >= shapeB->geometry.y[0] &&
                   shapeA->geometry.x[1] <= shapeB->geometry.y[2];
        if (b->shape == 4 || b->shape == 5)
            return pointPolygon(shapeA, shapeB);
    } else if (a->shape == 2) {
        if (b->shape == 1) {
            long long dx = shapeB->geometry.x[0] - shapeA->geometry.x[0],
                      dy = shapeB->geometry.x[1] - shapeA->geometry.x[1];
            return static_cast<int>(dy * dy + dx * dx) <= shapeA->geometry.x[2] * shapeA->geometry.x[2];
        }
        if (b->shape == 2) {
            long long dx = shapeA->geometry.x[0] - shapeB->geometry.x[0],
                      dy = shapeA->geometry.x[1] - shapeB->geometry.x[1];
            int radius = shapeB->geometry.x[2] + shapeA->geometry.x[2];
            return static_cast<int>(dy * dy + dx * dx) <= radius * radius;
        }
        if (b->shape == 3 || b->shape == 4 || b->shape == 5)
            return circlePolygon(shapeA, shapeB);
    } else if (a->shape == 3) {
        if (b->shape == 1)
            return shapeB->geometry.x[0] >= shapeA->geometry.x[0] &&
                   shapeB->geometry.x[0] <= shapeA->geometry.x[2] &&
                   shapeB->geometry.x[1] >= shapeA->geometry.y[0] &&
                   shapeB->geometry.x[1] <= shapeA->geometry.y[2];
        if (b->shape == 2)
            return circlePolygon(shapeB, shapeA);
        if (b->shape == 3) {
            const auto *u = &shapeA->geometry;
            const auto *v = &shapeB->geometry;
            if (u->right < v->left || u->left > v->right || u->bottom < v->top || u->top > v->bottom)
                return false;
            if ((v->top >= u->top && v->bottom <= u->bottom) ||
                (v->left >= u->left && v->right <= u->right) ||
                (u->top >= v->top && u->bottom <= v->bottom) || (u->left >= v->left && u->right <= v->right))
                return true;
            for (int i = 0; i < 4; ++i) {
                if (u->x[i] >= v->x[0] && u->x[i] <= v->x[2] && u->y[i] >= v->y[0] && u->y[i] <= v->y[2])
                    return true;
                if (v->x[i] >= u->x[0] && v->x[i] <= u->x[2] && v->y[i] >= u->y[0] && v->y[i] <= u->y[2])
                    return true;
            }
            return false;
        }
        if (b->shape == 4 || b->shape == 5)
            return boxPolygon(shapeA, shapeB);
    } else if (a->shape == 4 || a->shape == 5) {
        if (b->shape == 1)
            return pointPolygon(shapeB, shapeA);
        if (b->shape == 2)
            return circlePolygon(shapeB, shapeA);
        if (b->shape == 3)
            return boxPolygon(shapeB, shapeA);
        if (b->shape == 4 || b->shape == 5)
            return polygonPolygon(shapeA, shapeB);
    }
    return false;
}
bool VSpace::overlaps(Entity *a, Entity *b) {
    if (!a || !b)
        return false;
    if (a == b)
        return true;
    return overlapShapes(a, a, b, b);
}

int VSpace::shiftPosition(int address, int dx, int dy) {
    Entity *e = reinterpret_cast<Entity *>(address);
    if (!e)
        return failure;
    e->initial.translate(dx, dy);
    e->previousState.translate(dx, dy);
    e->translate(dx, dy);
    e->initial.dirty = true;
    e->previousState.dirty = true;
    e->dirty = true;
    prepareShape(e, e);
    return 0;
}

Entity *VSpace::addChild(Entity *entity, int id) {
    if (!entity || entity->childCount >= maxChildren)
        return nullptr;
    Entity *child = create(entity->userData, entity->flags, entity->spaceArgument);
    if (!child) {
        unregisterEntity(nullptr);
        return nullptr;
    }
    child->parent = entity;
    child->x = entity->x;
    child->y = entity->y;
    child->childId = id;
    entity->children[entity->childCount++] = child;
    child->dirty = true;
    child->flags = entity->flags;
    child->mask = entity->mask;
    return child;
}
int VSpace::removeChild(Entity *entity, int id) {
    if (!entity)
        return invalidArgument;
    if (!entity->childCount)
        return failure;
    unsigned i = 0;
    for (; i < maxChildren; ++i) {
        Entity *child = entity->children[i];
        if (child && child->childId == id) {
            unregisterEntity(child);
            entity->children[i] = nullptr;
            unsigned count = entity->childCount;
            if (i != count - 1) {
                entity->children[i] = entity->children[count - 1];
                entity->children[entity->childCount - 1] = nullptr;
            }
            --entity->childCount;
            return 0;
        }
    }
    return failure;
}

extern "C" int nodeGeneration;
extern "C" unsigned poolWrite, poolRead;
extern "C" Node *poolNodes[65536];
extern "C" void **poolEnd, **poolLimit;
extern "C" void __stdcall insertPool(void **, Node **);
#pragma function(memset)
Entity *VSpace::create(void *userData, int flags, SpaceArgument) {
    Entity *e = new Entity;
    e->userData = userData;
    e->storageSize = sizeof(Entity);
    e->flags = flags;
    e->x = 0;
    e->y = 0;
    e->left = 0;
    e->top = 0;
    e->width = 0;
    e->height = 0;
    e->angle = 0.f;
    e->shape = 0;
    e->mask = ~0u;
    e->group = 15;
    e->dx = 0;
    e->dy = 0;
    e->scaleX = 1.f;
    e->scaleY = 1.f;
    e->previous = nullptr;
    e->next = nullptr;
    e->owner = this;
    ++tree.live;
    Node *node = nullptr;
    if (poolRead != poolWrite) {
        node = poolNodes[poolRead];
        if (node && nodeGeneration >= node->generation) {
            poolNodes[poolRead] = nullptr;
            poolRead = static_cast<unsigned short>(poolRead + 1);
        } else
            node = nullptr;
    }
    if (!node) {
        node = static_cast<Node *>(allocateStorage(sizeof(Node)));
    }
    memset(node, 0, sizeof(Node));
    node->owner = e;
    node->x = -1;
    node->y = -1;
    node->z = -1;
    ++entityCount;
    e->node = node;
    e->tree = &tree;
    e->dirty = true;
    e->parent = nullptr;
    e->childCount = 0;
    e->childId = 0;
    // v142 coalesces the range-for into a different store sequence.
    e->children[0] = nullptr;
    e->children[1] = nullptr;
    e->children[2] = nullptr;
    e->children[3] = nullptr;
    e->children[4] = nullptr;
    e->children[5] = nullptr;
    e->children[6] = nullptr;
    e->children[7] = nullptr;
    e->children[8] = nullptr;
    e->children[9] = nullptr;
    e->children[10] = nullptr;
    e->children[11] = nullptr;
    e->children[12] = nullptr;
    e->children[13] = nullptr;
    e->children[14] = nullptr;
    e->children[15] = nullptr;
    e->field1ec = 0;
    e->resource = nullptr;
    e->offscreen = true;
    e->previous = last;
    last->next = e;
    last = e;
    return e;
}

int VSpace::unregisterEntity(Entity *e) {
    Entity *copy = e;
    if (!e)
        return invalidArgument;
    if (!e->parent) {
        pendingRemoval.push(copy);
    }
    e->userData = nullptr;
    clearChildren(e);
    if (e->resource) {
        e->resource->release();
        e->resource = nullptr;
    }
    Entity *next = e->next, *previous = e->previous;
    if (next)
        next->previous = previous;
    if (previous)
        previous->next = next;
    if (last == e) {
        last = next;
        if (!last)
            last = previous;
        if (!last)
            last = entry;
    }
    Node *node = e->node;
    if (node) {
        --tree.live;
        tree.detach(node);
        Node *slot = node;
        memset(node, 0, sizeof(Node));
        node->generation = nodeGeneration + 2;
        unsigned count = poolWrite;
        unsigned short incremented = static_cast<unsigned short>(count + 1);
        if (poolRead != incremented) {
            poolNodes[count] = node;
            poolWrite = incremented;
        } else if (poolEnd != poolLimit) {
            *poolEnd = node;
            // Reload the cursor after writing through it (v142 x86).
            _ReadWriteBarrier();
            ++poolEnd;
        } else {
            insertPool(poolEnd, &slot);
        }
        ++tree.changes;
        e->node = nullptr;
    }
    retired.appendRemoved(copy, e);
    return 0;
}

} // namespace VSpace
} // namespace AVS
#include "bindings.hpp"

#include "commit.hpp"
