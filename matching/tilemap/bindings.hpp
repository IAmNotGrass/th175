#pragma once
// This model uses the native declarations from types.hpp and model.cpp.
namespace AVS {
namespace TileMap {
extern "C" unsigned long long printfFlags;
extern "C" __declspec(noinline) inline unsigned long long *__cdecl __local_stdio_printf_options() {
    return &printfFlags;
}
extern "C" int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *,
                                               void *, char *);
extern "C" int __cdecl formatText(char *out, const char *format, ...) {
    int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, out, ~0u, format, nullptr,
                                         reinterpret_cast<char *>(&format) + 4);
    return result < 0 ? -1 : result;
}
// Keep the call opaque to LTCG. LINK resolves this alias to formatText.
extern "C" int __cdecl composeText(char *, const char *, ...);

using Vm = void *;
using Callback = int(__cdecl *)(Vm);
struct ScriptObject {
    unsigned type, value;
};
static_assert(sizeof(ScriptObject) == 8, "two-word script handle");
struct ScriptService : IUnknown {
    virtual void reserved3() = 0;
    virtual Vm rootVm() = 0;
    void *reserved004[25];
    void(__cdecl *popCount)(Vm, int);
    void *reserved06c;
    void(__cdecl *remove)(Vm, int);
    int(__cdecl *getTop)(Vm);
    void(__cdecl *setTop)(Vm, int);
    void *reserved07c[4];
    void(__cdecl *newTable)(Vm);
    void *reserved090[2];
    void(__cdecl *pushClosure)(Vm, Callback, int);
    void *reserved09c[4];
    void(__cdecl *pushString)(Vm, const char *, int);
    void(__cdecl *pushFloat)(Vm, float);
    void(__cdecl *pushInteger)(Vm, int);
    void(__cdecl *pushBool)(Vm, int);
    void *reserved0bc[11];
    int(__cdecl *getString)(Vm, int, const char **);
    int(__cdecl *getInteger)(Vm, int, int *);
    int(__cdecl *getFloat)(Vm, int, float *);
    int(__cdecl *getBool)(Vm, int, int *);
    void *reserved0f8;
    int(__cdecl *getPointer)(Vm, int, void **);
    void *reserved100[10];
    int(__cdecl *setInstance)(Vm, int, void *);
    int(__cdecl *getInstance)(Vm, int, void **, void *);
    void *reserved130;
    int(__cdecl *newClass)(Vm, int);
    int(__cdecl *makeInstance)(Vm, int);
    void *reserved13c[8];
    void(__cdecl *pushRoot)(Vm);
    void *reserved160;
    void(__cdecl *pushConstants)(Vm);
    void *reserved168[2];
    int(__cdecl *newSlot)(Vm, int, int);
    void *reserved174[2];
    int(__cdecl *getSlot)(Vm, int);
    void *reserved180;
    int(__cdecl *setSlot)(Vm, int);
    void *reserved188[9];
    int(__cdecl *setDelegate)(Vm, int);
    void *reserved1b0[11];
    int(__cdecl *raiseError)(Vm, const char *);
    void *reserved1e0[3];
    int(__cdecl *getObject)(Vm, int, ScriptObject *);
    void(__cdecl *pushObject)(Vm, ScriptObject);
    void(__cdecl *addRef)(Vm, ScriptObject *);
};
static_assert(sizeof(ScriptService) == 0x1f8, "interface prefix through addRef");

extern ScriptService *script;
extern ScriptObject chipClass, chipsClass, layerClass, layersClass;



