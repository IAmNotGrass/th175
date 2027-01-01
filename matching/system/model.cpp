#ifdef AVS_SYSTEM_LINK
// The independent image groups the labels in a single read-only block.
// The function probe uses separate external symbols to check relocations.
#include "labels.hpp"
namespace AVS {
namespace System {
constexpr auto &moduleName = labels.moduleName;
constexpr auto &logFormat = labels.logFormat;
constexpr auto &noDisplay = labels.noDisplay;
constexpr auto &initialName = labels.initialName;
constexpr auto &noLoop = labels.noLoop;
constexpr auto &noEnvironment = labels.noEnvironment;
constexpr auto &emptyPrefix = labels.emptyPrefix;
constexpr auto &allocationFailure = labels.allocationFailure;
constexpr auto &emptyName = labels.emptyName;
constexpr auto &noScript = labels.noScript;
constexpr auto &initFailure = labels.initFailure;
constexpr auto &initialized = labels.initialized;
constexpr auto &invalidRef = labels.invalidRef;
constexpr auto &released = labels.released;
constexpr auto &service30Id = labels.service30Id;
constexpr auto &loggerId = labels.loggerId;
constexpr auto &allocatorId = labels.allocatorId;
constexpr auto &registryId = labels.registryId;
constexpr auto &environmentId = labels.environmentId;
constexpr auto &squirrelId = labels.squirrelId;
constexpr auto &displayId = labels.displayId;
constexpr auto &gameLoopId = labels.gameLoopId;
constexpr auto &service44Id = labels.service44Id;
constexpr auto &service2cId = labels.service2cId;
constexpr auto &defaultPattern = labels.defaultPattern;
constexpr auto &diskSuffix = labels.diskSuffix;
constexpr auto &wildcard = labels.wildcard;
constexpr auto &filePattern = labels.filePattern;
constexpr auto &indexSuffix = labels.indexSuffix;
constexpr auto &appendMode = labels.appendMode;
constexpr auto &syncId = labels.syncId;
constexpr auto &renderId = labels.renderId;
constexpr auto &systemId = labels.systemId;
constexpr auto &findFileName = labels.findFileName;
constexpr auto &findNextName = labels.findNextName;
constexpr auto &findCloseName = labels.findCloseName;
constexpr auto &getFilenameName = labels.getFilenameName;
constexpr auto &getFileAttributesName = labels.getFileAttributesName;
constexpr auto &getFileAttributesRawName = labels.getFileAttributesRawName;
constexpr auto &getTimeName = labels.getTimeName;
constexpr auto &showCursorName = labels.showCursorName;
constexpr auto &enableVsyncName = labels.enableVsyncName;
constexpr auto &setFullscreenName = labels.setFullscreenName;
constexpr auto &isFullscreenName = labels.isFullscreenName;
constexpr auto &sleepName = labels.sleepName;
constexpr auto &setAppModeName = labels.setAppModeName;
constexpr auto &setClientRectName = labels.setClientRectName;
constexpr auto &getEnvName = labels.getEnvName;
constexpr auto &getSystemMetricsName = labels.getSystemMetricsName;
constexpr auto &touchName = labels.touchName;
constexpr auto &getUpdateFpsName = labels.getUpdateFpsName;
constexpr auto &getRenderFpsName = labels.getRenderFpsName;
constexpr auto &nextArgs = labels.nextArgs;
constexpr auto &closeArgs = labels.closeArgs;
constexpr auto &filenameArgs = labels.filenameArgs;
constexpr auto &findArgs = labels.findArgs;
constexpr auto &cursorArgs = labels.cursorArgs;
constexpr auto &vsyncArgs = labels.vsyncArgs;
constexpr auto &attributesArgs = labels.attributesArgs;
constexpr auto &rawArgs = labels.rawArgs;
constexpr auto &timeArgs = labels.timeArgs;
constexpr auto &metricsArgs = labels.metricsArgs;
constexpr auto &isFullscreenArgs = labels.isFullscreenArgs;
constexpr auto &fullscreenArgs = labels.fullscreenArgs;
constexpr auto &sleepArgs = labels.sleepArgs;
constexpr auto &appModeArgs = labels.appModeArgs;
constexpr auto &rectArgs = labels.rectArgs;
constexpr auto &envArgs = labels.envArgs;
constexpr auto &nextName = labels.nextName;
constexpr auto &getName = labels.getName;
constexpr auto &invalidInstance = labels.invalidInstance;
constexpr auto &invalidArgs = labels.invalidArgs;
} // namespace System
} // namespace AVS
#else
struct _iobuf;
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "api.hpp"
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned);
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, memcmp)
namespace AVS {
namespace System {
extern const char findFileName[] = "_system_find_file";
extern const char findNextName[] = "_system_find_next";
extern const char findCloseName[] = "_system_find_close";
extern const char getFilenameName[] = "_system_get_filename";
extern const char getFileAttributesName[] = "_system_get_fileattributes";
extern const char getFileAttributesRawName[] = "_system_get_fileattributesraw";
extern const char getTimeName[] = "_system_get_time";
extern const char showCursorName[] = "_system_show_cursor";
extern const char enableVsyncName[] = "_system_enable_vsync";
extern const char setFullscreenName[] = "_system_set_fullscreen";
extern const char isFullscreenName[] = "_system_is_fullscreen";
extern const char sleepName[] = "_system_sleep";
extern const char setAppModeName[] = "_system_set_appmode";
extern const char setClientRectName[] = "_system_set_clientrect";
extern const char getEnvName[] = "_system_get_env";
extern const char getSystemMetricsName[] = "_system_get_systemmetrics";
extern const char touchName[] = "_system_touch";
extern const char getUpdateFpsName[] = "_system_get_updatefps";
extern const char getRenderFpsName[] = "_system_get_renderfps";
extern const char nextName[] = "_nexti";
extern const char getName[] = "_get";
extern const Id service30Id = {{0x32cb1f09, 0x4ac1c402, 0xedb86fb4, 0xb4298693}};
extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id registryId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id environmentId = {{0x6d6cc25a, 0x453374fd, 0x2911cf8f, 0x5134c7fe}};
extern const Id squirrelId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
extern const Id displayId = {{0x52c6a3e8, 0x42d0bc66, 0x458171bd, 0xbbcc1331}};
extern const Id gameLoopId = {{0xe093e0eb, 0x4b1b41f1, 0xd746e19e, 0x6083df21}};
extern const Id service44Id = {{0xad62f783, 0x44c6d739, 0xb72f9383, 0x419da61f}};
extern const Id service2cId = {{0xfc873c85, 0x41f23343, 0x41ef2c9d, 0x83136220}};
extern const Id systemId = {{0xf6ed565, 0x4fc331c1, 0x8f8f9c8a, 0x4c4d4dd0}};
extern const char moduleName[] = "system";
extern const char logFormat[] = "%s: %s";
extern const char noDisplay[] = "IWin32GameApp not found.";
extern const char noLoop[] = "IGameLoop not found";
extern const char noEnvironment[] = "ISysEnvironment not found.";
extern const char allocationFailure[] = "Allocation failure for SystemAPI.";
extern const char noScript[] = "Squirrel not found.";
// The mapped system plugin names vspace in this diagnostic.
extern const char initFailure[] = "Initialize failure for vspace.";
extern const char initialized[] = "initialized.";
extern const char invalidRef[] = "system_api returned invalid refcount.";
extern const char released[] = "released.";
extern const char appendMode[] = "a";
extern const char timeArgs[] = "invalid arguments. (USAGE: _system_gettime();)";
extern const char cursorArgs[] = "invalid arguments. (USAGE: _system_show_cursor(_flag);)";
extern const char vsyncArgs[] = "invalid arguments. (USAGE: _system_enable_vsync(_flag);)";
extern const char metricsArgs[] = "invalid arguments. (USAGE: _system_get_systemmetrics(_index);)";
extern const char fullscreenArgs[] = "invalid arguments. (USAGE: _system_setfullscreen(true);)";
extern const char appModeArgs[] = "invalid arguments. (USAGE: _system_set_appmode(_is_appmode);)";
extern const char nextArgs[] = "invalid arguments. (USAGE: _system_findnext(_h_find);)";
extern const char closeArgs[] = "invalid arguments. (USAGE: _system_findclose(_h_find);)";
extern const char filenameArgs[] = "invalid arguments. (USAGE: _system_getfilename(_h_find);)";
extern const char findArgs[] = "invalid arguments. (USAGE: _system_findfile(_st_dir, _st_filter);)";
extern const char invalidInstance[] = "invalid instance";
extern const char invalidArgs[] = "invalid arguments";
extern const char attributesArgs[] = "invalid arguments. (USAGE: _system_getfileattributes(_st_filepath);)";
extern const char rawArgs[] = "invalid arguments. (USAGE: _system_getfileattributes(_st_filepath);)";
extern const char isFullscreenArgs[] = "invalid arguments. (USAGE: _system_isfullscreen();)";
extern const char sleepArgs[] = "invalid arguments. (USAGE: _system_sleep(_time_ms);)";
extern const char rectArgs[] = "invalid arguments. (USAGE: _system_set_clientrect(_width, _height);)";
extern const char envArgs[] = "invalid arguments. (USAGE: _system_get_env(_name);)";
extern const Id syncId = {{0xeef6eac0, 0x4aa73836, 0xdbff1c99, 0x26af3239}};
extern const Id renderId = {{0xe093e0eb, 0x4b1b41f1, 0xd746e19e, 0x6083df21}};
extern const char initialName[] = "";
extern const char emptyPrefix[] = "";
extern const char emptyName[] = "";
extern const char indexSuffix[] = ".index";
} // namespace System
} // namespace AVS
#endif

