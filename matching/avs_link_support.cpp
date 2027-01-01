// This diagnostic binary has no entry point and must never be loaded.
// This file is only compiled for the function probes, with /GL disabled.
// No support section contributes to the comparison. The compiler-generated
// .iobj must contain every registered function and every registered literal.
struct Allocator;
struct Logger;
struct Registry;
struct IUnknown;
Allocator *allocator;
long long allocationCount;
extern "C" {
void *typeInfoTable;
unsigned long long printfFlags;
unsigned __security_cookie;
void __fastcall __security_check_cookie(unsigned) {
}
int __cdecl __CxxFrameHandler3(...) {
    return 0;
}
void __cdecl __std_terminate() {
}
int __cdecl _purecall() {
    return 0;
}
void __cdecl __std_exception_copy(const void *, void *) {
}
void __cdecl __std_exception_destroy(void *) {
}
void *__cdecl memchr(const void *, int, unsigned);
#pragma function(memchr)
void *__cdecl memchr(const void *, int, unsigned) {
    return nullptr;
}
void __cdecl free(void *) {
}
void *__cdecl malloc(unsigned) {
    return nullptr;
}
int __cdecl atexit(void(__cdecl *)()) {
    return 0;
}
int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *, void *, char *) {
    return 0;
}
void __cdecl _invalid_parameter_noinfo_noreturn() {
    for (;;) {
    }
}
__declspec(noreturn) void __stdcall throwPlaceholder(void *, void *) {
    for (;;) {
    }
}
int __cdecl _Mtx_lock(void *) {
    return 0;
}
int __cdecl _Mtx_unlock(void *) {
    return 0;
}
void __cdecl _Mtx_init_in_situ(void *, int) {
}
void __cdecl _Mtx_destroy_in_situ(void *) {
}
void __cdecl mutexError(int) {
    for (;;) {
    }
}
}
#pragma comment(linker, "/alternatename:??_7type_info@@6B@=_typeInfoTable")
#pragma comment(linker, "/alternatename:__CxxThrowException@8=_throwPlaceholder@8")
void __cdecl operator delete(void *, unsigned) noexcept {
}
namespace std {
void __cdecl _Xout_of_range(const char *) {
    for (;;) {
    }
}
void __cdecl _Xlength_error(const char *) {
    for (;;) {
    }
}
} // namespace std
namespace AVS {
namespace GameObject {
Registry *registry;
Logger *logger;
class GameObjectAPI;
struct Counter;
struct ScriptService;
struct ScriptFactoryEntry;
struct ScriptFactoryMap {
    ScriptFactoryEntry *root;
    unsigned count;
};
GameObjectAPI *instance;
Counter *nodeCounter, *otherCounter;
ScriptService *script;
ScriptFactoryMap scriptFactories;
struct GameApp;
GameApp *gameApp;
IUnknown *environment, *service314, *service318, *service324, *service30c;
int otherCount;
} // namespace GameObject
namespace TileMap {
Registry *registry;
Logger *logger;
struct GameApp;
GameApp *gameApp;
struct ScriptService;
ScriptService *script;
struct ScriptObject {
    unsigned type, value;
};
ScriptObject chipClass, chipsClass, layerClass, layersClass;
IUnknown *service22644, *service22630, *service22638, *service2264c, *service2262c;
class TileMapAPI;
TileMapAPI *instance;
long long scratchAllocationCount, layerCount;
unsigned interactiveCount;
} // namespace TileMap
namespace Liquid {
Registry *registry;
Logger *logger;
struct Thread;
struct Signal;
struct Manager;
class Engine;
struct Mutex {
    unsigned char bytes[48];
};
Mutex mutexStorage;
int screenX, screenY, margin, kind2Count, kind1Count;
unsigned updateRequests;
bool paused;
bool updating;
Manager *manager;
Thread *thread;
Signal *workSignal;
Engine *engine;
IUnknown *instance, *servicedea5c, *servicedea4c, *servicedea3c, *servicedea50, *servicedea40;
} // namespace Liquid
} // namespace AVS
extern "C" {
int _fltused;
double __cdecl floor(double);
double __cdecl ceil(double);
#pragma function(floor, ceil)
double __cdecl floor(double x) { return x; }
double __cdecl ceil(double x) { return x; }
// PE32 load configuration through SEHandlerCount. Let link.exe populate
// the exception-handler metadata even for this non-runnable diagnostic.
extern const unsigned __safe_se_handler_table[];
extern const unsigned char __safe_se_handler_count;
struct LoadConfig {
    unsigned size;
    unsigned reserved[14];
    const unsigned *cookie;
    const unsigned *handlers;
    const unsigned char *count;
};
static_assert(sizeof(LoadConfig) == 72, "PE32 load configuration");
extern const LoadConfig _load_config_used = {
    sizeof(LoadConfig), {}, &__security_cookie, __safe_se_handler_table, &__safe_se_handler_count};
void *__cdecl memcpy(void *, const void *, unsigned);
void *__cdecl memset(void *, int, unsigned);
#pragma function(memset, memcpy)
void *__cdecl memcpy(void *d, const void *, unsigned) {
    return d;
}
void *__cdecl memset(void *d, int, unsigned) {
    return d;
}
}

