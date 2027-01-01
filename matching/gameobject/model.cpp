// Shared function model for the gameobject probe and standalone link.
// Compile as x86 C++ with MSVC, or Clang's Windows MS ABI target.
#define AVS_MESSAGES_HEADER "constants.hpp"
#include "avs_abi.hpp"
#include "script_index.hpp"

extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)

#if defined(_MSC_VER) && !defined(__clang__)
// MSVC supplies _ThrowInfo and lowers __GetExceptionInfo to its own RTTI.
namespace std {
template <class E> void *__GetExceptionInfo(E);
}
extern "C" __declspec(noreturn) void __stdcall _CxxThrowException(void *, _ThrowInfo *);
#endif

namespace std {
class bad_array_new_length : public bad_alloc {
  public:
    __declspec(noinline) bad_array_new_length() noexcept : bad_alloc(labels.badArrayLength) {
    }
    bad_array_new_length(const bad_array_new_length &other) noexcept : bad_alloc(other) {
    }
};
__declspec(noreturn) void __cdecl _Xlength_error(const char *);
__declspec(noinline) __declspec(noreturn) void failVector() {
    _Xlength_error(labels.vectorTooLong);
}
__declspec(noinline) __declspec(noreturn) void failMap() {
    _Xlength_error(labels.mapTooLong);
}
__declspec(noinline) __declspec(noreturn) void failString() {
    _Xlength_error(labels.stringTooLong);
}
__declspec(noinline) __declspec(noreturn) void failArray() {
    throw bad_array_new_length();
}
} // namespace std

extern "C" int __cdecl atexit(void(__cdecl *)());
extern "C" unsigned long long printfFlags;
// Share printf options with the static CRT initializer in standalone links.
extern "C" __declspec(noinline) inline unsigned long long *__cdecl __local_stdio_printf_options() {
    return &printfFlags;
}
extern "C" int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *,
                                               void *, char *);
// LINK resolves this declaration to formatText. Keeping the call opaque
// prevents LTCG from changing the stack alignment of the script callbacks.
extern "C" int __cdecl composeText(char *, const char *, ...);
extern "C" int __cdecl formatText(char *out, const char *format, ...) {
    int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, out, ~0u, format, nullptr,
                                         reinterpret_cast<char *>(&format) + 4);
    return result < 0 ? -1 : result;
}
void *__cdecl operator new(unsigned size);
__forceinline void *operator new(unsigned, void *p) noexcept {
    return p;
}
inline void operator delete(void *, void *) noexcept {
}
namespace AVS {
namespace GameObject {
struct IGameObject : IUnknown {
    virtual int initialize() = 0;
    virtual int terminate() = 0;
    virtual int update(int) = 0;
    virtual int afterUpdate(int) = 0;
    virtual int draw(int) = 0;
    virtual int notify(int, int) = 0;
    virtual int stateResult(int, int) = 0;
    virtual int setGroup(int) = 0;
    virtual int getGroup() = 0;
    virtual int endPending() = 0;
    ~IGameObject() = default;
};
struct Counter : IUnknown {
    virtual void set(int) = 0;
};
extern Counter *nodeCounter, *otherCounter;
extern int otherCount;
extern Logger *logger;
struct Node {
    IGameObject *object;
    Node *previous;
    Node *next;
    Node *parent;
    Node *firstChild;
    Node *lastChild;
};

// Model the two pointer ranges used while processing deferred removals.
struct NodeQueue {
    Node **begin;
    Node **end;
    Node **capacity;
    unsigned nextCapacity(unsigned need) const noexcept {
        const unsigned old = capacity - begin;
        if (old > 0x3fffffff - old / 2)
            return 0x3fffffff;
        const unsigned next = old + old / 2;
        if (next < need)
            return need;
        return next;
    }
    void reset();
    __declspec(noinline) Node **grow(Node **position, Node *const &value);
    // Both deferred queues pass a node pointer by reference to the growth path.
    void pushRef(Node *const &value) {
        auto last = end;
        if (last != capacity) {
            *last = value;
            ++end;
        } else
            grow(last, value);
    }
    struct Iterator { Node **ptr; };
};

__forceinline void releaseBuffer(void *data, unsigned size) {
    // Large blocks keep the original allocation just before the aligned pointer.
    if (size >= 4096) {
        size += 35;
        unsigned raw = static_cast<unsigned *>(data)[-1];
        unsigned offset = reinterpret_cast<unsigned>(data) - raw;
        if (offset < 4 || offset > 35)
            _invalid_parameter_noinfo_noreturn();
        data = reinterpret_cast<void *>(raw);
    }
    ::operator delete(data, size);
}
extern "C" unsigned __cdecl strlen(const char *);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
#pragma intrinsic(strlen, memcpy)
__declspec(noinline) char *__fastcall allocateBuffer(unsigned size) {
    if (size >= 4096) {
        unsigned expanded = size + 35;
        if (expanded <= size)
            std::failArray();
        void *data = allocateStorage(expanded);
        if (!data)
            _invalid_parameter_noinfo_noreturn();
        auto buffer = reinterpret_cast<char *>((reinterpret_cast<unsigned>(data) + 35) & ~31u);
        reinterpret_cast<void **>(buffer)[-1] = data;
        return buffer;
    }
    return size ? static_cast<char *>(allocateStorage(size)) : nullptr;
}
__forceinline void disposeNodes(Node **&first, Node **&last, Node **&limit) noexcept {
    if (first) {
        releaseBuffer(first, (limit - first) * sizeof(Node *));
        first = nullptr;
        last = nullptr;
        limit = nullptr;
    }
}
// Preserve the aligned byte count and the order of the three pointer resets.
void NodeQueue::reset() {
    if (begin) {
        auto data = begin;
        auto &first = begin;
        unsigned size = (reinterpret_cast<unsigned>(capacity) - reinterpret_cast<unsigned>(data)) &
                        ~(sizeof(Node *) - 1u);
        releaseBuffer(data, size);
        first = nullptr;
        end = nullptr;
        capacity = nullptr;
    }
}
// The three final pointer stores depend on the x86 scheduling mode.
Node **NodeQueue::grow(Node **position, Node *const &value) {
    constexpr unsigned maxCount = 0x3fffffff;
    const unsigned offset = position - begin, count = end - begin;
    if (count == maxCount)
        std::failVector();
    const unsigned requested = count + 1;
    const unsigned limit = nextCapacity(requested);
    if (limit > maxCount)
        std::failArray();
    auto fresh = reinterpret_cast<Node **>(allocateBuffer(limit * sizeof(Node *)));
    Node **result = fresh + offset;
    *result = value;
    if (position == end) {
        memcpy(fresh, begin, reinterpret_cast<char *>(end) - reinterpret_cast<char *>(begin));
    } else {
        memcpy(fresh, begin, reinterpret_cast<char *>(position) - reinterpret_cast<char *>(begin));
        memcpy(result + 1, position, reinterpret_cast<char *>(end) - reinterpret_cast<char *>(position));
    }
    if (begin)
        releaseBuffer(begin, (capacity - begin) * sizeof(Node *));
    begin = fresh;
    end = fresh + requested;
    capacity = fresh + limit;
    return result;
}

// Model x86 string storage. A long name stores a pointer in its first four bytes.
struct NameStorage {
    char small[16];
    unsigned length, capacity;
};
struct FactoryName : NameStorage {
    __declspec(noinline) FactoryName(const char *);
    FactoryName(FactoryName &&other) noexcept {
        char *empty = nullptr;
        memcpy(small, &empty, sizeof(empty));
        // Keep the empty destination's metadata stores ahead of the storage transfer.
        volatile NameStorage &initial = *this;
        initial.length = 0;
        initial.capacity = 0;
        memcpy(static_cast<NameStorage *>(this), static_cast<const NameStorage *>(&other),
               sizeof(NameStorage));
        other.length = 0;
        other.capacity = 15;
        other.small[0] = 0;
    }
    __forceinline void append(const char *);

    char *heapData() const {
        char *p;
        memcpy(&p, small, 4);
        return p;
    }

