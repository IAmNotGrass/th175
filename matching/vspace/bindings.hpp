#pragma once
namespace AVS {
namespace VSpace {
using Callback = int(__cdecl *)(void *);
int __cdecl registCallback(void *);
int __cdecl unregistCallback(void *);
int __cdecl commitCallback(void *);
int __cdecl restoreCallback(void *);
int __cdecl lookupCollisionsCallback(void *);
int __cdecl getContactListCallback(void *);
int __cdecl feedbackPositionCallback(void *);
int __cdecl directionTestCallback(void *);
int __cdecl hittestCallback(void *);
int __cdecl plotCollisionCallback(void *);
int __cdecl setWorldMetricsCallback(void *);
int __cdecl setViewportCallback(void *);
int __cdecl shiftPositionCallback(void *);
int __cdecl enableOffscreenCallback(void *);
int __cdecl nextiCallback(void *);
int __cdecl getCallback(void *);
extern const char labelVspaceRegist[] = "_vspace_regist";
extern const char labelVspaceUnregist[] = "_vspace_unregist";
extern const char labelVspaceCommit[] = "_vspace_commit";
extern const char labelVspaceRestore[] = "_vspace_restore";
extern const char labelVspaceLookupCollisions[] = "_vspace_lookup_collisions";
extern const char labelVspaceGetContactList[] = "_vspace_get_contact_list";
extern const char labelVspaceFeedbackPosition[] = "_vspace_feedback_position";
extern const char labelVspaceDirectionTest[] = "_vspace_direction_test";
extern const char labelVspaceHittest[] = "_vspace_hittest";
extern const char labelVspacePlotCollision[] = "_vspace_plot_collision";
extern const char labelVspaceSetWorldmetrics[] = "_vspace_set_worldmetrics";
extern const char labelVspaceSetViewport[] = "_vspace_set_viewport";
extern const char labelVspaceShiftPosition[] = "_vspace_shift_position";
extern const char labelVspaceEnableOffscreen[] = "_vspace_enable_offscreen";
extern const char labelNexti[] = "_nexti";
extern const char labelGet[] = "_get";
extern const char labelEntityFlagAngular[] = "ENTITY_FLAG_ANGULAR";
extern const char labelEntityFlagAngle[] = "ENTITY_FLAG_ANGLE";
extern const char labelEntityFlagRect2d[] = "ENTITY_FLAG_RECT2D";
extern const char labelEntityFlagPoint2d[] = "ENTITY_FLAG_POINT2D";
extern const char labelEntityFlagShape[] = "ENTITY_FLAG_SHAPE";
extern const char labelEntityFlagFrameset[] = "ENTITY_FLAG_FRAMESET";
extern const char labelEntityFlagMaskbits[] = "ENTITY_FLAG_MASKBITS";
extern const char labelEntityFlagScale[] = "ENTITY_FLAG_SCALE";
extern const char labelEntityFlagBarrier[] = "ENTITY_FLAG_BARRIER";
extern const char labelEntityShapeNone[] = "ENTITY_SHAPE_NONE";
extern const char labelEntityShapeCircle[] = "ENTITY_SHAPE_CIRCLE";
extern const char labelEntityShapeAabb[] = "ENTITY_SHAPE_AABB";
extern const char labelEntityShapePoint[] = "ENTITY_SHAPE_POINT";
extern const char labelEntityShapeBox[] = "ENTITY_SHAPE_BOX";
extern const char labelEntityShapeRightup[] = "ENTITY_SHAPE_RIGHTUP";
extern const char labelEntityDirectionLeft[] = "ENTITY_DIRECTION_LEFT";
extern const char labelEntityDirectionRight[] = "ENTITY_DIRECTION_RIGHT";
extern const char labelEntityDirectionTop[] = "ENTITY_DIRECTION_TOP";
extern const char labelEntityDirectionBottom[] = "ENTITY_DIRECTION_BOTTOM";

enum EntityFlag : unsigned {
    updatePosition = 0x1,
    updateBounds = 0x2,
    updateShape = 0x8,
    updateAngle = 0x10,
    updateFrames = 0x40,
    updateMask = 0x80,
    updateScale = 0x100,
    updateBarrier = 0x200,
};

constexpr unsigned scriptNull = 0x01000001;

struct ScriptObject {
    unsigned type, value;
};
static_assert(sizeof(ScriptObject) == 8, "VM object header");

// Script registration owns this cache until unregistration. Children share it.
// Other entity sources only need the ScriptObject header for read-only callbacks.
struct CommitData {
    ScriptObject object;
    void *x, *y, *scaleX, *scaleY, *left, *top, *width, *height;
    void *shape, *mask, *barrier, *angle;
    unsigned reserved[2], generation;
};
static_assert(sizeof(CommitData) == 0x44, "commit data");

// Store the host's void* output without aliasing a T* variable. This view
// borrows entity data. Interfaces returned by query need an explicit release.
template <class T> struct HostOutput {
    void *value = nullptr;

    T *get() const {
        return static_cast<T *>(value);
    }
    T *operator->() const {
        return get();
    }
};

extern ScriptObject constantTable;
struct ScriptHost : IUnknown {
    virtual void slot3() = 0;
    virtual void *context() = 0;
    char pad_68[0x64];
    void(__cdecl *pop)(void *, int);
    char pad_6c[0x4];
    void(__cdecl *remove)(void *, int);
    int(__cdecl *getTop)(void *);
    void(__cdecl *setTop)(void *, int);
    char pad_7c[0x1c];
    void(__cdecl *newClosure)(void *, Callback, int);
    char pad_ac[0x10];
    void(__cdecl *pushString)(void *, const char *, int);
    void(__cdecl *pushFloat)(void *, float);
    void(__cdecl *pushInteger)(void *, int);
    void(__cdecl *pushBool)(void *, int);
    char pad_ec[0x30];
    int(__cdecl *getInteger)(void *, int, int *);
    char pad_f4[0x4];
    void(__cdecl *getBool)(void *, int, int *);
    char pad_f8[4];
    int(__cdecl *getPointer)(void *, int, void *);
    char pad_100[0xc];
    void(__cdecl *setReleaseHook)(void *, int, int(__cdecl *)(void *));
    char pad_128[0x18];
    void(__cdecl *setInstance)(void *, int, void *);
    void(__cdecl *slot12c)(void *, int, void *, int);
    char pad_134[0x4];
    void(__cdecl *slot134)(void *, int);
    void(__cdecl *makeInstance)(void *, int);
    char pad_13c[0x20];
    void(__cdecl *pushRootTable)(void *);
    char pad_164[0x4];
    void(__cdecl *pushConstTable)(void *);
    char pad_170[0x8];
    int(__cdecl *newSlot)(void *, int, int);
    char pad_174[4];
    void(__cdecl *setValue)(void *, int);
    int(__cdecl *slot17c)(void *, int);
    char pad_180[4];
    void(__cdecl *set)(void *, int);
    char pad_188[0x40];
    int(__cdecl *slot1c8)(void *, int, int, int);
    char pad_1cc[0x10];
    int(__cdecl *throwError)(void *, const char *);
    char pad_1ec[0xc];
    int(__cdecl *slot1ec)(void *, int, ScriptObject *);
    void(__cdecl *pushObject)(void *, ScriptObject);
    void(__cdecl *slot1f4)(void *, const ScriptObject *);
    void(__cdecl *slot1f8)(void *, const ScriptObject *);
    char pad_1fc[4];
    void(__cdecl *slot200)(ScriptObject *);
};
extern ScriptHost *scriptHost;
extern VSpace *sceneService;

// Script handles carry an entity address in one x86 integer.
static_assert(sizeof(int) == sizeof(Entity *), "script handle width");
struct EntityHandle {
    int value;
    Entity *get() const {
        return reinterpret_cast<Entity *>(value);
    }
};

// The VM keeps the receiver in slot 1.
inline unsigned argumentCount(void *context) {
    return static_cast<unsigned>(scriptHost->getTop(context)) - 1;
}
extern const char invalidPlot[] = "invalid arguments.";
extern const char invalidOffscreen[] = "invalid arguments";
extern const char invalidShift[] = "invalid arguments";
extern const char invalidWorldMetrics[] = "invalid arguments.";
extern const char invalidViewport[] = "invalid arguments.";
extern const char invalidHitTest[] = "invalid arguments";
extern const char invalidLookup[] = "invalid arguments.";
int __cdecl lookupCollisionsCallback(void *context) {
    int type = scriptHost->getTop(context);
    if (type != 2 && type != 3 && type != 4)
        return scriptHost->throwError(context, invalidLookup);
    int second = -1, third = -1;
    EntityHandle first{};
    scriptHost->getInteger(context, 2, &first.value);
    int index = 3;
    if (type >= index) {
        scriptHost->getInteger(context, index, &second);
        index = 4;
    }
    if (type >= 4)
        scriptHost->getInteger(context, index, &third);
    sceneService->lookupCollisions(first.value, second, third);
    int result = sceneService->contactCount(first.get());
    scriptHost->pushBool(context, result != 0);
    return 1;
}
extern const char invalidDirection[] = "invalid arguments.";
int __cdecl directionTestCallback(void *context) {
    unsigned type = argumentCount(context);
    if (type != 3 && type != 4 && type != 5)
        return scriptHost->throwError(context, invalidDirection);
    int a, b, c, d, e;
    c = 1;
    d = 0;
    e = -1;
    b = -1;
    a = 0;
    scriptHost->getInteger(context, 2, &a);
    int index = 3;
    if (type == 5) {
        scriptHost->getInteger(context, index, &b);
        index = 4;
    }
    scriptHost->getInteger(context, index, &c);
    scriptHost->getInteger(context, ++index, &d);
    ++index;
    if (type == 4 || type == 5)
        scriptHost->getInteger(context, index, &e);
    int result = 0;
    sceneService->directionTest(a, b, c, d, e, &result);
    scriptHost->pushInteger(context, result);
    return 1;
}
int __cdecl setWorldMetricsCallback(void *context) {
    if (argumentCount(context) != 4)
        return scriptHost->throwError(context, invalidWorldMetrics);
    int width = 1920, height = 1080, level = 4, flags = 4;
    scriptHost->getInteger(context, 2, &width);
    scriptHost->getInteger(context, 3, &height);
    scriptHost->getInteger(context, 4, &level);
    scriptHost->getInteger(context, 5, &flags);
    int result = sceneService->setWorldMetrics(width, height, level, flags);
    scriptHost->pushInteger(context, result);
    return 1;
}
int __cdecl setViewportCallback(void *context) {
    if (argumentCount(context) != 4)
        return scriptHost->throwError(context, invalidViewport);
    int w, h, x = 0, y = 0;
    scriptHost->getInteger(context, 2, &x);
    scriptHost->getInteger(context, 3, &y);
    scriptHost->getInteger(context, 4, &w);
    scriptHost->getInteger(context, 5, &h);
    int result = sceneService->setViewport(x, y, w, h);
    scriptHost->pushInteger(context, result);
    return 1;
}
int __cdecl hittestCallback(void *context) {
    if (argumentCount(context) != 2)
        return scriptHost->throwError(context, invalidHitTest);
    EntityHandle first{};
    scriptHost->getInteger(context, 2, &first.value);
    EntityHandle second{};
    // This callback reads stack index 2 twice in the mapped image.
    scriptHost->getInteger(context, 2, &second.value);
    sceneService->overlaps(first.get(), second.get());
    return 1;
}
int __cdecl shiftPositionCallback(void *context) {
    if (argumentCount(context) != 3)
        return scriptHost->throwError(context, invalidShift);
    int handle = 0;
    scriptHost->getInteger(context, 2, &handle);
    int dx = 0;
    scriptHost->getInteger(context, 3, &dx);
    int dy = 0;
    scriptHost->getInteger(context, 4, &dy);
    sceneService->shiftPosition(handle, dx, dy);
    return 1;
}
int __cdecl plotCollisionCallback(void *context) {
    if (scriptHost->getTop(context) != 3)
        return scriptHost->throwError(context, invalidPlot);
    void *instance = nullptr;
    scriptHost->slot12c(context, 2, &instance, 0);
    int mode = 0;
    scriptHost->getInteger(context, 3, &mode);
    sceneService->reserved36(static_cast<Entity *>(instance), mode);
    return 0;
}
int __cdecl enableOffscreenCallback(void *context) {
    if (argumentCount(context) != 2)
        return scriptHost->throwError(context, invalidOffscreen);
    EntityHandle handle{};
    scriptHost->getInteger(context, 2, &handle.value);
    int enabled = 0;
    scriptHost->getBool(context, 3, &enabled);
    sceneService->setOffscreen(handle.get(), enabled == 1);
    return 1;
}
extern const char invalidRegist[] =
    "invalid arguments. (USAGE: _vspace_regist(_object, _flags[, _space_id]);)";
int __cdecl registCallback(void *context) {
    int count = scriptHost->getTop(context);
    if (count != 4 && count != 3)
        return scriptHost->throwError(context, invalidRegist);
    // Aggregate value initialization changes the v142 store sequence here.
    auto *obj = new CommitData;
    obj->object = {};
    obj->x = nullptr;
    obj->y = nullptr;
    obj->scaleX = nullptr;
    obj->scaleY = nullptr;
    obj->left = nullptr;
    obj->top = nullptr;
    obj->width = nullptr;
    obj->height = nullptr;
    obj->shape = nullptr;
    obj->mask = nullptr;
    obj->barrier = nullptr;
    obj->angle = nullptr;
    obj->reserved[0] = 0;
    obj->reserved[1] = 0;
    obj->generation = ~0u;
    int result = scriptHost->slot1ec(context, 2, &obj->object);
    if (result >= 0 && obj->object.type != scriptNull)
        scriptHost->slot1f4(context, &obj->object);
    int flags = 0;
    scriptHost->getInteger(context, 3, &flags);
    int spaceId = 0;
    if (count >= 4)
        scriptHost->getInteger(context, 4, &spaceId);
    SpaceArgument argument;
    memcpy(argument.bytes, &spaceId, sizeof(spaceId));
    Entity *entity = sceneService->create(obj, flags, argument);
    scriptHost->pushInteger(context, reinterpret_cast<int>(entity));
    return 1;
}

extern const char invalidContacts[] = "invalid arguments.";
struct ContactList {
    int count;
    Entity **items;
};
int __cdecl releaseContactList(void *address) {
    auto list = static_cast<ContactList *>(address);
    if (list) {
        releaseTreeBuffer(list->items);
        ::operator delete(list, sizeof(ContactList));
    }
    return 0;
}
int __cdecl getContactListCallback(void *context) {
    int type = scriptHost->getTop(context);
    if (type != 2 && type != 3)
        return scriptHost->throwError(context, invalidContacts);
    EntityHandle handle{};
    scriptHost->getInteger(context, 2, &handle.value);
    int mode = -1;
    if (type == 3)
        scriptHost->getInteger(context, 3, &mode);
    Entity **source = nullptr;
    int count = 0;
    sceneService->getContactList(handle.get(), &source, &count, mode);
    auto list = new ContactList();
    list->count = count;
    if (!count) {
        list->items = nullptr;
    } else {
        auto items = new Entity *[static_cast<unsigned>(count)];
        list->items = items;
        copyContacts(source, source + count, items);
    }
    scriptHost->pushObject(context, constantTable);
    scriptHost->makeInstance(context, -1);
    scriptHost->remove(context, -2);
    scriptHost->setInstance(context, -1, list);
    scriptHost->setReleaseHook(context, -1, &releaseContactList);
    return 1;
}

extern VSpace *space;
extern const char invalidNexti[] = "invalid instance";
extern const char invalidGetArray[] = "invalid instance";
extern const char invalidGetIndex[] = "invalid arguments";
extern const char invalidGetType[] = "invalid arguments";
inline bool hasContact(Entity *entity) {
    auto owner = space;
    for (auto p = owner->pendingRemoval.first, end = owner->pendingRemoval.last; p != end; ++p)
        if (*p == entity)
            return false;
    void *data = nullptr;
    sceneService->getUserData(entity, &data);
    return data != nullptr;
}
int __cdecl nextiCallback(void *context) {
    ContactList *list = nullptr;
    scriptHost->slot12c(context, 1, &list, 0);
    if (!list)
        return scriptHost->throwError(context, invalidNexti);
    if (!list->count || !list->items)
        return 0;
    ScriptObject key;
    int index = 0;
    scriptHost->slot1ec(context, 2, &key);
    if (key.type == scriptNull)
        index = 0;
    else {
        scriptHost->getInteger(context, 2, &index);
        ++index;
    }
    while (index < list->count) {
        if (hasContact(list->items[index]))
            break;
        ++index;
    }
    if (index >= list->count)
        return 0;
    scriptHost->pushInteger(context, index);
    return 1;
}
int __cdecl getCallback(void *context) {
    ContactList *list = nullptr;
    scriptHost->slot12c(context, 1, &list, 0);
    if (!list)
        return scriptHost->throwError(context, invalidGetArray);
    if (argumentCount(context) != 1)
        return scriptHost->throwError(context, invalidGetIndex);
    int index = -1;
    scriptHost->getInteger(context, 2, &index);
    if (index < 0)
        return scriptHost->throwError(context, invalidGetType);
    while (index < list->count) {
        if (hasContact(list->items[index]))
            break;
        ++index;
    }
    if (index >= list->count)
        return 0;
    HostOutput<ScriptObject> data;
    if (sceneService->getUserData(list->items[index], &data.value) < 0 || !data.get())
        return 0;
    scriptHost->pushObject(context, *data.get());
    return 1;
}

extern const char invalidFeedback[] = "invalid arguments.";
extern const char feedbackX[] = "x";
extern const char feedbackY[] = "y";
int __cdecl feedbackPositionCallback(void *context) {
    int type = scriptHost->getTop(context);
    if (type != 2 && type != 3)
        return scriptHost->throwError(context, invalidFeedback);
    EntityHandle handle{};
    scriptHost->getInteger(context, 2, &handle.value);
    int flags = -1;
    if (type == 3)
        scriptHost->getInteger(context, type, &flags);
    unsigned active;
    sceneService->getFlags(handle.get(), &active);
    if (active & updatePosition) {
        HostOutput<ScriptObject> data;
        if (sceneService->getUserData(handle.get(), &data.value) >= 0) {
            int x = 0, y = 0;
            sceneService->feedbackDelta(handle.get(), &x, &y, flags);
            sceneService->setPosition(handle.get(), x, y);
            type = scriptHost->getTop(context);
            scriptHost->pushObject(context, *data.get());
            scriptHost->pushString(context, feedbackX, -1);
            scriptHost->pushInteger(context, x);
            scriptHost->setValue(context, -3);
            scriptHost->pushString(context, feedbackY, -1);
            scriptHost->pushInteger(context, y);
            scriptHost->setValue(context, -3);
            scriptHost->setTop(context, type);
        }
    }
    return 0;
}

extern const char invalidRestore[] = "invalid arguments.";
extern const char restoreX[] = "x";
extern const char restoreY[] = "y";
extern const char restoreLeft[] = "left";
extern const char restoreTop[] = "top";
extern const char restoreWidth[] = "width";
extern const char restoreHeight[] = "height";
extern const char restoreShape[] = "shape";
extern const char restoreAngle[] = "angle";
inline void restoreInteger(void *context, const char *name, const int &value) {
    scriptHost->pushString(context, name, -1);
    scriptHost->pushInteger(context, value);
    scriptHost->newSlot(context, -3, 0);
}
int __cdecl restoreCallback(void *context) {
    if (scriptHost->getTop(context) != 2)
        return scriptHost->throwError(context, invalidRestore);
    EntityHandle handle{};
    scriptHost->getInteger(context, 2, &handle.value);
    HostOutput<ScriptObject> data;
    if (sceneService->getUserData(handle.get(), &data.value) >= 0) {
        unsigned flags = 0;
        sceneService->getFlags(handle.get(), &flags);
        int top = scriptHost->getTop(context);
        scriptHost->pushObject(context, *data.get());
        if (flags & updatePosition) {
            int x = 0, y = 0;
            sceneService->getPosition(handle.get(), &x, &y);
            restoreInteger(context, restoreX, x);
            restoreInteger(context, restoreY, y);
        }
        if (flags & updateBounds) {
            int left = 0, top = 0, width = 0, height = 0;
            sceneService->getBounds(handle.get(), &left, &top, &width, &height);
            restoreInteger(context, restoreLeft, left);
            restoreInteger(context, restoreTop, top);
            restoreInteger(context, restoreWidth, width);
            restoreInteger(context, restoreHeight, height);
        }
        if (flags & updateShape) {
            int shape = 0;
            sceneService->getShape(handle.get(), &shape);
            restoreInteger(context, restoreShape, shape);
        }
        if (flags & updateAngle) {
            float angle = 0;
            sceneService->getAngle(handle.get(), &angle);
            scriptHost->pushString(context, restoreAngle, -1);
            scriptHost->pushFloat(context, angle);
            scriptHost->newSlot(context, -3, 0);
        }
        scriptHost->setTop(context, top);
    }
    return 0;
}

inline void bindFunction(void *context, const char *name, Callback value) {
    scriptHost->pushRootTable(context);
    scriptHost->pushString(context, name, -1);
    scriptHost->newClosure(context, value, 0);
    scriptHost->newSlot(context, -3, 0);
    scriptHost->pop(context, 1);
}
inline void bindConstant(void *context, const char *name, int value) {
    scriptHost->pushConstTable(context);
    scriptHost->pushString(context, name, -1);
    scriptHost->pushInteger(context, value);
    scriptHost->set(context, -3);
    scriptHost->pop(context, 1);
}
__declspec(noinline) int __cdecl registerScripts() {
    void *context = scriptHost->context();
    bindFunction(context, labelVspaceRegist, &registCallback);
    bindFunction(context, labelVspaceUnregist, &unregistCallback);
    bindFunction(context, labelVspaceCommit, &commitCallback);
    bindFunction(context, labelVspaceRestore, &restoreCallback);
    bindFunction(context, labelVspaceLookupCollisions, &lookupCollisionsCallback);
    bindFunction(context, labelVspaceGetContactList, &getContactListCallback);
    bindFunction(context, labelVspaceFeedbackPosition, &feedbackPositionCallback);
    bindFunction(context, labelVspaceDirectionTest, &directionTestCallback);
    bindFunction(context, labelVspaceHittest, &hittestCallback);
    bindFunction(context, labelVspacePlotCollision, &plotCollisionCallback);
    bindFunction(context, labelVspaceSetWorldmetrics, &setWorldMetricsCallback);
    bindFunction(context, labelVspaceSetViewport, &setViewportCallback);
    bindFunction(context, labelVspaceShiftPosition, &shiftPositionCallback);
    bindFunction(context, labelVspaceEnableOffscreen, &enableOffscreenCallback);
    scriptHost->slot134(context, 0);
    scriptHost->pushString(context, labelNexti, -1);
    scriptHost->newClosure(context, &nextiCallback, 0);
    scriptHost->newSlot(context, -3, 0);
    scriptHost->pushString(context, labelGet, -1);
    scriptHost->newClosure(context, &getCallback, 0);
    scriptHost->newSlot(context, -3, 0);
    scriptHost->slot1ec(context, -1, &constantTable);
    scriptHost->slot1f4(context, &constantTable);
    scriptHost->pop(context, 1);
    bindConstant(context, labelEntityFlagAngular, updateAngle);
    bindConstant(context, labelEntityFlagAngle, updateAngle);
    bindConstant(context, labelEntityFlagRect2d, updateBounds);
    bindConstant(context, labelEntityFlagPoint2d, updatePosition);
    bindConstant(context, labelEntityFlagShape, updateShape);
    bindConstant(context, labelEntityFlagFrameset, updateFrames);
    bindConstant(context, labelEntityFlagMaskbits, updateMask);
    bindConstant(context, labelEntityFlagScale, updateScale);
    bindConstant(context, labelEntityFlagBarrier, updateBarrier);
    bindConstant(context, labelEntityShapeNone, 0);
    bindConstant(context, labelEntityShapeCircle, 2);
    bindConstant(context, labelEntityShapeAabb, 3);
    bindConstant(context, labelEntityShapePoint, 1);
    bindConstant(context, labelEntityShapeBox, 4);
    bindConstant(context, labelEntityShapeRightup, 5);
    bindConstant(context, labelEntityDirectionLeft, 1);
    bindConstant(context, labelEntityDirectionRight, 2);
    bindConstant(context, labelEntityDirectionTop, 4);
    bindConstant(context, labelEntityDirectionBottom, 8);
    return 0;
}

extern const char moduleName[] = "vspace";
extern const char messageFormat[] = "%s: %s";
extern const char invalidRefCount[] = "vspace returned invalid refcount.";
extern const char released[] = "released.";
struct Clock : IUnknown {
    virtual unsigned long long now() = 0;
};
struct Counter : IUnknown {
    virtual void notify(unsigned) = 0;
};
struct Meter : IUnknown {
    virtual void set(int) = 0;
};
struct Profiler : IUnknown {
    virtual IUnknown *create(const char *) = 0;
};
extern Registry *registry;
extern Logger *logger;
extern IUnknown *optional;
extern IUnknown *scriptSupport;
extern Clock *clockService;
extern Counter *queryCounter;
extern Meter *testCounter;
extern Profiler *profiler;
extern const char invalidUnregist[] = "invalid arguments.";
extern const char invalidHandle[] = "_vspace_unregist: detect invalid handle";
extern const char debugBreak[] = "_int3";
int __cdecl unregistCallback(void *context) {
    if (scriptHost->getTop(context) != 2)
        return scriptHost->throwError(context, invalidUnregist);
    ScriptObject obj;
    scriptHost->slot200(&obj);
    scriptHost->slot1ec(context, 2, &obj);
    if (obj.type == scriptNull)
        return 0;
    int rawHandle = 0;
    int status = scriptHost->getInteger(context, 2, &rawHandle);
    if (status < 0)
        rawHandle = 0;
    if (rawHandle < 0x1000) {
        if (logger)
            logger->error(messageFormat, moduleName, invalidHandle);
        int top = scriptHost->getTop(context);
        scriptHost->pushRootTable(context);
        scriptHost->pushString(context, debugBreak, -1);
        if (scriptHost->slot17c(context, -2) >= 0) {
            scriptHost->pushRootTable(context);
            scriptHost->slot1c8(context, 1, 0, 0);
        }
        scriptHost->setTop(context, top);
        return 0;
    }
    // Only a live registration can be released here.
    HostOutput<CommitData> data;
    if (sceneService->getUserData(EntityHandle{rawHandle}.get(), &data.value) >= 0) {
        if (data->object.type != scriptNull)
            scriptHost->slot1f8(context, &data->object);
        delete data.get();
    }
    sceneService->unregisterEntity(EntityHandle{rawHandle}.get());
    return 0;
}

extern "C" int __stdcall avs_release_instance() {
    if (sceneService) {
        if (registry)
            registry->remove(sceneService);
        if (sceneService->release() && logger)
            logger->info(messageFormat, moduleName, invalidRefCount);
    }
    drop(clockService);
    drop(scriptSupport);
    drop(scriptHost);
    drop(registry);
    drop(queryCounter);
    drop(testCounter);
    drop(profiler);
    drop(optional);
    drop(allocator);
    if (logger) {
        logger->info(messageFormat, moduleName, released);
        drop(logger);
    }
    return 0;
}

extern const char queryMetric[] = "vspace::qtree_find_hit [per frame]";
extern const char testMetric[] = "vspace::hit_test [per frame]";
extern const char allocationFailure[] = "Allocation failure for vspace.";
extern const char missingScript[] = "Squirrel not found.";
extern const char bindingFailure[] = "Initialize failure for vspace.";
extern const char initialized[] = "initialized.";
extern const Id profilerId = {{0xc1ed2152, 0x4cd2d368, 0xbceb7388, 0xc778b1a1}};
extern const Id clockId = {{0x32cb1f09, 0x4ac1c402, 0xedb86fb4, 0xb4298693}};
extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x086ef185, 0x7d7e99f5}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id registryId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id optionalId = {{0x5e380644, 0x40d86d64, 0xae22978b, 0x6c001efd}};
extern const Id scriptSupportId = {{0x2f0c5e2e, 0x4c29be76, 0x02a17ebb, 0x598138a6}};
extern const Id scriptId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};

extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (host->query(registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    host->query(loggerId, reinterpret_cast<void **>(&logger));
    host->query(optionalId, reinterpret_cast<void **>(&optional));
    if (host->query(profilerId, reinterpret_cast<void **>(&profiler)) >= 0) {
        queryCounter = static_cast<Counter *>(profiler->create(queryMetric));
        testCounter = static_cast<Meter *>(profiler->create(testMetric));
    }
    if (host->query(clockId, reinterpret_cast<void **>(&clockService)) < 0)
        return 0x80004005;
    auto obj = new VSpace;
    if (obj) {
        auto root = new Entity;
        obj->entry = root;
        obj->last = root;
        entityCount = 0;
        memset(root, 0, sizeof(Entity));
    }
    space = obj;
    sceneService = obj;
    if (!obj) {
        if (logger)
            logger->error(messageFormat, moduleName, allocationFailure);
        return 0x80004005;
    }
    registry->add(obj);
    if (host->query(scriptId, reinterpret_cast<void **>(&scriptHost)) < 0) {
        if (logger)
            logger->warn(messageFormat, moduleName, missingScript);
    } else {
        host->query(scriptSupportId, reinterpret_cast<void **>(&scriptSupport));
        if (registerScripts() < 0 && logger)
            logger->error(messageFormat, moduleName, bindingFailure);
    }
    if (logger)
        logger->info(messageFormat, moduleName, initialized);
    return 0;
}
} // namespace VSpace
} // namespace AVS
