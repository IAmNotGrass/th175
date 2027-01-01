#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
struct ChipMetadata : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void reserved12() = 0;
    virtual int dimensions(float *, float *, float *) = 0;
};
struct ChipBounds : ChipMetadata {
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual void reserved16() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual void reserved19() = 0;
    virtual void reserved20() = 0;
    virtual void reserved21() = 0;
    virtual void reserved22() = 0;
    virtual int bounds(void *) = 0;
};

int TileMapAPI::slot9(MapView *view, unsigned short id, IUnknown *resource) {
    if (!view || !resource)
        return 0x80070057;
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    unsigned short count = static_cast<unsigned short>(map->chips.end - map->chips.begin);
    if (count == 0xffff)
        return 0x80004005;
    map->lookup[id] = count;
    Chip chip{};
    chip.active = 1;
    chip.object = static_cast<Resource *>(resource);
    resource->retain();
    auto wrapper = new ChipResource;
    if (wrapper) {
        wrapper->index = id;
        wrapper->context = reinterpret_cast<ChipIndex *>(map);
    }
    chip.other = wrapper;
    float width, height, depth;
    static_cast<ChipMetadata *>(resource)->dimensions(&width, &height, &depth);
    chip.rest[2] = static_cast<int>(width);
    chip.rest[3] = static_cast<int>(height);
    chip.rest[5] = 15;
    ChipBounds *bounds;
    ChipMetadata *image, *fallback;
    if (resource->query(labels.regionId9, reinterpret_cast<void **>(&bounds)) >= 0) {
        struct Bounds {
            unsigned size;
            float left, top, width, height;
            float field5, field6, field7, field8, field9, field10;
        } data{};
        static_assert(sizeof(Bounds) == 44, "region information");
        data.size = sizeof(data);
        bounds->bounds(&data);
        chip.rest[0] = int(data.left);
        chip.rest[1] = int(data.top);
        chip.rest[2] = int(data.width);
        chip.rest[3] = int(data.height);
        bounds->release();
    } else if (resource->query(labels.imageId9, reinterpret_cast<void **>(&image)) >= 0) {
        float x, y, z;
        image->dimensions(&x, &y, &z);
        chip.rest[2] = int(x);
        chip.rest[3] = int(y);
        chip.rest[0] = 0;
        chip.rest[1] = 0;
        image->release();
    } else if (resource->query(labels.boundsFallback, reinterpret_cast<void **>(&fallback)) >= 0) {
        float x, y, z;
        fallback->dimensions(&x, &y, &z);
        chip.rest[2] = int(x);
        chip.rest[3] = int(y);
        chip.rest[0] = 0;
        chip.rest[1] = 0;
        fallback->release();
    }
    map->chips.pushRef(chip);
    for (auto p = map->layers.begin; p != map->layers.end; ++p)
        (*p)->enqueue(resource);
    return 0;
}

} // namespace TileMap
} // namespace AVS