namespace AVS {
namespace System {
// This interface passes the two-word script object by value.
struct ScriptObject {
    int type;
    void *value;
};
using Callback = int(__cdecl *)(void *);
struct Squirrel : IUnknown {
    virtual void reserved() = 0;
    virtual void *getVm() = 0;
    unsigned char pad4[0x64];
    void(__cdecl *pop)(void *, int);
    unsigned char pad6c[4];
    void(__cdecl *remove)(void *, int);
    int(__cdecl *getTop)(void *);
    unsigned char pad78[0x20];
    void(__cdecl *newClosure)(void *, Callback, int);
    unsigned char pad9c[0x10];
    void(__cdecl *pushString)(void *, const char *, int);
    unsigned char padb0[4];
    void(__cdecl *pushInteger)(void *, int);
    void(__cdecl *pushBool)(void *, int);
    unsigned char padbc[0x2c];
    int(__cdecl *getString)(void *, int, const char **);
    int(__cdecl *getInteger)(void *, int, int *);
    unsigned char padf0[4];
    int(__cdecl *getBool)(void *, int, int *);
    unsigned char padf8[0x14];
    void(__cdecl *setReleaseHook)(void *, int, int(__cdecl *)(void *, int));
    unsigned char pad110[0x18];
    int(__cdecl *setInstance)(void *, int, void *);
    int(__cdecl *getInstance)(void *, int, void **, void *);
    unsigned char pad130[4];
    int(__cdecl *newClass)(void *, int);
    int(__cdecl *createInstance)(void *, int);
    unsigned char pad13c[0x20];
    void(__cdecl *pushRoot)(void *);
    unsigned char pad160[0x10];
    int(__cdecl *newSlot)(void *, int, int);
    unsigned char pad174[0x68];
    int(__cdecl *error)(void *, const char *);
    unsigned char pad1e0[0xc];
    int(__cdecl *getObject)(void *, int, ScriptObject *);
    void(__cdecl *pushObject)(void *, ScriptObject);
    void(__cdecl *addRef)(void *, ScriptObject *);
};
extern Squirrel *g_squirrel;
extern ScriptObject iteratorClass;
__forceinline void bind(void *vm, const char *name, Callback cb) {
    g_squirrel->pushString(vm, name, -1);
    g_squirrel->newClosure(vm, cb, 0);
    g_squirrel->newSlot(vm, -3, 0);
}
int __cdecl findFileCallback(void *);
int __cdecl findNextCallback(void *);
int __cdecl findCloseCallback(void *);
int __cdecl getFilenameCallback(void *);
int __cdecl getFileAttributesCallback(void *);
int __cdecl getFileAttributesRawCallback(void *);
int __cdecl getTimeCallback(void *);
int __cdecl showCursorCallback(void *);
int __cdecl enableVsyncCallback(void *);
int __cdecl setFullscreenCallback(void *);
int __cdecl isFullscreenCallback(void *);
int __cdecl sleepCallback(void *);
int __cdecl setAppModeCallback(void *);
int __cdecl setClientRectCallback(void *);
int __cdecl getEnvCallback(void *);
int __cdecl getSystemMetricsCallback(void *);
int __cdecl touchCallback(void *);
int __cdecl getUpdateFpsCallback(void *);
int __cdecl getRenderFpsCallback(void *);
int __cdecl nextCallback(void *);
int __cdecl getCallback(void *);
__declspec(noinline) int __cdecl registerSystem() {
    auto vm = g_squirrel->getVm();
    g_squirrel->pushRoot(vm);
    bind(vm, findFileName, findFileCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, findNextName, findNextCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, findCloseName, findCloseCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getFilenameName, getFilenameCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getFileAttributesName, getFileAttributesCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getFileAttributesRawName, getFileAttributesRawCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getTimeName, getTimeCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, showCursorName, showCursorCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, enableVsyncName, enableVsyncCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, setFullscreenName, setFullscreenCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, isFullscreenName, isFullscreenCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, sleepName, sleepCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, setAppModeName, setAppModeCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, setClientRectName, setClientRectCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getEnvName, getEnvCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getSystemMetricsName, getSystemMetricsCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, touchName, touchCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getUpdateFpsName, getUpdateFpsCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->pushRoot(vm);
    bind(vm, getRenderFpsName, getRenderFpsCallback);
    g_squirrel->pop(vm, 1);
    g_squirrel->newClass(vm, 0);
    bind(vm, nextName, nextCallback);
    bind(vm, getName, getCallback);
    g_squirrel->getObject(vm, -1, &iteratorClass);
    g_squirrel->addRef(vm, &iteratorClass);
    g_squirrel->pop(vm, 1);
    return 0;
}

struct Display : IUnknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual unsigned window() = 0;
    virtual void slot8() = 0;
    virtual void slot9() = 0;
    virtual void slot10() = 0;
    virtual void fullscreen(bool) = 0;
    virtual void appMode(bool) = 0;
};
struct GameLoop : IUnknown {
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
    virtual int updateFps() = 0;
    virtual int renderFps() = 0;
};
struct Timing : IUnknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void sleep(int) = 0;
};
extern unsigned gameWindow;
class SystemAPI;
extern SystemAPI *g_system;
extern Registry *registry;
extern Display *g_display;
extern IUnknown *service2c;
extern Timing *timing;
extern Logger *logger;
struct Environment : IUnknown {
    virtual int getEnvironment(const char *, char *, unsigned) = 0;
};
extern Environment *environment;
extern GameLoop *gameLoop;
extern IUnknown *service44;
int __stdcall SystemAPI::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &systemId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall SystemAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall SystemAPI::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
extern "C" {
#ifdef AVS_SYSTEM_LINK
extern __declspec(dllimport) unsigned __stdcall GetFileAttributesA(const char *);
extern __declspec(dllimport) int __stdcall GetSystemMetrics(int);
extern __declspec(dllimport) unsigned __stdcall timeGetTime();
#else
extern unsigned(__stdcall *GetFileAttributesA)(const char *);
extern int(__stdcall *GetSystemMetrics)(int);
extern unsigned(__stdcall *timeGetTime)();
#endif
// The x86 CRT yield wrapper calls SwitchToThread through the import table.
void __cdecl _Thrd_yield();
_iobuf *__cdecl fopen(const char *, const char *);
int __cdecl fclose(_iobuf *);
}
unsigned SystemAPI::rawAttributes(const char *path) {
    return GetFileAttributesA(path);
}
int SystemAPI::time() {
    return timeGetTime();
}
int SystemAPI::metrics(int index) {
    return GetSystemMetrics(index);
}
int SystemAPI::touch(const char *path) {
    if (GetFileAttributesA(path) == ~0u)
        if (auto file = fopen(path, appendMode))
            fclose(file);
    return 0;
}
int SystemAPI::updateFps() {
    if (!gameLoop)
        return 0;
    return gameLoop->updateFps();
}
int SystemAPI::renderFps() {
    if (!gameLoop)
        return 0;
    return gameLoop->renderFps();
}
int SystemAPI::yieldThread() {
    _Thrd_yield();
    return 0;
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (host->query(registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(loggerId, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    if (host->query(service2cId, reinterpret_cast<void **>(&service2c)) < 0)
        return 0x80004005;
    if (host->query(service44Id, reinterpret_cast<void **>(&service44)) < 0)
        return 0x80004005;
    if (host->query(displayId, reinterpret_cast<void **>(&g_display)) < 0) {
        if (logger)
            logger->error(logFormat, moduleName, noDisplay);
        return 0x80004005;
    }
    gameWindow = g_display->window();
    if (host->query(service30Id, reinterpret_cast<void **>(&timing)) < 0)
        return 0x80004005;
    if (host->query(gameLoopId, reinterpret_cast<void **>(&gameLoop)) < 0 && logger)
        logger->warn(logFormat, moduleName, noLoop);
    if (host->query(environmentId, reinterpret_cast<void **>(&environment)) < 0 && logger)
        logger->error(logFormat, moduleName, noEnvironment);
    g_system = new SystemAPI;
    if (!g_system) {
        if (logger)
            logger->error(logFormat, moduleName, allocationFailure);
        return 0x80004005;
    }
    registry->add(g_system);
    if (host->query(squirrelId, reinterpret_cast<void **>(&g_squirrel)) < 0) {
        if (logger)
            logger->warn(logFormat, moduleName, noScript);
    } else if (registerSystem() < 0 && logger)
        logger->error(logFormat, moduleName, initFailure);
    if (logger)
        logger->info(logFormat, moduleName, initialized);
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (g_system) {
        if (registry)
            registry->remove(g_system);
        if (g_system->release() && logger)
            logger->warn(logFormat, moduleName, invalidRef);
    }
    drop(timing);
    drop(service44);
    drop(g_squirrel);
    drop(service2c);
    drop(g_display);
    drop(registry);
    drop(allocator);
    if (logger) {
        logger->info(logFormat, moduleName, released);
        drop(logger);
    }
    return 0;
}

int __cdecl getTimeCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 0)
        return g_squirrel->error(vm, timeArgs);
    int result = g_system->time();
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl showCursorCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, cursorArgs);
    int flag = 0;
    g_squirrel->getBool(vm, 2, &flag);
    g_system->showCursor(flag == 1);
    return 0;
}
int __cdecl enableVsyncCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, vsyncArgs);
    int flag = 0;
    g_squirrel->getBool(vm, 2, &flag);
    g_system->enableVsync(flag == 1);
    return 0;
}
int __cdecl getSystemMetricsCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, metricsArgs);
    int index = 0;
    g_squirrel->getInteger(vm, 2, &index);
    int result = g_system->metrics(index);
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl setFullscreenCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, fullscreenArgs);
    int flag;
    g_squirrel->getBool(vm, 2, &flag);
    g_display->fullscreen(flag == 1);
    return 0;
}
int __cdecl setAppModeCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, appModeArgs);
    int flag;
    g_squirrel->getBool(vm, 2, &flag);
    g_display->appMode(flag == 1);
    return 0;
}
int __cdecl getUpdateFpsCallback(void *vm) {
    int result = g_system->updateFps();
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl getRenderFpsCallback(void *vm) {
    int result = g_system->renderFps();
    g_squirrel->pushInteger(vm, result);
    return 1;
}

int __cdecl releaseIterator(void *, int) {
    return 0;
}
int __cdecl findFileCallback(void *vm) {
    if (g_squirrel->getTop(vm) != 3)
        return g_squirrel->error(vm, findArgs);
    const char *dir = nullptr, *filter = nullptr;
    g_squirrel->getString(vm, 2, &dir);
    g_squirrel->getString(vm, 3, &filter);
    auto handle = g_system->findFile(dir, filter);
    g_squirrel->pushObject(vm, iteratorClass);
    g_squirrel->createInstance(vm, -1);
    g_squirrel->remove(vm, -2);
    g_squirrel->setInstance(vm, -1, handle);
    g_squirrel->setReleaseHook(vm, -1, releaseIterator);
    return 1;
}
int __cdecl findNextCallback(void *vm) {
    if (g_squirrel->getTop(vm) != 2)
        return g_squirrel->error(vm, nextArgs);
    void *handle = nullptr;
    g_squirrel->getInstance(vm, 2, &handle, nullptr);
    if (!handle) {
        g_squirrel->pushBool(vm, 0);
        return 1;
    }
    int result = g_system->findNext(handle);
    g_squirrel->pushBool(vm, result);
    return 1;
}
int __cdecl findCloseCallback(void *vm) {
    if (g_squirrel->getTop(vm) != 2)
        return g_squirrel->error(vm, closeArgs);
    void *handle = nullptr;
    g_squirrel->getInstance(vm, 2, &handle, nullptr);
    g_system->findClose(handle);
    return 0;
}
int __cdecl getFilenameCallback(void *vm) {
    if (g_squirrel->getTop(vm) != 2)
        return g_squirrel->error(vm, filenameArgs);
    void *handle = nullptr;
    g_squirrel->getInstance(vm, 2, &handle, nullptr);
    if (!handle)
        return 0;
    g_squirrel->pushString(vm, static_cast<const char *>(handle), -1);
    return 1;
}
int __cdecl nextCallback(void *vm) {
    void *handle = nullptr;
    g_squirrel->getInstance(vm, 1, &handle, nullptr);
    if (!handle)
        return 0;
    ScriptObject key;
    g_squirrel->getObject(vm, 2, &key);
    if (key.type == 0x1000001) {
        g_squirrel->pushInteger(vm, 0);
        return 1;
    }
    if (!g_system->findNext(handle))
        return 0;
    int index = 0;
    g_squirrel->getInteger(vm, 2, &index);
    g_squirrel->pushInteger(vm, ++index);
    return 1;
}
int __cdecl getCallback(void *vm) {
    void *handle = nullptr;
    g_squirrel->getInstance(vm, 1, &handle, nullptr);
    if (!handle)
        return g_squirrel->error(vm, invalidInstance);
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, invalidArgs);
    g_squirrel->pushString(vm, static_cast<const char *>(handle), -1);
    return 1;
}
} // namespace System
} // namespace AVS
extern "C" {
#ifdef AVS_SYSTEM_LINK
extern __declspec(dllimport) int __stdcall IsWindow(unsigned);
extern __declspec(dllimport) int __stdcall GetWindowLongA(unsigned, int);
#else
extern int(__stdcall *IsWindow)(unsigned);
extern int(__stdcall *GetWindowLongA)(unsigned, int);
#endif
}
namespace AVS {
namespace System {
int __cdecl getFileAttributesCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, attributesArgs);
    const char *path = nullptr;
    g_squirrel->getString(vm, 2, &path);
    unsigned result = g_system->fileAttributes(path);
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl getFileAttributesRawCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, rawArgs);
    const char *path = nullptr;
    g_squirrel->getString(vm, 2, &path);
    unsigned result = g_system->rawAttributes(path);
    g_squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl isFullscreenCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 0)
        return g_squirrel->error(vm, isFullscreenArgs);
    if (!IsWindow(gameWindow)) {
        g_squirrel->pushBool(vm, 0);
        return 1;
    }
    int result = (GetWindowLongA(gameWindow, -16) & 0xc00000) == 0;
    g_squirrel->pushBool(vm, result);
    return 1;
}
int __cdecl sleepCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, sleepArgs);
    int delay;
    g_squirrel->getInteger(vm, 2, &delay);
    timing->sleep(delay);
    return 0;
}
int __cdecl setClientRectCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 2)
        return g_squirrel->error(vm, rectArgs);
    int width = 0x100;
    g_squirrel->getInteger(vm, 2, &width);
    int height = 0x100;
    g_squirrel->getInteger(vm, 3, &height);
    g_system->clientRect(width, height);
    return 0;
}
int __cdecl touchCallback(void *vm) {
    const char *path;
    g_squirrel->getString(vm, 2, &path);
    g_system->touch(path);
    return 0;
}
extern "C" void *__cdecl memset(void *, int, unsigned);
int __cdecl getEnvCallback(void *vm) {
    if (g_squirrel->getTop(vm) - 1 != 1)
        return g_squirrel->error(vm, envArgs);
    const char *name = nullptr;
    g_squirrel->getString(vm, 2, &name);
    if (environment) {
        char buffer[1000];
        memset(buffer, 0, sizeof buffer);
        if (environment->getEnvironment(name, buffer, sizeof buffer) >= 0) {
            g_squirrel->pushString(vm, buffer, -1);
            return 1;
        }
    }
    return 0;
}

