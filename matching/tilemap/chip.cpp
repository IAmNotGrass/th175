#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
ChipRef::~ChipRef() {}
void *ChipRef::get(unsigned id) {
    if (id > 0xfffe)
        return nullptr;
    auto index = owner->lookup[id];
    if (index == 0xffff || !owner->chips.begin[index].active
        || !owner->chips.begin[index].object)
        return nullptr;
    return &owner->chips.begin[index].group;
}
} // namespace TileMap
} // namespace AVS
