// Shared x86 declarations and runtime model for the AVS function probes.
// The MSVC run time, allocators and services are modeled only at the observed ABI.
#pragma once
static_assert(sizeof(void *) == 4, "x86 only");
struct Id {
    unsigned words[4];
};
struct IUnknown {
    virtual int __stdcall query(const Id &, void **) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
// The native STL unit supplies its own exception and allocation declarations.
#ifndef AVS_INTERFACES_ONLY
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned);
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, memcmp)

extern "C" __declspec(noreturn) void __cdecl _invalid_parameter_noinfo_noreturn();
extern "C" void *__cdecl malloc(unsigned);
extern "C" void __cdecl free(void *) noexcept;
void __cdecl operator delete(void *, unsigned) noexcept;
// A module with a contiguous literal block supplies its two messages here.
#ifdef AVS_MESSAGES_HEADER
#include AVS_MESSAGES_HEADER
#else
extern const char unknownException[] = "Unknown exception";
extern const char badAllocation[] = "bad allocation";
#endif

// Model the MSVC x86 exception ABI without pulling in the C++ headers.
namespace std {
struct Message {
    const char *text;
    bool owned;
};

extern "C" void __cdecl __std_exception_copy(const Message *, Message *) noexcept;
extern "C" void __cdecl __std_exception_destroy(Message *) noexcept;

class exception {
  public:
    exception(const exception &) noexcept;
    virtual ~exception() noexcept {
        __std_exception_destroy(&message);
    }
    virtual const char *what() const noexcept;

  protected:
    explicit exception(const char *literal) noexcept : message{} {
        message.text = literal;
    }
    Message message;
};

inline exception::exception(const exception &source) noexcept : message{} {
    __std_exception_copy(&source.message, &message);
}

inline const char *exception::what() const noexcept {
    return message.text ? message.text : unknownException;
}

class bad_alloc : public exception {
  protected:
    explicit bad_alloc(const char *message) noexcept : exception(message) {
    }

  public:
    bad_alloc() noexcept;
    bad_alloc(const bad_alloc &) noexcept;
};

inline bad_alloc::bad_alloc() noexcept : exception(badAllocation) {
}
inline bad_alloc::bad_alloc(const bad_alloc &source) noexcept : exception(source) {
}

static_assert(sizeof(Message) == 8 && sizeof(exception) == 12 && sizeof(bad_alloc) == 12, "x86 only");
} // namespace std

#endif

// Slot 5 has one ABI. The neighbor cleanup permits unwinding at the
// call site while the global delete path uses a nonthrowing declaration.
struct AllocationService : IUnknown {
    virtual void *allocate(unsigned) = 0;
    virtual void reserved4() = 0;
    virtual void deallocate(void *) = 0;
};
struct Allocator : AllocationService {
    virtual void deallocate(void *) noexcept override = 0;
};
extern Allocator *allocator;
extern long long allocationCount;
#ifndef AVS_INTERFACES_ONLY
#ifndef AVS_DECLARE_DELETE_ONLY
void __cdecl operator delete(void *data) noexcept {
    --allocationCount;
    if (allocator)
        allocator->deallocate(data);
    else
        free(data);
}
#endif
__forceinline void *allocateStorage(unsigned size) {
    ++allocationCount;
    if (allocator)
        return allocator->allocate(size);
    if (auto result = malloc(size))
        return result;
    throw std::bad_alloc();
}

#endif

struct Logger : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void error(const char *, ...) = 0;
    virtual void warn(const char *, ...) = 0;
    virtual void info(const char *, ...) = 0;
    virtual void debug(const char *, ...) = 0;
};
struct Registry : IUnknown {
    virtual void add(IUnknown *) = 0;
    virtual void remove(IUnknown *) = 0;
};
template <class T> void drop(T *&p) {
    if (p) {
        p->release();
        p = nullptr;
    }
}
