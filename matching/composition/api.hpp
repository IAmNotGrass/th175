#pragma once

// Common x86 layout used by the ABI model and the native STL translation unit.
namespace AVS {
namespace Composition {
struct KeyValue {
    union {
        char local[16];
        char *ptr;
    };
    unsigned length, capacity, value;
    void clear() noexcept;
};
template <unsigned Size> struct Tree {
    struct Node {
        Node *left, *parent, *right;
        unsigned char color, nil;
        unsigned short pad;
        char payload[Size - 16];
    };
    Node *head;
    unsigned size;
    void initialize();
    void erase(Tree &owner, Node *node) noexcept;
    __declspec(noinline) void destroySmall();
    void destroy();
};
static_assert(sizeof(KeyValue) == 28, "name and interface");

struct PointerVector {
    void **first, **last, **end;
};

// cache.cpp constructs the native vector and map in aligned x86 storage.
struct Map {
    Map() noexcept;
    alignas(4) unsigned char entriesStorage[12];
    int longest;
    __declspec(noinline) ~Map() noexcept;
};
static_assert(sizeof(Map) == 16, "x86");
struct MapBase {
    virtual ~MapBase();
};
struct FontPlotter {
    __forceinline virtual ~FontPlotter() noexcept;
};
struct ApiTree {
    alignas(4) unsigned char storage[8];
    ApiTree();
    ~ApiTree() noexcept;
};
struct ApiPointers {
    alignas(4) unsigned char storage[12];
    ApiPointers() noexcept;
    ~ApiPointers() noexcept;
    ApiPointers(const ApiPointers &) = delete;
    ApiPointers &operator=(const ApiPointers &) = delete;
};
// The native translation unit owns the lifetime of the recursive API lock.
struct ApiMutex {
    alignas(4) unsigned char storage[48];
    ApiMutex(const ApiMutex &) = delete;
    ApiMutex &operator=(const ApiMutex &) = delete;
    ApiMutex() noexcept;
    ~ApiMutex() noexcept;
};

struct CharacterOptions;
// Unresolved virtual methods preserve slot order and argument widths.
struct CompositionAPI : IUnknown {
    __declspec(noinline) CompositionAPI();
    __forceinline ~CompositionAPI();

    volatile long references;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int slot0c(const char *, void *);
    virtual int slot10(const char *, void *);
    virtual void *slot14(void *);
    virtual void *getCanvas(int);
    virtual IUnknown *getResource(const char *);
    virtual void *slot20(void *);
    virtual void *slot24(void *, void *);
    virtual void *slot28(void *, void *, void *);
    virtual void *createSprite(void *, float, float, float, float, float, float);
    virtual void *createPixelShader(const char *, const char *, const char *);
    virtual void *slot34();
    virtual int enable(bool);
    virtual void *createCharacter(const char *, int, const CharacterOptions *, int);
    void *makeCharacter(const char *, int, const CharacterOptions *, int);
    virtual void *createTextbox();
    virtual int addFont(const char *, const char *);
    virtual void *getDot();
    virtual int notify(const char *);
    virtual int slot50(int *, int *);
    struct Status {
        int total, active, finished;
    };
    virtual int getStatus(Status *);
    virtual int clearStatus();
    virtual int setShaderExt(const char *);
    virtual int slot60(IUnknown *);
    virtual int slot64(IUnknown *);

    IUnknown *pending[4096];
    volatile long readIndex;
    long reserved400c;
    volatile long current;
    long previous;
    ApiTree tree;
    Map map;
    FontPlotter primary;
    MapBase secondary;
    unsigned state;
    int width, height;
    char shaderExt[256];
    ApiPointers values;
    ApiMutex mutex;
    IUnknown *queue[0x10000];
    unsigned head, tail;
};
} // namespace Composition
} // namespace AVS
