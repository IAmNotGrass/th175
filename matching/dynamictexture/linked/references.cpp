#include "ripple.hpp"

extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, _InterlockedExchange)
namespace AVS
{
RefCounted::RefCounted() : refs(0)
{
    _InterlockedExchange(&refs, 0);
    active = true;
    _InterlockedExchange(&refs, 1);
}
unsigned __stdcall RefCounted::retain()
{
    return _InterlockedIncrement(&refs);
}
unsigned __stdcall RefCounted::release()
{
    long n = _InterlockedDecrement(&refs);
    if (n <= 0)
    {
        delete this;
        return 0;
    }
    return n;
}
} // namespace AVS