struct Id;

namespace AVS {
namespace Liquid {
struct WorkThread;
struct Particle;
int defaultWidth, defaultHeight;
float areaX, areaY;
float screenWidth, screenHeight;
unsigned neighborOffsets[36], neighborCount;
float sqrtTable[200001];
WorkThread *workThread;

struct Command {
    unsigned type;
    union {
        void(__cdecl *clear)();
        void(__stdcall *dynamic)(float, float, float, float);
        void(__stdcall *pair)(float, float);
        void(__stdcall *six)(float, float, float, float, float, float);
        void(__stdcall *five)(float, float, float, float, int);
    } callback;
    union {
        float payload[6];
        struct {
            float values[4];
            int option;
            float remaining;
        } optionPayload;
    };
};
Command commands[4096];
unsigned readPosition, writePosition;
float initialParticleValue;
unsigned processedRequests;
float iterationScale, velocityLimit, pressureScale;

extern const float interactionRadius = 14.f;
} // namespace Liquid
} // namespace AVS
extern "C" unsigned __cdecl _ftoui3() {
    return 0;
}
extern "C" double __cdecl _libm_sse2_sqrt_precise() {
    return 0.;
}

namespace AVS {
namespace GameObject {
using Vm = void *;
extern "C" {
Vm scriptVm0;
Vm scriptVm1;
Vm scriptVm2;
}
} // namespace GameObject
} // namespace AVS
extern "C" {
char scriptOutput[4096];
}

long long bufferAllocationCount;
extern "C" long long __stdcall _allmul(long long, long long) {
    return 0;
}
extern "C" double __cdecl _ltod3() {
    return 0.;
}
// Preserve the compiler helper's callee-pop ABI while exposing its undecorated runtime name.
#pragma comment(linker, "/alternatename:__allmul=__allmul@16")

namespace AVS {
namespace TileMap {
long long chipResourceCount;
} // namespace TileMap
} // namespace AVS

struct Id;
class DeviceManager;
namespace AVS {
namespace GameInput {
struct IDevice;
int deviceCount;
IDevice *devices[256];
DeviceManager *input;
extern "C" {
unsigned(__stdcall *inputTime)();
}

struct Point;
struct Rect;
bool keyboardFocus, mouseWheelDown, mouseWheelUp;
void *keyboardWindow;
extern "C" {
short(__stdcall *GetAsyncKeyState)(int);
int(__stdcall *GetClientRect)(void *, Rect *);
int(__stdcall *GetCursorPos)(Point *);
int(__stdcall *ScreenToClient)(void *, Point *);
}

extern "C" {
unsigned(__stdcall *xinputGetState)(int, void *);
unsigned(__stdcall *xinputSetState)(int, void *);
}
} // namespace GameInput
} // namespace AVS

extern "C" {
int wheelDelta;
void *previousWindowProc;
int(__stdcall *callWindowProc)(void *, void *, unsigned, unsigned, int);
}

namespace AVS {
namespace GameInput {
struct InputSystem;
struct GameApp;
struct ScriptService;
struct IMapper;
struct ScriptObject {
    unsigned type, value;
};
Registry *registry;
Logger *logger;
IUnknown *optionalService;
GameApp *gameApp;
InputSystem *directInput;
IMapper *mapper;
ScriptService *script;
ScriptObject pad1, pad2, pad3, pad4;
struct KeyStatus {
    short current, previous, repeat;
    bool tracked;
    unsigned char padding;
    short timer;
};
KeyStatus keyStatus[256];
int holdGroupMask, holdMaxFrame;
int waitRelease[4], invalidPeriod[4];

extern "C" {
void(__stdcall *xinputEnable)(int);
int(__stdcall *DirectInput8Create)(void *, unsigned, const Id &, InputSystem **, void *);
void *(__stdcall *GetModuleHandleA)(const char *);
void *(__stdcall *GetWindowLongA)(void *, int);
long(__stdcall *SetWindowLongA)(void *, int, int(__stdcall *)(void *, unsigned, unsigned, int));
void *(__stdcall *GetForegroundWindow)();
void *(__stdcall *GetParent)(void *);
}
} // namespace GameInput
} // namespace AVS