    void reset();
    __forceinline ~FactoryName() {
        if (capacity >= 16)
            releaseBuffer(heapData(), capacity + 1);
        length = 0;
        capacity = 15;
        small[0] = 0;
    }
};

__forceinline void FactoryName::append(const char *text) {
    const unsigned count = strlen(text), oldSize = length, oldCapacity = capacity;
    if (count <= oldCapacity - oldSize) {
        length = oldSize + count;
        char *data = small;
        if (oldCapacity >= 16)
            data = heapData();
        char *tail = data + oldSize;
        memcpy(tail, text, count);
        tail[count] = 0;
        return;
    }
    if (0x7fffffff - oldSize < count)
        std::failString();
    const unsigned requested = oldSize + count;
    unsigned next = requested | 15;
    if (next > 0x7fffffff)
        next = 0x7fffffff;
    else {
        unsigned half = oldCapacity / 2;
        if (oldCapacity > 0x7fffffff - half)
            next = 0x7fffffff;
        else if (next < oldCapacity + half)
            next = oldCapacity + half;
    }
    char *fresh = allocateBuffer(next + 1);
    length = requested;
    capacity = next;
    char *tail = fresh + oldSize;
    if (oldCapacity >= 16) {
        char *old = heapData();
        memcpy(fresh, old, oldSize);
        memcpy(tail, text, count);
        tail[count] = 0;
        releaseBuffer(old, oldCapacity + 1);
    } else {
        memcpy(fresh, small, oldSize);
        memcpy(tail, text, count);
        tail[count] = 0;
    }
    memcpy(small, &fresh, 4);
}
__declspec(noinline) FactoryName __cdecl appendSpawnName(FactoryName &&source, const char *text) {
    source.append(text);
    return static_cast<FactoryName &&>(source);
}

FactoryName::FactoryName(const char *name) {
    char *empty = nullptr;
    memcpy(small, &empty, 4);
    length = 0;
    capacity = 15;
    unsigned n = strlen(name);
    if (n <= 15) {
        length = n;
        memcpy(small, name, n);
        small[n] = 0;
    } else {
        if (n > 0x7fffffff)
            std::failString();
        unsigned limit = n | 15;
        if (limit > 0x7fffffff)
            limit = 0x7fffffff;
        else if (limit < 22)
            limit = 22;
        auto out = allocateBuffer(limit + 1);
        length = n;
        capacity = limit;
        memcpy(out, name, n);
        out[n] = 0;
        memcpy(small, &out, 4);
    }
}
void FactoryName::reset() {
    if (capacity >= 16)
        releaseBuffer(heapData(), capacity + 1);
    length = 0;
    capacity = 15;
    small[0] = 0;
}
using Factory = IGameObject *(__cdecl *)(const char *, Node *, void *);
// Both tree instantiations update only links, colour, sentinel and size.
template <class Entry> struct TreeOps {
    // The template argument selects the child to promote.
    // true promotes the left child (a right rotation).
    template <bool Left> static __forceinline void rotate(Entry *&root, Entry *pivot) noexcept {
        auto upper = Left ? pivot->left : pivot->right;
        (Left ? pivot->left : pivot->right) = Left ? upper->right : upper->left;
        if (!(Left ? upper->right : upper->left)->sentinel)
            (Left ? upper->right : upper->left)->parent = pivot;
        upper->parent = pivot->parent;
        if (pivot == root->parent)
            root->parent = upper;
        else if (pivot == (Left ? pivot->parent->right : pivot->parent->left))
            (Left ? pivot->parent->right : pivot->parent->left) = upper;
        else
            (Left ? pivot->parent->left : pivot->parent->right) = upper;
        (Left ? upper->right : upper->left) = pivot;
        pivot->parent = upper;
    }
    static __forceinline Entry *insert(Entry *&root, unsigned &count, Entry *parent, unsigned side,
                                       Entry *fresh) noexcept {
        auto header = root;
        ++count;
        fresh->parent = parent;
        if (parent == header) {
            header->left = fresh;
            header->parent = fresh;
            header->right = fresh;
            fresh->color = true;
            return fresh;
        }
        if (!side) {
            parent->right = fresh;
            if (parent == header->right)
                header->right = fresh;
        } else {
            parent->left = fresh;
            if (parent == header->left)
                header->left = fresh;
        }
        // Repair red parent-child pairs, keeping the two cases symmetric.
        for (auto current = fresh; !current->parent->color;) {
            if (current->parent == current->parent->parent->left) {
                auto uncle = current->parent->parent->right;
                if (!uncle->color) {
                    current->parent->color = true;
                    uncle->color = true;
                    current->parent->parent->color = false;
                    current = current->parent->parent;
                } else {
                    if (current == current->parent->right) {
                        current = current->parent;
                        rotate<false>(root, current);
                    }
                    current->parent->color = true;
                    current->parent->parent->color = false;
                    rotate<true>(root, current->parent->parent);
                }
            } else {
                auto uncle = current->parent->parent->left;
                if (!uncle->color) {
                    current->parent->color = true;
                    uncle->color = true;
                    current->parent->parent->color = false;
                    current = current->parent->parent;
                } else {
                    if (current == current->parent->left) {
                        current = current->parent;
                        rotate<true>(root, current);
                    }
                    current->parent->color = true;
                    current->parent->parent->color = false;
                    rotate<false>(root, current->parent->parent);
                }
            }
        }
        header->parent->color = true;
        return fresh;
    }
};
struct FactoryMap {
    struct Entry {
        Entry *left, *parent, *right;
        bool color, sentinel; // A set color bit denotes black.
        FactoryName key;
        Factory factory;
    };
    struct Search {
        Entry *parent;
        unsigned side;
        Entry *bound;
    };
    Entry *root;
    unsigned count;
    struct Location {
        Entry *parent;
        unsigned side;
    };
    __declspec(noinline) Entry *insert(Location at, Entry *fresh) noexcept;
    __declspec(noinline) Factory &operator[](FactoryName &&);
    void eraseTree(FactoryMap *, Entry *) noexcept;
    // At insertion sites LINK resolves this opaque call to lowerBound.
    Search lookupInsertion(const FactoryName &);
    __declspec(noinline) Search lowerBound(const FactoryName &) noexcept;
    static __declspec(noinline) bool __stdcall less(const FactoryName &, const FactoryName &) noexcept;
    Entry *find(const FactoryName &name) noexcept {
        const auto search = lowerBound(name);
        Entry *entry = search.bound;
        if (entry->sentinel || less(name, entry->key))
            return root;
        return entry;
    }
};
FactoryMap::Entry *FactoryMap::insert(Location at, Entry *fresh) noexcept {
    return TreeOps<Entry>::insert(root, count, at.parent, at.side, fresh);
}
bool __stdcall FactoryMap::less(const FactoryName &a, const FactoryName &b) noexcept {
    const char *rhs = b.small;
    if (b.capacity >= 16)
        rhs = b.heapData();
    const char *lhs = a.small;
    if (a.capacity >= 16)
        lhs = a.heapData();
    unsigned r = b.length, l = a.length;
    int result = memcmp(lhs, rhs, r < l ? r : l);
    if (!result)
        result = l < r ? -1 : l > r ? 1 : 0;
    return result < 0;
}

FactoryMap::Search FactoryMap::lowerBound(const FactoryName &name) noexcept {
    Search result = {root->parent, 0, root};
    Entry *node = result.parent;
    while (!node->sentinel) {
        result.parent = node;
        if (less(node->key, name)) {
            node = node->right;
            result.side = 0;
        } else {
            result.bound = node;
            node = node->left;
            result.side = 1;
        }
    }
    return result;
}
void FactoryMap::eraseTree(FactoryMap *owner, Entry *node) noexcept {
    while (!node->sentinel) {
        eraseTree(owner, node->right);
        Entry *old = node;
        node = node->left;
        old->key.reset();
        ::operator delete(old, sizeof(Entry));
    }
}
struct MapNodeGuard {
    FactoryMap *owner;
    FactoryMap::Entry *node;
    explicit MapNodeGuard(FactoryMap *map) noexcept : owner(map) {
    }
    FactoryMap::Entry *release() noexcept {
        auto p = node;
        node = nullptr;
        return p;
    }
    ~MapNodeGuard();
};

MapNodeGuard::~MapNodeGuard() {
    if (node)
        ::operator delete(node, sizeof(FactoryMap::Entry));
}
// Limit the search temporary to the lookup. The insertion path keeps its own
// copy of the location across allocation and construction of the new entry.
Factory &FactoryMap::operator[](FactoryName &&name) {
    auto found = [&]() {
        const Search source = lookupInsertion(name);
        return Search{source.parent, source.side, source.bound};
    }();
    Entry *bound = found.bound;
    if (bound->sentinel || less(name, bound->key)) {
        if (count == 0x5d1745d)
            std::failMap();
        Entry *head = root;
        // Link the guard to the map before allocating the entry.
        __declspec(align(8)) MapNodeGuard guard(this);
        guard.node = nullptr;
        Entry *node = static_cast<Entry *>(allocateStorage(sizeof(Entry)));
        guard.node = node;
        unsigned zero = 0;
        memcpy(node->key.small, &zero, 4);
        node->key.length = 0;
        node->key.capacity = 0;
        memcpy(static_cast<NameStorage *>(&node->key), &name, sizeof(NameStorage));
        name.length = 0;
        name.capacity = 15;
        name.small[0] = 0;
        node->factory = nullptr;
        node->left = head;
        node->parent = head;
        node->right = head;
        node->color = false;
        node->sentinel = false;
        node = guard.release();
        bound = insert({found.parent, found.side}, node);
    }
    return bound->factory;
}
// Only the temporary queue in clear() owns its allocation here.
struct LocalQueue : NodeQueue {
    LocalQueue() noexcept {
        begin = nullptr;
        end = nullptr;
        capacity = nullptr;
    }
    ~LocalQueue() {
        reset();
    }
};
struct IGameObjectAPI : IUnknown {
    virtual int registerFactory(const char *, Factory) = 0;
    virtual Node *create(const char *, void *, unsigned char) = 0;
    virtual int detach(Node *) = 0;
    virtual int remove(Node *) = 0;
    virtual int clear() = 0;
    virtual int defer(bool) = 0;
    virtual IUnknown *nodeObject(Node *) = 0;
    virtual int setGroup(int, unsigned) = 0;
    virtual int setStop(int) = 0;
    virtual unsigned currentGroup() = 0;
    virtual Node *firstRoot() = 0;
    virtual int addChild(Node *, Node *) = 0;
    virtual Node *firstChild(Node *) = 0;
    virtual Node *parent(Node *) = 0;
    virtual Node *nextSibling(Node *) = 0;
    virtual Node *nextRecursive(Node *) = 0;
    virtual Node *previousSibling(Node *) = 0;
    virtual int update() = 0;
    virtual int draw() = 0;
    virtual int notify(int, int) = 0;
    virtual int event(int, int, Node *) = 0;
};
class GameObjectAPI : public IGameObjectAPI {
  public:
    GameObjectAPI();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int registerFactory(const char *, Factory) override;
    Node *create(const char *, void *, unsigned char) override;
    int detach(Node *) override;
    int remove(Node *) override;
    int clear() override;
    int defer(bool) override;
    IUnknown *nodeObject(Node *) override;
    int setGroup(int, unsigned) override;
    int setStop(int) override;
    unsigned currentGroup() override;
    Node *firstRoot() override;
    int addChild(Node *, Node *) override;
    Node *firstChild(Node *) override;
    Node *parent(Node *) override;
    Node *nextSibling(Node *) override;
    Node *nextRecursive(Node *) override;
    Node *previousSibling(Node *) override;
    int update() override;
    int draw() override;
    int notify(int, int) override;
    int event(int, int, Node *) override;
    virtual ~GameObjectAPI();

