#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
Context::~Context() {
    _ReadWriteBarrier();
    auto it = layers.begin;
    for (; it != layers.end; ++it) {
        auto layer = *it;
        if (layer) {
            {
                LayerLock lock(&layer->mutex);
                layer->closing = 1;
            }
            static_cast<Layer *>(*it)->release();
        }
    }
    layers.end = layers.begin;
    _ReadWriteBarrier();
    auto chip = chips.begin;
    for (; chip != chips.end; ++chip) {
        if (chip->other) {
            chip->other->release();
            chip->other = nullptr;
        }
        if (chip->object) {
            chip->object->release();
            chip->object = nullptr;
        }
    }
    chips.end = chips.begin;
    _ReadWriteBarrier();
    if (owner)
        owner->release();
}
} // namespace TileMap
} // namespace AVS