namespace AVS {
namespace GameInput {
int focusMisses;
}
} // namespace AVS
namespace AVS {
namespace GameInput {
struct CursorInfo;
extern "C" {
void *(__stdcall *GetWindow)(void *, unsigned);
int(__stdcall *GetCursorInfo)(CursorInfo *);
}
} // namespace GameInput
} // namespace AVS

extern "C" long long __stdcall _alldiv(long long, long long) {
    return 0;
}
#pragma comment(linker, "/alternatename:__alldiv=__alldiv@16")

// VSpace probe only. Unresolved method bodies and callbacks are outside the comparison.

namespace AVS {
namespace VSpace {
struct ScriptHost;
ScriptHost *scriptHost;
struct ScriptObject {
    unsigned type, value;
};
ScriptObject constantTable;

class VSpace;
struct Clock;
struct Counter;
struct Meter;
struct Profiler;
VSpace *sceneService;
Registry *registry;
Logger *logger;
IUnknown *optional;
IUnknown *scriptSupport;
Clock *clockService;
Counter *queryCounter;
Meter *testCounter;
Profiler *profiler;

struct Entity;
unsigned overlapQueries;
struct GeometryState;
bool __fastcall prepareShape(Entity *, GeometryState *) {
    return false;
}
bool __fastcall circlePolygon(GeometryState *, GeometryState *) {
    return false;
}
bool __fastcall boxPolygon(GeometryState *, GeometryState *) {
    return false;
}
bool __fastcall polygonPolygon(GeometryState *, GeometryState *) {
    return false;
}

struct Entity;
class VSpace {
  public:
    virtual void lookupCollisions(int, int, int);
    virtual int feedbackDelta(Entity *, int *, int *, int);
    virtual void directionTest(int, int, int, int, int, int *);
};
void VSpace::lookupCollisions(int, int, int) {}
int VSpace::feedbackDelta(Entity *, int *, int *, int) { return 0; }
void VSpace::directionTest(int, int, int, int, int, int *) {}
class QuadTree {
  public:
    int resize(int, int, int, int);
};
int QuadTree::resize(int, int, int, int) {
    return 0;
}

VSpace *space;
int entityCount;

} // namespace VSpace
} // namespace AVS

namespace AVS {
namespace VSpace {
struct Node;
struct Entity;
extern "C" {
int nodeGeneration;
unsigned poolWrite, poolRead;
Node *poolNodes[65536];
void **poolEnd, **poolLimit;
void __stdcall insertPool(void **, Node **) {}
}
} // namespace VSpace
} // namespace AVS

namespace AVS {
namespace Regex {
class RegexAPI {
  public:
    virtual bool match(const char *, const char *);
    virtual bool search(const char *, const char *);
};
bool RegexAPI::match(const char *, const char *) {
    return false;
}
bool RegexAPI::search(const char *, const char *) {
    return false;
}
struct ScriptService;
ScriptService *g_squirrel;
RegexAPI *g_regex;
Registry *registry;
Logger *logger;
} // namespace Regex
} // namespace AVS

namespace AVS {
namespace CGS {
class Resolver;
class API {
  public:
    virtual int compile(const char *);
    virtual int compileFile(const char *);
};
int API::compile(const char *) {
    return 0;
}
int API::compileFile(const char *) {
    return 0;
}
API *api;
struct Squirrel;
Squirrel *g_squirrel;
int g_callbackCount;
Registry *registry;
Logger *logger;
struct ValueService;
ValueService *service78;
IUnknown *service7c;

} // namespace CGS
} // namespace AVS

namespace AVS {
namespace PLangEx {
struct Script;
Script *script;
IUnknown *extra;
IUnknown *service3;
IUnknown *service1;
IUnknown *service4;
IUnknown *service2;
Logger *logger;
void *vmObject;
extern const unsigned char shaderData[] = {0};
struct ScriptObject {
    int type;
    void *value;
};
ScriptObject vmClass;
int instanceCount;
long long bufferCount;

} // namespace PLangEx
} // namespace AVS
namespace AVS {
namespace CGS {
class VM {
  public:
    virtual int slot4();
};
int VM::slot4() {
    return 0;
}
} // namespace CGS
} // namespace AVS