    long references;
    FactoryMap factories;
    Node *root;
    Node *cursor;
    NodeQueue pendingRemove;
    NodeQueue pendingCallbacks;
    bool interactive;
    bool stopped;
    int groupCountdown;
    unsigned activeGroup;
    int stopCountdown;
};
static_assert(sizeof(Node) == 0x18, "observed node prefix");
static_assert(sizeof(FactoryName) == 24, "x86 string extent");
static_assert(sizeof(FactoryMap::Entry) == 0x2c, "map entry extent");
static_assert(sizeof(GameObjectAPI) == 0x40, "observed API allocation size");


static int queryFor(IUnknown *object, const Id &key, const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &key, sizeof(Id)))
        return 0x80004002;
    *out = object;
    object->retain();
    return 0;
}

int __stdcall GameObjectAPI::query(const Id &id, void **out) {
    return queryFor(this, labels.apiId, id, out);
}

unsigned __stdcall GameObjectAPI::release() {
    long remaining = _InterlockedDecrement(&references);
    if (!remaining) {
        delete this;
        return 0;
    }
    return references;
}

// The reference count is read again after incrementing it (RVA 0x1940).
unsigned __stdcall GameObjectAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}

GameObjectAPI::~GameObjectAPI() {
    disposeNodes(pendingCallbacks.begin, pendingCallbacks.end, pendingCallbacks.capacity);
    disposeNodes(pendingRemove.begin, pendingRemove.end, pendingRemove.capacity);
    factories.eraseTree(&factories, factories.root->parent);
    ::operator delete(factories.root, sizeof(FactoryMap::Entry));
}
int GameObjectAPI::registerFactory(const char *name, Factory factory) {
    if (!factory || !name || !*name)
        return 0x80070057;
    // Keep the store before the temporary key's destructor reads capacity.
    // The comma operator keeps the key alive through the compiler barrier.
    (factories[name] = factory, _ReadWriteBarrier());
    return 0;
}
// Lookup, allocation and initialization form a single function.
Node *GameObjectAPI::create(const char *name, void *data, unsigned char init) {
    auto entry = factories.find(name);
    if (entry == factories.root)
        return nullptr;
    Node *n = static_cast<Node *>(allocateStorage(sizeof(Node)));
    n->object = entry->factory(name, n, data);
    if (!n->object) {
        delete n;
        return nullptr;
    }
    n->previous = nullptr;
    n->next = nullptr;
    n->parent = nullptr;
    n->firstChild = nullptr;
    n->lastChild = nullptr;
    cursor->next = n;
    n->previous = cursor;
    cursor = n;
    if (n->object && init == 1)
        n->object->initialize();
    return n;
}
// Collect nodes before invoking callbacks and draining pending removals.
int GameObjectAPI::clear() {
    LocalQueue nodes;
    for (auto n = root->next; n;) {
        auto next = nextRecursive(n);
        nodes.pushRef(n);
        n = next;
    }
    static_cast<volatile bool &>(interactive) = true;
    for (NodeQueue::Iterator pos{nodes.begin}; pos.ptr != nodes.end; ++pos.ptr)
        if ((*pos.ptr)->object)
            (*pos.ptr)->object->endPending();
    static_cast<volatile bool &>(interactive) = false;
    // End the callback phase before reading the deferred removal range.
    _ReadWriteBarrier();
    NodeQueue::Iterator pending{pendingRemove.begin};
    for (; pending.ptr != pendingRemove.end; ++pending.ptr)
        remove(*pending.ptr);
    pendingRemove.end = pendingRemove.begin;
    Node *&head = root;
    head->next = nullptr;
    cursor = head;
    return 0;
}

// Depth-first successor with parent climb (RVA 0x20d0).
Node *GameObjectAPI::nextRecursive(Node *node) {
    if (!node)
        return nullptr;
    Node *result = node->firstChild;
    // Preserve the unconditional sibling read before checking the child.
    Node *sibling = static_cast<volatile Node *>(node)->next;
    if (!result) {
        result = sibling;
        if (!sibling) {
            node = node->parent;
            while (node) {
                sibling = node->next;
                if (sibling) {
                    result = sibling;
                    break;
                }
                node = node->parent;
            }
        }
    }
    return result;
}

