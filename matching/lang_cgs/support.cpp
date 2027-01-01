// This diagnostic binary has no entry point and must never be loaded.
// This file is only compiled for the function probes, with /GL disabled.
// No support section contributes to the comparison. The compiler-generated
// .iobj must contain every registered function and every registered literal.
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange)
#include "probe_types.hpp"
Allocator *allocator;
long long allocationCount;
long long arrayAllocationCount;
extern "C" {
void *typeInfoTable;
unsigned long long printfFlags;
unsigned __security_cookie;
void __fastcall __security_check_cookie(unsigned) {
}
int __cdecl __CxxFrameHandler3(...) {
    return 0;
}
void __cdecl __std_terminate() {
}
int __cdecl _purecall() {
    return 0;
}
void __cdecl __std_exception_copy(const void *, void *) {
}
void __cdecl __std_exception_destroy(void *) {
}
void *__cdecl memchr(const void *, int, unsigned);
#pragma function(memchr)
void *__cdecl memchr(const void *, int, unsigned) {
    return nullptr;
}
void __cdecl free(void *) {
}
void *__cdecl malloc(unsigned) {
    return nullptr;
}
int __cdecl atexit(void(__cdecl *)()) {
    return 0;
}
int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *, void *, char *) {
    return 0;
}
void __cdecl _invalid_parameter_noinfo_noreturn() {
    for (;;) {
    }
}
__declspec(noreturn) void __stdcall throwPlaceholder(void *, void *) {
    for (;;) {
    }
}
int __cdecl _Mtx_lock(void *) {
    return 0;
}
int __cdecl _Mtx_unlock(void *) {
    return 0;
}
void __cdecl _Mtx_init_in_situ(void *, int) {
}
void __cdecl _Mtx_destroy_in_situ(void *) {
}
void __cdecl mutexError(int) {
    for (;;) {
    }
}
}
#pragma comment(linker, "/alternatename:??_7type_info@@6B@=_typeInfoTable")
#pragma comment(linker, "/alternatename:__CxxThrowException@8=_throwPlaceholder@8")
void __cdecl operator delete(void *, unsigned) noexcept {
}
namespace std {
void __cdecl _Xout_of_range(const char *) {
    for (;;) {
    }
}
void __cdecl _Xlength_error(const char *) {
    for (;;) {
    }
}
} // namespace std

extern "C" {
int _fltused;
double __cdecl floor(double);
double __cdecl ceil(double);
#pragma function(floor, ceil)
double __cdecl floor(double x) { return x; }
double __cdecl ceil(double x) { return x; }
// PE32 load configuration through SEHandlerCount. Let link.exe populate
// the exception-handler metadata even for this non-runnable diagnostic.
extern const unsigned __safe_se_handler_table[];
extern const unsigned char __safe_se_handler_count;
struct LoadConfig {
    unsigned size;
    unsigned reserved[14];
    const unsigned *cookie;
    const unsigned *handlers;
    const unsigned char *count;
};
static_assert(sizeof(LoadConfig) == 72, "PE32 load configuration");
extern const LoadConfig _load_config_used = {
    sizeof(LoadConfig), {}, &__security_cookie, __safe_se_handler_table, &__safe_se_handler_count};
void *__cdecl memcpy(void *, const void *, unsigned);
void *__cdecl memset(void *, int, unsigned);
#pragma function(memset, memcpy)
void *__cdecl memcpy(void *d, const void *, unsigned) {
    return d;
}
void *__cdecl memset(void *d, int, unsigned) {
    return d;
}
}

extern "C" void *__cdecl memmove(void *d, const void *, unsigned);
#pragma function(memmove)
extern "C" void *__cdecl memmove(void *d, const void *, unsigned) {
    return d;
}

namespace AVS {
namespace CGS {
extern "C" int __fastcall cgsPeek(Lexical *);
Operation *ParserCalls::primary(Operation *) {
    return nullptr;
}
extern "C" int __fastcall cgsPeek(Lexical *) {
    return 0;
}

int API::compile(const char *) {
    return 0;
}
int API::compileFile(const char *) {
    return 0;
}
API *api;
struct Squirrel;
Squirrel *g_squirrel;
int g_callbackCount;
Registry *registry;
Logger *logger;
struct ValueService;
ValueService *service78;
IUnknown *service7c;

int VM::slot4() {
    return 0;
}

} // namespace CGS
} // namespace AVS
