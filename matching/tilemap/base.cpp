#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
unsigned __stdcall RefCounted::retain() {
    return _InterlockedIncrement(&references);
}
unsigned __stdcall RefCounted::release() {
    long n = _InterlockedDecrement(&references);
    if (n <= 0) {
        delete this;
        return 0;
    }
    return n;
}
RefCounted::~RefCounted() {}
} // namespace AVS
