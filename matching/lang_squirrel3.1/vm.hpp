#pragma once

namespace AVS {
namespace ABI {
struct String {
    unsigned reserved00[5];
    int length;
    unsigned reserved18[2];
    const char *text;
};
struct WeakRef;
struct Ref {
    virtual ~Ref();
    virtual void release();
    unsigned references;
    WeakRef *weakReference;
};
struct Collectable : Ref {
    virtual unsigned type() const = 0;
};
static_assert(sizeof(Ref) == 0xc && sizeof(Collectable) == 0xc, "x86 reference prefix");
template<class T>
__forceinline T decodePayload(unsigned bits) {
    static_assert(sizeof(T) == sizeof(bits), "x86 value payload width");
    T value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

struct Value {
    unsigned type;
    // A payload stores the representation of the type selected by the tag.
    unsigned bits;

    template<class T>
    __forceinline T payloadAs() const { return decodePayload<T>(bits); }

    template<class T>
    __forceinline void setPayload(T value) {
        static_assert(sizeof(T) == sizeof(bits), "x86 value payload width");
        __builtin_memcpy(&bits, &value, sizeof(bits));
    }
};
struct Owner {
    virtual void slot0();
    virtual void slot1();
    virtual void slot2();
    virtual void slot3();
    virtual void release();
};
struct Vm;
struct MetaMethodList {
    Value *items;
};
struct StringTable {
    Ref *add(const char *, int);
};
struct Shared {
    MetaMethodList *metaMethods;
    unsigned char reserved04[0x10];
    StringTable *strings;
    unsigned char reserved18[0x14];
    Value registry;
    Value constants;
    unsigned char gap[0x10];
    Owner *owner;
    unsigned char reserved50[0x50];
    void *foreign;
    int first;
    int second;
    bool flagA;
    bool flagB;
    unsigned char padding[2];
    void *foreign2;
    void *hook;
    char *scratch;
    int scratchCapacity;

    void destroy();
    char *setLimit(int);
    void clear(Vm *);
    int process(Vm *);
};
struct Vm : Collectable {
    unsigned type() const override;
    unsigned reserved0c[3];
    Value *values;
    unsigned fields[2];
    int top;
    int base;
    unsigned reserved2c;
    Value root;
    Value lastError;
    Value first;
    bool enabled;
    unsigned char padding[3];
    void *pointer;
    Value second;
    unsigned char reserved58[0xc];
    void *marker;
    unsigned char reserved68[0x20];
    void *foreign;
    Shared *shared;
    unsigned char reserved90[8];
    void *hook;
    void *state;

    Value *last();
    Value *relative(int);
    Value *absolute(int);
    void push(const Value *);
    void pop();
    void pushNull();
    int validate();
    void popMany(int);
    void remove(int);
    bool compare(Value *, Value *, int *);
    void __cdecl raiseError(const char *, ...);
    bool lookupSlot(Value *, Value *, Value *, unsigned, int);
    bool assignSlot(Value *, Value *, Value *, int);
};
static_assert(__builtin_offsetof(Shared, strings) == 0x14, "x86 string table offset");
static_assert(sizeof(Value) == 8 && __builtin_offsetof(Value, bits) == 4 && sizeof(Shared) == 0xc0,
              "x86 VM layout");
static_assert(sizeof(Vm) == 0xa0, "x86 VM prefix extent");
} // namespace ABI
} // namespace AVS