__forceinline void bindMethod(Vm vm, const char *name, Callback method) {
    script->pushString(vm, name, -1);
    script->pushClosure(vm, method, 0);
    script->newSlot(vm, -3, 0);
}
__forceinline void bindGlobal(Vm vm, const char *name, Callback method) {
    script->pushRoot(vm);
    bindMethod(vm, name, method);
    script->popCount(vm, 1);
}
__forceinline void saveClass(Vm vm, ScriptObject &type) {
    script->getObject(vm, -1, &type);
    script->addRef(vm, &type);
    script->popCount(vm, 1);
}
__forceinline void pushInstance(Vm vm, const ScriptObject &type, void *value) {
    script->pushObject(vm, type);
    script->makeInstance(vm, -1);
    script->remove(vm, -2);
    script->setInstance(vm, -1, value);
}
__forceinline void attachView(Vm vm, const char *name, const ScriptObject &type, MapView *map) {
    script->pushString(vm, name, -1);
    pushInstance(vm, type, map);
    script->newSlot(vm, -3, 0);
}
__forceinline void mapFromSlot(Vm vm, const char *name, int index, MapView *&map) {
    script->pushString(vm, name, -1);
    if (script->getSlot(vm, index) == 0)
        script->getInstance(vm, -1, reinterpret_cast<void **>(&map), nullptr);
    script->popCount(vm, 1);
}
template <class T> __forceinline void boundInstance(Vm vm, int index, T *&result) {
    script->getInstance(vm, index, reinterpret_cast<void **>(&result), nullptr);
}