struct CursorInfo {
    unsigned size, flags;
    void *handle;
    struct Point {
        int x, y;
    } position;
};
static_assert(sizeof(CursorInfo) == 20, "cursor ABI");
struct Rect {
    int left, top, right, bottom;
};
extern "C" {
#ifdef AVS_SYSTEM_LINK
extern __declspec(dllimport) int __stdcall GetCursorInfo(CursorInfo *);
extern __declspec(dllimport) int __stdcall ShowCursor(int);
extern __declspec(dllimport) int __stdcall SendMessageA(unsigned, unsigned, unsigned, int);
extern __declspec(dllimport) int __stdcall GetClientRect(unsigned, Rect *);
extern __declspec(dllimport) int __stdcall GetWindowRect(unsigned, Rect *);
extern __declspec(dllimport) int __stdcall SetWindowPos(unsigned, unsigned, int, int, int, int, unsigned);
#else
extern int(__stdcall *GetCursorInfo)(CursorInfo *);
extern int(__stdcall *ShowCursor)(int);
extern int(__stdcall *SendMessageA)(unsigned, unsigned, unsigned, int);
extern int(__stdcall *GetClientRect)(unsigned, Rect *);
extern int(__stdcall *GetWindowRect)(unsigned, Rect *);
extern int(__stdcall *SetWindowPos)(unsigned, unsigned, int, int, int, int, unsigned);
#endif
}
struct SyncService : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void enable(bool, void(__cdecl *)(), void *) = 0;
};
struct RenderService : IUnknown {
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
    virtual void reserved13() = 0;
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual void reserved16() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual void reserved19() = 0;
    virtual void reserved20() = 0;
    virtual void reserved21() = 0;
    virtual void reserved22() = 0;
    virtual void sync() = 0;
};
__declspec(noinline) void __cdecl syncCallback() {
    RenderService *service = nullptr;
    registry->query(renderId, reinterpret_cast<void **>(&service));
    if (service) {
        service->sync();
        service->release();
    }
}
int SystemAPI::enableVsync(bool enabled) {
    SyncService *service = nullptr;
    if (registry->query(syncId, reinterpret_cast<void **>(&service)) >= 0) {
        if (enabled == 1)
            service->enable(true, syncCallback, nullptr);
        else
            service->enable(enabled, nullptr, nullptr);
        service->release();
        return 0;
    }
    return 0x80004005;
}
int SystemAPI::showCursor(bool visible) {
    CursorInfo info = {};
    info.size = sizeof(CursorInfo);
    GetCursorInfo(&info);
    if (visible == 1) {
        if (!(info.flags & 1)) {
            auto show = ShowCursor;
            while (show(1) <= 0) {
            }
            SendMessageA(gameWindow, 0x5ba16, 1, 0);
        }
    } else if (info.flags & 1) {
        auto show = ShowCursor;
        while (show(0) > 0) {
        }
        SendMessageA(gameWindow, 0x5ba16, 0, 0);
    }
    return 0;
}
int SystemAPI::clientRect(int width, int height) {
    // Client rectangle first, then the outer window rectangle.
    Rect rects[2];
    Rect &window = rects[1];
    GetClientRect(gameWindow, &rects[0]);
    GetWindowRect(gameWindow, &window);
    SetWindowPos(gameWindow, 0, 0, 0, window.right - window.left - rects[0].right + rects[0].left + width,
              window.bottom - window.top - rects[0].bottom + rects[0].top + height, 6);
    return 0;
}
} // namespace System
} // namespace AVS

namespace AVS {
namespace System {
}
}