extern "C" void *__cdecl memmove(void *d, const void *, unsigned);
#pragma function(memmove)
extern "C" void *__cdecl memmove(void *d, const void *, unsigned) {
    return d;
}

namespace AVS {
namespace System {
struct Squirrel;
Squirrel *g_squirrel;
struct ScriptObject {
    int type;
    void *value;
};
ScriptObject iteratorClass;

unsigned gameWindow;
class SystemAPI;
SystemAPI *g_system;
Registry *registry;
struct Display;
Display *g_display;
IUnknown *service2c;
struct Timing;
Timing *timing;
Logger *logger;
struct Environment;
Environment *environment;
struct GameLoop;
GameLoop *gameLoop;
IUnknown *service44;
class SystemAPI {
  public:
    virtual void *findFile(const char *, const char *);
    virtual bool findNext(void *);

    virtual unsigned fileAttributes(const char *);
};
void *SystemAPI::findFile(const char *, const char *) {
    return 0;
}
bool SystemAPI::findNext(void *) {
    return 0;
}

unsigned SystemAPI::fileAttributes(const char *) {
    return 0;
}

extern "C" {
unsigned(__stdcall *sysAttributes)(const char *);
int(__stdcall *sysMetrics)(int);
unsigned(__stdcall *sysTime)();
int __stdcall SwitchToThread() {
    return 0;
}
void *__cdecl fopen(const char *, const char *) {
    return nullptr;
}
int __cdecl fclose(void *) {
    return 0;
}
}
} // namespace System
} // namespace AVS

extern "C" {
int(__stdcall *sysClose)(void *);
}
extern "C" {
int(__stdcall *sysIsWindow)(unsigned);
int(__stdcall *sysGetWindowLong)(unsigned, int);
}
namespace AVS {
namespace System {
struct CursorInfo;
struct Rect;
extern "C" {
int(__stdcall *sysCursorInfo)(CursorInfo *);
int(__stdcall *sysShowCursor)(int);
int(__stdcall *sysSend)(unsigned, unsigned, unsigned, int);
int(__stdcall *sysClientRect)(unsigned, Rect *);
int(__stdcall *sysWindowRect)(unsigned, Rect *);
int(__stdcall *sysSetPos)(unsigned, unsigned, int, int, int, int, unsigned);
}
} // namespace System
} // namespace AVS

extern "C" int __cdecl strcpy_s(char *, unsigned, const char *) {
    return 0;
}
extern "C" int __cdecl ucnv_convert_71(const char *, const char *, char *, int, const char *, int, int *) {
    return 0;
}
namespace AVS {
namespace Transcoder {
class TranscoderAPI;
TranscoderAPI *api;
Registry *registry;
Logger *logger;
unsigned char *dataBlock;
struct Archive;
extern "C" void __fastcall inspectArchive(Archive *, int *) {}
extern "C" {
void *(__cdecl *icuAllocate)(void *, unsigned);
void(__cdecl *icuFree)(void *, void *);
void *icuContext;
Archive *icuPackages[10];
alignas(4) unsigned char icuEmpty[28];
void *icuMutex;
unsigned char icuMutexState[52];
void(__cdecl *icuCleanup)();
void __cdecl cleanupData() {}
void *__fastcall initLock(void *) {
    return nullptr;
}
int __cdecl lockMutex(void *) {
    return 0;
}
void __cdecl unlockMutex(void *) {}
void __cdecl lockCommon(void *) {}
__declspec(noreturn) void __cdecl lockError(int) {
    for (;;) {
    }
}
}
} // namespace Transcoder
} // namespace AVS
extern "C" {
const unsigned char *(__stdcall *icuNext)(const unsigned char *);
}
namespace AVS {
namespace Transcoder {
extern "C" {
int triedDefault;
Archive *__fastcall getPackage(const char *, int, int *) {
    return nullptr;
}
Archive *__fastcall readPackage(const char *, int *) {
    return nullptr;
}
Archive *__fastcall loadItem(void *, void *, void *, const char *, const char *, int *, int *) {
    return nullptr;
}
}
} // namespace Transcoder
} // namespace AVS

