#pragma once
// Shared declarations for the model and the non-LTCG link probe.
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

namespace CGS {
#include "records.hpp"
struct Thread;
class Resolver;
struct Program;
struct Operation;
class Lexical;

using Entry = IUnknown;
template <class T> struct ListStorage {
    T *first, *last, *limit;
    static constexpr unsigned maxCount = ~0u / sizeof(T);
    unsigned nextCapacity(unsigned need) const noexcept {
        const unsigned old = limit - first;
        if (old > maxCount - old / 2)
            return maxCount;
        const unsigned next = old + old / 2;
        if (next < need)
            return need;
        return next;
    }

    __forceinline T *grow(T *, T *);
};

struct DepthList : ListStorage<unsigned> {
    __declspec(noinline) unsigned *insert(unsigned *position, unsigned *source);
    void append(unsigned value) {
        if (last != limit)
            *last++ = value;
        else
            insert(last, &value);
    }
};

struct PointerList : ListStorage<Entry *> {
    __forceinline void append(Entry *const &value) {
        if (last != limit)
            *last++ = value;
        else
            insert(last, const_cast<Entry **>(&value));
    }
    void reset() noexcept;
    __declspec(noinline) Entry **insert(Entry **, Entry **);
};

class API : public RefCounted {
  public:
    int __stdcall query(const Id &, void **) override;
    ~API() override;
    virtual int compile(const char *);
    virtual int compileFile(const char *);
    virtual int wakeup(Thread *);
    virtual Resolver *createResolver();
    virtual int slot8(int);
    virtual int slot9(int);
};

class VM : public IUnknown {
  public:
    long references;
    Program *context;
    int reserved;
    Frame stack[1000];
    Frame *base, *top;
    int selected, current;
    DepthList pending;
    PointerList listeners;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int slot3() {
        return current;
    }
    virtual int slot4();
    virtual int slot5();
    virtual int slot6(const char *, int, int, int);
    virtual int slot7(IUnknown *);
    virtual int slot8(IUnknown *);
    virtual int slot9(int) {
        return 0;
    }
    virtual int slot10() {
        return 0;
    }
    virtual ~VM();
    Frame pop() {
        return *--top;
    }
    void push(Frame item) {
        *top = item;
        ++top;
    }
    int enterFrame(unsigned, unsigned);
    int leaveFrame();
    __declspec(noinline) int findName(const char *);
};

struct ParserCalls {
    virtual ~ParserCalls() = default;
    Operation *emit(Operation *, int, int = 0, int = 0, double = 0.0);
    Operation *primary(Operation *);
};

} // namespace CGS
} // namespace AVS