extern "C" int __cdecl writeChipList(Vm vm) {
    return script->raiseError(vm, labels.names.chipsReadOnly);
}
extern "C" int __cdecl readLayer(Vm vm) {
    return script->raiseError(vm, labels.names.layerNoLookup);
}
extern "C" int __cdecl writeLayer(Vm vm) {
    return script->raiseError(vm, labels.names.layerReadOnly);
}
extern "C" int __cdecl layerPut(Vm vm) {
    Layer *layer = nullptr;
    boundInstance(vm, 1, layer);
    if (!layer)
        return script->raiseError(vm, labels.names.invalidPutInstance);
    if (script->getTop(vm) - 1 != 3)
        return script->raiseError(vm, labels.names.invalidPutArgs);
    int x = -1, y = -1, id = 0xffff;
    script->getInteger(vm, 2, &x);
    script->getInteger(vm, 3, &y);
    script->getInteger(vm, 4, &id);
    layer->setCell(x, y, static_cast<unsigned short>(id));
    return 0;
}
extern "C" int __cdecl layerGet(Vm vm) {
    Layer *layer = nullptr;
    boundInstance(vm, 1, layer);
    if (!layer)
        return script->raiseError(vm, labels.names.invalidGetInstance);
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.names.invalidGetArgs);
    int x = -1, y = -1;
    script->getInteger(vm, 2, &x);
    script->getInteger(vm, 3, &y);
    auto result = layer->getCell(x, y);
    script->pushInteger(vm, result);
    return 1;
}
extern "C" int __cdecl layerClear(Vm vm) {
    Layer *layer = nullptr;
    boundInstance(vm, 1, layer);
    if (!layer)
        return script->raiseError(vm, labels.names.invalidClearInstance);
    if (script->getTop(vm) - 1 != 0)
        return script->raiseError(vm, labels.names.invalidClearArgs);
    layer->reset();
    return 0;
}
extern "C" int __cdecl layerPlot(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.names.invalidPlotArgs);
    Layer *layer = nullptr;
    boundInstance(vm, 1, layer);
    if (!layer)
        return script->raiseError(vm, labels.names.invalidPlotInstance);
    IUnknown *target = nullptr;
    boundInstance(vm, 2, target);
    if (!target)
        return script->raiseError(vm, labels.names.invalidPlotTarget);
    IUnknown *canvas = nullptr;
    if (target->query(labels.names.canvasId, reinterpret_cast<void **>(&canvas)) < 0)
        return script->raiseError(vm, labels.names.invalidPlotCanvas);
    layer->draw(canvas);
    canvas->release();
    return 0;
}
extern "C" int __cdecl writeLayerList(Vm vm) {
    return script->raiseError(vm, labels.names.layersReadOnly);
}
extern "C" int __cdecl layerLength(Vm vm) {
    MapView *map = nullptr;
    boundInstance(vm, 1, map);
    if (!map)
        return script->raiseError(vm, labels.names.invalidLength);
    script->pushInteger(vm, map->layerTotal);
    return 1;
}
extern "C" int __cdecl writeMap(Vm vm) {
    return script->raiseError(vm, labels.names.mapReadOnly);
}
extern "C" int __cdecl readMap(Vm vm) {
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.propertyChip, -3, map);
    const char *key;
    script->getString(vm, 2, &key);
    if (strcmp(key, labels.names.propertyRows) == 0)
        script->pushInteger(vm, map->height);
    else if (strcmp(key, labels.names.propertyCols) == 0)
        script->pushInteger(vm, map->width);
    else if (strcmp(key, labels.names.propertyGridsize) == 0)
        script->pushInteger(vm, map->depth);
    else if (strcmp(key, labels.names.propertyNumlayer) == 0)
        script->pushInteger(vm, map->layerTotal);
    else
        return script->raiseError(vm, labels.names.indexNotFound);
    return 1;
}
extern "C" int __cdecl destroyMap(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.names.invalidDestroy);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.destroyChip, -2, map);
    instance->slot4(map);
    return 0;
}
extern "C" int __cdecl clearChips(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, labels.names.invalidClearChips);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.clearChipsChip, -2, map);
    instance->slot8(map);
    return 0;
}
extern "C" int __cdecl defineChip(Vm vm) {
    if (script->getTop(vm) - 1 != 3)
        return script->raiseError(vm, labels.names.invalidDefineChip);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.defineChipChip, -4, map);
    IUnknown *obj = nullptr;
    script->getPointer(vm, 3, reinterpret_cast<void **>(&obj));
    if (!obj)
        script->getInstance(vm, 3, reinterpret_cast<void **>(&obj), nullptr);
    IUnknown *resource = nullptr;
    if (obj)
        obj->query(labels.names.resourceId, reinterpret_cast<void **>(&resource));
    int id = 256;
    script->getInteger(vm, 4, &id);
    if (resource) {
        instance->slot9(map, static_cast<unsigned short>(id), resource);
        resource->release();
    }
    return 0;
}
extern "C" int __cdecl deleteChip(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, labels.names.invalidDeleteChip);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.deleteChipChip, -3, map);
    int id = -1;
    script->getInteger(vm, 3, &id);
    instance->slot10(map, static_cast<unsigned short>(id));
    return 0;
}
extern "C" int __cdecl setActiveArea(Vm vm) {
    if (script->getTop(vm) - 1 != 5)
        return script->raiseError(vm, labels.names.invalidArea);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.areaChip, -6, map);
    int left, top, width, height;
    script->getInteger(vm, 3, &left);
    script->getInteger(vm, 4, &top);
    script->getInteger(vm, 5, &width);
    script->getInteger(vm, 6, &height);
    instance->slot13(map, left, top, width, height);
    return 0;
}
extern "C" int __cdecl loadMap(Vm vm) {
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.loadChip, -3, map);
    const char *path;
    script->getString(vm, 2, &path);
    auto result = instance->slot14(map, path) >= 0;
    script->pushBool(vm, result);
    return 1;
}
extern "C" int __cdecl storeMap(Vm vm) {
    if (script->getTop(vm) - 1 != 3)
        return script->raiseError(vm, labels.names.invalidStore);
    MapView *map = nullptr;
    mapFromSlot(vm, labels.names.storeChip, -4, map);
    const char *a = nullptr, *b = nullptr;
    script->getString(vm, 3, &a);
    script->getString(vm, 4, &b);
    auto result = instance->slot11(map, a, b);
    script->pushInteger(vm, result);
    return 1;
}
extern "C" int __cdecl restoreMap(Vm vm) {
    int count = script->getTop(vm) - 1;
    if (count < 2)
        return script->raiseError(vm, labels.names.invalidRestore);
    const char *a = nullptr, *b = nullptr;
    int flag = 0;
    script->getString(vm, 2, &a);
    script->getString(vm, 3, &b);
    if (count >= 3)
        script->getBool(vm, 4, &flag);
    auto map = instance->slot12(a, b, flag == 1);
    if (!map)
        return 0;
    script->newTable(vm);
    script->newTable(vm);
    bindMethod(vm, labels.names.restoredGet, readMap);
    bindMethod(vm, labels.names.restoredSet, writeMap);
    script->setDelegate(vm, -2);
    attachView(vm, labels.names.restoredLayer, layersClass, map);
    attachView(vm, labels.names.restoredChip, chipsClass, map);
    return 1;
}
extern "C" int __cdecl createMap(Vm vm) {
    if (script->getTop(vm) - 1 != 4)
        return script->raiseError(vm, labels.names.invalidCreate);
    int width = 256;
    script->getInteger(vm, 2, &width);
    int height = 256;
    script->getInteger(vm, 3, &height);
    int gridSize = 32;
    script->getInteger(vm, 4, &gridSize);
    int layers = 1;
    script->getInteger(vm, 5, &layers);
    // This path creates and releases one map before publishing the next.
    auto first = instance->slot3(width, height, gridSize, layers);
    instance->slot4(first);
    auto map = instance->slot3(width, height, gridSize, layers);
    script->newTable(vm);
    script->newTable(vm);
    bindMethod(vm, labels.names.mapGet, readMap);
    bindMethod(vm, labels.names.mapSet, writeMap);
    bindMethod(vm, labels.names.mapLoad, loadMap);
    script->setDelegate(vm, -2);
    attachView(vm, labels.names.mapLayer, layersClass, map);
    attachView(vm, labels.names.mapChip, chipsClass, map);
    return 1;
}

