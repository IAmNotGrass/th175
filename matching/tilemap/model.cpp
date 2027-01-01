#include "types.hpp"

// Scratch arrays use a separate counter from ordinary allocations.
void *operator new[](unsigned size) {
    ++AVS::TileMap::scratchAllocationCount;
    if (allocator)
        return allocator->allocate(size);
    if (auto data = malloc(size))
        return data;
    throw std::bad_alloc();
}
void operator delete[](void *p) noexcept {
    --AVS::TileMap::scratchAllocationCount;
    if (allocator)
        allocator->deallocate(p);
    else
        free(p);
}

namespace AVS {
namespace TileMap {
bool ChipIdentity::acceptsId(const Id &id) {
    return memcmp(&id, &labels.chipId, 16) == 0;
}
template Chip *OwnedRange<Chip>::grow(Chip *, const Chip &);
int TileMapAPI::slot10(MapView *view, unsigned short id) {
    if (!view || id == 0xffff)
        return 0x80070057;
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    auto &lookup = map->lookup[id];
    auto index = lookup;
    if (index != 0xffff) {
        // Keep the 16-bit index and its widened value live across release().
        struct Index {
            unsigned short id;
            unsigned offset;
        };
        auto pair = [&]() { return Index{index, index}; }();
        map->chips.begin[pair.offset].active = 0;
        map->chips.begin[pair.id].object->release();
        map->chips.begin[pair.offset].object = nullptr;
        map->chips.begin[pair.offset].other->release();
        map->chips.begin[pair.offset].other = nullptr;
        lookup = 0xffff;
    }
    return 0;
}
int TileMapAPI::slot4(MapView *view) {
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    slot8(view);
    if (view->scratch) {
        --scratchAllocationCount;
        if (allocator)
            allocator->deallocate(view->scratch);
        else
            free(view->scratch);
        view->scratch = nullptr;
    }
    delete map;
    return 0;
}
int TileMapAPI::slot13(MapView *view, int x, int y, int width, int height) {
    if (!view)
        return 0x80070057;
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    map->left = x;
    map->right = x + width;
    map->top = y;
    map->bottom = y + height;
    return 0;
}
int TileMapAPI::slot5(MapView *view, int *width, int *height, int *depth) {
    if (!view || !width || !height || !depth)
        return 0x80004005;
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    *width = map->view.width;
    *height = map->view.height;
    *depth = map->view.depth;
    return 0;
}
int TileMapAPI::slot8(MapView *view) {
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    auto i = map->chips.begin;
    for (; i != map->chips.end; ++i) {
        if (i->object) {
            i->object->release();
            i->object = nullptr;
        }
        if (i->other) {
            i->other->release();
            i->other = nullptr;
        }
    }
    map->chips.end = map->chips.begin;
    for (unsigned i = 0; i < 65536; ++i)
        map->lookup[i] = 0xffff;
    return 0;
}
int TileMapAPI::layerCount(MapView *view) {
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    return map->layers.end - map->layers.begin;
}
int __stdcall TileMapAPI::query(const Id &key, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&key, &labels.apiId, 16))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall TileMapAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall TileMapAPI::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
bool Layer::acceptsId(const Id &id) {
    return memcmp(&id, &labels.layerRefId, 16) == 0;
}
int __stdcall Layer::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &labels.layerId, 16)) {
        *out = this;
        retain();
        return 0;
    }
    if (!memcmp(&id, &labels.layerId2, 16)) {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
int Layer::reset() {
    if (closing == 1 || !cells)
        return 0x80004005;
    int remaining = map->view.height * map->view.width;
    if (remaining > 0) {
        unsigned index = 0;
        do {
            cells[index].id = 0xffff;
            cells[index].fields[0] = 0;
            cells[index].fields[1] = 0;
            cells[index].fields[2] = 0;
            cells[index].fields[3] = 0;
            cells[index].fields[4] = 0;
            ++index;
        } while (--remaining);
    }
    return 0;
}
int Layer::setCell(int x, int y, unsigned short id) {
    if (closing == 1 || !cells || x < 0 || x >= map->view.width || y < 0 || y >= map->view.height)
        return 0x80004005;
    int index = map->view.width * y + x;
    cells[index].id = id;
    cells[index].fields[0] = 0;
    cells[index].fields[1] = 0;
    cells[index].fields[2] = 0;
    cells[index].fields[3] = 0;
    cells[index].fields[4] = 0;
    return 0;
}
unsigned short Layer::getCell(int x, int y) {
    if (closing == 1 || !cells || x < 0 || x >= map->view.width || y < 0 || y >= map->view.height)
        return 0xffff;
    return cells[map->view.width * y + x].id;
}
int Layer::enqueue(IUnknown *item) {
    if (!item)
        return 0x80004005;
    item->retain();
    queued.pushRef(item);
    return 0;
}
int TileMapAPI::slot6(MapView *view, int count) {
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    auto &layers = map->layers;
    for (auto it = layers.begin; it != layers.end; ++it) {
        auto layer = *it;
        if (layer)
            layer->release();
    }
    layers.end = layers.begin;
    for (int index = 0; index < count; ++index) {
        layers.push_back(new Layer);
        auto layer = layers.begin[index];
        layer->map = map;
        if (layer->cells) {
            --scratchAllocationCount;
            if (allocator)
                allocator->deallocate(layer->cells);
            else
                free(layer->cells);
        }
        layer->cells = new Cell[layer->map->view.width * layer->map->view.height];
        memset(layer->cells, 0, sizeof(Cell) * layer->map->view.width * layer->map->view.height);
        layer->reset();
    }
    return 0;
}
unsigned __stdcall Layer::retain() {
    _InterlockedIncrement(&layerReferences);
    return layerReferences;
}
unsigned __stdcall Layer::release() {
    long n = _InterlockedDecrement(&layerReferences);
    if (!n) {
        delete this;
        return 0;
    }
    return layerReferences;
}
int Layer::unsupportedTwo7(int, int) {
    return 0x80004005;
}
int Layer::unused9(float, float, float) {
    return 0x80004005;
}
int Layer::unused13(float, float, float) {
    return 0x80004005;
}
int Layer::unsupported17(int) {
    return 0x80004005;
}
int Layer::unknown20(int, int) {
    return 0;
}
void Layer::destroy() {
    auto resource = this;
    if (resource)
        delete resource;
}
Layer::~Layer() {
    --layerCount;
    {
        LayerLock lock(&mutex);
        closing = 1;
    }
    for (auto it = queued.begin; it != queued.end; ++it)
        (*it)->release();
    queued.end = queued.begin;
    // Finish the queue update before reading the cell allocation.
    _ReadWriteBarrier();
    if (cells) {
        --scratchAllocationCount;
        if (allocator)
            allocator->deallocate(cells);
        else
            free(cells);
        cells = nullptr;
    }
    if (map)
        map = nullptr;
}
extern "C" double __cdecl floor(double);
extern "C" double __cdecl ceil(double);
int Layer::update() {
    if (closing == 1 || !map)
        return 0x80004005;
    LayerLock lock(&mutex);
    int firstX = int(floor(double((x + offsetX) / map->view.depth)) - 1.0);
    if (firstX < 0)
        firstX = 0;
    int lastX = int(ceil(double((x + offsetX + width) / map->view.depth)) + 1.0);
    if (lastX >= map->view.width)
        lastX = map->view.width - 1;
    int firstY = int(floor(double((y + offsetY) / map->view.depth)) - 1.0);
    if (firstY < 0)
        firstY = 0;
    int lastY = int(ceil(double((y + offsetY + height) / map->view.depth)) + 1.0);
    if (lastY >= map->view.height)
        lastY = map->view.height - 1;
    for (int row = firstY; row <= lastY; ++row) {
        auto rowCells = cells + row * map->view.width;
        for (int col = firstX; col <= lastX; ++col) {
            auto cell = &rowCells[col];
            float px = float(col * map->view.depth) + offsetX - x;
            float py = float(row * map->view.depth) + offsetY - y;
            if (float(-map->view.depth) >= px || float(-map->view.depth) >= py ||
                px >= width || py >= height)
                continue;
            bool clip = clipped == 1;
            if (clip) {
                px = float(col * map->view.depth) * clipX + offsetX - x;
                py = float(row * map->view.depth) * clipY + offsetY - y;
            }
            auto id = map->lookup[cell->id];
            if (id == 0xffff)
                continue;
            auto chip = &map->chips.begin[id];
            if (!chip->active || !chip->object)
                continue;
            chip->object->m4();
            chip->object->m11(px, py, 0.0f);
            chip->object->m6(scaleX, scaleY, scaleZ);
            chip->object->m7(1, 1.0f);
            if (clipped == 1) {
                chip->object->m10(clipX, clipY, 1.0f);
            }
            chip->object->m12();
        }
    }
    return 0;
}

int Layer::m4() {
    x = 0;
    y = 0;
    width = 65535;
    height = 65535;
    offsetX = 0;
    offsetY = 0;
    scaleX = 1;
    scaleY = 1;
    scaleZ = 1;
    clipX = 1;
    clipY = 1;
    clipped = false;
    return 0;
}
int Layer::m5(float a, float b, float, float d, float e, float) {
    x = a;
    y = b;
    width = d;
    height = e;
    return 0;
}
int Layer::m6(float a, float b, float c) {
    scaleX = a;
    scaleY = b;
    scaleZ = c;
    return 0;
}
int Layer::m7(float, float, float) {
    return 0x80004005;
}
int Layer::m8(float a, float b, float) {
    clipX = a;
    clipY = b;
    clipped = true;
    return 0x80004005;
}
int Layer::m9(float a, float b, float) {
    offsetX = a;
    offsetY = b;
    return 0;
}

int Layer::unsupported2(int, int) {
    return 0x80004005;
}
int Layer::unsupported1(int) {
    return 0x80004005;
}
int Layer::unsupported0() {
    return 0x80004005;
}
bool Layer::alwaysTrue() {
    return true;
}
} // namespace TileMap
} // namespace AVS