IUnknown *GameObjectAPI::nodeObject(Node *node) {
    if (!node)
        return nullptr;
    return node->object;
}
Node *GameObjectAPI::firstChild(Node *node) {
    if (!node)
        return node;
    return node->firstChild;
}
Node *GameObjectAPI::parent(Node *node) {
    if (!node)
        return node;
    return node->parent;
}
Node *GameObjectAPI::nextSibling(Node *node) {
    if (!node)
        return node;
    return node->next;
}
Node *GameObjectAPI::previousSibling(Node *node) {
    if (!node || !node->previous)
        return nullptr;
    return node->previous;
}
Node *GameObjectAPI::firstRoot() {
    return root->next;
}
int GameObjectAPI::setGroup(int count, unsigned group) {
    groupCountdown = count;
    activeGroup = group;
    return 0;
}
int GameObjectAPI::setStop(int count) {
    stopCountdown = count;
    return 0;
}
unsigned GameObjectAPI::currentGroup() {
    if (stopCountdown > 0)
        return 0;
    return activeGroup;
}

// In the deferred path queue each node only once, then release its object and detach it.
int GameObjectAPI::remove(Node *value) {
    Node *n = value;
    if (!n)
        return 0x80070057;
    if (interactive == true) {
        NodeQueue::Iterator first{pendingRemove.begin};
        // Preserve the order of the two queue loads.
        _ReadWriteBarrier();
        NodeQueue::Iterator last{pendingRemove.end};
        for (; first.ptr != last.ptr; ++first.ptr)
            if (*first.ptr == n)
                break;
        if (first.ptr == last.ptr)
            pendingRemove.pushRef(value);
        if (n->object) {
            n->object->terminate();
            n->object->release();
            n->object = nullptr;
        }
        detach(n);
    } else {
        if (n->object) {
            n->object->terminate();
            n->object->release();
            n->object = nullptr;
        }
        detach(n);
        delete n;
    }
    return 0;
}

// Test the parent again after unlinking. Calls made while fixing a broken
// link can change the cursor. Preserve the two traversal values at each step.
int GameObjectAPI::detach(Node *node) {
    if (!node)
        return 0x80070057;
    auto next = node->next;
    node->next = nullptr;
    auto prev = node->previous;
    node->previous = nullptr;
    if (node->parent) {
        if (node->parent->firstChild == node) {
            node->parent->firstChild = prev ? prev : next;
            if (prev && logger)
                logger->warn(labels.logFormat, labels.moduleName, labels.invalidFirst);
        }
        if (node->parent->lastChild == node) {
            node->parent->lastChild = next ? next : prev;
            if (next && logger)
                logger->warn(labels.logFormat, labels.moduleName, labels.invalidLast);
        }
        node->parent = nullptr;
    }
    if (cursor == node) {
        if (node->parent) {
            struct Step {
                Node *current;
                Node *parent;
            };
            auto step = Step{node->parent, node->parent};
            Node *last = nullptr;
            do {
                cursor = step.current;
                auto previous = step.parent;
                auto p = step.current->parent;
                last = previous;
                step = Step{p, p};
            } while (step.current);
            while (last) {
                auto next = last->next;
                last = next;
                if (next)
                    cursor = next;
            }
        } else
            cursor = prev;
    }
    if (next)
        next->previous = prev;
    if (prev)
        prev->next = next;
    if (node->firstChild && logger)
        logger->error(labels.logFormat, labels.moduleName, labels.zombie);
    return 0;
}
int GameObjectAPI::defer(bool value) {
    stopped = value;
    if (!value) {
        for (auto it = pendingCallbacks.begin; it != pendingCallbacks.end; ++it)
            (*it)->object->endPending();
        pendingCallbacks.end = pendingCallbacks.begin;
    }
    return 0;
}
int GameObjectAPI::addChild(Node *p, Node *child) {
    if (!child)
        return 0x80070057;
    detach(child);
    if (!p) {
        child->previous = cursor;
        cursor->next = child;
        cursor = child;
        return 0;
    }
    if (!p->firstChild) {
        p->firstChild = p->lastChild = child;
        if (child == p && logger)
            logger->error(labels.logFormat, labels.moduleName, labels.loopError);
    } else if (p->lastChild) {
        p->lastChild->next = child;
        child->previous = p->lastChild;
        p->lastChild = child;
    } else if (logger)
        logger->error(labels.logFormat, labels.moduleName, labels.brokenError);
    child->parent = p;
    return 0;
}
int GameObjectAPI::update() {
    if (groupCountdown > 0 && --groupCountdown <= 0)
        setGroup(-1, 0xefffffffu);
    if (stopCountdown > 0) {
        --stopCountdown;
        return 0;
    }
    static_cast<volatile bool &>(interactive) = true;
    int count = 0;
    for (auto n = root->next; n;) {
        auto next = nextRecursive(n);
        if (n->object && (n->object->getGroup() & activeGroup))
            n->object->update(0);
        n = next;
        ++count;
    }
    nodeCounter->set(count);
    otherCounter->set(otherCount);
    for (auto n = root->next; n;) {
        auto next = nextRecursive(n);
        if (n->object)
            n->object->afterUpdate(0);
        n = next;
    }
    static_cast<volatile bool &>(interactive) = false;
    auto it = static_cast<volatile NodeQueue &>(pendingRemove).begin;
    if (it != pendingRemove.end) {
        do {
            remove(*it);
            ++it;
        } while (it != pendingRemove.end);
        it = pendingRemove.begin;
    }
    pendingRemove.end = it;
    return 0;
}
int GameObjectAPI::draw() {
    for (auto n = root->next; n;) {
        auto next = nextRecursive(n);
        if (n->object)
            n->object->draw(0);
        n = next;
    }
    return 0;
}
int GameObjectAPI::notify(int a, int b) {
    for (auto n = root->next; n;) {
        auto next = nextRecursive(n);
        if (n->object)
            n->object->notify(a, b);
        n = next;
    }
    return 0;
}
// The non-null branch still starts at root and uses virtual dispatch for recursion.
// This matches the instructions. The third argument and termination rules remain uncertain.
int GameObjectAPI::event(int a, int b, Node *from) {
    auto n = root->next;
    if (!from) {
        while (n) {
            auto next = nextRecursive(n);
            if (n->object && !n->object->stateResult(a, b))
                break;
            n = next;
        }
    } else {
        while (n) {
            auto next = nextSibling(n);
            if (n->object && !n->object->stateResult(a, b))
                break;
            if (firstChild(n))
                event(a, b, n);
            n = next;
        }
    }
    return 0;
}
using Vm = void *;
union ScriptObject {
    struct {
        unsigned type, value;
    };
    double alignment;
};
#pragma pack(push, 4)
class GameObjectSq : public IGameObject {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int initialize() override;
    int overload(int, const char *);
    // Keep allocation in the class. A second inline allocation helper
    // changes which locals share a slot with the constructor cleanup.
    static __forceinline void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto result = malloc(size))
            return result;
        throw std::bad_alloc();
    }
    GameObjectSq(Node *, ScriptObject);
    int capture();
    int terminate() override;
    int endPending() override;
    int update(int) override;
    int afterUpdate(int) override;
    int draw(int) override;
    int notify(int, int) override;
    int stateResult(int, int) override;
    int setGroup(int) override;
    int getGroup() override;
    virtual ~GameObjectSq();
    long references;
    Node *node;
    ScriptObject object;
    Vm vm;
    ScriptObject callbacks[10];
    // The spawn wrapper copies its factory name to +0x68 (RVA 0x4b45).
    // The constructor leaves this buffer uninitialized.
    char className[256];
    unsigned char setupState;
    int group;
    unsigned char removed;
};
#pragma pack(pop)
static_assert(sizeof(GameObjectSq) == 0x174, "observed allocation extent");
int __stdcall GameObjectSq::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &labels.primaryObjectId, sizeof(Id)) == 0) {
        *out = this;
        retain();
        return 0;
    }
    if (memcmp(&id, &labels.secondaryObjectId, sizeof(Id)) == 0) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall GameObjectSq::release() {
    long remaining = _InterlockedDecrement(&references);
    if (!remaining) {
        delete this;
        return 0;
    }
    return references;
}
int GameObjectSq::stateResult(int, int) {
    return removed == 1 ? 0x80004005 : 0;
}
int GameObjectSq::setGroup(int value) {
    if (removed == 1)
        return 0x80004005;
    group = value;
    return 0;
}
int GameObjectSq::getGroup() {
    if (removed == 1)
        return 0x80004005;
    return group;
}
// Callback names follow observed offsets. Unused slots retain their spacing.
struct StackFrame {
    const char *function, *source;
    int line;
};
struct ScriptService : IUnknown {
    virtual void reserved3() = 0;
    virtual Vm rootVm() = 0;
    void *reserved004;
    Vm(__cdecl *newThread)(Vm, int);
    void(__cdecl *setErrorHandler)(Vm);
    void *reserved010[9];
    void(__cdecl *setPrint)(Vm, void(__cdecl *)(Vm, const char *, ...),
                            void(__cdecl *)(Vm, const char *, ...));
    void *reserved038[9];
    void(__cdecl *debugInfo)(Vm, int);
    void(__cdecl *setCompilerError)(Vm, void(__cdecl *)(Vm, const char *, const char *, int, int));
    void *reserved064;
    void(__cdecl *popCount)(Vm, int);
    void(__cdecl *pop)(Vm);
    void *reserved070[1];
    int(__cdecl *getTop)(Vm);
    void(__cdecl *setTop)(Vm, int);
    void *reserved07c[7];
    void(__cdecl *pushClosure)(Vm, int(__cdecl *)(Vm), int);
    void *reserved09c[4];
    void(__cdecl *pushString)(Vm, const char *, int);
    void *reserved0b0[1];
    void(__cdecl *pushInteger)(Vm, int); // offset 0xb4
    void *reserved0b8[1];
    void(__cdecl *pushNode)(Vm, Node *);
    void *reserved0c0[10];
    int(__cdecl *getString)(Vm, int, const char **);
    int(__cdecl *getInteger)(Vm, int, int *);
    void *reserved0f0[3];
    int(__cdecl *getNode)(Vm, int, Node **);
    void *reserved100[23];
    void(__cdecl *pushRoot)(Vm);
    void *reserved160;
    void(__cdecl *pushConstants)(Vm);
    void *reserved168[2];
    int(__cdecl *newSlot)(Vm, int, int);
    void *reserved174[2];
    int(__cdecl *getSlot)(Vm, int);
    void *reserved180;
    int(__cdecl *setSlot)(Vm, int);
    void *reserved188[16];
    int(__cdecl *call)(Vm, int, int, int);
    void *reserved1cc[4];
    int(__cdecl *raiseError)(Vm, const char *);
    void *reserved1e0[2];
    void(__cdecl *lastError)(Vm);
    int(__cdecl *getObject)(Vm, int, ScriptObject *);
    void(__cdecl *pushObject)(Vm, ScriptObject);
    void(__cdecl *addRef)(Vm, ScriptObject *);
    unsigned(__cdecl *releaseObject)(Vm, ScriptObject *);
    void *reserved1fc[1];
    void(__cdecl *resetObject)(ScriptObject *);
    void *reserved204[14];
    int(__cdecl *stackInfo)(Vm, int, StackFrame *);
    void *reserved240;
    void(__cdecl *setDebugHook)(Vm, void *);
};
static_assert(sizeof(ScriptService) == 0x248, "service prefix through debug hook");
extern Registry *registry;
extern IUnknown *service30c, *service314, *service318, *service324;
extern GameObjectAPI *instance;
extern ScriptService *script;
int GameObjectSq::initialize() {
    if (object.type == 0x1000001 || callbacks[0].type == 0x1000001)
        return 0x80004005;
    Vm v = vm;
    script->pushObject(v, callbacks[0]);
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    setupState = 0;
    return 0;
}

