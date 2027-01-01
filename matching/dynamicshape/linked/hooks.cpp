#include "interfaces.hpp"
namespace AVS
{
namespace DynamicShape
{
extern "C" int __cdecl releaseTrail(Unknown *object, int)
{
    if (object)
        object->release();
    return 0;
}
} // namespace DynamicShape
} // namespace AVS