namespace AVS {
namespace TileMap {
extern TileMapAPI *instance;
struct GameApp : IUnknown {
    virtual void r3() = 0;
    virtual void r4() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void r7() = 0;
    virtual int width() = 0;
    virtual int height() = 0;
};

extern GameApp *gameApp;
} // namespace TileMap
} // namespace AVS

#include "bindings.hpp"

namespace AVS {
namespace TileMap {
extern IUnknown *service22644, *service22638, *service22630;
extern Registry *registry;
extern Logger *logger;
extern unsigned interactiveCount;
extern "C" int __stdcall avs_interactive() {
    ++interactiveCount;
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (registry)
            registry->remove(instance);
        if (instance->release() && logger)
            logger->warn(labels.logFormat, labels.moduleName, labels.refError);
    }
    drop(service22644);
    drop(script);
    drop(gameApp);
    drop(registry);
    drop(service22638);
    drop(service22630);
    drop(allocator);
    if (logger)
        logger->info(labels.logFormat, labels.moduleName, labels.stopped);
    drop(logger);
    return 0;
}
} // namespace TileMap
} // namespace AVS

inline void *operator new(unsigned, void *p) noexcept {
    return p;
}
inline void operator delete(void *, void *) noexcept {
}
namespace AVS {
namespace TileMap {

MapView *TileMapAPI::slot3(int w, int h, int d, int count) {
    Context *map = new Context(this, w, h, d, count);
    auto view = &map->view;
    slot6(view, count);
    view->scratch = nullptr;
    return view;
}
extern IUnknown *service2264c, *service2262c;
struct MapFile : IUnknown {
    virtual int read(void *, unsigned) = 0;
    virtual int write(const void *, unsigned) = 0;
    virtual int seek(int) = 0;
    virtual int close() = 0;
    virtual long long length() = 0;
};
struct MapFiles : IUnknown {
    virtual void reserved3() = 0;
    virtual MapFile *openRead(const char *, int) = 0;
    virtual MapFile *openWrite(const char *, int) = 0;
};
struct MapFileHeader {
    char magic[4];
    unsigned headerBytes;
    int height, width, depth, layers;
    unsigned layerBytes, dataOffset;
};
static_assert(sizeof(MapFileHeader) == 32, "ATM1 file header");
struct ChipFileHeader {
    unsigned magic, headerBytes, count, propertyBytes, dataOffset;
};
static_assert(sizeof(ChipFileHeader) == 20, "ATD1 file header");
int TileMapAPI::slot11(MapView *view, const char *chipPath, const char *mapPath) {
    if (!service2264c)
        return 0x80004005;
    if (!view || (!chipPath && !mapPath))
        return 0x80070057;
    auto map = Context::from(view);
    if (!map)
        return 0x80004005;
    if (chipPath) {
        auto file = static_cast<MapFiles *>(service2264c)->openWrite(chipPath, 0);
        if (file) {
            ChipFileHeader header;
            header.magic = 0x31445441; // ATD1
            header.headerBytes = sizeof(header);
            header.count = 0;
            for (int id = 0; id < 65535; ++id)
                if (map->view.table->get(id))
                    ++header.count;
            header.dataOffset = header.headerBytes;
            constexpr unsigned propertyBytes = sizeof(Chip::group) + sizeof(Chip::rest);
            header.propertyBytes = propertyBytes;
            file->write(&header, sizeof(header));
            for (unsigned short id = 0; id < 65535; ++id) {
                unsigned short ordinal = map->lookup[id];
                if (!map->view.table->get(id))
                    continue;
                file->write(&id, sizeof(id));
                auto chip = map->chips.begin + ordinal;
                file->write(&chip->group, propertyBytes);
                alignas(16) unsigned info[5]{};
                chip->object->serialize(info, sizeof(info));
                auto data = new unsigned char[info[0]];
                memcpy(data, info, sizeof(info[0]));
                if (chip->object->serialize(data, info[0]) >= 0)
                    file->write(data, info[0]);
                delete[] data;
            }
            file->close();
            file->release();
        }
    }
    if (mapPath) {
        auto file = static_cast<MapFiles *>(service2264c)->openWrite(mapPath, 0);
        if (file) {
            MapFileHeader header;
            memcpy(header.magic, labels.mapFileMagic, sizeof(header.magic));
            header.headerBytes = sizeof(header);
            header.width = view->width;
            header.height = view->height;
            header.depth = view->depth;
            header.layers = view->layerTotal;
            header.layerBytes = header.height * header.width * sizeof(unsigned short);
            header.dataOffset = header.headerBytes;
            file->write(&header, sizeof(header));
            auto buffer = new unsigned short[header.height * header.width];
            for (int index = 0; index < header.layers; ++index) {
                auto out = buffer;
                for (int y = 0; y < header.height; ++y) {
                    for (int x = 0; x < header.width; ++x)
                        *out++ = static_cast<Layer *>(map->view.layerGetter->get(index))->getCell(x, y);
                }
                file->write(buffer, header.layerBytes);
            }
            delete[] buffer;
            file->close();
            file->release();
        }
    }
    return 0;
}

MapView *TileMapAPI::slot12(const char *chipPath, const char *mapPath, bool allChips) {
    if (!service2264c || !chipPath || !mapPath)
        return nullptr;
    MapView *view = nullptr;
    auto file = static_cast<MapFiles *>(service2264c)->openRead(mapPath, 0);
    if (file) {
        MapFileHeader header{};
        file->read(&header, sizeof(header));
        if (memcmp(header.magic, labels.mapFileMagic, 4)) {
            slot4(view);
            file->close();
            file->release();
            return nullptr;
        }
        view = slot3(header.width, header.height, header.depth, header.layers);
        auto map = Context::from(view);
        if (!view || !map) {
            slot4(view);
            file->close();
            file->release();
            return nullptr;
        }
        if (!allChips) {
            view->scratch = new unsigned[65536];
            // The observed byte count stops three bytes short of the full array.
            memset(view->scratch, 0, 65535u * sizeof(unsigned) + 1);
        } else
            view->scratch = nullptr;
        auto buffer = new unsigned short[header.height * header.width];
        for (int index = 0; index < header.layers; ++index) {
            file->read(buffer, header.layerBytes);
            auto in = buffer;
            for (int y = 0; y < header.height; ++y) {
                for (int x = 0; x < header.width; ++x) {
                    unsigned short id = *in++;
                    if (id == 65535)
                        continue;
                    if (view->scratch)
                        ++static_cast<unsigned *>(view->scratch)[id];
                    static_cast<Layer *>(map->view.layerGetter->get(index))->setCell(x, y, id);
                }
            }
        }
        delete[] buffer;
        file->close();
        file->release();
    }
    slot14(view, chipPath);
    // The historical path assumes a successfully opened map at this point.
    if (view->scratch) {
        delete[] static_cast<unsigned *>(view->scratch);
        view->scratch = nullptr;
    }
    return view;
}

struct ResourceFactory : IUnknown {
    virtual void factoryReserved3() = 0;
    virtual void factoryReserved4() = 0;
    virtual void factoryReserved5() = 0;
    virtual void factoryReserved6() = 0;
    virtual void factoryReserved7() = 0;
    virtual IUnknown *fromBytes(const void *) = 0;
};
__forceinline unsigned word32(const unsigned char *p) {
    unsigned value;
    memcpy(&value, p, sizeof value);
    return value;
}
__forceinline unsigned short word16(const unsigned char *p) {
    unsigned short value;
    memcpy(&value, p, sizeof value);
    return value;
}
__forceinline unsigned char *scratchBytes(unsigned size) {
    ++scratchAllocationCount;
    if (allocator)
        return static_cast<unsigned char *>(allocator->allocate(size));
    if (auto result = malloc(size))
        return static_cast<unsigned char *>(result);
    throw std::bad_alloc();
}
__forceinline void discardScratch(void *p) noexcept {
    --scratchAllocationCount;
    if (allocator)
        allocator->deallocate(p);
    else
        free(p);
}
__forceinline int TileMapAPI::importChips(MapView *view, const unsigned char *data) {
    if (!data)
        return 0x80070057;
    slot8(view);
    auto cursor = data + 20;
    if (word32(data) != 0x31445441 || word32(data + 12) > 108)
        return 0x80004005;
    for (unsigned short ordinal = 0; ordinal < static_cast<int>(word32(data + 8)); ++ordinal) {
        unsigned short id = word16(cursor);
        cursor += 2;
        auto properties = cursor;
        cursor += 108;
        auto payload = cursor;
        cursor += word32(cursor);
        if (view->scratch && !static_cast<unsigned *>(view->scratch)[id])
            continue;
        unsigned key = word16(properties - 2);
        struct Accepted {
            unsigned short id;
            unsigned key;
            const unsigned char *payload;
        };
        Accepted accepted{id, key, payload};
        auto resource = static_cast<ResourceFactory *>(service22644)->fromBytes(accepted.payload);
        if (slot9(view, accepted.id, resource) >= 0)
            memcpy(view->table->get(accepted.key), properties, word32(data + 12));
        resource->release();
    }
    return 0;
}
int TileMapAPI::slot14(MapView *view, const char *path) {
    if (!view || !path)
        return 0x80070057;
    auto file = static_cast<MapFiles *>(service2264c)->openRead(path, 0);
    if (!file)
        return 0x80004005;
    int bytes = static_cast<int>(file->length());
    if (bytes < 4) {
        file->close();
        file->release();
        return 0x80004005;
    }
    auto data = scratchBytes(bytes);
    file->read(data, bytes);
    file->close();
    file->release();
    int result = 0x80004005;
    if (memcmp(data, "ATD1", 4) == 0)
        result = importChips(view, data);
    discardScratch(data);
    return result;
}

extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(labels.allocId, reinterpret_cast<void **>(&allocator));
    if (host->query(labels.registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(labels.loggerId, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    if (host->query(labels.service2264cId, reinterpret_cast<void **>(&service2264c)) < 0)
        return 0x80004005;
    if (host->query(labels.gameAppId, reinterpret_cast<void **>(&gameApp)) < 0) {
        if (logger)
            logger->error(labels.logFormat, labels.moduleName, labels.noApp);
        return 0x80004005;
    }
    gameApp->width();
    gameApp->height();
    if (host->query(labels.service22630Id, reinterpret_cast<void **>(&service22630)) < 0)
        return 0x80004005;
    if (service22630->query(labels.service22638Id, reinterpret_cast<void **>(&service22638)) < 0)
        return 0x80004005;
    if (host->query(labels.service22644Id, reinterpret_cast<void **>(&service22644)) < 0) {
        if (logger)
            logger->error(labels.logFormat, labels.moduleName, labels.noGraphics);
        return 0x80004005;
    }
    if (host->query(labels.service2262cId, reinterpret_cast<void **>(&service2262c)) < 0) {
        if (logger)
            logger->error(labels.logFormat, labels.moduleName, labels.noOther);
        return 0x80004005;
    }
    TileMapAPI *p = static_cast<TileMapAPI *>(allocateStorage(sizeof(TileMapAPI)));
    if (p) {
        new (p) TileMapAPI();
        auto r = registry;
        instance = p;
        r->add(p);
    } else {
        instance = nullptr;
        if (logger)
            logger->error(labels.logFormat, labels.moduleName, labels.noMemory);
        return 0x80004005;
    }
    if (host->query(labels.scriptId, reinterpret_cast<void **>(&script)) < 0) {
        if (logger)
            logger->warn(labels.logFormat, labels.moduleName, labels.noScript);
    } else if (initializeBindings() < 0 && logger)
        logger->error(labels.logFormat, labels.moduleName, labels.initFailure);
    if (logger)
        logger->info(labels.logFormat, labels.moduleName, labels.initialized);
    return 0;
}
} // namespace TileMap
} // namespace AVS