extern "C" int __cdecl emptyCallback(Vm) {
    return 0;
}
int GameObjectSq::capture() {
    int top = script->getTop(vm);
    script->pushObject(vm, object);
    script->pushString(vm, labels.captureName0, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName0, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[0]);
        script->popCount(vm, 1);
    }
    script->pushString(vm, labels.captureName1, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName1, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[1]);
        script->popCount(vm, 1);
    }
    script->pushString(vm, labels.captureName2, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName2, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[2]);
        script->popCount(vm, 1);
    }
    script->getTop(vm);
    script->pushString(vm, labels.captureName3, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName3, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[3]);
        script->popCount(vm, 1);
    }
    script->pushString(vm, labels.captureName4, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName4, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[4]);
        script->popCount(vm, 1);
    }
    script->pushString(vm, labels.captureName5, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName5, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[5]);
        script->popCount(vm, 1);
    }
    script->pushString(vm, labels.captureName6, -1);
    if (script->getSlot(vm, -2) < 0) {
        script->pushString(vm, labels.fallbackName6, -1);
        script->pushClosure(vm, emptyCallback, 0);
        script->newSlot(vm, -3, 0);
    } else {
        script->getObject(vm, -1, &callbacks[6]);
        script->popCount(vm, 1);
    }
    script->setTop(vm, top);
    return 0;
}
int GameObjectSq::overload(int mask, const char *name) {
    if (mask & 1) {
        int top = script->getTop(vm);
        script->pushObject(vm, object);
        script->pushString(vm, name, -1);
        if (script->getSlot(vm, -2) >= 0) {
            script->getObject(vm, -1, &callbacks[7]);
            script->popCount(vm, 1);
        } else
            script->resetObject(&callbacks[7]);
        script->setTop(vm, top);
    }
    if (mask & 2) {
        int top = script->getTop(vm);
        script->pushObject(vm, object);
        script->pushString(vm, name, -1);
        if (script->getSlot(vm, -2) >= 0) {
            script->getObject(vm, -1, &callbacks[9]);
            script->popCount(vm, 1);
        } else
            script->resetObject(&callbacks[9]);
        script->setTop(vm, top);
    }
    if (mask & 4) {
        int top = script->getTop(vm);
        script->pushObject(vm, object);
        script->pushString(vm, name, -1);
        if (script->getSlot(vm, -2) >= 0) {
            script->getObject(vm, -1, &callbacks[8]);
            script->popCount(vm, 1);
        } else
            script->resetObject(&callbacks[8]);
        script->setTop(vm, top);
    }
    return 0;
}
int GameObjectSq::notify(int name, int) {
    if (removed == 1 || object.type == 0x1000001)
        return 0x80004005;
    Vm v = vm;
    int top = script->getTop(v);
    script->pushObject(v, object);
    script->pushString(v, reinterpret_cast<const char *>(name), -1);
    script->getSlot(v, -2);
    script->call(v, 0, 0, 0);
    script->setTop(v, top);
    return 0;
}

int GameObjectSq::update(int handle) {
    if (removed == 1 || object.type == 0x1000001 || callbacks[2].type == 0x1000001)
        return 0x80004005;
    Vm v = reinterpret_cast<Vm>(handle);
    if (!v)
        v = vm;
    if (callbacks[7].type != 0x1000001)
        script->pushObject(v, callbacks[7]);
    else
        script->pushObject(v, callbacks[2]);
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    return 0;
}

int GameObjectSq::afterUpdate(int handle) {
    if (removed == 1 || object.type == 0x1000001 || callbacks[3].type == 0x1000001)
        return 0x80004005;
    Vm v = reinterpret_cast<Vm>(handle);
    if (!v)
        v = vm;
    if (callbacks[8].type != 0x1000001)
        script->pushObject(v, callbacks[8]);
    else
        script->pushObject(v, callbacks[3]);
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    return 0;
}

int GameObjectSq::draw(int handle) {
    if (removed == 1 || object.type == 0x1000001 || callbacks[4].type == 0x1000001)
        return 0x80004005;
    Vm v = reinterpret_cast<Vm>(handle);
    if (!v)
        v = vm;
    if (callbacks[9].type != 0x1000001)
        script->pushObject(v, callbacks[9]);
    else
        script->pushObject(v, callbacks[4]);
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    return 0;
}

int GameObjectSq::terminate() {
    if (setupState == 1 || object.type == 0x1000001 || callbacks[1].type == 0x1000001)
        return 0x80004005;
    Vm v = vm;
    int top = script->getTop(v);
    script->pushObject(v, object);
    script->pushString(v, labels.destructName, -1);
    if (script->getSlot(v, -2) < 0) {
        script->resetObject(&callbacks[1]);
        script->setTop(v, top);
        setupState = 1;
        return 0x80004005;
    }
    script->getObject(v, -1, &callbacks[1]);
    script->popCount(v, 1);
    script->pushObject(v, callbacks[1]);
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    script->setTop(v, top);
    setupState = 1;
    return 0;
}

