#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
LayerRef::~LayerRef() {}
void *LayerRef::get(int index) {
    if (!owner || index < 0)
        return nullptr;
    // x86 byte-address distance also defines the initially empty null range.
    unsigned bytes = reinterpret_cast<unsigned>(owner->layers.end) - reinterpret_cast<unsigned>(owner->layers.begin);
    int count = static_cast<int>(bytes) >> 2;
    if (index >= count)
        return nullptr;
    return owner->layers.begin[index];
}
} // namespace TileMap
} // namespace AVS
