#pragma once
#include <atomic>
class CCallbackBase;
extern "C" {
__declspec(dllimport) int __cdecl SteamAPI_GetHSteamUser();
__declspec(dllimport) void __cdecl SteamAPI_RunCallbacks();
__declspec(dllimport) void *__cdecl SteamInternal_ContextInit(void *);
__declspec(dllimport) void __cdecl SteamAPI_UnregisterCallback(CCallbackBase *);
__declspec(dllimport) void __cdecl SteamAPI_RegisterCallback(CCallbackBase *, int);
__declspec(dllimport) bool __cdecl SteamAPI_Init();
__declspec(dllimport) void *__cdecl SteamInternal_FindOrCreateUserInterface(int, const char *);
__declspec(dllimport) void __cdecl SteamAPI_Shutdown();
__declspec(dllimport) void __stdcall Sleep(unsigned long);
}

struct Id {
    unsigned words[4];
};
// Allow the abstract base table here. Suppressing it changes CRT object order.
struct IUnknown {
    virtual int __stdcall query(const Id &, void **) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
namespace AVS {
namespace Steam {

using Unknown = ::IUnknown;
struct Allocator : Unknown {
    virtual void *allocate(unsigned) = 0;
    virtual void reserved4() = 0;
    virtual void deallocate(void *) noexcept = 0;
};
struct Registry : Unknown {
    virtual void add(void *) = 0;
    virtual void remove(void *) = 0;
};
struct Logger : Unknown {
    // The intervening slots are not called here.
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual void reserved8() = 0;
    virtual void reserved9() = 0;
    virtual void reserved10() = 0;
    virtual void reserved11() = 0;
    virtual void error(const char *, ...) = 0;
    virtual void warn(const char *, ...) = 0;
    virtual void info(const char *, ...) = 0;
};

struct GameApp : Unknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void *window() = 0;
};
struct Loop : Unknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual void slot9() = 0;
    virtual void slot10() = 0;
    virtual void slot11() = 0;
    virtual void pause(bool, int) = 0;
};
struct SteamInput {
    virtual bool init(bool) = 0;
    virtual bool shutdown() = 0;
    virtual bool setManifest(const char *) = 0;
    virtual void runFrame(bool) = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual int getConnectedControllers(unsigned long long *) = 0;
};
struct Services {
    Unknown *unused;
    Registry *registry;
    Allocator *allocator;
    std::atomic<bool> overlay;
    GameApp *gameApp;
    Logger *logger;
    Loop *loop;
    void *windowHandle;
    bool initialized;
};
extern Services services;
struct Labels {
    alignas(4) char noGameApp[24];
    alignas(4) char noLoop[20];
    alignas(4) char noSteam[21];
    alignas(4) char ready[13];
    alignas(4) char stopped[10];
    alignas(4) char lost[24];
    alignas(4) char pause[6];
    alignas(4) char lostAgain[24];

    Id logId, allocId, registryId, windowId, loopId;
};
extern const Labels labels;
SteamInput *getInput();
} // namespace Steam
} // namespace AVS