unsigned __stdcall GameObjectSq::retain() {
    _InterlockedIncrement(&references);
    return references;
}
GameObjectSq::~GameObjectSq() {
    --otherCount;
    if (script->releaseObject(vm, &object) >= 2 && logger)
        logger->warn(labels.logFormat, labels.moduleName, labels.sqRefError);
}
int GameObjectSq::endPending() {
    if (removed == 1 || object.type == 0x1000001 || callbacks[6].type == 0x1000001)
        return 0x80004005;
    auto value = node;
    if (instance->stopped == true) {
        auto &queue = instance->pendingCallbacks;
        queue.pushRef(value);
        return 0;
    }
    Vm v = vm;
    // Mark the node as removed while evaluating the callback argument.
    auto mark = [&]() -> ScriptObject & {
        removed = 1;
        return callbacks[6];
    };
    script->pushObject(v, mark());
    script->pushObject(v, object);
    script->call(v, 1, 0, 0);
    script->pop(v);
    return 0;
}
struct GameApp : IUnknown {
    virtual void reserve3() = 0;
    virtual void reserve4() = 0;
    virtual void reserve5() = 0;
    virtual void reserve6() = 0;
    virtual int startup() = 0;
};
struct Telemetry : IUnknown {
    virtual Counter *counter(const char *) = 0;
};
extern GameApp *gameApp;
extern IUnknown *environment;
extern "C" int __cdecl initializeObjectBindings();
GameObjectAPI::GameObjectAPI() {
    references = 1;
    factories.root = nullptr;
    factories.count = 0;
    auto head = static_cast<FactoryMap::Entry *>(allocateStorage(sizeof(FactoryMap::Entry)));
    head->left = head;
    head->parent = head;
    head->right = head;
    head->color = true;
    head->sentinel = true;
    factories.root = head;
    pendingRemove.begin = nullptr;
    pendingRemove.end = nullptr;
    pendingRemove.capacity = nullptr;
    pendingCallbacks.begin = nullptr;
    pendingCallbacks.end = nullptr;
    pendingCallbacks.capacity = nullptr;
    root = static_cast<Node *>(allocateStorage(sizeof(Node)));
    *root = Node{};
    auto first = root;
    interactive = false;
    stopped = false;
    groupCountdown = -1;
    activeGroup = ~0u;
    stopCountdown = -1;
    cursor = first;
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(labels.allocId, reinterpret_cast<void **>(&allocator));
    if (host->query(labels.registryId, reinterpret_cast<void **>(&registry)) < 0 ||
        host->query(labels.loggerId, reinterpret_cast<void **>(&logger)) < 0 ||
        host->query(labels.inputId, reinterpret_cast<void **>(&service314)) < 0)
        return 0x80004005;
    Telemetry *telemetry = nullptr;
    host->query(labels.telemetryId, reinterpret_cast<void **>(&telemetry));
    if (telemetry) {
        char name[256] = {};
        composeText(name, labels.counterFormat, labels.counterModule);
        nodeCounter = telemetry->counter(name);
        composeText(name, labels.instanceFormat, labels.instanceModule);
        otherCounter = telemetry->counter(name);
        telemetry->release();
    }
    if (host->query(labels.service324Id, reinterpret_cast<void **>(&service324)) < 0)
        return 0x80004005;
    if (host->query(labels.gameAppId, reinterpret_cast<void **>(&gameApp)) < 0) {
        if (logger)
            logger->error(labels.logFormat, labels.moduleName, labels.noApp);
        return 0x80004005;
    }
    gameApp->startup();
    if (host->query(labels.service318Id, reinterpret_cast<void **>(&service318)) < 0 ||
        host->query(labels.service30cId, reinterpret_cast<void **>(&service30c)) < 0)
        return 0x80004005;
    if (host->query(labels.environmentId, reinterpret_cast<void **>(&environment)) < 0 && logger)
        logger->error(labels.logFormat, labels.moduleName, labels.noEnvironment);
    // The host allocator can return null. Publish the API only after construction.
    auto api = static_cast<GameObjectAPI *>(allocateStorage(sizeof(GameObjectAPI)));
    if (api) {
        new (api) GameObjectAPI();
        instance = api;
        registry->add(api);
    } else {
        instance = nullptr;
        if (!logger)
            return 0x80004005;
        logger->error(labels.logFormat, labels.moduleName, labels.allocationFailure);
        return 0x80004005;
    }
    if (host->query(labels.scriptId, reinterpret_cast<void **>(&script)) < 0) {
        if (logger)
            logger->warn(labels.logFormat, labels.moduleName, labels.noScript);
    } else if (initializeObjectBindings() < 0 && logger)
        logger->error(labels.logFormat, labels.moduleName, labels.bindingFailure);
    if (logger)
        logger->info(labels.logFormat, labels.moduleName, labels.initialized);
    return 0;
}

extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (registry)
            registry->remove(instance);
        if (instance->release() && logger)
            logger->warn(labels.logFormat, labels.moduleName, labels.refError);
    }
    drop(nodeCounter);
    drop(otherCounter);
    drop(service30c);
    drop(service318);
    drop(service324);
    drop(script);
    drop(service314);
    drop(gameApp);
    drop(registry);
    drop(allocator);
    if (logger)
        logger->info(labels.logFormat, labels.moduleName, labels.stoppedMessage);
    drop(logger);
    return 0;
}

#pragma pack(push, 4)
struct ScriptFactoryPair {
    ScriptObject first, second;
};
#pragma pack(pop)

// The script index pairs two handles with each key. It has a different
// node extent and destruction path from the API's factory map.
struct ScriptFactoryEntry {
    ScriptFactoryEntry *left, *parent, *right;
    bool color, sentinel;
    FactoryName key;
    ScriptFactoryPair pair;
};
static_assert(sizeof(ScriptFactoryEntry) == 0x38, "script index entry");
extern ScriptFactoryMap scriptFactories;
ScriptFactoryEntry *ScriptFactoryMap::insert(Location at, ScriptFactoryEntry *fresh) noexcept {
    return TreeOps<ScriptFactoryEntry>::insert(root, count, at.parent, at.side, fresh);
}
void ScriptFactoryMap::eraseTree(ScriptFactoryMap *owner, ScriptFactoryEntry *node) noexcept {
    while (!node->sentinel) {
        eraseTree(owner, node->right);
        auto old = node;
        node = node->left;
        old->key.reset();
        ::operator delete(old, sizeof(ScriptFactoryEntry));
    }
}
extern "C" __declspec(code_seg(".text$yd")) void __cdecl releaseIndex() {
    scriptFactories.eraseTree(&scriptFactories, scriptFactories.root->parent);
    ::operator delete(scriptFactories.root, sizeof(ScriptFactoryEntry));
}
extern "C" __declspec(code_seg(".text$di")) void __cdecl initIndex() {
    auto head = static_cast<ScriptFactoryEntry *>(allocateStorage(sizeof(ScriptFactoryEntry)));
    head->left = head;
    head->parent = head;
    head->right = head;
    head->color = 1;
    head->sentinel = 1;
    // Model publication after the sentinel links and flags have been written.
    static_cast<ScriptFactoryEntry *volatile &>(scriptFactories.root) = head;
    atexit(releaseIndex);
}
struct ScriptFactorySearch {
    ScriptFactoryEntry *parent;
    unsigned side;
    ScriptFactoryEntry *bound;
};
// Model the x86 aggregate return explicitly. The caller owns fresh search
// storage and reads the bound from that storage after the call.
extern "C" __declspec(noinline) ScriptFactorySearch *__stdcall findScriptFactory(
    ScriptFactorySearch &__restrict result, const FactoryName &name) noexcept {
    auto root = scriptFactories.root;
    auto node = root->parent;
    result.parent = node;
    result.side = 0;
    result.bound = root;
    while (!node->sentinel) {
        result.parent = node;
        if (FactoryMap::less(node->key, name)) {
            node = node->right;
            result.side = 0;
        } else {
            result.bound = node;
            node = node->left;
            result.side = 1;
        }
    }
    return &result;
}
struct ScriptFactoryGuard {
    ScriptFactoryMap *owner;
    ScriptFactoryEntry *node = nullptr;
    explicit ScriptFactoryGuard(ScriptFactoryMap *m) noexcept : owner(m) {
    }
    ScriptFactoryEntry *release() noexcept {
        auto p = node;
        node = nullptr;
        return p;
    }
    ~ScriptFactoryGuard();
};
ScriptFactoryGuard::~ScriptFactoryGuard() {
    if (node)
        ::operator delete(node, sizeof(ScriptFactoryEntry));
}

