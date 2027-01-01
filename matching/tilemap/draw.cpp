#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
struct LayerTarget : IUnknown {
    virtual void targetSlot3() = 0;
    virtual void select(Resource *) = 0;
    virtual void targetSlot5() = 0;
    virtual void targetSlot6() = 0;
    virtual void targetSlot7() = 0;
    virtual void targetSlot8() = 0;
    virtual void targetSlot9() = 0;
    virtual void targetSlot10() = 0;
    virtual void targetSlot11() = 0;
    virtual void position(float, float, float) = 0;
    virtual void targetSlot13() = 0;
    virtual void targetSlot14() = 0;
    virtual void targetSlot15() = 0;
    virtual void targetSlot16() = 0;
    virtual void targetSlot17() = 0;
    virtual void targetSlot18() = 0;
    virtual void targetSlot19() = 0;
    virtual void targetSlot20() = 0;
    virtual void targetSlot21() = 0;
    virtual void targetSlot22() = 0;
    virtual void bounds(int *, int *) = 0;
};
int Layer::draw(IUnknown *object) {
    if (closing == 1 || !map || !object)
        return 0x80004005;
    auto target = static_cast<LayerTarget *>(object);
    int minX, minY;
    target->bounds(&minX, &minY);
    int left = map->left;
    int top = map->top;
    int right = map->right;
    int bottom = map->bottom;
    for (int row = 0; row < map->view.height; ++row) {
        auto cell = cells + row * map->view.width;
        for (int col = 0; col < map->view.width; ++col, ++cell) {
            int px = col * map->view.depth;
            int py = row * map->view.depth;
            if (px < left || px > right || py < top || py > bottom)
                continue;
            auto id = map->lookup[cell->id];
            if (id == 0xffff)
                continue;
            auto chip = &map->chips.begin[id];
            if (!chip->active || !chip->object)
                continue;
            target->select(chip->object);
            target->position(float(px), float(py), 0.0f);
        }
    }
    return 0;
}

} // namespace TileMap
} // namespace AVS
