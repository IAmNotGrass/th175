#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

extern const char badArrayLength[] = "bad array new length";
extern const char vectorTooLong[] = "vector too long";
namespace std {
__declspec(noreturn) void __cdecl _Xlength_error(const char *);
__declspec(noinline) __declspec(noreturn) void failVector() {
    _Xlength_error(vectorTooLong);
}
}