// Keep the thrown object in separate, typed x86 exception storage. The
// runtime takes over its lifetime, including destruction after handling.
__forceinline ScriptFactoryEntry *allocateScriptEntry() {
    ++allocationCount;
    if (allocator)
        return static_cast<ScriptFactoryEntry *>(allocator->allocate(sizeof(ScriptFactoryEntry)));
    if (auto node = malloc(sizeof(ScriptFactoryEntry)))
        return static_cast<ScriptFactoryEntry *>(node);
#if defined(_MSC_VER) && !defined(__clang__)
    struct ExceptionStorage {
        const void *vtable;
        std::Message message;
    };
    static_assert(sizeof(ExceptionStorage) == sizeof(std::bad_alloc), "x86 exception size");
    static_assert(alignof(ExceptionStorage) == alignof(std::bad_alloc), "x86 exception alignment");
    ExceptionStorage storage;
    void *address = &storage;
    auto error = new (address) std::bad_alloc;
    _CxxThrowException(address, static_cast<_ThrowInfo *>(std::__GetExceptionInfo(*error)));
#else
    throw std::bad_alloc();
#endif
}

__declspec(noinline) ScriptFactoryPair &__stdcall registerScriptFactory(FactoryName &&name) {
    ScriptFactorySearch found;
    findScriptFactory(found, name);
    auto bound = found.bound;
    if (bound->sentinel || FactoryMap::less(name, bound->key)) {
        if (scriptFactories.count == 0x4924924)
            std::failMap();
        auto head = scriptFactories.root;
        __declspec(align(8)) ScriptFactoryGuard guard(&scriptFactories);
        guard.node = nullptr;
        auto node = allocateScriptEntry();
        guard.node = node;
        unsigned zero = 0;
        memcpy(node->key.small, &zero, 4);
        node->key.length = 0;
        node->key.capacity = 0;
        memcpy(static_cast<NameStorage *>(&node->key), &name, sizeof(NameStorage));
        name.length = 0;
        name.capacity = 15;
        name.small[0] = 0;
        node->pair = {};
        node->left = head;
        node->parent = head;
        node->right = head;
        node->color = false;
        node->sentinel = false;
        node = guard.release();
        bound = scriptFactories.insert({found.parent, found.side}, node);
    }
    return bound->pair;
}

// Same signature as registerScriptFactory. The link map must put both
// names at one address before we accept the calling code.
ScriptFactoryPair &__stdcall scriptFactorySlot(FactoryName &&);

// Registration takes two script handles. Spawn uses only one and passes
// its argument block through the native factory. The union models shared
// storage for these two callback signatures.
#pragma pack(push, 4)
struct ScriptArguments {
    union {
        ScriptObject object;
        ScriptFactoryPair pair;
    };
};
struct SpawnData {
    Vm vm;
    const char *name;
    ScriptArguments values;
};
#pragma pack(pop)
static_assert(sizeof(ScriptArguments) == 16 && sizeof(SpawnData) == 24, "callback storage");

inline GameObjectSq::GameObjectSq(Node *n, ScriptObject o) {
    ++otherCount;
    references = 1;
    node = n;
    vm = script->rootVm();
    object = o;
    setupState = 0;
    removed = 0;
    group = -1;
    script->addRef(vm, &object);
    script->resetObject(&callbacks[0]);
    script->resetObject(&callbacks[1]);
    script->resetObject(&callbacks[2]);
    script->resetObject(&callbacks[3]);
    script->resetObject(&callbacks[4]);
    script->resetObject(&callbacks[5]);
    script->resetObject(&callbacks[6]);
    script->resetObject(&callbacks[7]);
    script->resetObject(&callbacks[8]);
    script->resetObject(&callbacks[9]);
    capture();
}
__forceinline ScriptFactoryEntry *lookupScriptFactory(const FactoryName &key) {
    ScriptFactorySearch found;
    findScriptFactory(found, key);
    auto p = found.bound;
    if (p->sentinel || FactoryMap::less(key, p->key))
        return scriptFactories.root;
    return p;
}
__forceinline void logSpawnError(FactoryName &&text) {
    const char *message = text.small;
    if (text.capacity >= 16)
        message = text.heapData();
    if (logger)
        logger->error(labels.logFormat, labels.moduleName, message);
}
IGameObject *__cdecl makeScriptObject(const char *name, Node *node, void *data) {
    ScriptFactoryEntry *found;
    {
        FactoryName key(name);
        found = lookupScriptFactory(key);
    }
    if (found == scriptFactories.root || !data)
        return nullptr;
    auto input = static_cast<SpawnData *>(data);
    Vm vm = input->vm;
    ScriptObject value;
    int top = script->getTop(vm);
    script->pushObject(vm, found->pair.first);
    script->pushObject(vm, found->pair.second);
    script->pushString(vm, input->name, -1);
    script->pushObject(vm, input->values.object);
    script->call(vm, 3, 1, 0);
    script->resetObject(&value);
    script->getObject(vm, -1, &value);
    if (value.type == 0x1000001) {
        script->setTop(vm, top);
        logSpawnError(appendSpawnName(FactoryName(labels.makeFailure), name));
        return nullptr;
    }
    script->addRef(vm, &value);
    script->setTop(vm, top);
    auto created = new GameObjectSq(node, value);
    script->releaseObject(vm, &value);
    return created;
}

int __cdecl registerClassFactoryCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 3)
        return script->raiseError(vm, labels.invalidFactoryArgs);
    struct Inputs {
        ScriptArguments values;
        const char *name;
    } inputs;
    new (&inputs.values.pair) ScriptFactoryPair;
    script->getString(vm, 2, &inputs.name);
    script->resetObject(&inputs.values.pair.first);
    script->getObject(vm, 3, &inputs.values.pair.first);
    script->resetObject(&inputs.values.pair.second);
    script->getObject(vm, 4, &inputs.values.pair.second);
    {
        FactoryName key(inputs.name);
        scriptFactorySlot(static_cast<FactoryName &&>(key)) = inputs.values.pair;
    }
    instance->registerFactory(inputs.name, makeScriptObject);
    return 0;
}
extern "C" int __cdecl firstRootCallback(Vm vm) {
    auto node = instance->firstRoot();
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}

extern "C" int __cdecl overloadCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 3)
        return script->raiseError(vm, labels.overloadArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    auto object = instance->nodeObject(in);
    int mask = 0;
    script->getInteger(vm, 3, &mask);
    const char *name = nullptr;
    script->getString(vm, 4, &name);
    GameObjectSq *sq = nullptr;
    if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
        sq->overload(mask, name);
        sq->release();
    }
    return 0;
}

extern "C" int __cdecl setObjectGroupCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.setObjectGroupArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    auto object = instance->nodeObject(in);
    int group = 0;
    script->getInteger(vm, 3, &group);
    GameObjectSq *sq = nullptr;
    if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
        sq->setGroup(group);
        sq->release();
    }
    return 0;
}

extern "C" int __cdecl captureInterfaceCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.captureInterfaceArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    auto object = instance->nodeObject(in);

    GameObjectSq *sq = nullptr;
    if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
        sq->capture();
        sq->release();
    }
    return 0;
}

extern "C" int __cdecl addChildCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.invalidAddArgs);
    Node *parent = nullptr;
    script->getNode(vm, 2, &parent);
    Node *child = nullptr;
    script->getNode(vm, 3, &child);
    instance->addChild(parent, child);
    return 0;
}

extern "C" int __cdecl firstChildCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.firstChildArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    Node *node = instance->firstChild(in);
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}

extern "C" int __cdecl parentCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.parentArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    Node *node = instance->parent(in);
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}

