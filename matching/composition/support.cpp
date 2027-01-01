// This diagnostic binary has no entry point and must never be loaded.
// This file is only compiled for the function probes, with /GL disabled.
// No support section contributes to the comparison. The compiler-generated
// .iobj must contain every registered function and every registered literal.
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "cache.hpp"
#include "api.hpp"
#include "canvas_impl.hpp"
#include "textbox.hpp"
#include "frames.hpp"
#include "resource.hpp"

namespace AVS {
namespace Composition {
#include "sprite.hpp"

struct Rect {
    int left, top, right, bottom;
};
extern "C" {
int(__stdcall *GetClientRect)(void *, Rect *);
}
} // namespace Composition
} // namespace AVS

Allocator *allocator;
long long allocationCount;
extern "C" {
void *typeInfoTable;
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
}
#pragma comment(linker, "/alternatename:??_7type_info@@6B@=_typeInfoTable")
#pragma comment(linker, "/alternatename:__CxxThrowException@8=_throwPlaceholder@8")
void __cdecl operator delete(void *, unsigned) noexcept {
}
namespace std {
void __cdecl _Xlength_error(const char *) {
    for (;;) {
    }
}
} // namespace std
extern "C" {
int _fltused;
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
extern "C" void *__cdecl memmove(void *d, const void *, unsigned);
#pragma function(memmove)
extern "C" void *__cdecl memmove(void *d, const void *, unsigned) {
    return d;
}
extern "C" int __cdecl strcpy_s(char *, unsigned, const char *) {
    return 0;
}
namespace std {
void __cdecl _Throw_C_error(int) {
    for (;;) {
    }
}
} // namespace std

extern "C" {
unsigned __stdcall currentThreadId() {
    return 0;
}
void preRenderImpl() {}
void renderImpl() {}
unsigned renderCount, renderThread;
}
namespace AVS {
namespace Composition {
IUnknown *fontShader;

IUnknown *scriptHost;

IUnknown *service74;

struct CompositionAPI;
CompositionAPI *instance;

struct ResourceCache;
ResourceCache *resourceCache;

struct Timer;
Timer *timer;

IUnknown *service84;

struct ScriptService;
ScriptService *squirrel;

IUnknown *display;

Registry *registry;

struct Device;
Device *device;

IUnknown *syncService;

IUnknown *fileService;

IUnknown *serviceC0;

struct Handler;
Handler *handler;

IUnknown *profiler;

Logger *logger;

IUnknown *shader0;

IUnknown *shader1;

bool g_framesetCombine;
} // namespace Composition
} // namespace AVS
extern "C" {
unsigned preCount;
void *windowHandle;
int screenWidth, screenHeight;
int spriteViewportX, spriteViewportY;
}
extern "C" {
unsigned interactiveThread, blendChangeCount, lastTick;
unsigned __int64 frames, lastFrames;
unsigned __int64 __stdcall _aulldiv(unsigned __int64, unsigned __int64) {
    return 0;
}
}
#pragma comment(linker, "/alternatename:__aulldiv=__aulldiv@16")
namespace AVS {
namespace Composition {
IUnknown *activeCanvas;

int blendMode;

int blendOp;

int sourceBlend;

int destinationBlend;

extern const char emptyShaderPaths[146] = {};

int spriteType;

} // namespace Composition
} // namespace AVS
extern "C" {
bool enabled;
volatile long statTotal, statActive, statFinished;
}
namespace AVS {
namespace Composition {
void *CompositionAPI::makeCharacter(const char *, int, const CharacterOptions *, int) {
    return 0;
}

void *CompositionAPI::slot14(void *) {
    return 0;
}
extern "C" void *__fastcall probeCanvasConstructor(void *storage, void *, int) {
    return storage;
}
#pragma comment(linker, "/alternatename:??0CanvasAllocation@Composition@AVS@@QAE@H@Z=@probeCanvasConstructor@12")
extern "C" int *__stdcall canvasBufferCounter(int *) { return nullptr; }
extern "C" {
unsigned(__stdcall *canvasThreadIdImport)() = currentThreadId;
}
#pragma comment(linker, "/alternatename:__imp__GetCurrentThreadId@0=_canvasThreadIdImport")
extern "C" {
unsigned(__stdcall *timeGetTime)() = nullptr;
}
#pragma comment(linker, "/alternatename:__imp__timeGetTime@0=_timeGetTime")
void *CompositionAPI::slot20(void *) {
    return 0;
}
void *CompositionAPI::createPixelShader(const char *, const char *, const char *) {
    return 0;
}

int CompositionAPI::addFont(const char *, const char *) {
    return 0;
}
} // namespace Composition
} // namespace AVS

extern "C" int atoi(const char *) {
    return 0;
}
namespace AVS {
namespace Composition {

IUnknown *transcoderService, *initRender, *initDevice, *service78;
long long cacheAllocationCount;
extern const unsigned char initPixelShaderA[1] = {}, initPixelShaderB[1] = {};

extern "C" int __cdecl loadTarget(const char *, int, const char *, IUnknown **) { return -1; }
long long cacheNameCount;

struct ScriptObject {
    int type, value;
};
ScriptObject canvasClass;
ScriptObject object34Class;
ScriptObject object3cClass;
ScriptObject object44Class;
ScriptObject keyframeClass;
ScriptObject framePointerClass;
ScriptObject resourceClass;
ScriptObject animationClass;
ScriptObject pixelClass;
ScriptObject dotClass;
ScriptObject textboxClass;

int framePointerTag;

int animationTag;

int textboxTag;

int pixelTag;

int canvasTag;

int Textbox::slot12() { return 0x80004005; }
int Textbox::setCharacterOffset(const char *, float, float) { return 0x80004005; }
TextGlyph *Textbox::parseText(const char *, void *) { return nullptr; }
int Textbox::layoutText(TextGlyph *) noexcept { return 0x80004005; }
extern "C" void *__fastcall probeTextboxConstructor(void *storage, void *) { return storage; }
#pragma comment(linker, "/alternatename:??0Textbox@Composition@AVS@@QAE@XZ=@probeTextboxConstructor@8")

int Sprite::finalize() { return 0; }
int Sprite::slot5(float, float, float, float, float, float) { return 0; }
int Sprite::initialize(void *, float, float, float, float, float, float) { return 0; }

// These types have translation-unit-local definitions in model.cpp and cache.cpp.
// Resolve only the x86 symbols. __fastcall uses ECX for this, skips EDX, and
// pops the same stack arguments as __thiscall. No support vtable is emitted.
struct TimeLine;
struct Resource;
extern "C" int __fastcall probeTimeLine04(TimeLine *, void *, void *) { return 0; }
extern "C" int __fastcall probeTimeLine05(TimeLine *, void *, const char *) { return 0; }
extern "C" int __fastcall probeTimeLine14(TimeLine *, void *, int, int) { return 0; }
extern "C" int __fastcall probeTimeLine15(TimeLine *, void *, int) { return 0; }
extern "C" int __fastcall probeResource14(Resource *, void *, void *, unsigned) { return -1; }
extern "C" int __fastcall probeResourceLoad(Resource *, void *, const char *, int, const char *) { return -1; }
#pragma comment(linker, "/alternatename:?slot04@TimeLine@Composition@AVS@@UAEHPAX@Z=@probeTimeLine04@12")
#pragma comment(linker, "/alternatename:?slot05@TimeLine@Composition@AVS@@UAEHPBD@Z=@probeTimeLine05@12")
#pragma comment(linker, "/alternatename:?slot14@TimeLine@Composition@AVS@@UAEHHH@Z=@probeTimeLine14@16")
#pragma comment(linker, "/alternatename:?slot15@TimeLine@Composition@AVS@@UAEHH@Z=@probeTimeLine15@12")
#pragma comment(linker, "/alternatename:?slot14@Resource@Composition@AVS@@UAEHPAXI@Z=@probeResource14@16")
#pragma comment(linker, "/alternatename:?loadBitmapData@Resource@Composition@AVS@@QAEHPBDH0@Z=@probeResourceLoad@20")
} // namespace Composition
} // namespace AVS
extern "C" double __cdecl _libm_sse2_cos_precise() { return 0.; }
extern "C" double __cdecl _libm_sse2_sin_precise() { return 0.; }

struct _iobuf;
extern "C" int __cdecl strncmp(const char *, const char *, unsigned);
extern "C" int __cdecl strncmp(const char *, const char *, unsigned) { return 0; }
extern "C" void *__cdecl realloc(void *, unsigned) { return nullptr; }
extern "C" int *__cdecl _errno() { static int value; return &value; }
namespace AVS { namespace Composition { namespace Gif {
struct File;
extern "C" int __fastcall gifReadDescriptor(File *) { return 0; }
}}}
extern "C" void *__cdecl calloc(unsigned, unsigned) { return nullptr; }
extern "C" int __cdecl fclose(_iobuf *) { return 0; }
extern "C" unsigned __cdecl fread(void *, unsigned, unsigned, _iobuf *) { return 0; }