// As in writeChip, the current paths assume successful argument/instance lookup and getBounds.
// getBounds can fail without initializing the outputs; no script error contract is established here.
extern "C" int __cdecl readChip(Vm vm) {
    const char *key;
    script->getString(vm, 2, &key);
    ChipResource *chip = nullptr;
    boundInstance(vm, 1, chip);
    if (strcmp(key, labels.names.sourceFile) == 0) {
        char path[260] = {};
        if (chip->getName(path, sizeof(path)) < 0)
            return 0;
        script->pushString(vm, path, -1);
        return 1;
    } else if (strcmp(key, labels.names.readBarrier) == 0) {
        script->pushInteger(vm, chip->getField2());
    } else if (strcmp(key, labels.names.readLeft) == 0) {
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        script->pushInteger(vm, left);
    } else if (strcmp(key, labels.names.readTop) == 0) {
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        script->pushInteger(vm, top);
    } else if (strcmp(key, labels.names.readWidth) == 0) {
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        script->pushInteger(vm, width);
    } else if (strcmp(key, labels.names.readHeight) == 0) {
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        script->pushInteger(vm, height);
    } else if (strcmp(key, labels.names.readShape) == 0) {
        script->pushInteger(vm, chip->getGroup());
    } else if (strcmp(key, labels.names.readMaskbits) == 0) {
        script->pushInteger(vm, chip->getField1());
    } else if (strcmp(key, labels.names.readFlag0) == 0) {
        script->pushInteger(vm, chip->getIndexed1(0));
    } else if (strcmp(key, labels.names.readFlag1) == 0) {
        script->pushInteger(vm, chip->getIndexed1(1));
    } else if (strcmp(key, labels.names.readFlag2) == 0) {
        script->pushInteger(vm, chip->getIndexed1(2));
    } else if (strcmp(key, labels.names.readFlag3) == 0) {
        script->pushInteger(vm, chip->getIndexed1(3));
    } else if (strcmp(key, labels.names.readFlag4) == 0) {
        script->pushInteger(vm, chip->getIndexed1(4));
    } else if (strcmp(key, labels.names.readFlag5) == 0) {
        script->pushInteger(vm, chip->getIndexed1(5));
    } else if (strcmp(key, labels.names.readFlag6) == 0) {
        script->pushInteger(vm, chip->getIndexed1(6));
    } else if (strcmp(key, labels.names.readFlag7) == 0) {
        script->pushInteger(vm, chip->getIndexed1(7));
    } else if (strcmp(key, labels.names.readFlag8) == 0) {
        script->pushInteger(vm, chip->getIndexed1(8));
    } else if (strcmp(key, labels.names.readFlag9) == 0) {
        script->pushInteger(vm, chip->getIndexed1(9));
    } else if (strcmp(key, labels.names.readValue0) == 0) {
        script->pushInteger(vm, chip->getIndexed2(0));
    } else if (strcmp(key, labels.names.readValue1) == 0) {
        script->pushInteger(vm, chip->getIndexed2(1));
    } else if (strcmp(key, labels.names.readValue2) == 0) {
        script->pushInteger(vm, chip->getIndexed2(2));
    } else if (strcmp(key, labels.names.readValue3) == 0) {
        script->pushInteger(vm, chip->getIndexed2(3));
    } else if (strcmp(key, labels.names.readValue4) == 0) {
        script->pushInteger(vm, chip->getIndexed2(4));
    } else if (strcmp(key, labels.names.readValue5) == 0) {
        script->pushInteger(vm, chip->getIndexed2(5));
    } else if (strcmp(key, labels.names.readValue6) == 0) {
        script->pushInteger(vm, chip->getIndexed2(6));
    } else if (strcmp(key, labels.names.readValue7) == 0) {
        script->pushInteger(vm, chip->getIndexed2(7));
    } else if (strcmp(key, labels.names.readValue8) == 0) {
        script->pushInteger(vm, chip->getIndexed2(8));
    } else if (strcmp(key, labels.names.readValue9) == 0) {
        script->pushInteger(vm, chip->getIndexed2(9));
    } else {
        char message[1000] = {};
        composeText(message, labels.names.readError, key);
        return script->raiseError(vm, message);
    }
    return 1;
}