extern "C" {
unsigned __stdcall currentThreadId() {
    return 0;
}
void preRenderImpl() {}
void renderImpl() {}
unsigned renderCount, renderThread;
}
extern "C" {
unsigned preCount;
void *windowHandle;
int screenWidth, screenHeight;
}
extern "C" {
unsigned interactiveThread, blendChangeCount, lastTick;
unsigned __int64 frames, lastFrames;
unsigned __int64 __stdcall _aulldiv(unsigned __int64, unsigned __int64) {
    return 0;
}
}
#pragma comment(linker, "/alternatename:__aulldiv=__aulldiv@16")
extern "C" {
bool enabled;
volatile int statTotal, statActive, statFinished;
}
extern "C" int atoi(const char *) {
    return 0;
}
namespace std {
void __cdecl _Throw_C_error(int) {
    for (;;) {
    }
}
} // namespace std

namespace AVS {
namespace GraphicsDX11 {
struct ScriptRegistry;
IUnknown *instance;
Registry *registry;
ScriptRegistry *scripts;
IUnknown *service9afc, *service9b34, *service9b2c, *service9aec, *service9af4, *service9ae0;
IUnknown *service9af8, *service9b20, *service9b14, *service9ad8, *service9ae4, *service9af0;

struct Context;
Context *context;
IUnknown *defaultView, *currentView;

struct BufferDevice;
BufferDevice *bufferDevice;
long long bufferAllocationCount;

struct ResourcePair {
    virtual int slot9();
};
int ResourcePair::slot9() {
    return 0;
}
int resourcePairCount;
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
long long smallResourceCount;
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
struct Graphics {
    virtual int slot14(void *, void *, void *);
    virtual int setPixel(IUnknown *);
};
int Graphics::slot14(void *, void *, void *) {
    return 0;
}
int Graphics::setPixel(IUnknown *) {
    return 0;
}
struct CommandRecord;
struct Rect;
} // namespace GraphicsDX11
} // namespace AVS
extern "C" {
int(__stdcall *dxSetEvent)(void *);
void(__stdcall *dxSleep)(unsigned);
void(__stdcall *dxDebug)(const char *);
unsigned dxSubmitted, dxRead, dxWrite;
AVS::GraphicsDX11::CommandRecord *dxActiveCommand;
unsigned dxCommandWrite, dxPendingCopies;
int (__stdcall *dxCopyRect)(AVS::GraphicsDX11::Rect *, const AVS::GraphicsDX11::Rect *);
volatile unsigned dxCompleted;
float dxColor[4], dxU, dxV;
long dxDefaultClipRight, dxDefaultClipBottom;
IUnknown *dxCurrent, *dxOther;
}
namespace AVS {
namespace GraphicsDX11 {
struct Plotter {
    virtual int begin(unsigned);
    virtual int end();
};
int Plotter::begin(unsigned) {
    return 0;
}
int Plotter::end() {
    return 0;
}
} // namespace GraphicsDX11
} // namespace AVS

#pragma comment(linker, "/alternatename:__imp__Sleep@4=_dxSleep")
#pragma comment(linker, "/alternatename:__imp__CopyRect@8=_dxCopyRect")
extern "C" {
unsigned vertexShaderCount, pixelShaderCount;
}
namespace AVS {
namespace GraphicsDX11 {
// Probe-only definitions for unscored external texture methods.
struct LargeResource {
    virtual int slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
};
int LargeResource::slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned) {
    return 0;
}
struct VertexShader {
    virtual int slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
};
int VertexShader::slot4(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned) {
    return 0;
}
} // namespace GraphicsDX11
} // namespace AVS
namespace AVS {
namespace GraphicsDX11 {
struct ShaderBlob;
extern "C" {
int (__stdcall *createShaderResourceViewFromMemory)(
    BufferDevice *, const void *, unsigned, const void *, void *, IUnknown **, int *);
int (__stdcall *dxCompile)(const void *, unsigned, const char *, const void *, void *,
                           const char *, const char *, unsigned, unsigned, void *,
                           ShaderBlob **, ShaderBlob **, int *);
}
} // namespace GraphicsDX11
} // namespace AVS

// Non-TLS dependencies of the pinned thread-safe statics library member.
extern "C" {
long long peakQueries;
int resetQueries;
int __cdecl __scrt_initialize_onexit_tables(int) {
    return 0;
}
void __cdecl __scrt_fastfail(unsigned) {}
}

extern "C" long __cdecl _ftol2_sse() { return 0; }

long long arrayAllocationCount;

namespace AVS {
namespace GraphicsDX11 {
unsigned char boundStateFlag;
int largeResourceCount;
unsigned largeResourceBytes;
} // namespace GraphicsDX11
} // namespace AVS
