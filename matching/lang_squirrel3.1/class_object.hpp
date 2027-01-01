#pragma once

#include "vm.hpp"

namespace AVS {
namespace ABI {
struct ClassObject : Collectable {
    ~ClassObject() override;
    void release() override;
    unsigned type() const override;
    char reserved0c[0xc4];
    void *userPointer;
    int (__cdecl *releaseHook)(void *, int);
    char reservedd8[8];
    int size;
};

static_assert(sizeof(ClassObject) == 0xe4, "x86 class allocation size");

struct TableObject;
struct Delegable : Collectable {
    unsigned reserved0c[3];
    TableObject *delegate;
    virtual void mark(Collectable **);
    virtual void finalize();
    virtual bool getMetaMethod(Vm *, int, Value &);
};
struct TableObject : Delegable {
    bool get(const Value &, Value &);
    TableObject(Shared *, int);
    ~TableObject() override;
    void release() override;
    unsigned type() const override;
    unsigned reserved1c[3];
    int size;
    unsigned revision;
};
static_assert(sizeof(Delegable) == 0x1c, "x86 delegate prefix");
static_assert(sizeof(TableObject) == 0x30, "x86 table allocation");
struct ArrayObject : Collectable {
    ArrayObject(Shared *, int);
    ~ArrayObject() override;
    void release() override;
    unsigned type() const override;
    unsigned reserved0c[3];
    void *items;
    int size;
    unsigned capacity;
};
static_assert(sizeof(ArrayObject) == 0x24, "x86 array allocation");
} // namespace ABI
} // namespace AVS