extern "C" int __cdecl writeChip(Vm vm) {
    const char *key;
    script->getString(vm, 2, &key);
    ChipResource *chip = nullptr;
    boundInstance(vm, 1, chip);
    if (strcmp(key, labels.names.writeBarrier) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setField2(value);
    } else if (strcmp(key, labels.names.writeLeft) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        chip->setBounds(value, top, width, height);
    } else if (strcmp(key, labels.names.writeTop) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        chip->setBounds(left, value, width, height);
    } else if (strcmp(key, labels.names.writeWidth) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        chip->setBounds(left, top, value, height);
    } else if (strcmp(key, labels.names.writeHeight) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        int left, top, width, height;
        chip->getBounds(&left, &top, &width, &height);
        chip->setBounds(left, top, width, value);
    } else if (strcmp(key, labels.names.writeShape) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setGroup(value);
    } else if (strcmp(key, labels.names.writeMaskbits) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setField1(value);
    } else if (strcmp(key, labels.names.writeFlag0) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(0, value);
    } else if (strcmp(key, labels.names.writeFlag1) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(1, value);
    } else if (strcmp(key, labels.names.writeFlag2) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(2, value);
    } else if (strcmp(key, labels.names.writeFlag3) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(3, value);
    } else if (strcmp(key, labels.names.writeFlag4) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(4, value);
    } else if (strcmp(key, labels.names.writeFlag5) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(5, value);
    } else if (strcmp(key, labels.names.writeFlag6) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(6, value);
    } else if (strcmp(key, labels.names.writeFlag7) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(7, value);
    } else if (strcmp(key, labels.names.writeFlag8) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(8, value);
    } else if (strcmp(key, labels.names.writeFlag9) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed1(9, value);
    } else if (strcmp(key, labels.names.writeValue0) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(0, value);
    } else if (strcmp(key, labels.names.writeValue1) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(1, value);
    } else if (strcmp(key, labels.names.writeValue2) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(2, value);
    } else if (strcmp(key, labels.names.writeValue3) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(3, value);
    } else if (strcmp(key, labels.names.writeValue4) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(4, value);
    } else if (strcmp(key, labels.names.writeValue5) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(5, value);
    } else if (strcmp(key, labels.names.writeValue6) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(6, value);
    } else if (strcmp(key, labels.names.writeValue7) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(7, value);
    } else if (strcmp(key, labels.names.writeValue8) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(8, value);
    } else if (strcmp(key, labels.names.writeValue9) == 0) {
        int value;
        script->getInteger(vm, 3, &value);
        chip->setIndexed2(9, value);
    } else {
        char message[1000] = {};
        composeText(message, labels.names.writeError, key);
        return script->raiseError(vm, message);
    }
    return 1;
}