extern "C" int __cdecl nextSiblingCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.nextSiblingArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    Node *node = instance->nextSibling(in);
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}

extern "C" int __cdecl nextRecursiveCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.nextRecursiveArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    Node *node = instance->nextRecursive(in);
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}

extern "C" int __cdecl previousSiblingCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.previousSiblingArgs);
    Node *in = nullptr;
    script->getNode(vm, 2, &in);
    Node *node = instance->previousSibling(in);
    if (node) {
        auto object = instance->nodeObject(node);
        GameObjectSq *sq = nullptr;
        if (object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq)) >= 0) {
            script->pushObject(vm, sq->object);
            sq->release();
            return 1;
        }
    }
    return 0;
}
extern "C" int __cdecl setGroupCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.invalidGroupArgs);
    int count = -1;
    script->getInteger(vm, 2, &count);
    int group = -1;
    script->getInteger(vm, 3, &group);
    instance->setGroup(count, group);
    return 0;
}
extern "C" int __cdecl setStopCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.invalidStopArgs);
    int count = -1;
    script->getInteger(vm, 2, &count);
    instance->setStop(count);
    return 0;
}
extern "C" int __cdecl removeCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.invalidRemoveArgs);
    Node *node;
    script->getNode(vm, 2, &node);
    instance->remove(node);
    return 0;
}
extern "C" int __cdecl detachCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.invalidDetachArgs);
    Node *node;
    script->getNode(vm, 2, &node);
    instance->detach(node);
    return 0;
}
extern "C" char *__cdecl strcpy(char *, const char *);
#pragma intrinsic(strcpy)
int __cdecl spawnCallback(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.invalidSpawnArgs);
    SpawnData data;
    new (&data.values.object) ScriptObject;
    data.vm = vm;
    script->getString(vm, 2, &data.name);
    script->getObject(vm, 3, &data.values.object);
    // Keep the node alive across the interface query and VM stack operations.
    struct NativeResult {
        ScriptObject object;
        Node *node;
    } created;
    created.node = instance->create(data.name, &data, 0);
    if (!created.node) {
        logSpawnError(appendSpawnName(FactoryName(labels.spawnFailure), data.name));
    } else {
        auto object = instance->nodeObject(created.node);
        GameObjectSq *sq = nullptr;
        object->query(labels.scriptObjectId, reinterpret_cast<void **>(&sq));
        if (sq) {
            if (strlen(data.name) < 255)
                strcpy(sq->className, data.name);
            created.object = sq->object;
            script->pushObject(vm, created.object);
            script->pushString(vm, labels.nativeHandleName, -1);
            script->pushNode(vm, created.node);
            script->newSlot(vm, -3, 0);
            sq->initialize();
            sq->release();
            return 1;
        }
    }
    return 0;
}
extern "C" int __cdecl interactiveCallback(Vm) {
    instance->update();
    return 0;
}
extern "C" int __cdecl plotCallback(Vm) {
    instance->draw();
    return 0;
}
extern "C" int __cdecl clearCallback(Vm) {
    instance->clear();
    return 0;
}
extern "C" int __cdecl getActiveGroupCallback(Vm vm) {
    const int value = instance->currentGroup();
    script->pushInteger(vm, value);
    return 1;
}

extern "C" Vm scriptVm0;
extern "C" Vm scriptVm1;
extern "C" Vm scriptVm2;
extern "C" char scriptOutput[4096];
extern "C" void __cdecl printScript(Vm, const char *format, ...) {
    __stdio_common_vsprintf(*__local_stdio_printf_options() | 2, scriptOutput, sizeof(scriptOutput), format, nullptr,
                            reinterpret_cast<char *>(&format) + 4);
    logger->debug(labels.printFormat, scriptOutput);
}
extern "C" int __cdecl runtimeError(Vm vm) {
    const char *message = nullptr;
    script->getString(vm, 2, &message);
    if (!message) {
        script->lastError(vm);
        script->getString(vm, -1, &message);
    }
    logger->error(labels.scriptErrorFormat, labels.errorModule, message, labels.unknownFunction, labels.unknownSource, -1);
    logger->error(labels.stackFormat, labels.stackModule);
    for (int i = 0; i < 128; ++i) {
        StackFrame frame;
        if (script->stackInfo(vm, i + 1, &frame) < 0)
            break;
        logger->error(labels.frameFormat, labels.frameModule, i, frame.function, frame.source, frame.line);
    }
    logger->error(labels.endFormat, labels.endModule);
    return 0;
}
extern "C" void __cdecl compilerError(Vm, const char *text, const char *file, int line, int col) {
    logger->error(labels.compileFormat, labels.compileModule, text, file, line, col);
}
__forceinline void bindCallback(Vm v, const char *key, int(__cdecl *cb)(Vm)) {
    script->pushString(v, key, -1);
    script->pushClosure(v, cb, 0);
    script->newSlot(v, -3, 0);
}
__forceinline void bindMask(Vm v, const char *key, int value) {
    script->pushConstants(v);
    script->pushString(v, key, -1);
    script->pushInteger(v, value);
    script->setSlot(v, -3);
    script->popCount(v, 1);
}
__forceinline void getAndPopTopObject(Vm v, ScriptObject &object) {
    script->getObject(v, -1, &object);
    script->pop(v);
}
__forceinline void setupThread(Vm parent, Vm &v) {
    v = script->newThread(parent, 512);
    script->setPrint(v, printScript, printScript);
    script->debugInfo(v, 1);
    script->setDebugHook(v, nullptr);
    script->setCompilerError(v, compilerError);
    script->pushClosure(v, runtimeError, 0);
    script->setErrorHandler(v);
}
// The registration order and the four mask values follow the observed calls.
extern "C" int __cdecl initializeObjectBindings() {
    Vm vm = script->rootVm();
    script->pushRoot(vm);
    bindCallback(vm, labels.registerClassFactoryCallbackName, registerClassFactoryCallback);
    bindCallback(vm, labels.spawnCallbackName, spawnCallback);
    bindCallback(vm, labels.removeCallbackName, removeCallback);
    bindCallback(vm, labels.detachCallbackName, detachCallback);
    bindCallback(vm, labels.interactiveCallbackName, interactiveCallback);
    bindCallback(vm, labels.plotCallbackName, plotCallback);
    bindCallback(vm, labels.clearCallbackName, clearCallback);
    bindCallback(vm, labels.overloadCallbackName, overloadCallback);
    bindCallback(vm, labels.setObjectGroupCallbackName, setObjectGroupCallback);
    bindCallback(vm, labels.setGroupCallbackName, setGroupCallback);
    bindCallback(vm, labels.setStopCallbackName, setStopCallback);
    bindCallback(vm, labels.getActiveGroupCallbackName, getActiveGroupCallback);
    bindCallback(vm, labels.firstRootCallbackName, firstRootCallback);
    bindCallback(vm, labels.addChildCallbackName, addChildCallback);
    bindCallback(vm, labels.firstChildCallbackName, firstChildCallback);
    bindCallback(vm, labels.parentCallbackName, parentCallback);
    bindCallback(vm, labels.nextSiblingCallbackName, nextSiblingCallback);
    bindCallback(vm, labels.nextRecursiveCallbackName, nextRecursiveCallback);
    bindCallback(vm, labels.previousSiblingCallbackName, previousSiblingCallback);
    bindCallback(vm, labels.captureInterfaceCallbackName, captureInterfaceCallback);
    script->popCount(vm, 1);
    bindMask(vm, labels.maskInteractive, 1);
    bindMask(vm, labels.maskPlot, 2);
    bindMask(vm, labels.maskDetermination, 4);
    bindMask(vm, labels.maskMessage, 8);
    ScriptObject root, constants;
    script->pushRoot(vm);
    getAndPopTopObject(vm, root);
    script->pushConstants(vm);
    getAndPopTopObject(vm, constants);
    // Both VM objects are retained on every iteration in the reference.
    for (int i = 0; i < 10000; i++) {
        script->addRef(vm, &root);
        script->addRef(vm, &constants);
    }
    setupThread(vm, scriptVm0);
    setupThread(vm, scriptVm1);
    setupThread(vm, scriptVm2);
    return 0;
}
} // namespace GameObject
} // namespace AVS