extern "C" int __cdecl readChipList(Vm vm) {
    MapView *map = nullptr;
    boundInstance(vm, 1, map);
    ScriptObject index;
    script->getObject(vm, 2, &index);
    if (index.type != 0x5000002)
        return script->raiseError(vm, labels.names.chipIndexError);
    int id;
    script->getInteger(vm, 2, &id);
    auto owner = Context::from(map);
    if (!owner || static_cast<unsigned>(id) > 0xfffe)
        return 0;
    auto pos = owner->lookup[id];
    if (pos == 0xffff)
        return 0;
    auto chip = owner->chips.begin[pos].other;
    if (!chip)
        return 0;
    pushInstance(vm, chipClass, chip);
    return 1;
}
extern "C" int __cdecl readLayerList(Vm vm) {
    MapView *map = nullptr;
    boundInstance(vm, 1, map);
    if (!map)
        return script->raiseError(vm, labels.names.invalidLayers);
    ScriptObject index;
    script->getObject(vm, 2, &index);
    if (index.type != 0x5000002)
        return script->raiseError(vm, labels.names.layerIndexError);
    int id;
    script->getInteger(vm, 2, &id);
    auto layer = map->layerGetter->get(id);
    if (!layer) {
        char message[1000] = {};
        composeText(message, labels.names.missingLayer, id);
        return script->raiseError(vm, message);
    }
    pushInstance(vm, layerClass, layer);
    return 1;
}

extern "C" __declspec(noinline) int __cdecl initializeBindings() {
    Vm vm = script->rootVm();
    bindGlobal(vm, labels.names.bindDestroy, destroyMap);
    bindGlobal(vm, labels.names.bindCreate, createMap);
    bindGlobal(vm, labels.names.bindClearchip, clearChips);
    bindGlobal(vm, labels.names.bindDefinechip, defineChip);
    bindGlobal(vm, labels.names.bindDeleteChip, deleteChip);
    bindGlobal(vm, labels.names.bindStorefile, storeMap);
    bindGlobal(vm, labels.names.bindRestorefile, restoreMap);
    bindGlobal(vm, labels.names.bindSetActivearea, setActiveArea);

    script->newClass(vm, 0);
    bindMethod(vm, labels.names.chipGet, readChip);
    bindMethod(vm, labels.names.chipSet, writeChip);
    saveClass(vm, chipClass);

    script->newClass(vm, 0);
    bindMethod(vm, labels.names.chipsGet, readChipList);
    bindMethod(vm, labels.names.chipsSet, writeChipList);
    saveClass(vm, chipsClass);

    script->newClass(vm, 0);
    bindMethod(vm, labels.names.layerGet, readLayer);
    bindMethod(vm, labels.names.layerSet, writeLayer);
    bindMethod(vm, labels.names.layerPutMethod, layerPut);
    bindMethod(vm, labels.names.layerGetMethod, layerGet);
    bindMethod(vm, labels.names.layerClearMethod, layerClear);
    bindMethod(vm, labels.names.layerPlotMethod, layerPlot);
    saveClass(vm, layerClass);

    script->newClass(vm, 0);
    bindMethod(vm, labels.names.layersGet, readLayerList);
    bindMethod(vm, labels.names.layersSet, writeLayerList);
    bindMethod(vm, labels.names.layersLength, layerLength);
    saveClass(vm, layersClass);

    script->pushConstants(vm);
    script->pushString(vm, labels.names.invalidChipId, -1);
    script->pushInteger(vm, 0xffff);
    script->setSlot(vm, -3);
    script->popCount(vm, 1);
    return 0;
}
} // namespace TileMap
} // namespace AVS
