extern "C" char _InterlockedExchange8(volatile char *, char);
#pragma intrinsic(_InterlockedExchange8)
extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)

#if defined(__clang__)
using __m128d = double __attribute__((vector_size(16)));
inline __m128d _mm_setzero_pd() {
    return {};
}
inline void _mm_storel_pd(double *p, __m128d v) {
    *p = v[0];
}
#else
#pragma pack(push, 4)
typedef struct __declspec(intrin_type) {
    double v[2];
} __m128d;
#pragma pack(pop)
extern "C" __m128d _mm_setzero_pd();
extern "C" void _mm_storel_pd(double *, __m128d);
#pragma intrinsic(_mm_setzero_pd, _mm_storel_pd)
#endif
// These host storage overloads are distinct from the reserved void* placement forms.
inline void *operator new(unsigned, unsigned char *p) noexcept {
    return p;
}
inline void operator delete(void *, unsigned char *) noexcept {}
#include "avs_abi.hpp"
#include "cache.hpp"
#include "api.hpp"
#include "canvas_impl.hpp"
#include "textbox.hpp"
#include "frames.hpp"
#include "resource.hpp"

// cvttss2si also defines the x86 indefinite result for an out-of-range
// conversion, including a wrap width rounded from INT_MAX to 2^31.
#if defined(__clang__)
using __m128 = float __attribute__((vector_size(16)));
inline __m128 _mm_load_ss(const float *p) { return __m128{*p, 0, 0, 0}; }
inline int _mm_cvtt_ss2si(__m128 v) { return __builtin_ia32_cvttss2si(v); }
#else
typedef union __declspec(intrin_type) __m128 { float lanes[4]; } __m128;
extern "C" __m128 _mm_load_ss(const float *);
extern "C" int _mm_cvtt_ss2si(__m128);
#pragma intrinsic(_mm_load_ss, _mm_cvtt_ss2si)
#endif
extern "C" double __cdecl fabs(double);
#pragma intrinsic(fabs)
extern "C" double __cdecl cos(double);
extern "C" double __cdecl sin(double);
#pragma intrinsic(cos, sin)
extern "C" void *__cdecl memset(void *, int, unsigned);
void *__cdecl operator new(unsigned size) {
    return allocateStorage(size);
}
namespace AVS {
namespace Transcoder {
// Same class declaration as transcoder_icu/model.cpp. initIdTranscoder
// selects this service and slot 4 converts into the caller's buffer.
class TranscoderAPI : public IUnknown {
  public:
    long references = 1;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;

    virtual int measure(const char *, int, int, int);
    virtual int convert(const char *, int, char *, int, int, int);
    virtual int detectEncoding(const unsigned char *, int);
    virtual const unsigned char *nextChar(const unsigned char *, int);
    virtual bool hasBom(const unsigned char *);
    virtual ~TranscoderAPI() {}
};
static_assert(sizeof(TranscoderAPI) == 8, "x86");
} // namespace Transcoder
namespace Composition {
extern const Id compositionId = {{0xf0460ee, 0x438303c7, 0x79f1cdb6, 0x4b5a88ff}};
extern const char moduleName[] = "composition";
extern const char logFormat[] = "%s: %s";
extern const char invalidRef[] = "composition returned invalid refcount";
extern const char moduleNameRelease[] = "composition";
extern const char logFormatRelease[] = "%s: %s";
extern const char released[] = "released";
extern "C" int __cdecl atexit(void(__cdecl *)());

inline void releaseBlock(void *p, unsigned bytes) noexcept {
    if (bytes >= 4096) {
        bytes += 35;
        auto base = static_cast<void **>(p)[-1];
        unsigned offset = reinterpret_cast<unsigned>(p) - reinterpret_cast<unsigned>(base);
        if (offset < 4 || offset > 35)
            _invalid_parameter_noinfo_noreturn();
        p = base;
    }
    operator delete(p, bytes);
}
inline void KeyValue::clear() noexcept {
    if (capacity >= 16)
        releaseBlock(ptr, capacity + 1);
    length = 0;
    capacity = 15;
    local[0] = 0;
}
template <unsigned Size>
inline void Tree<Size>::initialize() {
    auto node = static_cast<Node *>(allocateStorage(sizeof(Node)));
    node->left = node;
    node->parent = node;
    node->right = node;
    node->color = node->nil = 1;
    head = node;
}
template <unsigned Size>
inline void Tree<Size>::erase(Tree &owner, Node *node) noexcept {
    while (!node->nil) {
        erase(owner, node->right);
        auto old = node;
        node = node->left;
        operator delete(old, sizeof(Node));
    }
}
template <unsigned Size>
inline void Tree<Size>::destroySmall() {
    erase(*this, head->parent);
    operator delete(head, sizeof(Node));
}
template <unsigned Size>
inline void Tree<Size>::destroy() {
    static_assert(Size == 24, "small tree layout");
    destroySmall();
}
struct List {
    struct Node {
        Node *next, *prev;
        char payload[336];
    };
    Node *head;
    unsigned size;
    void initialize() {
        auto node = static_cast<Node *>(allocateStorage(sizeof(Node)));
        node->next = node;
        node->prev = node;
        head = node;
    }
    void destroy() {
        auto sentinel = head;
        sentinel->prev->next = nullptr;
        auto p = sentinel->next;
        while (p) {
            auto next = p->next;
            operator delete(p, sizeof(Node));
            p = next;
        }
        operator delete(head, sizeof(Node));
    }
};
extern "C" {
Tree<24> staticTreeA;
void destroyTreeA() {
    staticTreeA.destroy();
}
void initializeTreeA() {
    staticTreeA.initialize();
    atexit(destroyTreeA);
}
}
extern "C" {
Tree<24> staticTreeB;
void destroyTreeB() {
    staticTreeB.destroy();
}
void initializeTreeB() {
    staticTreeB.initialize();
    atexit(destroyTreeB);
}
}
extern "C" {
Tree<24> staticTreeC;
void destroyTreeC() {
    staticTreeC.destroy();
}
void initializeTreeC() {
    staticTreeC.initialize();
    atexit(destroyTreeC);
}
}
extern "C" {
List staticList;
void destroyList() {
    staticList.destroy();
}
void initializeList() {
    staticList.initialize();
    atexit(destroyList);
}
}


// Keep the complete independent destruction model to check the native STL fold.
extern "C" __declspec(noinline) void __cdecl destroyKeyValues(KeyValue *first, KeyValue *last, void *) noexcept {
    while (first != last) {
        first->clear();
        ++first;
    }
}

extern "C" void __cdecl releaseKeyValues(KeyValue *first, KeyValue *last, KeyValue *limit) noexcept {
    if (first) {
        destroyKeyValues(first, last, first);
        releaseBlock(first, static_cast<unsigned>(limit - first) * sizeof(KeyValue));
    }
}
int __stdcall CompositionAPI::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &compositionId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall CompositionAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
} // namespace Composition
} // namespace AVS
extern "C" unsigned __stdcall currentThreadId();
extern "C" void __cdecl preRenderImpl();
extern "C" void __cdecl renderImpl();
extern "C" unsigned renderCount, renderThread;
extern "C" int __stdcall avs_pre_render() {
    preRenderImpl();
    return 0;
}
extern "C" int __stdcall avs_render() {
    unsigned thread = currentThreadId();
    ++renderCount;
    renderThread = thread;
    renderImpl();
    return 0;
}
namespace AVS {
namespace Composition {

static_assert(sizeof(CompositionAPI) == 0x44188, "x86");

// x86 Squirrel object handle passed by value.
struct ScriptObject {
    int type, value;
};
extern ScriptObject canvasClass;
extern ScriptObject object34Class;
extern ScriptObject object3cClass;
extern ScriptObject object44Class;
extern ScriptObject keyframeClass;
extern ScriptObject framePointerClass;
extern ScriptObject resourceClass;
extern ScriptObject animationClass;
extern ScriptObject pixelClass;
extern ScriptObject dotClass;
extern ScriptObject textboxClass;
struct ScriptService : IUnknown {
    virtual void reserved3() = 0;
    virtual void *getVm() = 0;
    void *reserved04[25];
    void(__cdecl *pop)(void *, int);
    void *reserved6c;
    void(__cdecl *remove)(void *, int);
    int(__cdecl *top)(void *);
    void *reserved78[5];
    void(__cdecl *newTable)(void *);
    void *reserved90[2];
    void(__cdecl *closure)(void *, int(__cdecl *)(void *), int);
    void *reserved9c[4];
    void(__cdecl *pushString)(void *, const char *, int);
    void *reservedb0;
    void(__cdecl *pushInteger)(void *, int);
    void(__cdecl *pushBool)(void *, int);
    void *reservedbc;
    void(__cdecl *pushNull)(void *);
    void *reservedc4[9];
    int(__cdecl *getString)(void *, int, const char **);
    int(__cdecl *getInteger)(void *, int, int *);
    int(__cdecl *getFloat)(void *, int, float *);
    int(__cdecl *getBool)(void *, int, int *);
    void *reservedf8[3];
    void(__cdecl *setTypeTag)(void *, int, int);
    int(__cdecl *getType)(void *, int, int *);
    void(__cdecl *setReleaseHook)(void *, int, int(__cdecl *)(void *));
    void *reserved110[6];
    void(__cdecl *setInstance)(void *, int, void *);
    int(__cdecl *getUserPointer)(void *, int, void **, void *);
    void *reserved130;
    void(__cdecl *newClass)(void *, int);
    void(__cdecl *createInstance)(void *, int);
    void *reserved13c[8];
    void(__cdecl *pushRoot)(void *);
    void *reserved160;
    void(__cdecl *pushConstants)(void *);
    void *reserved168[2];
    int(__cdecl *newSlot)(void *, int, int);
    void *reserved174;
    void(__cdecl *setValue)(void *, int);
    void *reserved17c[2];
    int(__cdecl *set)(void *, int);
    void *reserved188[21];
    int(__cdecl *error)(void *, const char *);
    void *reserved1e0[3];
    int(__cdecl *getObject)(void *, int, void *);
    void(__cdecl *pushObject)(void *, ScriptObject);
    void(__cdecl *addRef)(void *, void *);
};
extern IUnknown *fontShader;
extern IUnknown *scriptHost;
extern IUnknown *service74;
extern CompositionAPI *instance;
extern ResourceCache *resourceCache;
struct Timer : IUnknown {
    virtual __int64 tick() = 0;
};
extern Timer *timer;
extern IUnknown *service84;
extern ScriptService *squirrel;
extern IUnknown *display;
extern Registry *registry;
struct Device : IUnknown {

    virtual int begin(unsigned) = 0;
    virtual int end() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual void slot9() = 0;
    virtual void rgba(float, float, float, float) = 0;
    virtual void xy(float, float) = 0;
    virtual void slot12() = 0;
    virtual void uv(float, float) = 0;
    virtual void slot14() = 0;
    virtual void slot15() = 0;
    virtual void slot16() = 0;
    virtual void slot17() = 0;
    virtual void setState(unsigned, unsigned, unsigned) = 0;
};
extern Device *device;

extern IUnknown *syncService;
extern IUnknown *fileService;
extern IUnknown *serviceC0;
struct Handler : IUnknown {
    virtual void report(unsigned) = 0;
};
extern Handler *handler;
extern IUnknown *profiler;
extern Logger *logger;
extern IUnknown *shader0;
extern IUnknown *shader1;
extern bool g_framesetCombine;
extern const char framesetError[] = "invalid arguments";
extern const char shaderExtError[] = "invalid arguments. (USAGE: _composition_set_shader_ext(_st_ext);)";
extern const char shaderExtTypeError[] = "invalid arguments. (USAGE: _composition_set_shader_ext(_st_ext);)";
extern const char fontShaderError[] = "invalid arguments. (USAGE: _composition_set_font_shader(_shader);)";
extern const char shaderError[] =
    "invalid arguments. (USAGE: _composition_set_shader(_stage, _shader_instance);)";
extern const char enableError[] = "invalid arguments";
extern const char fontCountError[] = "invalid arguments";
extern const char fontNameError[] = "invalid arguments";
extern const char fontPathError[] = "invalid arguments";
extern const char notifyCountError[] =
    "invalid arguments. (USAGE: _composition_notify_filechanged(_st_file_path);)";
extern const char notifyStringError[] =
    "invalid arguments. (USAGE: _composition_notify_filechanged(_st_file_path);)";
extern const char totalKey[] = "total";
extern const char activeKey[] = "active";
extern const char finishedKey[] = "finished";
int __cdecl enableResourcecacheCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, enableError);
    int flag = 0;
    squirrel->getBool(vm, 2, &flag);
    instance->enable(flag == 1);
    return 0;
}
int __cdecl addFontCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 2)
        return squirrel->error(vm, fontCountError);
    const char *name = 0;
    if (squirrel->getString(vm, 2, &name) < 0)
        return squirrel->error(vm, fontNameError);
    const char *path = 0;
    if (squirrel->getString(vm, 3, &path) < 0)
        return squirrel->error(vm, fontPathError);
    int result = instance->addFont(name, path);
    squirrel->pushInteger(vm, result);
    return 1;
}
int __cdecl notifyFilechangedCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, notifyCountError);
    const char *path = 0;
    if (squirrel->getString(vm, 2, &path) < 0)
        return squirrel->error(vm, notifyStringError);
    instance->notify(path);
    return 0;
}
int __cdecl getDelayloadstatusCallback(void *vm) {
    CompositionAPI::Status status = {};
    instance->getStatus(&status);
    squirrel->newTable(vm);
    squirrel->pushString(vm, totalKey, -1);
    squirrel->pushInteger(vm, status.total);
    squirrel->set(vm, -3);
    squirrel->pushString(vm, activeKey, -1);
    squirrel->pushInteger(vm, status.active);
    squirrel->set(vm, -3);
    squirrel->pushString(vm, finishedKey, -1);
    squirrel->pushInteger(vm, status.finished);
    squirrel->set(vm, -3);
    return 1;
}
int __cdecl clearDelayloadstatusCallback(void *) {
    instance->clearStatus();
    return 0;
}
int __cdecl setShaderExtCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, shaderExtError);
    const char *ext = nullptr;
    if (squirrel->getString(vm, 2, &ext) < 0)
        return squirrel->error(vm, shaderExtTypeError);
    instance->setShaderExt(ext);
    return 0;
}
int __cdecl setFontShaderCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, fontShaderError);
    IUnknown *shader = nullptr;
    squirrel->getUserPointer(vm, 2, reinterpret_cast<void **>(&shader), nullptr);
    if (shader) {
        if (fontShader)
            fontShader->release();
        fontShader = shader;
        if (fontShader)
            fontShader->retain();
    }
    return 0;
}
int __cdecl setShaderCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 2)
        return squirrel->error(vm, shaderError);
    int stage = 0;
    squirrel->getInteger(vm, 2, &stage);
    IUnknown *shader = nullptr;
    squirrel->getUserPointer(vm, 3, reinterpret_cast<void **>(&shader), nullptr);
    if (shader) {
        switch (stage) {
        case 0:
            if (shader0)
                shader0->release();
            shader0 = shader;
            break;
        case 1:
            if (shader1)
                shader1->release();
            shader1 = shader;
            break;
        case 2:
            if (fontShader)
                fontShader->release();
            fontShader = shader;
            break;
        default:
            return 0;
        }
        if (shader)
            shader->retain();
    }
    return 0;
}
int __cdecl clearResourcecacheCallback(void *) {
    if (resourceCache)
        resourceCache->clear();
    return 0;
}
int __cdecl holdResourcecacheCallback(void *) {
    if (resourceCache)
        resourceCache->hold();
    return 0;
}
int __cdecl unholdResourcecacheCallback(void *) {
    if (resourceCache)
        resourceCache->unhold();
    return 0;
}
int __cdecl enableFramesetCombineCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, framesetError);
    int flag = 0;
    squirrel->getBool(vm, 2, &flag);
    g_framesetCombine = flag == 1;
    return 0;
}
} // namespace Composition
} // namespace AVS
using namespace AVS::Composition;
extern "C" int __stdcall avs_release_instance() {
    drop(fontShader);
    drop(scriptHost);
    drop(service74);
    if (instance) {
        if (registry)
            registry->remove(instance);
        if (instance->release() && logger)
            logger->warn(logFormat, moduleName, invalidRef);
    }
    drop(resourceCache);
    drop(timer);
    drop(service84);
    drop(squirrel);
    drop(display);
    drop(registry);
    drop(device);
    drop(syncService);
    drop(fileService);
    drop(serviceC0);
    drop(handler);
    drop(profiler);
    drop(allocator);
    if (logger)
        logger->info(logFormatRelease, moduleNameRelease, released);
    drop(logger);
    return 0;
}
extern "C" long __cdecl _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange)
struct Rect {
    int left, top, right, bottom;
};
extern "C" int(__stdcall *GetClientRect)(void *, Rect *);
extern "C" unsigned preCount;

extern "C" void *windowHandle;
extern "C" int screenWidth, screenHeight;
extern "C" const char clientWidthName[] = "_CLIENT_WIDTH";
extern "C" const char clientHeightName[] = "_CLIENT_HEIGHT";
extern "C" const char screenWidthName[] = "_SCREEN_WIDTH";
extern "C" const char screenHeightName[] = "_SCREEN_HEIGHT";
extern "C" int __stdcall avs_pre_interactive() {
    ++preCount;
    CompositionAPI *state = instance;
    _InterlockedExchange(&state->previous, state->current);
    while (state->head != state->tail) {
        unsigned index = state->head;
        IUnknown *item = state->queue[index];
        if (item) {
            item->release();
            state->queue[index] = nullptr;
        }
        state->head = (state->head + 1) % 0xffff;
    }
    if (squirrel) {
        Rect rect;
        GetClientRect(windowHandle, &rect);
        int width = rect.right - rect.left;
        int height = rect.bottom - rect.top;
        void *vm = squirrel->getVm();
        squirrel->pushRoot(vm);
        squirrel->pushString(vm, clientWidthName, -1);
        squirrel->pushInteger(vm, width);
        squirrel->set(vm, -3);
        squirrel->pushString(vm, clientHeightName, -1);
        squirrel->pushInteger(vm, height);
        squirrel->set(vm, -3);
        squirrel->pushString(vm, screenWidthName, -1);
        squirrel->pushInteger(vm, screenWidth);
        squirrel->set(vm, -3);
        squirrel->pushString(vm, screenHeightName, -1);
        squirrel->pushInteger(vm, screenHeight);
        squirrel->set(vm, -3);
        squirrel->pop(vm, 1);
    }
    return 0;
}
extern "C" unsigned interactiveThread;
extern "C" unsigned blendChangeCount;

extern "C" unsigned lastTick;
#pragma pack(push, 4)
union Parts {
    unsigned __int64 value;
    struct {
        unsigned low, high;
    };
};
#pragma pack(pop)
extern "C" Parts frames, lastFrames;
extern "C" int __stdcall avs_interactive() {
    interactiveThread = currentThreadId();
    blendChangeCount = 0;
    if (timer && handler) {
        Parts now;
        now.value = timer->tick();
        if (static_cast<__int64>(now.value - static_cast<unsigned __int64>(lastTick)) >= 1000) {
            lastTick = now.low;
            Parts difference;
            difference.value = frames.value - lastFrames.value;
            lastFrames.value = frames.value;
            if (!renderCount)
                renderCount = 1;
            if (handler) {
                handler->report(static_cast<unsigned>(difference.value / static_cast<int>(renderCount)));
            }
            renderCount = 0;
        }
    }
    return 0;
}
namespace AVS {
namespace Composition {
extern const char dotError[] = "invalid arguments. (USAGE: _composition_create_dot();)";

int __cdecl releaseScriptObject(void *p) {
    if (p)
        static_cast<IUnknown *>(p)->release();
    return 0;
}
int __cdecl createDotCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 0)
        return squirrel->error(vm, dotError);
    void *dot = instance->getDot();
    if (!dot)
        return 0;
    squirrel->pushObject(vm, dotClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, dot);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}

extern const char canvasError[] = "invalid arguments. (USAGE: _composition_create_canvas([queue_size]);)";

extern IUnknown *activeCanvas;
int __cdecl releaseCanvas(void *p) {
    if (p) {
        if (p == activeCanvas)
            activeCanvas = nullptr;
        static_cast<IUnknown *>(p)->release();
    }
    return 0;
}
int __cdecl createCanvasCallback(void *vm) {
    int count = squirrel->top(vm) - 1;
    if (count > 1)
        return squirrel->error(vm, canvasError);
    int size = 25600;
    if (count >= 1)
        squirrel->getInteger(vm, 2, &size);
    void *canvas = instance->getCanvas(size);
    if (!canvas)
        return 0;
    squirrel->pushObject(vm, canvasClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, canvas);
    squirrel->setReleaseHook(vm, -1, releaseCanvas);
    return 1;
}

extern int blendMode, blendOp, sourceBlend, destinationBlend;
__declspec(noinline) void __fastcall setBlendMode(int mode) {
    if (!device || blendMode == mode)
        return;
    blendMode = mode;
    int source, destination, operation;
    switch (mode) {
    case 1:
        source = 1;
        destination = source + 4;
        operation = source + 5;
        break;
    case 2:
        source = 1;
        destination = source + 4;
        operation = source + 1;
        break;
    case 3:
        source = 3;
        destination = source + 2;
        operation = source - 1;
        break;
    case 4:
        source = 1;
        destination = source;
        operation = source + 2;
        break;
    case 5:
        source = 1;
        destination = source + 8;
        operation = source + 1;
        break;
    default:
        source = 1;
        operation = source;
        destination = source + 1;
        break;
    }
    if (blendOp != source) {
        device->setState(0xab, source, 0);
        blendOp = source;
    }
    if (sourceBlend != destination) {
        device->setState(0x13, destination, 0);
        sourceBlend = destination;
    }
    if (destinationBlend != operation) {
        device->setState(0x14, operation, 0);
        destinationBlend = operation;
    }
    ++blendChangeCount;
}

extern const char pixelError[] =
    "invalid arguments. (USAGE: _composition_create_pixelshader(_st_file_path);)";
extern const char pixelFailed[] = "failed to load -> %s";

// Distinct empty strings in the mapped read-only data.
extern const char emptyShaderPaths[];
int __cdecl createPixelshaderCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 3)
        return squirrel->error(vm, pixelError);
    const char *a = emptyShaderPaths;
    squirrel->getString(vm, 2, &a);
    const char *b = emptyShaderPaths + 1;
    squirrel->getString(vm, 3, &b);
    const char *c = emptyShaderPaths + 0x25;
    squirrel->getString(vm, 4, &c);
    void *shader = instance->createPixelShader(a, b, c);
    if (!shader)
        logger->error(pixelFailed, a);
    squirrel->pushObject(vm, pixelClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    if (shader)
        squirrel->setInstance(vm, -1, shader);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}

extern const char spriteTypeError[] = "invalid arguments";
extern const char spriteResourceError[] = "failed";
extern const char spriteError[] = "invalid arguments. (USAGE: _composition_create_sprite(resource, left, "
                                  "top, width, height, center_x, center_y);)";
extern const char spriteNullError[] = "failed";
extern const char textboxError[] = "invalid arguments. (USAGE: _composition_create_textbox();)";
extern int spriteType;

int __cdecl createSpriteCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 7)
        return squirrel->error(vm, spriteError);
    int type;
    squirrel->getType(vm, 2, &type);
    if (type != spriteType)
        return squirrel->error(vm, spriteTypeError);
    void *resource = nullptr;
    squirrel->getUserPointer(vm, 2, &resource, nullptr);
    if (!resource)
        return squirrel->error(vm, spriteResourceError);
    float left = 0;
    squirrel->getFloat(vm, 3, &left);
    float top = 0;
    squirrel->getFloat(vm, 4, &top);
    float width = 0;
    squirrel->getFloat(vm, 5, &width);
    float height = 0;
    squirrel->getFloat(vm, 6, &height);
    float centerX = 0;
    squirrel->getFloat(vm, 7, &centerX);
    float centerY = 0;
    squirrel->getFloat(vm, 8, &centerY);
    void *sprite = instance->createSprite(resource, left, top, width, height, centerX, centerY);
    if (!sprite)
        return squirrel->error(vm, spriteNullError);
    squirrel->pushObject(vm, dotClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, sprite);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}

int __cdecl createTextboxCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 0)
        return squirrel->error(vm, textboxError);
    void *box = instance->createTextbox();
    if (!box)
        return 0;
    squirrel->pushObject(vm, textboxClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, box);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}
int __cdecl rippleCallback(void *) {
    return 0;
}


MapBase::~MapBase() {}

// The script and drawing paths reference separate copies of the same FrameSet IID.
extern const Id frameFactoryId = {{0x58be0f8b, 0x415b37c9, 0x1dda4c94, 0x93aa7a58}};
extern const char framePointerError[] =
    "invalid arguments. (USAGE: _composition_create_framepointer(_frameset);)";
extern const char frameCreateError[] = "failed to create framepointer";
extern const char emptyName[] = "";
extern const char keyframeName[] = "keyframe";

struct FramePointer : CachedResource {
    FramePointer(FrameSet *, KeyframeCollection *);
    ~FramePointer() override;
    unsigned __stdcall release() override;
    int slot18() override;
    int __stdcall query(const Id &, void **) override;
    int finalize() override;
    int slot5(float, float, float, float, float, float) override;
    int slot6(float, float, float) override;
    int slot7(int, float) override;
    int slot8(float, float, float) override;
    int slot9(float, float, float) override;
    int slot10(float, float, float) override;
    int slot11(float, float, float) override;
    int slot12() override;
    int readDimensions(float *, float *, float *) override;
    int slot14(void *, unsigned) override;
    int slot15(const void *) override;
    unsigned char slot16(const Id &) override;
    int slot17(int) override;
    unsigned char ready() override;
    virtual int slot20(float, float);
    virtual KeyframeCollection *keyframe();
    virtual int step();
    virtual int seek(int);
    virtual int frame();
    virtual int totalFrame();
    virtual int keyCount();
    virtual int currentKeyframe(IndexedScriptTarget **);
    virtual int keyIndex();

    unsigned kind;
    volatile char deferredRelease;
    void *setObject;
    void *imageObject;
    int position, drawPosition, currentIndex;
    float offsetX, offsetY, scaleX, scaleY;
    KeyframeCollection *frames;

    // query receives a void ** and returns a single-inheritance interface.
    // Keep the actual output locations erased until a typed call is made.
    CachedResource *frameSet() const {
        return static_cast<CachedResource *>(static_cast<IUnknown *>(setObject));
    }
    CachedResource *image() const {
        return static_cast<CachedResource *>(static_cast<IUnknown *>(imageObject));
    }
};
static_assert(sizeof(FramePointer) == 0x3c, "frame pointer object size");
int __cdecl createFramepointerCallback(void *vm) {
    int count = squirrel->top(vm) - 1;
    if (static_cast<unsigned>(count - 1) <= 1) {
        void *frameset = nullptr;
        squirrel->getUserPointer(vm, 2, &frameset, nullptr);
        if (!frameset)
            return squirrel->error(vm, frameCreateError);
        const char *name = emptyName;
        if (count >= 2)
            squirrel->getString(vm, 3, &name);
        void *factoryObject = nullptr;
        if (static_cast<IUnknown *>(frameset)->query(frameFactoryId, &factoryObject) < 0)
            return 0;
        auto *factory = static_cast<FrameSet *>(static_cast<IUnknown *>(factoryObject));
        void *pointer = factory->create(name);
        static_cast<FrameSet *>(static_cast<IUnknown *>(factoryObject))->release();
        if (!pointer)
            return 0;
        squirrel->pushObject(vm, framePointerClass);
        squirrel->createInstance(vm, -1);
        squirrel->remove(vm, -2);
        squirrel->setInstance(vm, -1, pointer);
        squirrel->setReleaseHook(vm, -1, releaseScriptObject);
        squirrel->top(vm);
        squirrel->pushString(vm, keyframeName, -1);
        squirrel->pushObject(vm, keyframeClass);
        squirrel->createInstance(vm, -1);
        squirrel->remove(vm, -2);
        squirrel->setInstance(vm, -1, static_cast<FramePointer *>(pointer)->keyframe());
        squirrel->setValue(vm, -3);
        squirrel->top(vm);
        return 1;
    }
    return squirrel->error(vm, framePointerError);
}
} // namespace Composition
} // namespace AVS
extern "C" int __cdecl strcpy_s(char *, unsigned, const char *);
extern "C" {
extern bool enabled;
extern volatile long statTotal, statActive, statFinished;
}
namespace AVS {
namespace Composition {
int CompositionAPI::enable(bool value) {
    enabled = value;
    return 0;
}
void *CompositionAPI::createCharacter(const char *name, int index, const CharacterOptions *options,
                                      int flags) {
    return makeCharacter(name, index, options, flags);
}
int CompositionAPI::notify(const char *path) {
    if (enabled == 1) {
        CachedResource *resource = resourceCache->lookup(path);
        if (resource) {
            int result = resource->slot18();
            resource->release();
            return result;
        }
    }
    return 0;
}
int CompositionAPI::slot50(int *first, int *second) {
    if (!second)
        return 0x80070057;
    *first = width;
    *second = height;
    return 0;
}
// The API reports negative active counts as zero.
int CompositionAPI::getStatus(Status *out) {
    if (!out)
        return 0x80070057;
    out->total = statTotal;
    int active = statActive;
    _ReadWriteBarrier();
    out->active = active < 0 ? 0 : active;
    out->finished = statFinished;
    return 0;
}
int CompositionAPI::clearStatus() {
    _InterlockedExchange(&statTotal, 0);
    _InterlockedExchange(&statActive, 0);
    _InterlockedExchange(&statFinished, 0);
    return 0;
}
int CompositionAPI::setShaderExt(const char *value) {
    if (!value)
        shaderExt[0] = 0;
    else
        strcpy_s(shaderExt, 256, value);
    return 0;
}
// Release immediately on the interactive thread, otherwise enqueue for the next pass.
int CompositionAPI::slot60(IUnknown *value) {
    if (!value)
        return 0x80070057;
    if (currentThreadId() == interactiveThread)
        value->release();
    else {
        unsigned next = (tail + 1) % 0xffff;
        if (next != head) {
            queue[tail] = value;
            tail = next;
        }
    }
    return 0;
}
// Ring size is 4096. The producer takes a new reference before publishing the index.
int CompositionAPI::slot64(IUnknown *value) {
    long index = current;
    unsigned read = readIndex;
    _ReadWriteBarrier();
    if (((index + 1) & 0xfff) == read)
        return 0x80004005;
    unsigned slot = current;
    _ReadWriteBarrier();
    pending[slot] = value;
    value->retain();
    _InterlockedExchange(&current, (current + 1) & 0xfff);
    return 0;
}

FontPlotter::~FontPlotter() noexcept {}
__forceinline CompositionAPI::~CompositionAPI() {}
int __cdecl loadBitmap(const char *, int, const char *, IUnknown **);
int __cdecl loadGif(const char *, int, const char *, IUnknown **);
extern "C" int __cdecl loadTarget(const char *, int, const char *, IUnknown **);
extern const char gifSignature[] = "GIF89a";
extern const char targetName[] = "RenderTarget";
CompositionAPI::CompositionAPI() : references(1), readIndex(0), reserved400c(0), current(0), previous(0) {
    map.longest = 1;
    _InterlockedExchange(&readIndex, 0);
    _InterlockedExchange(&reserved400c, 0);
    _InterlockedExchange(&current, 0);
    _InterlockedExchange(&previous, 0);
    width = screenWidth;
    height = screenHeight;
    state = 0;
    shaderExt[0] = 0;
    memset(queue, 0, sizeof(queue));
    head = 0;
    tail = 0;
    struct Signature { char data[5]; };
    Signature name = {{'\x89', 'P', 'N', 'G', 0}};
    slot0c(name.data, reinterpret_cast<void *>(&loadBitmap));
    name.data[0] = 'B';
    name.data[1] = 'M';
    name.data[2] = 0;
    slot0c(name.data, reinterpret_cast<void *>(&loadBitmap));
    name = Signature{{'\xff', '\xd8', '\xff', '\xe0', 0}};
    slot0c(name.data, reinterpret_cast<void *>(&loadBitmap));
    slot0c(gifSignature, reinterpret_cast<void *>(&loadGif));
    slot0c(targetName, reinterpret_cast<void *>(&loadTarget));
}
unsigned __stdcall CompositionAPI::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}

extern const char characterError[] = "invalid arguments. (USAGE: _composition_create_sprite(resource, left, "
                                     "top, width, height, center_x, center_y);)";
#pragma pack(push, 4)
struct CharacterOptions {
    unsigned size;
    const char *font;
    int width, height;
    double a, b;
    int flags;
};
#pragma pack(pop)
int __cdecl createCharacterCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 5)
        return squirrel->error(vm, characterError);
    struct Arguments {
        const char *name;
        int index;
        const char *font;
        int height, width;
    } args;
    args.name = emptyShaderPaths + 0x41;
    squirrel->getString(vm, 2, &args.name);
    args.index = 0x3a4;
    squirrel->getInteger(vm, 3, &args.index);
    args.font = emptyShaderPaths + 0x91;
    squirrel->getString(vm, 4, &args.font);
    args.width = 16;
    squirrel->getInteger(vm, 5, &args.width);
    args.height = 400;
    squirrel->getInteger(vm, 6, &args.height);
    CharacterOptions options;
    options.width = args.width;
    options.height = args.height;
    __m128d zero = _mm_setzero_pd();
    _mm_storel_pd(&options.a, zero);
    _mm_storel_pd(&options.b, zero);
    options.flags = 0;
    options.size = sizeof(options);
    options.font = args.font;
    void *character = instance->createCharacter(args.name, args.index, &options, 0);
    if (!character)
        return 0;
    squirrel->pushObject(vm, dotClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, character);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}

extern IUnknown *transcoderService, *initRender, *initDevice, *service78;

extern const unsigned char initPixelShaderA[], initPixelShaderB[];
extern int __cdecl initializeCompositionScripts();

struct InitEnvironment : IUnknown {
    virtual int get(const char *, char *, unsigned) = 0;
};
struct InitProfiler : IUnknown {
    virtual IUnknown *create(const char *) = 0;
};
struct InitDisplay : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void *window() = 0;
    virtual int width() = 0;
    virtual int height() = 0;
};
struct InitShaderVM : IUnknown {
    virtual void reserved3() = 0;
    virtual void setShader(const void *, unsigned, const char *, const char *) = 0;
};
struct InitSquirrelVM : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual InitShaderVM *getVm() = 0;
};
struct InitDeviceProvider : IUnknown {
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
    virtual IUnknown *getDevice() = 0;
};
CacheNode::CacheNode() {
    ++cacheAllocationCount;
    name = nullptr;
    value = nullptr;
    next = nullptr;
}
CacheNode *CacheNode::create() {
    void *storage = allocateStorage(sizeof(CacheNode));
    return storage ? ::new (static_cast<unsigned char *>(storage)) CacheNode : nullptr;
}
extern const Id resourceCacheId = {{0x421e9b17, 0x4f797855, 0x3957319c, 0x2de4e165}};
extern const Id initIdAllocator = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id initIdRegistry = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id initIdLogger = {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}};
extern const Id initIdProfiler = {{0xc1ed2152, 0x4cd2d368, 0xbceb7388, 0xc778b1a1}};
extern const Id initIdFile = {{0xad62f783, 0x44c6d739, 0xb72f9383, 0x419da61f}};
extern const Id initIdTranscoder = {{0x1a1c85e, 0x4bd12817, 0xf20b59e, 0x839fe5da}};
extern const Id initIdServiceC0 = {{0x94e2ca4e, 0x4ed26a50, 0xd2d99aa4, 0xc1b88c2f}};
extern const Id initIdService84 = {{0x281bdffb, 0x49b1fbf9, 0xc1b0d5b6, 0x66b9ec9}};
extern const Id initIdTimer = {{0x32cb1f09, 0x4ac1c402, 0xedb86fb4, 0xb4298693}};
extern const Id initIdEnvironment = {{0x6d6cc25a, 0x453374fd, 0x2911cf8f, 0x5134c7fe}};
extern const Id initIdDisplay = {{0x52c6a3e8, 0x42d0bc66, 0x458171bd, 0xbbcc1331}};
extern const Id initIdRender = {{0xe093e0eb, 0x4b1b41f1, 0xd746e19e, 0x6083df21}};
extern const Id initIdSync = {{0xeef6eac0, 0x4aa73836, 0xdbff1c99, 0x26af3239}};
extern const Id initIdDevice = {{0xfc1c8518, 0x41ee1932, 0xed733682, 0x6766132b}};
extern const Id initIdSquirrelVM = {{0xd8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
extern const Id initIdSquirrel = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
extern const Id initIdService78 = {{0x2f0c5e2e, 0x4c29be76, 0x2a17ebb, 0x598138a6}};
extern const Id initIdShaderService = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
extern const char initTextMarker[] = "composition::command [per frame]";
extern const char initTextResolutionX[] = "win32.gameapp.resolution_x";
extern const char initTextResolutionY[] = "win32.gameapp.resolution_y";
extern const char initTextWindowWidth[] = "win32.window.width";
extern const char initTextWindowHeight[] = "win32.window.height";
extern const char initTextMissingApp[] = "IWin32GameApp not found";
extern const char initTextModuleA[] = "composition";
extern const char initTextFormatA[] = "%s: %s";
extern const char initTextProfileA[] = "ps_4_0";
extern const char initTextStageA[] = "PS";
extern const char initTextProfileB[] = "ps_4_0";
extern const char initTextStageB[] = "PS";
extern const char initTextAllocationFailure[] = "Allocation failure for composition";
extern const char initTextModuleB[] = "composition";
extern const char initTextFormatB[] = "%s: %s";
extern const char initTextMissingSquirrel[] = "Squirrel not found";
extern const char initTextModuleC[] = "composition";
extern const char initTextFormatC[] = "%s: %s";
extern const char initTextInitializeFailure[] = "Initialize failure for composition";
extern const char initTextModuleD[] = "composition";
extern const char initTextFormatD[] = "%s: %s";
extern const char initTextClientWidth[] = "_CLIENT_WIDTH";
extern const char initTextClientHeight[] = "_CLIENT_HEIGHT";
extern const char initTextScreenWidth[] = "_SCREEN_WIDTH";
extern const char initTextScreenHeight[] = "_SCREEN_HEIGHT";
extern const char initTextInitialized[] = "initialized";
extern const char initTextModuleE[] = "composition";
extern const char initTextFormatE[] = "%s: %s";
} // namespace Composition
} // namespace AVS
extern "C" int __cdecl atoi(const char *);

extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(initIdAllocator, reinterpret_cast<void **>(&allocator));
    if (host->query(initIdRegistry, reinterpret_cast<void **>(&registry)) < 0 ||
        host->query(initIdLogger, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    if (host->query(initIdProfiler, reinterpret_cast<void **>(&profiler)) >= 0)
        handler = static_cast<Handler *>(reinterpret_cast<InitProfiler *>(profiler)->create(initTextMarker));
    if (host->query(initIdFile, reinterpret_cast<void **>(&fileService)) < 0 ||
        host->query(initIdTranscoder, reinterpret_cast<void **>(&transcoderService)) < 0)
        return 0x80004005;
    host->query(initIdServiceC0, reinterpret_cast<void **>(&serviceC0));
    host->query(initIdService84, reinterpret_cast<void **>(&service84));
    host->query(initIdTimer, reinterpret_cast<void **>(&timer));

    InitEnvironment *environment = nullptr;
    int windowWidth = 0, windowHeight = 0;
    if (host->query(initIdEnvironment, reinterpret_cast<void **>(&environment)) >= 0) {
        char buffer[100];
        memset(buffer, 0, sizeof(buffer));
        if (environment->get(initTextResolutionX, buffer, sizeof(buffer)) >= 0)
            windowWidth = screenWidth = atoi(buffer);
        if (environment->get(initTextResolutionY, buffer, sizeof(buffer)) >= 0)
            windowHeight = screenHeight = atoi(buffer);
        if (environment->get(initTextWindowWidth, buffer, sizeof(buffer)) >= 0)
            windowWidth = atoi(buffer);
        if (environment->get(initTextWindowHeight, buffer, sizeof(buffer)) >= 0)
            windowHeight = atoi(buffer);
        environment->release();
    }
    if (host->query(initIdDisplay, reinterpret_cast<void **>(&display)) < 0) {
        logger->error(initTextFormatA, initTextModuleA, initTextMissingApp);
        return 0x80004005;
    }

    screenWidth = static_cast<InitDisplay *>(display)->width();
    screenHeight = static_cast<InitDisplay *>(display)->height();
    windowHandle = static_cast<InitDisplay *>(display)->window();
    if (host->query(initIdRender, reinterpret_cast<void **>(&initRender)) < 0 ||
        host->query(initIdSync, reinterpret_cast<void **>(&syncService)) < 0)
        return 0x80004005;
    syncService->query(initIdDevice, reinterpret_cast<void **>(&device));
    InitSquirrelVM *temporary = nullptr;
    if (syncService->query(initIdSquirrelVM, reinterpret_cast<void **>(&temporary)) >= 0) {
        scriptHost = temporary->getVm();
        if (scriptHost)
            reinterpret_cast<InitShaderVM *>(scriptHost)
                ->setShader(initPixelShaderA, 0x1f0, initTextStageA, initTextProfileA);
        fontShader = temporary->getVm();
        if (fontShader)
            reinterpret_cast<InitShaderVM *>(fontShader)
                ->setShader(initPixelShaderB, 0x32c, initTextStageB, initTextProfileB);
        temporary->release();
    }

    void *memory = allocateStorage(sizeof(CompositionAPI));
    instance = memory ? ::new (static_cast<unsigned char *>(memory)) CompositionAPI : nullptr;
    if (!instance) {
        logger->error(initTextFormatB, initTextModuleB, initTextAllocationFailure);
        return 0x80004005;
    } else {
        registry->add(instance);
        memory = allocateStorage(resourceCacheSize);
        resourceCache = memory ? constructResourceCache(memory) : nullptr;
        initDevice = reinterpret_cast<InitDeviceProvider *>(instance)->getDevice();
        if (initDevice)
            initDevice->query(initIdShaderService, reinterpret_cast<void **>(&service74));
        if (host->query(initIdSquirrel, reinterpret_cast<void **>(&squirrel)) < 0) {
            logger->warn(initTextFormatC, initTextModuleC, initTextMissingSquirrel);
        } else {
            host->query(initIdService78, reinterpret_cast<void **>(&service78));
            if (initializeCompositionScripts() < 0)
                logger->error(initTextFormatD, initTextModuleD, initTextInitializeFailure);
            void *vm = squirrel->getVm();
            // The original publishes the four dimensions through the script host.
            squirrel->pushRoot(vm);
            squirrel->pushString(vm, initTextClientWidth, -1);
            squirrel->pushInteger(vm, windowWidth);
            squirrel->set(vm, -3);
            squirrel->pushString(vm, initTextClientHeight, -1);
            squirrel->pushInteger(vm, windowHeight);
            squirrel->set(vm, -3);
            squirrel->pushString(vm, initTextScreenWidth, -1);
            squirrel->pushInteger(vm, screenWidth);
            squirrel->set(vm, -3);
            squirrel->pushString(vm, initTextScreenHeight, -1);
            squirrel->pushInteger(vm, screenHeight);
            squirrel->set(vm, -3);
            squirrel->pop(vm, 1);
        }
    }
    logger->info(initTextFormatE, initTextModuleE, initTextInitialized);
    return 0;
}
namespace AVS {
namespace Composition {

extern const char resourceError[] =
    "invalid arguments. (USAGE: _composition_create_resource(_st_file_path);)";
extern const char resourceTypeError[] =
    "invalid arguments. (USAGE: _composition_create_resource(_st_file_path);)";
extern const char animationKey[] = "animation";

int __cdecl createResourceCallback(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, resourceError);
    const char *path = nullptr;
    if (squirrel->getString(vm, 2, &path) < 0)
        return squirrel->error(vm, resourceTypeError);
    auto resource = instance->getResource(path);
    if (!resource)
        return 0;
    void *image = nullptr;
    int hr = resource->query(frameFactoryId, &image);
    if (hr >= 0) {
        squirrel->pushObject(vm, animationClass);
        squirrel->createInstance(vm, -1);
        squirrel->remove(vm, -2);
        squirrel->setInstance(vm, -1, image);
        squirrel->setReleaseHook(vm, -1, releaseScriptObject);
        squirrel->pushString(vm, animationKey, -1);
        squirrel->pushObject(vm, resourceClass);
        squirrel->createInstance(vm, -1);
        squirrel->remove(vm, -2);
        squirrel->setInstance(vm, -1, image);
        squirrel->setValue(vm, -3);
        static_cast<IUnknown *>(image)->release();
        return 1;
    }
    squirrel->pushObject(vm, dotClass);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, resource);
    squirrel->setReleaseHook(vm, -1, releaseScriptObject);
    return 1;
}

extern int framePointerTag;
} // namespace Composition
} // namespace AVS
namespace AVS {
namespace Composition {
extern int animationTag;
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern int textboxTag;
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern int pixelTag;
}
} // namespace AVS
namespace AVS {
namespace Composition {

extern const char method190f0Error[] = "can't set value";
int __cdecl method190f0(void *vm) {
    return squirrel->error(vm, method190f0Error);
}
extern const char method19110Error[] = "invalid instance";
int __cdecl method19110(void *vm) {
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!target)
        return squirrel->error(vm, method19110Error);
    squirrel->pushInteger(vm, 0x10);
    return 1;
}

extern const char keyframeGetInstance[] = "invalid instance";
extern const char keyframeGetInteger[] = "index must be integer";
extern const char keyframeGetTimeline[] = "failed to get timeline";
extern const char keyframeGetMissing[] = "key \"%d\" are not found";
extern const char keyframeGetCollision[] = "collision";
extern "C" void __cdecl formatFrameIndexError(char *, const char *, int);
static __forceinline void pushFrameObject(void *vm, ScriptObject type) {
    squirrel->pushObject(vm, type);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
}
// The indexed getter requires a key in VM slot 2. Check its Squirrel
// object type before reading the integer. Both instances borrow the frame.
int __cdecl method19560(void *vm) {
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!object)
        return squirrel->error(vm, keyframeGetInstance);
    ScriptObject key;
    squirrel->getObject(vm, 2, &key);
    if (key.type != 0x05000002)
        return squirrel->error(vm, keyframeGetInteger);
    int index = -1;
    squirrel->getInteger(vm, 2, &index);
    IndexedScriptTarget *frame = nullptr;
    if (!object)
        return squirrel->error(vm, keyframeGetTimeline);
    static_cast<KeyframeCollection *>(object)->copyFrame(index, &frame);
    if (!frame) {
        char message[1000] = {};
        formatFrameIndexError(message, keyframeGetMissing, index);
        return squirrel->error(vm, message);
    }
    pushFrameObject(vm, object44Class);
    squirrel->setInstance(vm, -1, frame);
    squirrel->pushString(vm, keyframeGetCollision, -1);
    pushFrameObject(vm, object3cClass);
    squirrel->setInstance(vm, -1, frame);
    squirrel->setValue(vm, -3);
    return 1;
}

extern const char keyframeSetError[] = "can't set value";
int __cdecl method197d0(void *vm) {
    return squirrel->error(vm, keyframeSetError);
}
extern const char keyframeLenError[] = "invalid instance";
int __cdecl method197f0(void *vm) {
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!object)
        return squirrel->error(vm, keyframeLenError);
    int result = static_cast<KeyframeCollection *>(object)->frameCount();
    squirrel->pushInteger(vm, result);
    return 1;
}
extern const char keyframeCreateError[] = "invalid instance";
int __cdecl method19860(void *vm) {
    void *instance = nullptr;
    squirrel->getUserPointer(vm, 1, &instance, nullptr);
    if (!instance)
        return squirrel->error(vm, keyframeCreateError);
    return 0;
}
extern const char keyframeRemoveError[] = "invalid instance";
int __cdecl method198b0(void *vm) {
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!object)
        return squirrel->error(vm, keyframeRemoveError);
    return 0;
}
extern const char keyframeGetFrameError[] = "invalid instance";
int __cdecl method19900(void *vm) {
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!object)
        return squirrel->error(vm, keyframeGetFrameError);
    int index = 0;
    squirrel->getInteger(vm, 2, &index);
    // getFrame leaves the output alone on failure. This call requires
    // a nonempty timeline and a nonnegative index.
    KeyframeValue *frame = nullptr;
    static_cast<KeyframeCollection *>(object)->getFrame(index, &frame);
    squirrel->pushInteger(vm, frame->timestamp);
    return 1;
}
extern const char keyframeSaveError[] = "invalid instance";
int __cdecl method199a0(void *vm) {
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!object)
        return squirrel->error(vm, keyframeSaveError);
    const char *value = nullptr;
    squirrel->getString(vm, 2, &value);
    static_cast<KeyframeCollection *>(object)->slot05(value);
    return 0;
}

extern const char method19ee0Error[] = "invalid instance";
int __cdecl method19ee0(void *vm) {
    void *pointer = nullptr;
    squirrel->getUserPointer(vm, 1, &pointer, nullptr);
    if (!pointer)
        return squirrel->error(vm, method19ee0Error);
    auto *keyframe = static_cast<FramePointer *>(pointer)->keyframe();
    if (keyframe) {
        static_cast<FramePointer *>(pointer)->keyIndex();
        keyframe->slot15(static_cast<FramePointer *>(pointer)->frame());
    }
    return 0;
}
extern const char method19e70Error[] = "invalid instance";
int __cdecl method19e70(void *vm) {
    void *pointer = nullptr;
    squirrel->getUserPointer(vm, 1, &pointer, nullptr);
    if (!pointer)
        return squirrel->error(vm, method19e70Error);
    auto *keyframe = static_cast<FramePointer *>(pointer)->keyframe();
    if (keyframe)
        keyframe->slot14(static_cast<FramePointer *>(pointer)->frame(), 0);
    return 0;
}
extern const char method19d60InstanceError[] = "invalid instance";
extern const char method19d60ArgumentsError[] = "invalid arguments";
int __cdecl method19d60(void *vm) {
    void *pointer = nullptr;
    squirrel->getUserPointer(vm, 1, &pointer, nullptr);
    if (!pointer)
        return squirrel->error(vm, method19d60InstanceError);
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, method19d60ArgumentsError);
    int value = -1;
    squirrel->getInteger(vm, 2, &value);
    static_cast<FramePointer *>(pointer)->seek(value);
    return 0;
}
extern const char method19e10Error[] = "invalid instance";
int __cdecl method19e10(void *vm) {
    void *pointer = nullptr;
    squirrel->getUserPointer(vm, 1, &pointer, nullptr);
    if (!pointer)
        return squirrel->error(vm, method19e10Error);
    static_cast<FramePointer *>(pointer)->step();
    return 0;
}

extern const char method1a080Error[] = "invalid operation";
int __cdecl method1a080(void *vm) {
    return squirrel->error(vm, method1a080Error);
}

extern const char method1a210Error[] =
    "invalid arguments. (USAGE: dump_params();)";
extern const char method1a210InvalidInstance[] = "invalid instance";
int __cdecl method1a210(void *vm) {
    if (static_cast<unsigned>(squirrel->top(vm)) - 1U != 0U)
        return squirrel->error(vm, method1a210Error);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!target)
        return squirrel->error(vm, method1a210InvalidInstance);
    return 0;
}

struct ResourceScriptTarget : IUnknown {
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
    virtual int readDimensions(float *, float *, float *) = 0;
    virtual void reserved14() = 0;
    virtual void reserved15() = 0;
    virtual void reserved16() = 0;
    virtual void reserved17() = 0;
    virtual void reserved18() = 0;
    virtual void reserved19() = 0;
    virtual void reserved20() = 0;
    virtual void reserved21() = 0;
    virtual void reserved22() = 0;
    virtual int length() = 0;
    virtual int nameAt(char *, unsigned, int) = 0;
};
int __cdecl method1a0a0(void *vm) {
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    squirrel->pushInteger(vm, static_cast<ResourceScriptTarget *>(target)->length());
    return 1;
}

extern const char method1a280Error[] =
    "invalid arguments. (USAGE: pixelshader.clearconst();)";
struct PixelShaderScriptObject : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual int clearConst() = 0;
    virtual int pushConst(const char *, int) = 0;
};
int __cdecl method1a280(void *vm) {
    unsigned top = static_cast<unsigned>(squirrel->top(vm));
    if (top - 1U != 0U)
        return squirrel->error(vm, method1a280Error);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (target)
        static_cast<PixelShaderScriptObject *>(target)->clearConst();
    return 0;
}

extern const char method1a2f0ServiceError[] = "ISquirrelUtil not found";
extern const char method1a2f0UsageError[] =
    "invalid arguments. (USAGE: pixelshader.pushconst(_val);)";
extern const char method1a2f0TypeError[] =
    "pushconst detect invalid parameter type";
struct SquirrelUtil : IUnknown {
    virtual int getInteger(void *, int, int *) = 0;
    // SquirrelUtil::readFloat writes the output on every normal return.
    virtual int getFloat(void *, int, float *) = 0;
    virtual void reserved14() = 0;
    virtual int getUserPointer(void *, int, void **, void *) = 0;
    virtual int getValueType(const ScriptObject *) = 0;
    virtual int getValueInteger(const ScriptObject *) = 0;
    virtual float getValueFloat(const ScriptObject *) = 0;
};
int __cdecl method1a2f0(void *vm) {
    if (!service78)
        return squirrel->error(vm, method1a2f0ServiceError);
    if (static_cast<unsigned>(squirrel->top(vm)) - 1U != 1U)
        return squirrel->error(vm, method1a2f0UsageError);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!target)
        return 0;
    ScriptObject value;
    squirrel->getObject(vm, 2, &value);
    int type = static_cast<SquirrelUtil *>(service78)->getValueType(&value);
    switch (type) {
    case 0x05000002: {
        int integer = static_cast<SquirrelUtil *>(service78)->getValueInteger(&value);
        static_cast<PixelShaderScriptObject *>(target)->pushConst(
            reinterpret_cast<const char *>(&integer), sizeof(integer));
        return 0;
    }
    case 0x05000004: {
        float number = static_cast<SquirrelUtil *>(service78)->getValueFloat(&value);
        static_cast<PixelShaderScriptObject *>(target)->pushConst(
            reinterpret_cast<const char *>(&number), sizeof(number));
        return 0;
    }
    default:
        break;
    }
    return squirrel->error(vm, method1a2f0TypeError);
}

// Dot, Sprite and Resource share these slots when attached to dotClass.
// dotClass stores the IUnknown subobject of a CachedResource in the VM.
// Recover that exact pointer before converting to the shared native interface.
int __cdecl method1a5e0(void *vm) {
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (target && static_cast<CachedResource *>(static_cast<IUnknown *>(target))->ready() == 1)
        squirrel->pushBool(vm, 1);
    else
        squirrel->pushBool(vm, 0);
    return 1;
}

long long textGlyphCount;
int Textbox::freeText(TextGlyph *text) {
    if (!text)
        return 0x80070057;
    while (text) {
        TextGlyph *next = text->next;
        freeText(text->child);
        if (text->image)
            text->image->release();
        --textGlyphCount;
        text->~TextGlyph();
        releaseBlock(text, sizeof(TextGlyph));
        text = next;
    }
    return 0;
}
extern const Id textboxId = {{0x2f0ecc7c, 0x44027af3, 0xa640c9ba, 0x4d41b57a}};
extern const Id textboxCommonId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
int __stdcall Textbox::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &textboxId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &textboxCommonId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}
int Textbox::finalize() {
    state->offsetX = 0.0f;
    state->offsetY = 0.0f;
    state->currentWidth = state->wrapWidth;
    state->currentHeight = state->wrapHeight;
    state->red = 1.0f;
    state->green = 1.0f;
    state->blue = 1.0f;
    state->shader = nullptr;
    return 0;
}
int Textbox::slot6(float red, float green, float blue) {
    state->red = red;
    state->green = green;
    state->blue = blue;
    return 0;
}
int Textbox::slot7(int mode, float alpha) {
    state->mode = mode;
    state->alpha = alpha;
    return 0;
}
int Textbox::slot8(float, float, float) {
    return 0x80004005;
}
int Textbox::slot9(float, float, float) {
    return 0x80004005;
}
int Textbox::slot10(float, float, float) {
    return 0x80004005;
}
int Textbox::slot11(float x, float y, float) {
    state->offsetX = x + state->offsetX;
    state->offsetY = y + state->offsetY;
    return 0;
}
int Textbox::slot14(void *, unsigned) {
    return 0x80004005;
}
int Textbox::slot59(unsigned, unsigned) {
    return 0x80004005;
}
int Textbox::slot15(const void *) {
    return 0x80004005;
}
unsigned char Textbox::slot16(const Id &id) {
    if (!memcmp(&id, &textboxId, sizeof(Id)))
        return 1;
    return 0;
}
int Textbox::slot17(int) {
    return 0;
}
int Textbox::slot18() {
    return 0x80004005;
}
unsigned char Textbox::ready() {
    return 1;
}
int Textbox::slot20(float, float) {
    return 0;
}
int Textbox::setPixelShader(IUnknown *shader) {
    state->shader = shader;
    return 0;
}

int Textbox::setFontFace(const char *name) {
    static_cast<Transcoder::TranscoderAPI *>(transcoderService)->convert(
        name, -1, state->fontFace, sizeof(state->fontFace), 932, state->codePage);
    return 0;
}
const char *Textbox::getFontFace() {
    return state->fontFace;
}
int Textbox::setSecondaryFontFace(const char *name) {
    static_cast<Transcoder::TranscoderAPI *>(transcoderService)->convert(
        name, -1, state->secondaryFontFace, sizeof(state->secondaryFontFace), 932, state->codePage);
    return 0;
}
const char *Textbox::getSecondaryFontFace() {
    return state->secondaryFontFace;
}
int Textbox::setSecondaryFontSize(int value) {
    state->secondaryFontSize = value;
    return 0;
}
int Textbox::getSecondaryFontSize() {
    return state->secondaryFontSize;
}

int Textbox::readDimensions(float *width, float *height, float *depth) {
    if (!state)
        return 0x80004005;
    if (width)
        *width = state->measuredWidth;
    if (height)
        *height = state->measuredHeight;
    if (depth)
        *depth = 0.0f;
    return 0;
}

// Slots 26 through 49 are direct accesses to an initialized render state.
// Their native implementations do not acquire the text mutation lock.
int Textbox::setCodePage(int value) {
    state->codePage = value;
    return 0;
}
int Textbox::getCodePage() {
    return state->codePage;
}
int Textbox::setFontSize(int value) {
    state->fontSize = value;
    return 0;
}
int Textbox::getFontSize() {
    return state->fontSize;
}
int Textbox::setFontWeight(int value) {
    state->fontWeight = value;
    return 0;
}
int Textbox::getFontWeight() {
    return state->fontWeight;
}
int Textbox::setWordWrap(int value) {
    state->wordWrap = value;
    return 0;
}
int Textbox::getWordWrap() {
    return state->wordWrap;
}
int Textbox::setWrapWidth(int value) {
    state->wrapWidth = static_cast<float>(value);
    return 0;
}
int Textbox::getWrapWidth() {
    return _mm_cvtt_ss2si(_mm_load_ss(&state->wrapWidth));
}
int Textbox::setQuality(int value) {
    state->quality = value;
    return 0;
}
int Textbox::getQuality() {
    return state->quality;
}
int Textbox::setHorizontalAlignment(int value) {
    state->horizontalAlignment = value;
    return 0;
}
int Textbox::getHorizontalAlignment() {
    return state->horizontalAlignment;
}
int Textbox::setVerticalAlignment(int value) {
    state->verticalAlignment = value;
    return 0;
}
int Textbox::getVerticalAlignment() {
    return state->verticalAlignment;
}
int Textbox::setDrawArea(bool value) {
    state->drawArea = value;
    return 0;
}
bool Textbox::getDrawArea() {
    return state->drawArea;
}
int Textbox::setLineSpacing(int value) {
    state->lineSpacing = value;
    return 0;
}
int Textbox::getLineSpacing() {
    return state->lineSpacing;
}
int Textbox::setCharacterSpacing(int value) {
    state->characterSpacing = value;
    return 0;
}
int Textbox::getCharacterSpacing() {
    return state->characterSpacing;
}
int Textbox::setWrapHeight(int value) {
    state->wrapHeight = static_cast<float>(value);
    return 0;
}
int Textbox::getWrapHeight() {
    return _mm_cvtt_ss2si(_mm_load_ss(&state->wrapHeight));
}
int Textbox::setSpacing(int character, int line) {
    state->characterSpacing = character;
    state->lineSpacing = line;
    return 0;
}
int Textbox::getSpacing(int *character, int *line) {
    if (character)
        *character = state->characterSpacing;
    if (line)
        *line = state->lineSpacing;
    return 0;
}
int Textbox::setTextureMargin(int value) {
    state->textureMargin = value;
    return 0;
}

extern "C" int __cdecl strcmp(const char *, const char *);
#pragma intrinsic(strcmp)
extern "C" void __cdecl formatIndexError(char *, const char *, const char *);

extern const char method18f60InstanceError[] = "invalid instance";
extern const char method18f60IndexTypeError[] = "index need only integer";
extern const char method18f60IndexRangeError[] = "index \"%d\" are not found";
extern const char method19180OffsetX[] = "offset_x";
extern const char method19180OffsetY[] = "offset_y";
extern const char method19180UseLocal[] = "use_local";
extern const char method19180IndexError[] = "the index \"%s\" is not found";
extern const char method19350OffsetX[] = "offset_x";
extern const char method19350OffsetY[] = "offset_y";
extern const char method19350UseLocal[] = "use_local";
extern const char method19350IndexError[] = "the index \"%s\" is not found";

int __cdecl method18f60(void *vm) {
    // An indexed metamethod receives its receiver and key in slots 1 and 2.
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!target)
        return squirrel->error(vm, method18f60InstanceError);
    ScriptObject key;
    squirrel->getObject(vm, 2, &key);
    if (key.type != 0x5000002)
        return squirrel->error(vm, method18f60IndexTypeError);
    int index = -1;
    squirrel->getInteger(vm, 2, &index);
    if (index < 0 || static_cast<unsigned>(index) >= 16) {
        char message[1000] = {};
        formatFrameIndexError(message, method18f60IndexRangeError, index);
        return squirrel->error(vm, message);
    }
    auto *item = &static_cast<IndexedScriptTarget *>(target)->entries[index];
    squirrel->pushObject(vm, object34Class);
    squirrel->createInstance(vm, -1);
    squirrel->remove(vm, -2);
    squirrel->setInstance(vm, -1, item);
    return 1;
}

int __cdecl method19180(void *vm) {
    // This static model covers bound instances with a string key, offsets
    // representable as int and an unknown key that fits the error buffer.
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!strcmp(key, method19180OffsetX)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<IndexedScriptTarget *>(target)->x));
    } else if (!strcmp(key, method19180OffsetY)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<IndexedScriptTarget *>(target)->y));
    } else if (!strcmp(key, method19180UseLocal)) {
        squirrel->pushBool(vm, static_cast<IndexedScriptTarget *>(target)->useLocal != 0);
    } else {
        char message[1000] = {};
        formatIndexError(message, method19180IndexError, key);
        return squirrel->error(vm, message);
    }
    return 1;
}

// This static model covers a bound instance with a string key and an
// unknown key that fits the error buffer. A known key has a correctly
// typed integer or boolean value in slot 3.
int __cdecl method19350(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    int value;
    if (!strcmp(key, method19350OffsetX)) {
        squirrel->getInteger(vm, 3, &value);
        static_cast<IndexedScriptTarget *>(target)->x = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, method19350OffsetY)) {
        squirrel->getInteger(vm, 3, &value);
        static_cast<IndexedScriptTarget *>(target)->y = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, method19350UseLocal)) {
        squirrel->getBool(vm, 3, &value);
        static_cast<IndexedScriptTarget *>(target)->useLocal = value == 1;
        return 1;
    }
    char message[1000] = {};
    formatIndexError(message, method19350IndexError, key);
    return squirrel->error(vm, message);
}

extern const char collisionGetShape[] = "shape";
extern const char collisionGetLeft[] = "left";
extern const char collisionGetTop[] = "top";
extern const char collisionGetWidth[] = "width";
extern const char collisionGetHeight[] = "height";
extern const char collisionGetAngle[] = "angle";
extern const char collisionGetError[] = "the index \"%s\" is not found";
// A valid call supplies an entry, a string key and an integer setter value.
// All five float fields fit int and the error text fits the original buffer.
int __cdecl method189a0(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!strcmp(key, collisionGetShape)) {
        squirrel->pushInteger(vm, static_cast<CollisionEntry *>(target)->shape);
    } else if (!strcmp(key, collisionGetLeft)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<CollisionEntry *>(target)->left));
    } else if (!strcmp(key, collisionGetTop)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<CollisionEntry *>(target)->top));
    } else if (!strcmp(key, collisionGetWidth)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<CollisionEntry *>(target)->width));
    } else if (!strcmp(key, collisionGetHeight)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<CollisionEntry *>(target)->height));
    } else if (!strcmp(key, collisionGetAngle)) {
        squirrel->pushInteger(vm, static_cast<int>(static_cast<CollisionEntry *>(target)->angle));
    } else {
        char message[1000] = {};
        formatIndexError(message, collisionGetError, key);
        return squirrel->error(vm, message);
    }
    return 1;
}

extern const char collisionSetShape[] = "shape";
extern const char collisionSetLeft[] = "left";
extern const char collisionSetTop[] = "top";
extern const char collisionSetWidth[] = "width";
extern const char collisionSetHeight[] = "height";
extern const char collisionSetAngle[] = "angle";
extern const char collisionSetError[] = "the index \"%s\" is not found";
// A valid call supplies an entry, a string key and an integer setter value.
// All five float fields fit int and the error text fits the original buffer.
int __cdecl method18bf0(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!strcmp(key, collisionSetShape)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->shape = value;
        return 1;
    }
    if (!strcmp(key, collisionSetLeft)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->left = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, collisionSetTop)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->top = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, collisionSetWidth)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->width = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, collisionSetHeight)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->height = static_cast<float>(value);
        return 1;
    }
    if (!strcmp(key, collisionSetAngle)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        static_cast<CollisionEntry *>(target)->angle = static_cast<float>(value);
        return 1;
    }
    char message[1000] = {};
    formatIndexError(message, collisionSetError, key);
    return squirrel->error(vm, message);
}

extern const char resourceGetTypeError[] = "invalid operation";
extern const char resourceGetIndexError[] = "invalid operation";
// The resource array is bound to the same image as its animation owner.
// Slot 2 holds the index object. A successful lookup supplies a terminated name.
int __cdecl method19f60(void *vm) {
    ScriptObject key;
    squirrel->getObject(vm, 2, &key);
    if (key.type != 0x05000002)
        return squirrel->error(vm, resourceGetTypeError);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    int index = -1;
    squirrel->getInteger(vm, 2, &index);
    char name[260] = {};
    if (static_cast<ResourceScriptTarget *>(target)->nameAt(name, sizeof(name), index) < 0)
        return squirrel->error(vm, resourceGetIndexError);
    squirrel->pushString(vm, name, -1);
    return 1;
}

extern const char animationWidth[] = "width";
extern const char animationHeight[] = "height";
extern const char animationIndexError[] = "index not found";
// This property getter requires a bound animation and a string key.
// The returned dimensions must be representable as integers.
int __cdecl method1a0f0(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    if (!strcmp(key, animationWidth)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        static_cast<ResourceScriptTarget *>(target)->readDimensions(&width, &height, &tall);
        squirrel->pushInteger(vm, int(width));
    } else if (!strcmp(key, animationHeight)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        static_cast<ResourceScriptTarget *>(target)->readDimensions(&width, &height, &tall);
        squirrel->pushInteger(vm, int(height));
    } else {
        return squirrel->error(vm, animationIndexError);
    }
    return 1;
}

extern const char spriteGetWidth[] = "width";
extern const char spriteGetHeight[] = "height";
extern const char spriteGetTall[] = "tall";
extern const char spriteGetError[] = "the index \"%s\" is not found";
int __cdecl method1a400(void *vm) {
    // This static model covers a bound image with a string key in slot 2.
    // Its dimensions fit in int and an unknown key fits the error buffer.
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *target = nullptr;
    squirrel->getUserPointer(vm, 1, &target, nullptr);
    auto *image = static_cast<CachedResource *>(static_cast<IUnknown *>(target));
    struct DimensionOutputs {
        float first, second, selected;
    } outputs;
    if (!strcmp(key, spriteGetWidth)) {
        outputs.selected = outputs.first = outputs.second = 0.0f;
        image->readDimensions(&outputs.selected, &outputs.first, &outputs.second);
    } else if (!strcmp(key, spriteGetHeight)) {
        outputs.selected = outputs.first = outputs.second = 0.0f;
        image->readDimensions(&outputs.second, &outputs.selected, &outputs.first);
    } else if (!strcmp(key, spriteGetTall)) {
        outputs.selected = outputs.first = outputs.second = 0.0f;
        image->readDimensions(&outputs.second, &outputs.first, &outputs.selected);
    } else {
        char message[1000] = {};
        formatIndexError(message, spriteGetError, key);
        return squirrel->error(vm, message);
    }
    squirrel->pushInteger(vm, static_cast<int>(outputs.selected));
    return 1;
}

extern const char framePointerGet_frame[] = "frame";
extern const char framePointerGet_total_frame[] = "total_frame";
extern const char framePointerGet_width[] = "width";
extern const char framePointerGet_height[] = "height";
extern const char framePointerGet_tall[] = "tall";
extern const char framePointerGet_key_count[] = "key_count";
extern const char framePointerGet_key_index[] = "key_index";
extern const char framePointerGet_error[] = "the index \"%s\" is not found";

// Property callbacks model valid VM calls with a bound instance in slot 1
// and a string key in slot 2. The setter requires the property's value type
// in slot 3. Formatted diagnostics must fit the original 1000-byte buffer.
// The original callbacks do not recover from failed conversions here.
int __cdecl method19a40(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *object = nullptr;
    squirrel->getUserPointer(vm, 1, &object, nullptr);
    if (!strcmp(key, framePointerGet_frame)) {
        squirrel->pushInteger(vm, static_cast<FramePointer *>(object)->frame());
    } else if (!strcmp(key, framePointerGet_total_frame)) {
        squirrel->pushInteger(vm, static_cast<FramePointer *>(object)->totalFrame());
    } else if (!strcmp(key, framePointerGet_width)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        static_cast<FramePointer *>(object)->readDimensions(&width, &height, &tall);
        squirrel->pushInteger(vm, int(width));
    } else if (!strcmp(key, framePointerGet_height)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        static_cast<FramePointer *>(object)->readDimensions(&width, &height, &tall);
        squirrel->pushInteger(vm, int(height));
    } else if (!strcmp(key, framePointerGet_tall)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        static_cast<FramePointer *>(object)->readDimensions(&width, &height, &tall);
        squirrel->pushInteger(vm, int(tall));
    } else if (!strcmp(key, framePointerGet_key_count)) {
        squirrel->pushInteger(vm, static_cast<FramePointer *>(object)->keyCount());
    } else if (!strcmp(key, framePointerGet_key_index)) {
        squirrel->pushInteger(vm, static_cast<FramePointer *>(object)->keyIndex());
    } else {
        char message[1000] = {};
        formatIndexError(message, framePointerGet_error, key);
        return squirrel->error(vm, message);
    }
    return 1;
}

extern const char textboxGet_width[] = "width";
extern const char textboxGet_height[] = "height";
extern const char textboxGet_tall[] = "tall";
extern const char textboxGet_fontface[] = "fontface";
extern const char textboxGet_font_face[] = "font_face";
extern const char textboxGet_fontsize[] = "fontsize";
extern const char textboxGet_font_size[] = "font_size";
extern const char textboxGet_fontweight[] = "fontweight";
extern const char textboxGet_font_weight[] = "font_weight";
extern const char textboxGet_codepage[] = "codepage";
extern const char textboxGet_wordwrap[] = "wordwrap";
extern const char textboxGet_wordwrap_width[] = "wordwrap_width";
extern const char textboxGet_quality[] = "quality";
extern const char textboxGet_h_align[] = "h_align";
extern const char textboxGet_v_align[] = "v_align";
extern const char textboxGet_draw_area[] = "draw_area";
extern const char textboxGet_line_spacing[] = "line_spacing";
extern const char textboxGet_char_spacing[] = "char_spacing";
extern const char textboxGet_error[] = "the index \"%s\" is not found";

// The VM and its release hook share the erased IUnknown subobject.
// These callbacks require a bound textbox receiver and correctly typed keys and values.
static Textbox *textboxFromHandle(void *handle) {
    return static_cast<Textbox *>(static_cast<IUnknown *>(handle));
}

int __cdecl method1a640(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *box = nullptr;
    squirrel->getUserPointer(vm, 1, &box, nullptr);
    int measured;
    if (!strcmp(key, textboxGet_width)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        textboxFromHandle(box)->readDimensions(&width, &height, &tall);
        measured = int(width);
    } else if (!strcmp(key, textboxGet_height)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        textboxFromHandle(box)->readDimensions(&width, &height, &tall);
        measured = int(height);
    } else if (!strcmp(key, textboxGet_tall)) {
        float width = 0.f, height = 0.f, tall = 0.f;
        textboxFromHandle(box)->readDimensions(&width, &height, &tall);
        measured = int(tall);
    } else {
        goto properties;
    }
    squirrel->pushInteger(vm, measured);
    return 1;
  properties:
    if (!strcmp(key, textboxGet_fontface) || !strcmp(key, textboxGet_font_face)) {
        squirrel->pushString(vm, textboxFromHandle(box)->getFontFace(), -1);
        return 1;
    }
    if (!strcmp(key, textboxGet_fontsize) || !strcmp(key, textboxGet_font_size)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getFontSize());
        return 1;
    }
    // The second spelling uses a nonzero strcmp result in the original getter.
    if (!strcmp(key, textboxGet_fontweight) || strcmp(key, textboxGet_font_weight)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getFontWeight());
        return 1;
    }
    if (!strcmp(key, textboxGet_codepage)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getCodePage());
        return 1;
    }
    if (!strcmp(key, textboxGet_wordwrap)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getWordWrap());
        return 1;
    }
    if (!strcmp(key, textboxGet_wordwrap_width)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getWrapWidth());
        return 1;
    }
    if (!strcmp(key, textboxGet_quality)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getQuality());
        return 1;
    }
    if (!strcmp(key, textboxGet_h_align)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getHorizontalAlignment());
        return 1;
    }
    if (!strcmp(key, textboxGet_v_align)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getVerticalAlignment());
        return 1;
    }
    if (!strcmp(key, textboxGet_draw_area)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getDrawArea());
        return 1;
    }
    if (!strcmp(key, textboxGet_line_spacing)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getLineSpacing());
        return 1;
    }
    if (!strcmp(key, textboxGet_char_spacing)) {
        squirrel->pushInteger(vm, textboxFromHandle(box)->getCharacterSpacing());
        return 1;
    }
    char message[1000] = {};
    formatIndexError(message, textboxGet_error, key);
    return squirrel->error(vm, message);
}
extern const char textboxSet_fontface[] = "fontface";
extern const char textboxSet_font_face[] = "font_face";
extern const char textboxSet_fontsize[] = "fontsize";
extern const char textboxSet_font_size[] = "font_size";
extern const char textboxSet_fontweight[] = "fontweight";
extern const char textboxSet_font_weight[] = "font_weight";
extern const char textboxSet_codepage[] = "codepage";
extern const char textboxSet_wordwrap[] = "wordwrap";
extern const char textboxSet_width[] = "width";
extern const char textboxSet_quality[] = "quality";
extern const char textboxSet_h_align[] = "h_align";
extern const char textboxSet_v_align[] = "v_align";
extern const char textboxSet_draw_area[] = "draw_area";
extern const char textboxSet_line_spacing[] = "line_spacing";
extern const char textboxSet_char_spacing[] = "char_spacing";
extern const char textboxSet_texutre_margin[] = "texutre_margin";
extern const char textboxSet_error[] = "the index \"%s\" is not found";

int __cdecl method1ace0(void *vm) {
    const char *key;
    squirrel->getString(vm, 2, &key);
    void *box = nullptr;
    squirrel->getUserPointer(vm, 1, &box, nullptr);
    if (!strcmp(key, textboxSet_fontface) || !strcmp(key, textboxSet_font_face)) {
        const char *value;
        squirrel->getString(vm, 3, &value);
        textboxFromHandle(box)->setFontFace(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_fontsize) || !strcmp(key, textboxSet_font_size)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setFontSize(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_fontweight) || !strcmp(key, textboxSet_font_weight)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setFontWeight(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_codepage)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setCodePage(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_wordwrap)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setWordWrap(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_width)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setWrapWidth(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_quality)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setQuality(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_h_align)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setHorizontalAlignment(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_v_align)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setVerticalAlignment(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_draw_area)) {
        int value;
        squirrel->getBool(vm, 3, &value);
        textboxFromHandle(box)->setDrawArea(value == 1);
        return 0;
    }
    if (!strcmp(key, textboxSet_line_spacing)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setLineSpacing(value);
        return 0;
    }
    if (!strcmp(key, textboxSet_char_spacing)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setCharacterSpacing(value);
        return 0;
    }
    // Preserve the spelling used by the script lookup.
    if (!strcmp(key, textboxSet_texutre_margin)) {
        int value;
        squirrel->getInteger(vm, 3, &value);
        textboxFromHandle(box)->setTextureMargin(value);
        return 0;
    }
    char message[1000] = {};
    formatIndexError(message, textboxSet_error, key);
    return squirrel->error(vm, message);
}

extern const char textboxEmptyText[] = "";
extern const char textboxEmptyCharacter[] = "";
extern const char textboxTextInstanceError[] = "invalid instance";
extern const char textboxTextArgsError[] = "invalid arguments";
extern const char textboxOffsetInstanceError[] = "invalid instance";
extern const char textboxOffsetArgsError[] = "invalid arguments";

int __cdecl method1b3f0(void *vm) {
    void *box = nullptr;
    squirrel->getUserPointer(vm, 1, &box, nullptr);
    if (!box)
        return squirrel->error(vm, textboxTextInstanceError);
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, textboxTextArgsError);
    const char *text = textboxEmptyText;
    squirrel->getString(vm, 2, &text);
    textboxFromHandle(box)->setText(text);
    return 0;
}

int __cdecl method1b4a0(void *vm) {
    void *box = nullptr;
    squirrel->getUserPointer(vm, 1, &box, nullptr);
    if (!box)
        return squirrel->error(vm, textboxOffsetInstanceError);
    if (squirrel->top(vm) - 1 != 3)
        return squirrel->error(vm, textboxOffsetArgsError);
    const char *character = textboxEmptyCharacter;
    squirrel->getString(vm, 2, &character);
    float x = 0.f;
    squirrel->getFloat(vm, 3, &x);
    float y = 0.f;
    squirrel->getFloat(vm, 4, &y);
    textboxFromHandle(box)->setCharacterOffset(character, x, y);
    return 0;
}
extern const char registration_composition_create_resource_38cdc[] = "_composition_create_resource";
extern const char registration_composition_create_dot_38cfc[] = "_composition_create_dot";
extern const char registration_composition_create_pixelshader_38d14[] = "_composition_create_pixelshader";
extern const char registration_composition_create_canvas_38d34[] = "_composition_create_canvas";
extern const char registration_composition_create_sprite_38d50[] = "_composition_create_sprite";
extern const char registration_composition_create_character_38d6c[] = "_composition_create_character";
extern const char registration_composition_create_textbox_38d8c[] = "_composition_create_textbox";
extern const char registration_composition_create_ripple_38da8[] = "_composition_create_ripple";
extern const char registration_composition_create_framepointer_38dc4[] = "_composition_create_framepointer";
extern const char registration_composition_enable_resourcecache_38de8[] = "_composition_enable_resourcecache";
extern const char registration_composition_addfont_38e0c[] = "_composition_addfont";
extern const char registration_composition_notify_filechanged_38e24[] = "_composition_notify_filechanged";
extern const char registration_composition_get_delayloadstatus_38e44[] = "_composition_get_delayloadstatus";
extern const char registration_composition_clear_delayloadstatus_38e68[] =
    "_composition_clear_delayloadstatus";
extern const char registration_composition_set_shader_ext_38e8c[] = "_composition_set_shader_ext";
extern const char registration_composition_set_font_shader_38ea8[] = "_composition_set_font_shader";
extern const char registration_composition_set_shader_38ec8[] = "_composition_set_shader";
extern const char registration_composition_clear_resourcecache_38ee0[] = "_composition_clear_resourcecache";
extern const char registration_composition_hold_resourcecache_38f04[] = "_composition_hold_resourcecache";
extern const char registration_composition_unhold_resourcecache_38f24[] = "_composition_unhold_resourcecache";
extern const char registration_composition_enable_frameset_combine_38f48[] =
    "_composition_enable_frameset_combine";
extern const char registration_BLEND_NORMAL_38f70[] = "BLEND_NORMAL";
extern const char registration_BLEND_ALPHA_38f80[] = "BLEND_ALPHA";
extern const char registration_BLEND_ADD_38f8c[] = "BLEND_ADD";
extern const char registration_BLEND_SUB_38f98[] = "BLEND_SUB";
extern const char registration_BLEND_MULTI_38fa4[] = "BLEND_MULTI";
extern const char registration_BLEND_INVERT_38fb0[] = "BLEND_INVERT";
extern const char registration_SHADER_STAGE_CLEAR_38fc0[] = "SHADER_STAGE_CLEAR";
extern const char registration_SHADER_STAGE_SPRITE_38fd4[] = "SHADER_STAGE_SPRITE";
extern const char registration_SHADER_STAGE_FONT_38fe8[] = "SHADER_STAGE_FONT";
extern const char registration_TEXTURE_FILTER_POINT_38ffc[] = "TEXTURE_FILTER_POINT";
extern const char registration_TEXTURE_FILTER_LINEAR_39014[] = "TEXTURE_FILTER_LINEAR";
extern const char registration_WORDWRAP_NONE_3902c[] = "WORDWRAP_NONE";
extern const char registration_WORDWRAP_TRIM_3903c[] = "WORDWRAP_TRIM";
extern const char registration_WORDWRAP_BREAK_3904c[] = "WORDWRAP_BREAK";
extern const char registration_FONT_QUAALITY_NOFILTER_3905c[] = "FONT_QUAALITY_NOFILTER";
extern const char registration_FONT_QUAALITY_ANTIALIASED_39074[] = "FONT_QUAALITY_ANTIALIASED";
extern const char registration_TEXT_ALIGNMENT_LEFT_39090[] = "TEXT_ALIGNMENT_LEFT";
extern const char registration_TEXT_ALIGNMENT_CENTER_390a4[] = "TEXT_ALIGNMENT_CENTER";
extern const char registration_TEXT_ALIGNMENT_RIGHT_390bc[] = "TEXT_ALIGNMENT_RIGHT";
extern const char registration_TEXT_ALIGNMENT_TOP_390d4[] = "TEXT_ALIGNMENT_TOP";
extern const char registration_TEXT_ALIGNMENT_MIDDLE_390e8[] = "TEXT_ALIGNMENT_MIDDLE";
extern const char registration_TEXT_ALIGNMENT_BOTTOM_39100[] = "TEXT_ALIGNMENT_BOTTOM";
extern const char registration_FONT_WEIGHT_DONTCARE_39118[] = "FONT_WEIGHT_DONTCARE";
extern const char registration_FONT_WEIGHT_THIN_39130[] = "FONT_WEIGHT_THIN";
extern const char registration_FONT_WEIGHT_EXTRALIGHT_39144[] = "FONT_WEIGHT_EXTRALIGHT";
extern const char registration_FONT_WEIGHT_ULTRALIGHT_3915c[] = "FONT_WEIGHT_ULTRALIGHT";
extern const char registration_FONT_WEIGHT_LIGHT_39174[] = "FONT_WEIGHT_LIGHT";
extern const char registration_FONT_WEIGHT_NORMAL_39188[] = "FONT_WEIGHT_NORMAL";
extern const char registration_FONT_WEIGHT_REGULAR_3919c[] = "FONT_WEIGHT_REGULAR";
extern const char registration_FONT_WEIGHT_MEDIUM_391b0[] = "FONT_WEIGHT_MEDIUM";
extern const char registration_FONT_WEIGHT_SEMIBOLD_391c4[] = "FONT_WEIGHT_SEMIBOLD";
extern const char registration_FONT_WEIGHT_BOLD_391dc[] = "FONT_WEIGHT_BOLD";
extern const char registration_FONT_WEIGHT_EXTRABOLD_391f0[] = "FONT_WEIGHT_EXTRABOLD";
extern const char registration_FONT_WEIGHT_ULTRABOLD_39208[] = "FONT_WEIGHT_ULTRABOLD";
extern const char registration_FONT_WEIGHT_HEAVY_39220[] = "FONT_WEIGHT_HEAVY";
extern const char registration_FONT_WEIGHT_BLACK_39234[] = "FONT_WEIGHT_BLACK";
extern const char registration_CODEPAGE_UTF8_39248[] = "CODEPAGE_UTF8";
extern const char registration_CODEPAGE_SJIS_39258[] = "CODEPAGE_SJIS";
extern const char registration_CODEPAGE_ASCII_39268[] = "CODEPAGE_ASCII";
extern const char registration_get_39e80[] = "_get";
extern const char registration_set_39e88[] = "_set";
extern const char registration_get_39f00[] = "_get";
extern const char registration_set_39f08[] = "_set";
extern const char registration_len_39f10[] = "len";
extern const char registration_get_39f80[] = "_get";
extern const char registration_set_39f88[] = "_set";
extern const char registration_collision_39f90[] = "collision";
extern const char registration_get_3a01c[] = "_get";
extern const char registration_set_3a024[] = "_set";
extern const char registration_len_3a02c[] = "len";
extern const char registration_create_3a030[] = "create";
extern const char registration_remove_3a038[] = "remove";
extern const char registration_get_frame_3a040[] = "get_frame";
extern const char registration_save_3a04c[] = "save";
extern const char registration_get_3a130[] = "_get";
extern const char registration_seek_3a138[] = "seek";
extern const char registration_step_3a140[] = "step";
extern const char registration_create_keyframe_3a148[] = "create_keyframe";
extern const char registration_remove_keyframe_3a158[] = "remove_keyframe";
extern const char registration_keyframe_3a168[] = "keyframe";
extern const char registration_get_3a238[] = "_get";
extern const char registration_set_3a240[] = "_set";
extern const char registration_len_3a248[] = "len";
extern const char registration_get_3a288[] = "_get";
extern const char registration_dump_params_3a290[] = "dump_params";
extern const char registration_animation_3a29c[] = "animation";
extern const char registration_clearconst_3a308[] = "clearconst";
extern const char registration_clear_const_3a314[] = "clear_const";
extern const char registration_pushconst_3a320[] = "pushconst";
extern const char registration_push_const_3a32c[] = "push_const";
extern const char registration_get_3a3ec[] = "_get";
extern const char registration_step_3a3f4[] = "step";
extern const char registration_is_ready_3a3fc[] = "is_ready";
extern const char registration_get_3a43c[] = "_get";
extern const char registration_set_3a444[] = "_set";
extern const char registration_settext_3a44c[] = "settext";
extern const char registration_set_text_3a454[] = "set_text";
extern const char registration_step_3a460[] = "step";
extern const char registration_set_characteroffset_3a468[] = "set_characteroffset";

__forceinline void bindCallback(void *vm, const char *name, int(__cdecl *function)(void *)) {
    squirrel->pushString(vm, name, -1);
    squirrel->closure(vm, function, 0);
    squirrel->newSlot(vm, -3, 0);
}
__forceinline void bindConstant(void *vm, const char *name, int value) {
    squirrel->pushConstants(vm);
    squirrel->pushString(vm, name, -1);
    squirrel->pushInteger(vm, value);
    squirrel->set(vm, -3);
    squirrel->pop(vm, 1);
}
__declspec(noinline) int __cdecl bindClasses(void *);
__declspec(noinline) int __cdecl initializeCompositionScripts() {
    void *vm = squirrel->getVm();
    squirrel->pushRoot(vm);
    bindCallback(vm, registration_composition_create_resource_38cdc, createResourceCallback);
    bindCallback(vm, registration_composition_create_dot_38cfc, createDotCallback);
    bindCallback(vm, registration_composition_create_pixelshader_38d14, createPixelshaderCallback);
    bindCallback(vm, registration_composition_create_canvas_38d34, createCanvasCallback);
    bindCallback(vm, registration_composition_create_sprite_38d50, createSpriteCallback);
    bindCallback(vm, registration_composition_create_character_38d6c, createCharacterCallback);
    bindCallback(vm, registration_composition_create_textbox_38d8c, createTextboxCallback);
    bindCallback(vm, registration_composition_create_ripple_38da8, rippleCallback);
    bindCallback(vm, registration_composition_create_framepointer_38dc4, createFramepointerCallback);
    bindCallback(vm, registration_composition_enable_resourcecache_38de8, enableResourcecacheCallback);
    bindCallback(vm, registration_composition_addfont_38e0c, addFontCallback);
    bindCallback(vm, registration_composition_notify_filechanged_38e24, notifyFilechangedCallback);
    bindCallback(vm, registration_composition_get_delayloadstatus_38e44, getDelayloadstatusCallback);
    bindCallback(vm, registration_composition_clear_delayloadstatus_38e68, clearDelayloadstatusCallback);
    bindCallback(vm, registration_composition_set_shader_ext_38e8c, setShaderExtCallback);
    bindCallback(vm, registration_composition_set_font_shader_38ea8, setFontShaderCallback);
    bindCallback(vm, registration_composition_set_shader_38ec8, setShaderCallback);
    bindCallback(vm, registration_composition_clear_resourcecache_38ee0, clearResourcecacheCallback);
    bindCallback(vm, registration_composition_hold_resourcecache_38f04, holdResourcecacheCallback);
    bindCallback(vm, registration_composition_unhold_resourcecache_38f24, unholdResourcecacheCallback);
    bindCallback(vm, registration_composition_enable_frameset_combine_38f48, enableFramesetCombineCallback);
    squirrel->pop(vm, 1);
    bindClasses(vm);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a3ec, method1a400);
    bindCallback(vm, registration_step_3a3f4, rippleCallback);
    bindCallback(vm, registration_is_ready_3a3fc, method1a5e0);
    squirrel->setTypeTag(vm, -1, spriteType = reinterpret_cast<int>(&spriteType));
    squirrel->getObject(vm, -1, &dotClass);
    squirrel->addRef(vm, &dotClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a130, method19a40);
    bindCallback(vm, registration_seek_3a138, method19d60);
    bindCallback(vm, registration_step_3a140, method19e10);
    bindCallback(vm, registration_create_keyframe_3a148, method19e70);
    bindCallback(vm, registration_remove_keyframe_3a158, method19ee0);
    squirrel->pushString(vm, registration_keyframe_3a168, -1);
    squirrel->pushNull(vm);
    squirrel->newSlot(vm, -3, 0);
    squirrel->setTypeTag(vm, -1, framePointerTag = reinterpret_cast<int>(&spriteType));
    squirrel->getObject(vm, -1, &framePointerClass);
    squirrel->addRef(vm, &framePointerClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a288, method1a0f0);
    bindCallback(vm, registration_dump_params_3a290, method1a210);
    squirrel->pushString(vm, registration_animation_3a29c, -1);
    squirrel->pushNull(vm);
    squirrel->newSlot(vm, -3, 0);
    squirrel->setTypeTag(vm, -1, animationTag = reinterpret_cast<int>(&spriteType));
    squirrel->getObject(vm, -1, &animationClass);
    squirrel->addRef(vm, &animationClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a01c, method19560);
    bindCallback(vm, registration_set_3a024, method197d0);
    bindCallback(vm, registration_len_3a02c, method197f0);
    bindCallback(vm, registration_create_3a030, method19860);
    bindCallback(vm, registration_remove_3a038, method198b0);
    bindCallback(vm, registration_get_frame_3a040, method19900);
    bindCallback(vm, registration_save_3a04c, method199a0);
    squirrel->getObject(vm, -1, &keyframeClass);
    squirrel->addRef(vm, &keyframeClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_39f80, method19180);
    bindCallback(vm, registration_set_39f88, method19350);
    squirrel->pushString(vm, registration_collision_39f90, -1);
    squirrel->pushNull(vm);
    squirrel->newSlot(vm, -3, 0);
    squirrel->getObject(vm, -1, &object44Class);
    squirrel->addRef(vm, &object44Class);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_39f00, method18f60);
    bindCallback(vm, registration_set_39f08, method190f0);
    bindCallback(vm, registration_len_39f10, method19110);
    squirrel->getObject(vm, -1, &object3cClass);
    squirrel->addRef(vm, &object3cClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_39e80, method189a0);
    bindCallback(vm, registration_set_39e88, method18bf0);
    squirrel->getObject(vm, -1, &object34Class);
    squirrel->addRef(vm, &object34Class);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a43c, method1a640);
    bindCallback(vm, registration_set_3a444, method1ace0);
    bindCallback(vm, registration_settext_3a44c, method1b3f0);
    bindCallback(vm, registration_set_text_3a454, method1b3f0);
    bindCallback(vm, registration_step_3a460, rippleCallback);
    bindCallback(vm, registration_set_characteroffset_3a468, method1b4a0);
    squirrel->setTypeTag(vm, -1, textboxTag = reinterpret_cast<int>(&spriteType));
    squirrel->getObject(vm, -1, &textboxClass);
    squirrel->addRef(vm, &textboxClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_clearconst_3a308, method1a280);
    bindCallback(vm, registration_clear_const_3a314, method1a280);
    bindCallback(vm, registration_pushconst_3a320, method1a2f0);
    bindCallback(vm, registration_push_const_3a32c, method1a2f0);
    squirrel->setTypeTag(vm, -1, pixelTag = reinterpret_cast<int>(&pixelTag));
    squirrel->getObject(vm, -1, &pixelClass);
    squirrel->addRef(vm, &pixelClass);
    squirrel->pop(vm, 1);
    squirrel->newClass(vm, 0);
    bindCallback(vm, registration_get_3a238, method19f60);
    bindCallback(vm, registration_set_3a240, method1a080);
    bindCallback(vm, registration_len_3a248, method1a0a0);
    squirrel->getObject(vm, -1, &resourceClass);
    squirrel->addRef(vm, &resourceClass);
    squirrel->pop(vm, 1);
    bindConstant(vm, registration_BLEND_NORMAL_38f70, 0);
    bindConstant(vm, registration_BLEND_ALPHA_38f80, 1);
    bindConstant(vm, registration_BLEND_ADD_38f8c, 2);
    bindConstant(vm, registration_BLEND_SUB_38f98, 3);
    bindConstant(vm, registration_BLEND_MULTI_38fa4, 4);
    bindConstant(vm, registration_BLEND_INVERT_38fb0, 5);
    bindConstant(vm, registration_SHADER_STAGE_CLEAR_38fc0, 0);
    bindConstant(vm, registration_SHADER_STAGE_SPRITE_38fd4, 1);
    bindConstant(vm, registration_SHADER_STAGE_FONT_38fe8, 2);
    bindConstant(vm, registration_TEXTURE_FILTER_POINT_38ffc, 1);
    bindConstant(vm, registration_TEXTURE_FILTER_LINEAR_39014, 2);
    bindConstant(vm, registration_WORDWRAP_NONE_3902c, 0);
    bindConstant(vm, registration_WORDWRAP_TRIM_3903c, 1);
    bindConstant(vm, registration_WORDWRAP_BREAK_3904c, 2);
    bindConstant(vm, registration_FONT_QUAALITY_NOFILTER_3905c, 0);
    bindConstant(vm, registration_FONT_QUAALITY_ANTIALIASED_39074, 1);
    bindConstant(vm, registration_TEXT_ALIGNMENT_LEFT_39090, 0);
    bindConstant(vm, registration_TEXT_ALIGNMENT_CENTER_390a4, 1);
    bindConstant(vm, registration_TEXT_ALIGNMENT_RIGHT_390bc, 2);
    bindConstant(vm, registration_TEXT_ALIGNMENT_TOP_390d4, 0);
    bindConstant(vm, registration_TEXT_ALIGNMENT_MIDDLE_390e8, 1);
    bindConstant(vm, registration_TEXT_ALIGNMENT_BOTTOM_39100, 2);
    bindConstant(vm, registration_FONT_WEIGHT_DONTCARE_39118, 0);
    bindConstant(vm, registration_FONT_WEIGHT_THIN_39130, 100);
    bindConstant(vm, registration_FONT_WEIGHT_EXTRALIGHT_39144, 200);
    bindConstant(vm, registration_FONT_WEIGHT_ULTRALIGHT_3915c, 200);
    bindConstant(vm, registration_FONT_WEIGHT_LIGHT_39174, 300);
    bindConstant(vm, registration_FONT_WEIGHT_NORMAL_39188, 400);
    bindConstant(vm, registration_FONT_WEIGHT_REGULAR_3919c, 400);
    bindConstant(vm, registration_FONT_WEIGHT_MEDIUM_391b0, 500);
    bindConstant(vm, registration_FONT_WEIGHT_SEMIBOLD_391c4, 600);
    bindConstant(vm, registration_FONT_WEIGHT_BOLD_391dc, 700);
    bindConstant(vm, registration_FONT_WEIGHT_EXTRABOLD_391f0, 800);
    bindConstant(vm, registration_FONT_WEIGHT_ULTRABOLD_39208, 800);
    bindConstant(vm, registration_FONT_WEIGHT_HEAVY_39220, 900);
    bindConstant(vm, registration_FONT_WEIGHT_BLACK_39234, 900);
    bindConstant(vm, registration_CODEPAGE_UTF8_39248, 65001);
    bindConstant(vm, registration_CODEPAGE_SJIS_39258, 932);
    bindConstant(vm, registration_CODEPAGE_ASCII_39268, 0);
    return 0;
}

} // namespace Composition
} // namespace AVS
namespace AVS {
namespace Composition {
// The script and the active canvas both store the IUnknown subobject.
static __forceinline Canvas *canvasFromHandle(void *handle) {
    return static_cast<Canvas *>(static_cast<IUnknown *>(handle));
}
static __forceinline void scriptCanvas(void *vm, void **target) {
    static_cast<SquirrelUtil *>(service78)->getUserPointer(vm, 1, target, nullptr);
}
static __forceinline Canvas *scriptCanvas(void *vm) {
    void *target = nullptr;
    scriptCanvas(vm, &target);
    return canvasFromHandle(target);
}
static __forceinline int returnScriptCanvas(void *vm) {
    ScriptObject self;
    squirrel->getObject(vm, 1, &self);
    squirrel->pushObject(vm, self);
    return 1;
}
int __cdecl canvasMethod17440(void *vm) {
    void *destination;
    scriptCanvas(vm, &destination);
    if (!destination)
        return 0;
    activeCanvas = static_cast<IUnknown *>(destination);

    float x, y, width, height, xScale, yScale, alpha;
    int mode;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &width);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 5, &height);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 7, &xScale);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 8, &yScale);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 9, &mode);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 10, &alpha);

    void *source;
    static_cast<SquirrelUtil *>(service78)->getUserPointer(
        vm, 6, &source, nullptr);
    if (!source)
        return 0;

    auto *image = static_cast<CanvasCommandSource *>(static_cast<IUnknown *>(source));
    canvasFromHandle(destination)->blit(x, y, width, height, image, xScale, yScale, mode, alpha);
    return returnScriptCanvas(vm);
}
extern const char canvasPlotError2[] = "invalid arguments";
extern const char canvasPlotError3[] = "invalid arguments";
extern const char canvasPlotError4[] = "invalid arguments";
extern const char canvasPlotError5[] = "invalid arguments";
extern const Id canvasPlotObjectId = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
int __cdecl canvasMethod175c0(void *vm) {
    int count = squirrel->top(vm) - 1;
    void *target = nullptr;
    scriptCanvas(vm, &target);
    activeCanvas = static_cast<IUnknown *>(target);

    void *source = nullptr;
    void *layer3 = nullptr;
    void *layer4 = nullptr;
    void *layer5 = nullptr;
    static_cast<SquirrelUtil *>(service78)->getUserPointer(
        vm, 2, &source, reinterpret_cast<void *>(spriteType));
    if (!source)
        return squirrel->error(vm, canvasPlotError2);
    if (count >= 2) {
        static_cast<SquirrelUtil *>(service78)->getUserPointer(
            vm, 3, &layer3, reinterpret_cast<void *>(spriteType));
        if (!source)
            return squirrel->error(vm, canvasPlotError3);
    }
    if (count >= 3) {
        static_cast<SquirrelUtil *>(service78)->getUserPointer(
            vm, 4, &layer4, reinterpret_cast<void *>(spriteType));
        if (!source)
            return squirrel->error(vm, canvasPlotError4);
    }
    if (count >= 4) {
        static_cast<SquirrelUtil *>(service78)->getUserPointer(
            vm, 5, &layer5, reinterpret_cast<void *>(spriteType));
        if (!source)
            return squirrel->error(vm, canvasPlotError5);
    }
    if (target) {
        auto *image = static_cast<CanvasCommandSource *>(static_cast<IUnknown *>(source));
        canvasFromHandle(target)->plot(image);
        if (layer3) {
            void *queried = nullptr;
            if (static_cast<IUnknown *>(layer3)->query(canvasPlotObjectId, &queried) >= 0) {
                canvasFromHandle(target)->addResource(static_cast<IUnknown *>(queried));
                static_cast<IUnknown *>(queried)->release();
            }
        }
        if (layer4) {
            void *queried = nullptr;
            if (static_cast<IUnknown *>(layer4)->query(canvasPlotObjectId, &queried) >= 0) {
                canvasFromHandle(target)->addResource(static_cast<IUnknown *>(queried));
                static_cast<IUnknown *>(queried)->release();
            }
        }
        if (layer5) {
            void *queried = nullptr;
            if (static_cast<IUnknown *>(layer5)->query(canvasPlotObjectId, &queried) >= 0) {
                canvasFromHandle(target)->addResource(static_cast<IUnknown *>(queried));
                static_cast<IUnknown *>(queried)->release();
            }
        }
    }
    ScriptObject self;
    squirrel->getObject(vm, 1, &self);
    squirrel->pushObject(vm, self);
    return 1;
}
extern const char canvasMethod177c0Error[] =
    "invalid arguments. (USAGE: canvas.Center(_x, _y[, _z]);)";
int __cdecl canvasMethod177c0(void *vm) {
    int count = squirrel->top(vm);
    if (count != 4 && count != 3)
        return squirrel->error(vm, canvasMethod177c0Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float x, y;
    float z = 0.0f;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
    // Center reads stack slot 4 only when top(vm) == 3.
    if (count != 4)
        static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &z);
    if (auto *canvas = canvasFromHandle(target))
        canvas->center(x, y, z);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod178d0Error[] =
    "invalid arguments. (USAGE: canvas.Rotate([_x, _y,] _z);)";
int __cdecl canvasMethod178d0(void *vm) {
    int count = squirrel->top(vm);
    if (count != 4 && count != 2)
        return squirrel->error(vm, canvasMethod178d0Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float x = 0.0f;
    float y = 0.0f;
    float angle;
    int angleIndex = 2;
    if (count == 4) {
        static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
        static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
        angleIndex = count;
    }
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, angleIndex, &angle);
    if (auto *canvas = canvasFromHandle(target))
        canvas->rotate(x, y, angle);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod179f0Error[] =
    "invalid arguments. (USAGE: canvas.Scale(_x, _y[, _z]);)";
int __cdecl canvasMethod179f0(void *vm) {
    int count = squirrel->top(vm);
    if (count != 4 && count != 3)
        return squirrel->error(vm, canvasMethod179f0Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float x, y;
    float z = 1.0f;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
    if (count != 4)
        static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &z);
    if (auto *canvas = canvasFromHandle(target))
        canvas->scale(x, y, z);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod17b00Error[] =
    "invalid arguments. (USAGE: canvas.Translate(_x, _y[, _z]);)";
int __cdecl canvasMethod17b00(void *vm) {
    int count = squirrel->top(vm);
    if (count != 4 && count != 3)
        return squirrel->error(vm, canvasMethod17b00Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float x, y;
    float z = 0.0f;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
    if (count != 4)
        static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &z);
    if (auto *canvas = canvasFromHandle(target))
        canvas->translate(x, y, z);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod17c10Error[] =
    "invalid arguments. (USAGE: canvas.Clipping(_x, _y, _z, _w, _h, _t);)";
int __cdecl canvasMethod17c10(void *vm) {
    if (squirrel->top(vm) != 7)
        return squirrel->error(vm, canvasMethod17c10Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float x, y, z, w, h, t;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &z);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 5, &w);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 6, &h);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 7, &t);
    if (auto *canvas = canvasFromHandle(target))
        canvas->setClipping(x, y, z, w, h, t);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod17d60Error[] =
    "invalid arguments. (USAGE: canvas.Color(_r, _g, _b);)";
int __cdecl canvasMethod17d60(void *vm) {
    if (squirrel->top(vm) != 4)
        return squirrel->error(vm, canvasMethod17d60Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    float r, g, b;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &r);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &g);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &b);
    if (auto *canvas = canvasFromHandle(target))
        canvas->setColor(r, g, b);
    return returnScriptCanvas(vm);
}
extern const char canvasMethod17e60Error[] =
    "invalid arguments. (USAGE: canvas.Blend(_mode, _alpha);)";
int __cdecl canvasMethod17e60(void *vm) {
    if (squirrel->top(vm) != 3)
        return squirrel->error(vm, canvasMethod17e60Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    int mode;
    float alpha;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &mode);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &alpha);
    if (auto *canvas = canvasFromHandle(target))
        canvas->setBlend(mode, alpha);
    return returnScriptCanvas(vm);
}
int __cdecl canvasMethod17f30(void *vm) {
    if (auto *canvas = scriptCanvas(vm))
        canvas->publish(0);
    activeCanvas = nullptr;
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod17f70Error[] =
    "invalid arguments. (USAGE: canvas.Filter(_mag, _min, _mip);)";
int __cdecl canvasMethod17f70(void *vm) {
    int count = squirrel->top(vm);
    if (count != 2 && count != 4)
        return squirrel->error(vm, canvasMethod17f70Error);
    auto *canvas = scriptCanvas(vm);
    int filter = 0;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &filter);
    if (canvas)
        canvas->filter(filter, filter, filter);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod18010Error[] =
    "invalid arguments. (USAGE: canvas.PostMessage(_msg, _wparam);)";
int __cdecl canvasMethod18010(void *vm) {
    if (squirrel->top(vm) != 3)
        return squirrel->error(vm, canvasMethod18010Error);
    auto *canvas = scriptCanvas(vm);
    int message = 0;
    int parameter = 0;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &message);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 3, &parameter);
    if (canvas)
        canvas->postMessage(message, parameter, 0);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod180c0Error[] =
    "invalid arguments. (USAGE: canvas.Filter(_mag, _min, _mip);)";
extern const Id canvasRenderTargetId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
int __cdecl canvasMethod180c0(void *vm) {
    int count = squirrel->top(vm) - 1;
    if (count != 1 && count != 2)
        return squirrel->error(vm, canvasMethod180c0Error);
    void *canvasObject = nullptr;
    void *targetObject;
    scriptCanvas(vm, &canvasObject);
    int targetIndex = 2;
    activeCanvas = nullptr;
    int index = 0;
    if (count == 2) {
        static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &index);
        targetIndex = 3;
    }
    void *sourceObject = nullptr;
    static_cast<SquirrelUtil *>(service78)->getUserPointer(vm, targetIndex, &sourceObject, nullptr);
    if (canvasObject && sourceObject) {
        targetObject = nullptr;
        static_cast<IUnknown *>(sourceObject)->query(canvasRenderTargetId, &targetObject);
        if (targetObject) {
            auto *canvas = canvasFromHandle(canvasObject);
            canvas->setRenderTarget(index, static_cast<IUnknown *>(targetObject));
            static_cast<IUnknown *>(targetObject)->release();
        }
    }
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
// The clear callback uses the same historical Filter diagnostic.
extern const char canvasMethod181b0Error[] =
    "invalid arguments. (USAGE: canvas.Filter(_mag, _min, _mip);)";
int __cdecl canvasMethod181b0(void *vm) {
    if (squirrel->top(vm) != 1)
        return squirrel->error(vm, canvasMethod181b0Error);
    auto *canvas = scriptCanvas(vm);
    activeCanvas = nullptr;
    if (canvas)
        canvas->clear();
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod18220Error[] =
    "invalid arguments. (USAGE: canvas.origin(_x, _y);)";
int __cdecl canvasMethod18220(void *vm) {
    if (squirrel->top(vm) != 3)
        return squirrel->error(vm, canvasMethod18220Error);
    auto *canvas = scriptCanvas(vm);
    int x = 0;
    int y = 0;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &x);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 3, &y);
    if (canvas)
        canvas->setOrigin(x, y);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod182d0Error[] =
    "invalid arguments. (USAGE: canvas.pixelshader(_shader);)";
int __cdecl canvasMethod182d0(void *vm) {
    if (squirrel->top(vm) != 2)
        return squirrel->error(vm, canvasMethod182d0Error);
    void *target = activeCanvas;
    if (!target)
        scriptCanvas(vm, &target);
    void *shader = nullptr;
    static_cast<SquirrelUtil *>(service78)->getUserPointer(vm, 2, &shader, nullptr);
    if (auto *canvas = canvasFromHandle(target))
        canvas->setPixelShader(shader);
    return returnScriptCanvas(vm);
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod18390Error[] =
    "invalid arguments. (USAGE: canvas.line(_x0, _y0, _x1, _y1, _r, _g, _b, _a);)";
int __cdecl canvasMethod18390(void *vm) {
    if (squirrel->top(vm) - 1 != 8)
        return squirrel->error(vm, canvasMethod18390Error);
    auto *canvas = scriptCanvas(vm);
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 2, &x0);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &y0);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &x1);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 5, &y1);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 6, &r);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 7, &g);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 8, &b);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 9, &a);
    if (canvas)
        canvas->line(x0, y0, x1, y1, r, g, b, a);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod18530Error[] =
    "invalid arguments. (USAGE: canvas.set_clippingarea(_left, _top, _right, _bottom);)";
int __cdecl canvasMethod18530(void *vm) {
    if (squirrel->top(vm) - 1 != 4)
        return squirrel->error(vm, canvasMethod18530Error);
    auto *canvas = scriptCanvas(vm);
    int left = -1;
    int top = -1;
    int right = -1;
    int bottom = -1;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &left);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 3, &top);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 4, &right);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 5, &bottom);
    if (canvas)
        canvas->setClippingArea(left, top, right, bottom);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod18620Error[] =
    "invalid arguments. (USAGE: canvas.set_clippingarea(_left, _top, _right, _bottom);)";
int __cdecl canvasMethod18620(void *vm) {
    if (squirrel->top(vm) - 1 != 1)
        return squirrel->error(vm, canvasMethod18620Error);
    auto *canvas = scriptCanvas(vm);
    int method = -1;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &method);
    if (canvas)
        canvas->setClearMethod(method);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod186b0Error[] =
    "invalid arguments. (USAGE: canvas.Clipping(_x, _y, _z, _w, _h, _t);)";
int __cdecl canvasMethod186b0(void *vm) {
    if (squirrel->top(vm) != 8)
        return squirrel->error(vm, canvasMethod186b0Error);
    auto *canvas = scriptCanvas(vm);
    int mode = 0;
    float t, h, w, z, y, x;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &mode);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &x);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &y);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 5, &z);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 6, &w);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 7, &h);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 8, &t);
    if (canvas)
        canvas->setDefaultClipping(mode, x, y, z, w, h, t);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod187f0Error[] =
    "invalid arguments. (USAGE: canvas.Color(_r, _g, _b);)";
int __cdecl canvasMethod187f0(void *vm) {
    if (squirrel->top(vm) != 5)
        return squirrel->error(vm, canvasMethod187f0Error);
    auto *canvas = scriptCanvas(vm);
    int mode = 0;
    float b, g, r;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &mode);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 3, &r);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &g);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 5, &b);
    if (canvas)
        canvas->setDefaultColor(mode, r, g, b);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvasMethod188e0Error[] =
    "invalid arguments. (USAGE: canvas.Blend(_mode, _alpha);)";
int __cdecl canvasMethod188e0(void *vm) {
    if (squirrel->top(vm) != 4)
        return squirrel->error(vm, canvasMethod188e0Error);
    auto *canvas = scriptCanvas(vm);
    int mode = 0;
    float alpha;
    int alphaMode;
    activeCanvas = nullptr;
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 2, &mode);
    static_cast<SquirrelUtil *>(service78)->getInteger(vm, 3, &alphaMode);
    static_cast<SquirrelUtil *>(service78)->getFloat(vm, 4, &alpha);
    if (canvas)
        canvas->setDefaultBlend(mode, alphaMode, alpha);
    return 0;
}
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_translate_39724[] = "translate";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_center_39774[] = "center";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_clipping_3977c[] = "clipping";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_publish_397cc[] = "publish";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_postmessage_397d4[] = "postmessage";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_plot_39830[] = "plot";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_blit_39838[] = "blit";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_rotate_39840[] = "rotate";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_scale_39848[] = "scale";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_color_39850[] = "color";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_blend_39858[] = "blend";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_filter_39860[] = "filter";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_post_message_39868[] = "post_message";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_setrendertarget_39878[] = "setrendertarget";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_rendertarget_39888[] = "rendertarget";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_clear_39898[] = "clear";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_origin_398a0[] = "origin";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_set_origin_398a8[] = "set_origin";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_pixelshader_398b4[] = "pixelshader";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_line_398c0[] = "line";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_set_clippingarea_398c8[] = "set_clippingarea";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_default_clipping_398dc[] = "default_clipping";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_default_color_398f0[] = "default_color";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_default_blend_39900[] = "default_blend";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern const char canvas_set_clear_method_39910[] = "set_clear_method";
}
} // namespace AVS
namespace AVS {
namespace Composition {
extern int canvasTag;
__declspec(noinline) int __cdecl bindClasses(void *vm) {
    squirrel->newClass(vm, 0);
    bindCallback(vm, canvas_plot_39830, canvasMethod175c0);
    bindCallback(vm, canvas_blit_39838, canvasMethod17440);
    bindCallback(vm, canvas_center_39774, canvasMethod177c0);
    bindCallback(vm, canvas_rotate_39840, canvasMethod178d0);
    bindCallback(vm, canvas_scale_39848, canvasMethod179f0);
    bindCallback(vm, canvas_translate_39724, canvasMethod17b00);
    bindCallback(vm, canvas_clipping_3977c, canvasMethod17c10);
    bindCallback(vm, canvas_color_39850, canvasMethod17d60);
    bindCallback(vm, canvas_blend_39858, canvasMethod17e60);
    bindCallback(vm, canvas_publish_397cc, canvasMethod17f30);
    bindCallback(vm, canvas_filter_39860, canvasMethod17f70);
    bindCallback(vm, canvas_postmessage_397d4, canvasMethod18010);
    bindCallback(vm, canvas_post_message_39868, canvasMethod18010);
    bindCallback(vm, canvas_setrendertarget_39878, canvasMethod180c0);
    bindCallback(vm, canvas_rendertarget_39888, canvasMethod180c0);
    bindCallback(vm, canvas_clear_39898, canvasMethod181b0);
    bindCallback(vm, canvas_origin_398a0, canvasMethod18220);
    bindCallback(vm, canvas_set_origin_398a8, canvasMethod18220);
    bindCallback(vm, canvas_pixelshader_398b4, canvasMethod182d0);
    bindCallback(vm, canvas_line_398c0, canvasMethod18390);
    bindCallback(vm, canvas_set_clippingarea_398c8, canvasMethod18530);
    bindCallback(vm, canvas_default_clipping_398dc, canvasMethod186b0);
    bindCallback(vm, canvas_default_color_398f0, canvasMethod187f0);
    bindCallback(vm, canvas_default_blend_39900, canvasMethod188e0);
    bindCallback(vm, canvas_set_clear_method_39910, canvasMethod18620);
    squirrel->setTypeTag(vm, -1, canvasTag = reinterpret_cast<int>(&canvasTag));
    squirrel->getObject(vm, -1, &canvasClass);
    squirrel->addRef(vm, &canvasClass);
    squirrel->pop(vm, 1);
    return 0;
}

void *CompositionAPI::createTextbox() {
    return static_cast<IUnknown *>(new Textbox);
}
extern "C" __declspec(dllimport) unsigned __stdcall GetCurrentThreadId();
extern const Id canvasId = {{0x50b2ae05, 0x4e7e446a, 0x5d3543bd, 0x60f2225a}};

int __stdcall CanvasAllocation::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &canvasId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}

unsigned __stdcall CanvasAllocation::retain() {
    return _InterlockedIncrement(&references);
}

unsigned __stdcall CanvasAllocation::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}

__declspec(noinline) CanvasCommand **CanvasAllocation::threadCommand() {
    for (;;) {
        const unsigned thread = GetCurrentThreadId();
        for (unsigned i = 0; i < 4; ++i) {
            if (commandThreads[i] == thread)
                return &threadCommands[i];
        }
        for (unsigned i = 0;; ++i) {
            if (i >= 4)
                return nullptr;
            if (commandThreads[i] == 0) {
                commandThreads[i] = thread;
                break;
            }
        }
    }
}

extern const Id canvasSourceShaderId = {{0x94887bf3, 0x480590ff, 0x0f8bfe9a, 0xe07d1003}};
extern const Id canvasSourceMetadataId = {{0x3f0bb542, 0x483dc151, 0xcdad6297, 0xbf3089f0}};

__declspec(noinline) int CanvasAllocation::blit(float x, float y, float width, float height,
                                                CanvasCommandSource *source, float xScale, float yScale,
                                                int mode, float alpha) {
    if (!source)
        return 0x80070057;
    source->retain();
    const int next = (writeIndex + 1) % commandCapacity;
    if (next == readIndex) {
        source->release();
        return 0x80004005;
    }
    auto **slot = threadCommand();
    if (!slot) {
        source->release();
        return 0x80004005;
    }
    *slot = commands + writeIndex;
    (*slot)->source = source;
    (*slot)->state = 1;
    (*slot)->flags[7] = 1;
    (*slot)->mode = mode;
    (*slot)->alpha = alpha;
    (*slot)->flags[5] = 1;
    (*slot)->xScale = xScale;
    (*slot)->yScale = yScale;
    (*slot)->zScale = 0;
    (*slot)->width = width;
    (*slot)->height = height;
    (*slot)->depth = 0;
    (*slot)->flags[4] = 1;
    (*slot)->x = x;
    (*slot)->y = y;
    (*slot)->z = 0;
    (*slot)->flags[0] = 0;
    (*slot)->flags[6] = 1;
    (*slot)->flags[3] = 0;
    (*slot)->flags[1] = 0;
    (*slot)->flags[2] = 0;
    (*slot)->hasSourceState = 0;
    (*slot)->red = 1.0f;
    (*slot)->green = 1.0f;
    (*slot)->blue = 1.0f;
    (*slot)->fontShader = nullptr;
    (*slot)->secondaryShader = nullptr;
    (*slot)->extraResources[0] = nullptr;
    (*slot)->extraResources[1] = nullptr;
    (*slot)->extraResources[2] = nullptr;
    (*slot)->extraResources[3] = nullptr;
    (*slot)->extraResourceCount = 0;
    if (source->slot16(canvasSourceShaderId) == 1)
        (*slot)->fontShader = fontShader;
    void *metadata = nullptr;
    if (source->query(canvasSourceMetadataId, &metadata) >= 0) {
        (*slot)->sourceState = static_cast<CanvasSourceMetadata *>(metadata)->sourceState();
        (*slot)->hasSourceState = 1;
        static_cast<CanvasSourceMetadata *>(metadata)->release();
    }
    writeIndex = next;
    return 0;
}

int CanvasAllocation::plot(CanvasCommandSource *source) {
    if (!source)
        return 0x80070057;
    source->retain();
    const int next = (writeIndex + 1) % commandCapacity;
    if (next == readIndex) {
        source->release();
        return 0x80004005;
    }
    auto **slot = threadCommand();
    if (!slot) {
        source->release();
        return 0x80004005;
    }
    *slot = commands + writeIndex;
    (*slot)->source = source;
    (*slot)->state = 1;
    (*slot)->flags[7] = 0;
    (*slot)->flags[0] = 0;
    (*slot)->flags[5] = 0;
    (*slot)->flags[6] = 1;
    (*slot)->flags[3] = 0;
    (*slot)->flags[1] = 0;
    (*slot)->flags[2] = 0;
    (*slot)->flags[4] = 0;
    (*slot)->hasSourceState = 0;
    (*slot)->red = 1.0f;
    (*slot)->green = 1.0f;
    (*slot)->blue = 1.0f;
    (*slot)->fontShader = nullptr;
    (*slot)->secondaryShader = nullptr;
    (*slot)->extraResources[0] = nullptr;
    (*slot)->extraResources[1] = nullptr;
    (*slot)->extraResources[2] = nullptr;
    (*slot)->extraResources[3] = nullptr;
    (*slot)->extraResourceCount = 0;
    writeIndex = next;
    if (source->slot16(canvasSourceShaderId) == 1)
        (*slot)->fontShader = fontShader;

    const auto queryState = [](IUnknown *object, CanvasCommand **command) {
        void *metadata = nullptr;
        if (object->query(canvasSourceMetadataId, &metadata) >= 0) {
            (*command)->sourceState = static_cast<CanvasSourceMetadata *>(metadata)->sourceState();
            (*command)->hasSourceState = 1;
            static_cast<CanvasSourceMetadata *>(metadata)->release();
        }
    };
    queryState(source, slot);
    return 0;
}

int CanvasAllocation::setClipping(float xScale, float yScale, float zScale,
                        float width, float height, float depth) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    auto *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    command->xScale = xScale;
    (*slot)->yScale = yScale;
    (*slot)->zScale = zScale;
    (*slot)->width = width;
    (*slot)->height = height;
    (*slot)->depth = depth;
    (*slot)->flags[5] = 1;
    return 0;
}
int CanvasAllocation::setColor(float red, float green, float blue) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    auto *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    command->red = red;
    (*slot)->green = green;
    (*slot)->blue = blue;
    (*slot)->flags[6] = 1;
    return 0;
}
int CanvasAllocation::setBlend(int mode, float alpha) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    auto *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    command->alpha = alpha;
    (*slot)->mode = mode;
    (*slot)->flags[7] = 1;
    return 0;
}

int CanvasAllocation::center(float x, float y, float z) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    command->center[0] = x;
    (*slot)->center[1] = y;
    (*slot)->center[2] = z;
    (*slot)->flags[0] = 1;
    return 0;
}
int CanvasAllocation::rotate(float x, float y, float z) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    command->rotate[0] = x;
    (*slot)->rotate[1] = y;
    (*slot)->rotate[2] = z;
    (*slot)->flags[3] = 1;
    return 0;
}
int CanvasAllocation::scale(float x, float y, float z) {
    CanvasCommand *volatile *slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    if (command->flags[3] == 0) {
        command->localScale[0] = x;
        (*slot)->localScale[1] = y;
        (*slot)->localScale[2] = z;
        (*slot)->flags[1] = 1;
    } else {
        command->rotatedScale[0] = x;
        (*slot)->rotatedScale[1] = y;
        (*slot)->rotatedScale[2] = z;
        (*slot)->flags[2] = 1;
    }
    return 0;
}
int CanvasAllocation::translate(float x, float y, float z) {
    CanvasCommand **slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005u);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005u);
    (*slot)->x = x;
    (*slot)->y = y;
    (*slot)->z = z;
    (*slot)->flags[4] = 1;
    return 0;
}

int CanvasAllocation::setPixelShader(void *value) {
    CanvasCommand **slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005U);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005U);
    command->fontShader = static_cast<IUnknown *>(value);
    return 0;
}

int CanvasAllocation::setSecondaryShader(void *value) {
    CanvasCommand **slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005U);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005U);
    command->secondaryShader = static_cast<IUnknown *>(value);
    return 0;
}

int CanvasAllocation::addResource(IUnknown *value) {
    CanvasCommand **slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005U);
    CanvasCommand *command = *slot;
    if (!command || command->state != 1)
        return static_cast<int>(0x80004005U);
    int index = command->extraResourceCount;
    if (index >= 4)
        return static_cast<int>(0x80004005U);
    IUnknown *old = command->extraResources[index];
    if (old) {
        old->release();
        command = *slot;
        index = command->extraResourceCount;
        command->extraResources[index] = nullptr;
    }
    command = *slot;
    index = command->extraResourceCount;
    command->extraResources[index] = value;
    ++(*slot)->extraResourceCount;
    if (value)
        value->retain();
    return 0;
}

int CanvasAllocation::publish(unsigned) {
    publishBegin = lastPublishedIndex;
    publishEnd = writeIndex;
    instance->slot64(this);
    lastPublishedIndex = writeIndex;
    return 0;
}


int CanvasAllocation::line(float x0, float y0, float z0, float x1, float y1, float z1,
                           float x2, float y2) {
    CanvasCommand **slot = threadCommand();
    if (!slot)
        return static_cast<int>(0x80004005U);
    const int current = writeIndex;
    const int next = (current + 1) % commandCapacity;
    if (next == readIndex)
        return static_cast<int>(0x80004005U);
    *slot = commands + current;
    (*slot)->state = 2;
    (*slot)->lineAttributes[0] = x0;
    (*slot)->lineAttributes[1] = y0;
    (*slot)->lineAttributes[2] = z0;
    (*slot)->lineAttributes[3] = x1;
    (*slot)->lineAttributes[4] = y1;
    (*slot)->lineAttributes[5] = z1;
    (*slot)->lineAttributes[6] = x2;
    (*slot)->lineAttributes[7] = y2;
    writeIndex = next;
    return 0;
}

int CanvasAllocation::filter(int magnification, int minification, int mip) {
    magnificationFilter = magnification;
    mipFilter = mip;
    minificationFilter = minification;
    return 0;
}

int CanvasAllocation::postMessage(int first, int second, int third) {
    auto **slot = threadCommand();
    if (slot) {
        const int current = writeIndex;
        int next = current + 1;
        next %= commandCapacity;
        if (next != readIndex) {
            *slot = commands + current;
            (*slot)->state = 7;
            (*slot)->integerCoordinates[0] = first;
            (*slot)->integerCoordinates[1] = second;
            (*slot)->integerCoordinates[2] = third;
            writeIndex = next;
            return 0;
        }
    }
    return static_cast<int>(0x80004005u);
}

extern const Id canvasRenderTargetQueryId = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
int CanvasAllocation::setRenderTarget(int index, IUnknown *source) {
    if (index >= 0) {
        if (static_cast<unsigned>(index) < 4) {
            IUnknown **slot = &renderTargets[index];
            if (*slot) {
                (*slot)->release();
                *slot = nullptr;
            }
            if (source) {
                void *queried = nullptr;
                source->query(canvasRenderTargetQueryId, &queried);
                if (queried) {
                    auto *target = static_cast<CanvasRenderTarget *>(static_cast<IUnknown *>(queried));
                    *slot = target->slot21();
                    static_cast<IUnknown *>(queried)->release();
                }
            }
            return 0;
        }
    }
    return static_cast<int>(0x80070057u);
}

int CanvasAllocation::clear() {
    auto **slot = threadCommand();
    if (slot) {
        const int current = writeIndex;
        int next = current + 1;
        next %= commandCapacity;
        if (next != readIndex) {
            *slot = commands + current;
            (*slot)->state = 6;
            writeIndex = next;
            return 0;
        }
    }
    return static_cast<int>(0x80004005u);
}

int CanvasAllocation::setOrigin(int x, int y) {
    auto **slot = threadCommand();
    if (slot) {
        const int current = writeIndex;
        int next = current + 1;
        next %= commandCapacity;
        if (next != readIndex) {
            *slot = commands + current;
            (*slot)->state = 8;
            (*slot)->integerCoordinates[0] = x;
            (*slot)->integerCoordinates[1] = y;
            origin[0] = y;
            writeIndex = next;
            return 0;
        }
    }
    return static_cast<int>(0x80004005u);
}

int CanvasAllocation::getOrigin(int *x, int *y) {
    if (x)
        *x = origin[0];
    if (y)
        *y = origin[1];
    return 0;
}

int CanvasAllocation::setClippingArea(int index, int x, int y, int width) {
    auto **slot = threadCommand();
    if (slot) {
        const int current = writeIndex;
        int next = current + 1;
        next %= commandCapacity;
        if (next != readIndex) {
            *slot = commands + current;
            (*slot)->state = 9;
            (*slot)->integerCoordinates[0] = index;
            (*slot)->integerCoordinates[1] = x;
            (*slot)->integerCoordinates[2] = y;
            (*slot)->integerCoordinates[3] = width;
            writeIndex = next;
            return 0;
        }
    }
    return static_cast<int>(0x80004005u);
}

int CanvasAllocation::setDefaultClipping(int index, float xScale, float yScale, float zScale,
                                         float width, float height, float depth) {
    if (index < 0)
        return static_cast<int>(0x80070057u);
    if (static_cast<unsigned>(index) >= 4u)
        return static_cast<int>(0x80070057u);
    CanvasCommand *command = defaultCommands + index;
    command->xScale = xScale;
    command->yScale = yScale;
    command->zScale = zScale;
    command->width = width;
    command->height = height;
    command->flags[5] = 1;
    command->depth = depth;
    return 0;
}

int CanvasAllocation::setDefaultColor(int index, float red, float green, float blue) {
    if (index < 0)
        return static_cast<int>(0x80070057u);
    if (static_cast<unsigned>(index) >= 4u)
        return static_cast<int>(0x80070057u);
    CanvasCommand *command = defaultCommands + index;
    command->red = red;
    command->green = green;
    command->flags[6] = 1;
    command->blue = blue;
    return 0;
}

int CanvasAllocation::setDefaultBlend(int index, int mode, float alpha) {
    if (index < 0)
        return static_cast<int>(0x80070057u);
    if (static_cast<unsigned>(index) >= 4u)
        return static_cast<int>(0x80070057u);
    CanvasCommand *command = defaultCommands + index;
    command->mode = mode;
    command->flags[7] = 1;
    command->alpha = alpha;
    return 0;
}

// Both setters release and then retain the incoming reference. The caller
// must keep it alive independently of this slot during the update.
int CanvasAllocation::setDefaultPixelShader(int index, IUnknown *value) {
    if (index < 0)
        return static_cast<int>(0x80070057u);
    if (static_cast<unsigned>(index) >= 4u)
        return static_cast<int>(0x80070057u);
    if (value)
        value->release();
    defaultCommands[index].fontShader = value;
    if (value)
        value->retain();
    return 0;
}

int CanvasAllocation::setDefaultSecondaryShader(int index, IUnknown *value) {
    if (index < 0)
        return static_cast<int>(0x80070057u);
    if (static_cast<unsigned>(index) >= 4u)
        return static_cast<int>(0x80070057u);
    if (value)
        value->release();
    defaultCommands[index].secondaryShader = value;
    if (value)
        value->retain();
    return 0;
}

int CanvasAllocation::setClearMethod(int) {
    return 0;
}

long long canvasAllocationCount;
extern long long cacheNameCount;
extern "C" int *__stdcall canvasBufferCounter(int *);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
#pragma intrinsic(memcpy)
struct CanvasPosition {
    Tree<24>::Node *parent;
    unsigned side;
    Tree<24>::Node *bound;
};
static __forceinline int canvasKey(const Tree<24>::Node *node) {
    int key;
    memcpy(&key, node->payload, sizeof(key));
    return key;
}
__declspec(noinline) CanvasPosition __stdcall canvasBound(const int &key) {
    CanvasPosition found{staticTreeC.head->parent, 0, staticTreeC.head};
    for (auto *p = found.parent; !p->nil;) {
        found.parent = p;
        if (canvasKey(p) < key) {
            found.side = 0;
            p = p->right;
        } else {
            found.bound = p;
            found.side = 1;
            p = p->left;
        }
    }
    return found;
}
CanvasAllocation::~CanvasAllocation() {
    --canvasAllocationCount;
    int *counter = canvasBufferCounter(&commandCapacity);
    --*counter;
    for (unsigned i = 0; i != 4; ++i) {
        if (renderTargets[i]) {
            renderTargets[i]->release();
            renderTargets[i] = nullptr;
        }
    }
    for (int i = 0; i < commandCapacity; ++i) {
        CanvasCommand &command = commands[i];
        if (command.state != 1)
            continue;
        if (command.source) {
            command.source->release();
            command.source = nullptr;
        }
        for (int j = 0; j < command.extraResourceCount; ++j) {
            if (command.extraResources[j]) {
                command.extraResources[j]->release();
                command.extraResources[j] = nullptr;
            }
        }
    }
    if (commands) {
        --cacheNameCount;
        if (allocator)
            allocator->deallocate(commands);
        else
            free(commands);
    }
}

} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
extern const Id spriteSourceId = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
extern const Id spriteResourceId = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
extern const Id spriteId = {{0x7b0724c1, 0x4f69d3f6, 0x7db77aa2, 0x08d77db0}};
extern const Id spriteCommonId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
#include "sprite.hpp"

unsigned spriteCount;

__forceinline CompositionReferenceBase::CompositionReferenceBase() noexcept : references(0) {
    _InterlockedExchange(&references, 0);
    baseState = 1;
    _InterlockedExchange(&references, 1);
}
__forceinline CompositionReferenceBase::~CompositionReferenceBase() {}
unsigned __stdcall CompositionReferenceBase::retain() {
    return _InterlockedIncrement(&references);
}
unsigned __stdcall CompositionReferenceBase::release() {
    long remaining = _InterlockedDecrement(&references);
    if (remaining <= 0) {
        delete this;
        remaining = 0;
    }
    return remaining;
}

__declspec(noinline) Sprite::Sprite() : kind(1), deferredRelease(0), active(0) {
    ++spriteCount;
    state = new SpriteState;
    if (state) {
        memset(state, 0, sizeof(SpriteState));
        state->color[0] = 1.0f;
        state->color[1] = 1.0f;
        state->color[2] = 1.0f;
        state->color[3] = 1.0f;
        state->mode = 1;
    }
    margins[0] = 0.0f;
    margins[1] = 0.0f;
    margins[2] = 0.0f;
    margins[3] = 0.0f;
    terminalX = terminalY = -1.0f;
    resource = nullptr;
    _InterlockedExchange8(&active, 0);
}

__declspec(noinline) Sprite::~Sprite() {
    --spriteCount;
    if (state) {
        if (state->first)
            state->first->release();
        if (state->second)
            state->second->release();
        delete state;
        state = nullptr;
    }
    if (resource) {
        resource->release();
        resource = nullptr;
    }
}

unsigned __stdcall Sprite::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}
unsigned __stdcall Textbox::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}


CharacterSprite::CharacterSprite() : characterOffsetX(0.0f), characterOffsetY(0.0f) {}
__forceinline CharacterSprite::~CharacterSprite() = default;

extern const Id characterSpriteId = {{0x94887bf3, 0x480590ff, 0x0f8bfe9a, 0xe07d1003}};
unsigned char CharacterSprite::slot16(const Id &id) {
    if (!memcmp(&id, &characterSpriteId, sizeof(Id)))
        return 1;
    return 0;
}
int CharacterSprite::slot11(float x, float y, float) {
    const float adjustedY = y + characterOffsetY;
    if (!state)
        return 0x80004005;
    state->offsetX = (x + characterOffsetX) + state->offsetX;
    state->offsetY = state->offsetY - adjustedY;
    return 0;
}

int __stdcall CharacterSprite::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &characterSpriteId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return Sprite::query(id, out);
}

int __stdcall Sprite::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &spriteSourceId, sizeof(Id))) {
        if (resource)
            return resource->query(id, out);
        return 0x80004005;
    }
    if (!memcmp(&id, &spriteResourceId, sizeof(Id))) {
        if (resource)
            return resource->query(id, out);
        return 0x80004005;
    }
    if (!memcmp(&id, &spriteId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &spriteCommonId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}
unsigned __stdcall Sprite::retain() {
    return _InterlockedIncrement(&references);
}
int Sprite::slot6(float red, float green, float blue) {
    if (!state)
        return 0x80004005;
    state->color[0] = red;
    state->color[1] = green;
    state->color[2] = blue;
    return 0;
}
int Sprite::slot7(int modeValue, float alpha) {
    if (!state)
        return 0x80004005;
    state->mode = modeValue;
    state->color[3] = alpha;
    return 0;
}
int Sprite::slot8(float x, float y, float) {
    const float oldX = state->centerX;
    const float oldY = state->centerY;
    state->centerX = x;
    state->centerY = -y;
    state->transformFlags = 0;
    state->corners[0].x = state->corners[0].x - (state->centerX - oldX);
    state->corners[0].y = state->corners[0].y - (state->centerY - oldY);
    state->corners[1].x = state->corners[1].x - (state->centerX - oldX);
    state->corners[1].y = state->corners[1].y - (state->centerY - oldY);
    state->corners[2].x = state->corners[2].x - (state->centerX - oldX);
    state->corners[2].y = state->corners[2].y - (state->centerY - oldY);
    state->corners[3].x = state->corners[3].x - (state->centerX - oldX);
    state->corners[3].y = state->corners[3].y - (state->centerY - oldY);
    return 0;
}
int Sprite::slot9(float, float, float angle) {
    if (!state)
        return 0x80004005;
    for (int i = 0; i < 4; ++i) {
        const double c = cos(-angle);
        const double s = sin(-angle);
        const double x = state->corners[i].x;
        const double y = state->corners[i].y;
        state->corners[i].x = static_cast<float>(x * c - y * s);
        state->corners[i].y = static_cast<float>(x * s + y * c);
    }
    return 0;
}
int Sprite::slot10(float x, float y, float) {
    if (!state)
        return 0x80004005;
    state->corners[0].x = x * state->corners[0].x;
    state->corners[0].y = y * state->corners[0].y;
    state->corners[1].x = x * state->corners[1].x;
    state->corners[1].y = y * state->corners[1].y;
    state->corners[2].x = x * state->corners[2].x;
    state->corners[2].y = y * state->corners[2].y;
    state->corners[3].x = x * state->corners[3].x;
    state->corners[3].y = y * state->corners[3].y;
    return 0;
}
int Sprite::slot11(float x, float y, float) {
    if (!state)
        return 0x80004005;
    state->offsetX = x + state->offsetX;
    state->offsetY = state->offsetY - y;
    return 0;
}
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
#pragma intrinsic(memcpy)
struct SpriteTextureService : IUnknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual int setTexture(unsigned, IUnknown *) = 0;
};
extern "C" int spriteViewportX, spriteViewportY;

int Sprite::slot12() {
    const char isActive = active;
    _ReadWriteBarrier();
    if (!isActive || !state || !state->second)
        return 0x80004005;

    if (device) {
        setBlendMode(state->mode);
        const float offsetX = state->offsetX - static_cast<float>(spriteViewportX) - margins[0];
        const float offsetY = static_cast<float>(spriteViewportY) + state->offsetY + margins[1];
        float width = terminalX;
        if (width <= 0.0f)
            width = static_cast<float>(screenWidth);
        float height = terminalY;
        if (height <= 0.0f)
            height = static_cast<float>(screenHeight);

        static_cast<SpriteTextureService *>(syncService)->setTexture(0, state->second);
        device->begin(7);
        device->rgba(state->color[0], state->color[1], state->color[2], state->color[3]);
        device->uv(state->corners[0].u, state->corners[0].v);
        device->xy((offsetX + state->corners[0].x) * 2.0f / width,
                   (offsetY + state->corners[0].y) * 2.0f / height);
        device->uv(state->corners[1].u, state->corners[1].v);
        device->xy((offsetX + state->corners[1].x) * 2.0f / width,
                   (offsetY + state->corners[1].y) * 2.0f / height);
        device->uv(state->corners[2].u, state->corners[2].v);
        device->xy((offsetX + state->corners[2].x) * 2.0f / width,
                   (offsetY + state->corners[2].y) * 2.0f / height);
        device->uv(state->corners[3].u, state->corners[3].v);
        device->xy((offsetX + state->corners[3].x) * 2.0f / width,
                   (offsetY + state->corners[3].y) * 2.0f / height);
        device->end();
    }
    state->second->release();
    state->second = nullptr;
    return 0;
}

int Sprite::readDimensions(float *width, float *height, float *depth) {
    if (!state)
        return 0x80004005;
    if (width)
        *width = static_cast<float>(state->width);
    if (height)
        *height = static_cast<float>(state->height);
    if (depth)
        *depth = 0.0f;
    return 0;
}
int Sprite::slot14(void *out, unsigned capacity) {
    constexpr unsigned headerSize = sizeof(unsigned) + sizeof(Id);
    if (!resource || !state)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    const char isActive = active;
    _ReadWriteBarrier();
    if (!isActive)
        return 0x80004005;
    if (capacity < headerSize)
        return 0x8007007a;

    auto *bytes = static_cast<unsigned char *>(out);
    if (capacity == headerSize) {
        if (resource->slot14(bytes, headerSize) < 0)
            return 0x80004005;
        const Id type = spriteId;
        unsigned required;
        memcpy(&required, bytes, sizeof(required));
        required += headerSize + sizeof(SpritePlacement);
        memcpy(bytes, &required, sizeof(required));
        memcpy(bytes + sizeof(unsigned), &type, sizeof(type));
        return 1;
    }

    // The caller sizes a full write buffer using the header-only query.
    memcpy(bytes + sizeof(unsigned), &spriteId, sizeof(spriteId));
    bytes += headerSize;
    memcpy(bytes, &capacity, sizeof(capacity));
    if (resource->slot14(bytes, headerSize) < 0)
        return 0x80004005;
    unsigned resourceSize;
    memcpy(&resourceSize, bytes, sizeof(resourceSize));
    if (resource->slot14(bytes, resourceSize) < 0)
        return 0x80004005;
    memcpy(&resourceSize, bytes, sizeof(resourceSize));
    bytes += resourceSize;
    auto &placement = state->placement;
    placement.version = 1;
    memcpy(bytes, &placement, 16);
    memcpy(bytes + 16, reinterpret_cast<const unsigned char *>(&placement) + 16, 16);
    return 0;
}
int Sprite::slot15(const void *in) {
    constexpr unsigned headerSize = sizeof(unsigned) + sizeof(Id);
    auto *bytes = static_cast<const unsigned char *>(in);
    if (!bytes)
        return 0x80070057;
    // The complete resource record includes the nested resource and placement block.
    bytes += headerSize;
    auto *savedService = service84;
    auto *resourceBytes = bytes;
    unsigned resourceSize;
    memcpy(&resourceSize, bytes, sizeof(resourceSize));
    bytes += resourceSize;
    service84 = nullptr;
    auto *loaded = static_cast<IUnknown *>(instance->slot20(const_cast<unsigned char *>(resourceBytes)));
    if (!loaded)
        return 0x80004005;
    service84 = savedService;

    const auto version = bytes[4];
    SpritePlacement placement;
    memcpy(&placement, bytes, sizeof(placement));
    if (version > 1)
        return 0x80004005;
    initialize(loaded, placement.left, placement.top, placement.width, placement.height,
               placement.centerX, placement.centerY);
    loaded->release();
    return 0;
}
unsigned char Sprite::slot16(const Id &id) {
    if (!memcmp(&id, &spriteId, sizeof(Id)))
        return 1;
    return 0;
}
__declspec(noinline) int Sprite::slot17(int) {
    return 0;
}
int Sprite::slot18() {
    return 0x80004005;
}
unsigned char Sprite::ready() {
    const auto loadFlag = [](const volatile char &flag) {
        const char value = flag;
        _ReadWriteBarrier();
        return value;
    };
    const char deferred = loadFlag(deferredRelease);
    if (deferred == 1)
        return deferred;
    if (!loadFlag(active) || !resource || !state || !state->first || !state->second || state->first == service74 ||
        state->second == service74 || !resource->ready() || !loadFlag(active))
        return 0;
    return 1;
}
__declspec(noinline) int Sprite::slot20(float x, float y) {
    terminalX = x;
    terminalY = y;
    return 0;
}
// Cloning requires an initialized sprite. The copy owns the first resource
// and rebuilds its own second resource in finalize().
__declspec(noinline) int Sprite::slot22(Sprite **out) {
    if (!out)
        return 0x80070057;
    Sprite *copy = new Sprite;
    if (!copy)
        return 0x80004005;
    memcpy(copy->state, state, sizeof(SpriteState));
    if (copy->state->first)
        copy->state->first->retain();
    copy->state->second = nullptr;
    copy->resource = resource;
    if (copy->resource)
        copy->resource->retain();
    copy->left = left;
    copy->top = top;
    copy->width = width;
    copy->height = height;
    copy->centerX = centerX;
    copy->centerY = centerY;
    memcpy(copy->margins, margins, sizeof(margins));
    copy->finalize();
    *out = copy;
    return 0;
}

struct SpritePlacementResult {
    unsigned size;
    float left, top, x, y, centerX, centerY;
    float a, b, c, d;
};
__declspec(noinline) int Sprite::slot23(void *out) {
    if (!out)
        return 0x80070057;
    if (!state)
        return 0x80004005;
    auto *result = static_cast<SpritePlacementResult *>(out);
    if (result->size < sizeof(SpritePlacementResult))
        return 0x8007007a;
    result->left = left;
    result->top = top;
    result->x = width - static_cast<float>(fabs(static_cast<double>(margins[0])) + fabs(static_cast<double>(margins[2])));
    result->y = height - static_cast<float>(fabs(static_cast<double>(margins[1])) + fabs(static_cast<double>(margins[3])));
    result->centerX = centerX;
    result->centerY = centerY;
    result->a = margins[0];
    result->b = margins[1];
    result->c = margins[2];
    result->d = margins[3];
    return 0;
}
__declspec(noinline) int Sprite::slot24(float a, float b, float c, float d) {
    margins[0] = a;
    margins[2] = c;
    margins[1] = b;
    margins[3] = d;
    return 0;
}
static_assert(sizeof(Sprite) == 0x7c, "x86 sprite storage");
void *CompositionAPI::createSprite(void *resource, float left, float top, float width, float height,
                                   float centerX, float centerY) {
    Sprite *sprite = new Sprite;
    if (!sprite)
        return nullptr;
    if (sprite->initialize(resource, left, top, width, height, centerX, centerY) < 0) {
        sprite->release();
        return nullptr;
    }
    return static_cast<IUnknown *>(sprite);
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
extern const Id resourceTypeId = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
// Read the byte paired with the x86 interlocked exchange.
static unsigned char loadResourceFlag(const volatile char &flag) {
    const char value = flag;
    _ReadWriteBarrier();
    return value;
}
int Resource::finalize() {
    if (!state)
        return 0x80004005;
    state->previousActive = loadResourceFlag(state->active);
    if (!state->previousActive)
        ready();
    memcpy(state->currentVertices, state->vertices, sizeof(state->vertices));
    state->offsets[0] = 0;
    state->offsets[1] = 0;
    state->offsets[2] = 0;
    state->centerX = screenWidth * -0.5f;
    state->centerY = screenHeight * 0.5f;
    return 0;
}
int Resource::slot12() {
    if (!state || !state->source)
        return 0x80004005;
    if (device) {
        setBlendMode(state->mode);
        const float offsetX = state->centerX - static_cast<float>(spriteViewportX);
        const float offsetY = static_cast<float>(spriteViewportY) + state->centerY;
        if (state->previousActive == 1)
            static_cast<SpriteTextureService *>(syncService)->setTexture(0, state->source);
        else
            static_cast<SpriteTextureService *>(syncService)->setTexture(0, service74);
        float width = state->terminalX;
        if (width <= 0.0f)
            width = static_cast<float>(screenWidth);
        float height = state->terminalY;
        if (height <= 0.0f)
            height = static_cast<float>(screenHeight);

        device->begin(7);
        device->rgba(state->color[0], state->color[1], state->color[2], state->color[3]);
        device->uv(state->currentVertices[0].u, state->currentVertices[0].v);
        device->xy((offsetX + state->currentVertices[0].x) * 2.0f / width,
                   (offsetY + state->currentVertices[0].y) * 2.0f / height);
        device->uv(state->currentVertices[1].u, state->currentVertices[1].v);
        device->xy((offsetX + state->currentVertices[1].x) * 2.0f / width,
                   (offsetY + state->currentVertices[1].y) * 2.0f / height);
        device->uv(state->currentVertices[2].u, state->currentVertices[2].v);
        device->xy((offsetX + state->currentVertices[2].x) * 2.0f / width,
                   (offsetY + state->currentVertices[2].y) * 2.0f / height);
        device->uv(state->currentVertices[3].u, state->currentVertices[3].v);
        device->xy((offsetX + state->currentVertices[3].x) * 2.0f / width,
                   (offsetY + state->currentVertices[3].y) * 2.0f / height);
        device->end();
    }
    return 0;
}
int Resource::readDimensions(float *width, float *height, float *tall) {
    if (!state)
        return 0x80004005;
    if (width)
        *width = static_cast<float>(state->originalWidth);
    if (height)
        *height = static_cast<float>(state->originalHeight);
    if (tall)
        *tall = 0;
    return 0;
}
unsigned char Resource::ready() {
    if (loadResourceFlag(deferredRelease) == 1)
        return 1;
    if (!state || state->source == service74)
        return 0;
    if (!loadResourceFlag(state->active) && state->pendingImage) {
        _InterlockedExchange8(&state->active, state->pendingImage->ready());
        if (loadResourceFlag(state->active) == 1) {
            state->pendingImage->release();
            state->pendingImage = nullptr;
        }
    }
    return loadResourceFlag(state->active);
}
extern "C" unsigned __cdecl strlen(const char *);
#pragma intrinsic(strlen)
int Resource::slot20(float x, float y) {
    state->terminalX = x;
    state->terminalY = y;
    return 0;
}
ResourceSource *Resource::slot21() {
    if (!state || !state->source)
        return nullptr;
    state->source->retain();
    return state->source;
}
int Resource::slot22(char *destination, unsigned capacity) {
    if (!state)
        return 0x80004005;
    if (!destination)
        return 0x80070057;
    const char *source = state->name;
    if (capacity < strlen(source) + 1)
        return 0x8007007a;
    char ch;
    do {
        ch = *source++;
        *destination = ch;
        ++destination;
    } while (ch);
    return 0;
}
// The original interface requires a terminated name fitting the resource field.
int Resource::slot23(const char *source) {
    if (!state)
        return 0x80004005;
    if (!source)
        return 0x80070057;
    char *destination = state->name;
    char ch;
    do {
        ch = *source++;
        *destination = ch;
        ++destination;
    } while (ch);
    return 0;
}
long long resourceCount;
__declspec(noinline) Resource::Resource() : kind(1), deferredRelease(0) {
    ++resourceCount;
    // The host allocator may return null. The fallback throws on allocation failure.
    void *storage = allocateStorage(sizeof(ResourceData));
    state = storage ? ::new (static_cast<unsigned char *>(storage)) ResourceData : nullptr;
    if (!state)
        return;
    // The active byte is initialized by the constructor and then published by exchange.
    // finalize() sets previousActive before the drawing path reads it.
    memset(state, 0, 0x2e0);
    state->color[0] = 1.0f;
    state->color[1] = 1.0f;
    state->color[2] = 1.0f;
    state->color[3] = 1.0f;
    state->mode = 1;
    state->terminalX = -1.0f;
    state->terminalY = -1.0f;
    _InterlockedExchange8(&state->active, 0);
}
// Pending: the deleting destructor differs in vptr/cache-load scheduling.
Resource::~Resource() {
    --resourceCount;
    if (resourceCache)
        resourceCache->remove(this, true);
    if (state) {
        if (state->source)
            _InterlockedExchange(&kind, state->source->release());
        state->~ResourceData();
        releaseBlock(state, sizeof(ResourceData));
        state = nullptr;
    }
}
__declspec(noinline) int Resource::slot17(int) {
    return 0;
}
unsigned __stdcall Resource::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}
unsigned __stdcall Resource::retain() {
    return _InterlockedIncrement(&references);
}
extern const Id resourceQueryId0 = {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}};
extern const Id resourceQueryId1 = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
extern const Id resourceQueryId2 = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
int Resource::slot5(float x, float y, float, float width, float height, float) {
    if (!state)
        return 0x80004005;
    if (width < 0)
        width = static_cast<float>(state->originalWidth);
    if (height < 0)
        height = static_cast<float>(state->originalHeight);
    const float u0 = x / state->width;
    const float v0 = y / state->height;
    const float u1 = (x + width) / state->width;
    const float v1 = (y + height) / state->height;
    state->currentVertices[0].x = 0;
    state->currentVertices[0].y = 0;
    state->currentVertices[0].u = u0;
    state->currentVertices[0].v = v0;
    state->currentVertices[1].x = width;
    state->currentVertices[1].y = 0;
    state->currentVertices[1].u = u1;
    state->currentVertices[1].v = v0;
    state->currentVertices[2].x = width;
    state->currentVertices[2].y = -height;
    state->currentVertices[2].u = u1;
    state->currentVertices[2].v = v1;
    state->currentVertices[3].x = 0;
    state->currentVertices[3].y = -height;
    state->currentVertices[3].u = u0;
    state->currentVertices[3].v = v1;
    return 0;
}
int Resource::slot6(float r, float g, float b) {
    if (!state)
        return 0x80004005;
    state->color[0] = r;
    state->color[1] = g;
    state->color[2] = b;
    return 0;
}
int Resource::slot7(int mode, float alpha) {
    if (!state)
        return 0x80004005;
    state->mode = mode;
    state->color[3] = alpha;
    return 0;
}
int Resource::slot8(float x, float y, float) {
    if (!state)
        return 0x80004005;
    const float oldX = state->offsets[0];
    const float oldY = state->offsets[1];
    state->offsets[0] = x;
    state->offsets[1] = -y;
    state->offsets[2] = 0;
    for (int i = 0; i < 4; ++i) {
        state->currentVertices[i].x -= state->offsets[0] - oldX;
        state->currentVertices[i].y -= state->offsets[1] - oldY;
    }
    return 0;
}
int Resource::slot9(float, float, float angle) {
    if (!state)
        return 0x80004005;
    for (int i = 0; i < 4; ++i) {
        const double c = cos(angle);
        const double s = sin(angle);
        const double x = state->currentVertices[i].x;
        const double y = state->currentVertices[i].y;
        state->currentVertices[i].x = static_cast<float>(x * c - y * s);
        state->currentVertices[i].y = static_cast<float>(x * s + y * c);
    }
    return 0;
}
int Resource::slot10(float x, float y, float) {
    if (!state)
        return 0x80004005;
    for (int i = 0; i < 4; ++i) {
        state->currentVertices[i].x *= x;
        state->currentVertices[i].y *= y;
    }
    return 0;
}
int Resource::slot11(float x, float y, float) {
    if (!state)
        return 0x80004005;
    state->centerX += x;
    state->centerY -= y;
    return 0;
}
unsigned char Resource::slot16(const Id &id) {
    if (!memcmp(&id, &resourceQueryId1, sizeof(Id)))
        return 1;
    return 0;
}
int Resource::slot18() {
    if (!state || !state->name[0])
        return 0x80004005;
    const bool wasEnabled = enabled;
    enabled = false;
    IUnknown *object = instance->getResource(state->name);
    enabled = wasEnabled;
    if (!object)
        return 0x80004005;
    void *result = nullptr;
    if (object->query(resourceQueryId1, &result) < 0) {
        object->release();
        return 0x80004005;
    }
    auto *resource = static_cast<Resource *>(static_cast<IUnknown *>(result));
    ResourceData *old = state;
    state = resource->state;
    resource->state = old;
    static_cast<Resource *>(static_cast<IUnknown *>(result))->release();
    object->release();
    return 0;
}
int __stdcall Resource::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &resourceQueryId0, sizeof(Id))) {
        *out = static_cast<IUnknown *>(state->source);
        state->source->retain();
        return 0;
    }
    if (!memcmp(&id, &resourceQueryId1, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &resourceQueryId2, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}
int __cdecl loadBitmap(const char *data, int length, const char *name, IUnknown **out) {
    if (!syncService)
        return 0x80004005;
    if (!data || length <= 0 || !out)
        return 0x80070057;
    Resource *resource = new Resource;
    if (!resource)
        return 0x80004005;
    if (!resource->state) {
        resource->release();
        return 0x80004005;
    }
    if (resource->loadBitmapData(data, length, name) < 0) {
        resource->release();
        return 0x80004005;
    }
    *out = resource;
    return 0;
}

// Pending. The caller is verified separately using the inferred internal calling convention.
__declspec(noinline) int initializeResource(ResourceSource *source, Resource **out, const char *name) {
    if (!syncService)
        return 0x80004005;
    if (!source || !out)
        return 0x80070057;
    Resource *resource = new Resource;
    if (!resource)
        return 0x80004005;
    ResourceData *state = resource->state;
    if (!state) {
        delete resource;
        return 0x80004005;
    }
    if (state->source)
        state->source->release();
    state->source = source;
    source->retain();
    state->originalWidth = state->width = source->width();
    state->originalHeight = state->height = source->height();
    state->vertices[0].x = 0;
    state->vertices[0].y = 0;
    state->vertices[0].u = 0;
    state->vertices[0].v = 0;
    state->vertices[1].x = static_cast<float>(state->width);
    state->vertices[1].y = 0;
    state->vertices[1].u = 1;
    state->vertices[1].v = 0;
    state->vertices[2].x = static_cast<float>(state->width);
    state->vertices[2].y = -static_cast<float>(state->height);
    state->vertices[2].u = 1;
    state->vertices[2].v = 1;
    state->vertices[3].x = 0;
    state->vertices[3].y = -static_cast<float>(state->height);
    state->vertices[3].u = 0;
    state->vertices[3].v = 1;
    resource->finalize();
    if (source == service74)
        _InterlockedExchange8(&state->active, 0);
    else
        _InterlockedExchange8(&state->active, 1);
    *out = resource;
    char *destination = state->name;
    while ((*destination++ = *name++) != 0) {
    }
    state->record.flags = 1;
    return 0;
}
void *CompositionAPI::slot28(void *id, void *source, void *name) {
    if (memcmp(id, &resourceTypeId, sizeof(Id)) == 0) {
        Resource *result = nullptr;
        if (initializeResource(static_cast<ResourceSource *>(source), &result,
                               static_cast<const char *>(name)) >= 0)
            return static_cast<IUnknown *>(result);
    }
    return nullptr;
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
extern const Id initIdDotService = {{0x0d8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}};
extern const char dotCreateName[] = "AVS::Composition::CreateDot";
extern const char dotResourceName[] = "AVS::Composition::CreateDot()";
void *CompositionAPI::getDot() {
    DotService *service = nullptr;
    if (syncService->query(initIdDotService, reinterpret_cast<void **>(&service)) >= 0) {
        DotFactory *factory = service->getFactory();
        int result = factory->initialize(1, 1, 20, 40, 0, 1, dotCreateName);
        service->release();
        if (result < 0) {
            factory->release();
            return nullptr;
        }
        int *handle = nullptr;
        int other = 0;
        if (factory->create(&handle, 0, 0, 0, &other) < 0) {
            factory->release();
            return nullptr;
        }
        *handle = -1;
        factory->finish();
        void *dot = instance->slot28(const_cast<Id *>(&resourceTypeId), factory,
                                    const_cast<char *>(dotResourceName));
        factory->release();
        return dot;
    }
    return nullptr;
}
} // namespace Composition
} // namespace AVS

// The drawing face of the frame set at vtable RVA 0x3aa5c. Its backing
// collection is the same frame protocol used by the script bindings.
namespace AVS {
namespace Composition {
extern const Id frameSetId = {{0x58be0f8b, 0x415b37c9, 0x1dda4c94, 0x93aa7a58}};
extern const Id frameResourceId = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
extern const Id frameCommonId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};
extern const Id frameObjectId = {{0xe2a2c0e2, 0x439b30f2, 0x4d4be999, 0x62a719f0}};

int __stdcall FrameSet::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &frameSetId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &frameResourceId, sizeof(Id))) {
        if (auto *source = firstSource())
            return source->query(id, out);
        return 0x80004002;
    }
    if (!memcmp(&id, &frameCommonId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &frameObjectId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}

int FrameSet::finalize() {
    if (auto *source = firstSource()) {
        source->finalize();
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot5(float a, float b, float c, float d, float e, float f) {
    if (auto *source = firstSource()) {
        source->slot5(a, b, c, d, e, f);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot6(float a, float b, float c) {
    if (auto *source = firstSource()) {
        source->slot6(a, b, c);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot7(int a, float b) {
    if (auto *source = firstSource()) {
        source->slot7(a, b);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot8(float a, float b, float c) {
    if (auto *source = firstSource()) {
        source->slot8(a, b, c);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot9(float a, float b, float c) {
    if (auto *source = firstSource()) {
        source->slot9(a, b, c);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot10(float a, float b, float c) {
    if (auto *source = firstSource()) {
        source->slot10(a, b, c);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot11(float a, float b, float c) {
    if (auto *source = firstSource()) {
        source->slot11(a, b, c);
        return 0;
    }
    return 0x80004005;
}

int FrameSet::slot12() {
    if (auto *source = firstSource()) {
        source->slot12();
        return 0;
    }
    return 0x80004005;
}

int FrameSet::readDimensions(float *a, float *b, float *c) {
    if (auto *source = firstSource()) {
        source->readDimensions(a, b, c);
        return 0;
    }
    return 0x80004005;
}

unsigned char FrameSet::slot16(const Id &id) {
    if (!memcmp(&id, &frameSetId, sizeof(Id)))
        return 1;
    return 0;
}

unsigned char FrameSet::ready() {
    if (!state)
        return 0;
    return loadResourceFlag(deferredRelease) == 1 ? 1 : loaded;
}

int FrameSet::copyName(char *out, unsigned capacity) {
    if (!out)
        return 0x80070057;
    if (strcpy_s(out, capacity, state->name) >= 0)
        return 0;
    return 0x80004005;
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
extern const Id pointerSetId = {{0x58be0f8b, 0x415b37c9, 0x1dda4c94, 0x93aa7a58}};
extern const Id pointerResourceId = {{0xef900624, 0x4b268875, 0x7a85368e, 0x13c659e8}};
extern const Id pointerImageId = {{0x7b0724c1, 0x4f69d3f6, 0x7db77aa2, 0x08d77db0}};
extern const Id framePointerId = {{0x3f0bb542, 0x483dc151, 0xcdad6297, 0xbf3089f0}};
extern const Id pointerCommonId = {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}};

int __stdcall FramePointer::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &framePointerId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    if (!memcmp(&id, &pointerSetId, sizeof(Id)) || !memcmp(&id, &pointerResourceId, sizeof(Id))) {
        if (frameSet())
            return frameSet()->query(id, out);
        return 0x80004002;
    }
    if (!memcmp(&id, &pointerCommonId, sizeof(Id))) {
        *out = static_cast<IUnknown *>(this);
        retain();
        return 0;
    }
    return 0x80004002;
}

int FramePointer::finalize() {
    if (!frameSet())
        return 0x80004005;
    offsetX = 0;
    offsetY = 0;
    scaleX = 1;
    scaleY = 1;
    if (image()) {
        image()->finalize();
        float width, height, depth;
        image()->readDimensions(&width, &height, &depth);
        if (frames) {
            int index = frames->findFrame(drawPosition);
            IndexedScriptTarget *record = nullptr;
            if (frames->copyFrame(index, &record) >= 0) {
                image()->slot8(-record->x, -record->y, 0);
            }
        }
    }
    return 0;
}

int FramePointer::slot5(float a, float b, float c, float d, float e, float f) {
    if (image())
        image()->slot5(a, b, c, d, e, f);
    return 0;
}

int FramePointer::slot6(float x, float y, float z) {
    if (image())
        image()->slot6(x, y, z);
    return 0;
}

int FramePointer::slot7(int x, float y) {
    if (image())
        image()->slot7(x, y);
    return 0;
}

int FramePointer::slot8(float x, float y, float z) {
    if (image() && frames) {
        int index = frames->findFrame(drawPosition);
        IndexedScriptTarget *record = nullptr;
        int result = frames->copyFrame(index, &record);
        auto *target = image();
        if (result >= 0) {
            target->slot8(x - record->x, y - record->y, z);
        } else {
            target->slot8(x, y, z);
        }
    }
    return 0;
}

int FramePointer::slot9(float x, float y, float z) {
    if (image())
        image()->slot9(x, y, z);
    return 0;
}

int FramePointer::slot10(float x, float y, float z) {
    scaleX = x;
    scaleY = y;
    if (image())
        image()->slot10(x, y, z);
    return 0;
}

int FramePointer::slot11(float x, float y, float z) {
    offsetX = x;
    offsetY = y;
    if (image())
        image()->slot11(x, y, z);
    return 0;
}

int FramePointer::slot12() {
    if (image())
        image()->slot12();
    return 0;
}

int FramePointer::readDimensions(float *x, float *y, float *z) {
    if (image())
        image()->readDimensions(x, y, z);
    return 0;
}

int FramePointer::slot14(void *out, unsigned capacity) {
    constexpr unsigned headerSize = sizeof(unsigned) + sizeof(Id);
    if (!frameSet())
        return 0x80004005;
    if (!out)
        return 0x80070057;
    if (capacity < headerSize)
        return 0x8007007a;

    auto *bytes = static_cast<unsigned char *>(out);
    if (capacity == headerSize) {
        if (frameSet()->slot14(bytes, headerSize) < 0)
            return 0x80004005;
        const Id type = framePointerId;
        unsigned required;
        memcpy(&required, bytes, sizeof(required));
        required += headerSize;
        memcpy(bytes, &required, sizeof(required));
        memcpy(bytes + sizeof(unsigned), &type, sizeof(type));
        return 1;
    }

    // The full write buffer is sized by the caller via the header query.
    memcpy(bytes + sizeof(unsigned), &framePointerId, sizeof(Id));
    bytes += headerSize;
    memcpy(bytes, &capacity, sizeof(capacity));
    if (frameSet()->slot14(bytes, headerSize) < 0)
        return 0x80004005;
    unsigned required;
    memcpy(&required, bytes, sizeof(required));
    if (frameSet()->slot14(bytes, required) < 0)
        return 0x80004005;
    return 0;
}

int FramePointer::slot15(const void *in) {
    if (!in)
        return 0x80070057;
    if (frameSet()) {
        frameSet()->release();
        setObject = nullptr;
    }
    auto *nested = static_cast<const unsigned char *>(in) + sizeof(unsigned) + sizeof(Id);
    auto *loaded = static_cast<IUnknown *>(instance->slot20(const_cast<unsigned char *>(nested)));
    if (!loaded)
        return 0x80004005;
    if (loaded->query(pointerSetId, &setObject) < 0) {
        loaded->release();
        return 0x80004005;
    }
    loaded->release();
    position = 0;
    imageObject = nullptr;
    currentIndex = -1;
    return 0;
}

unsigned char FramePointer::slot16(const Id &id) {
    if (!memcmp(&id, &framePointerId, sizeof(Id)))
        return 1;
    return 0;
}

int FramePointer::slot17(int value) {
    int previous = drawPosition;
    drawPosition = value;
    if (frames) {
        int index = frames->findFrame(value);
        if (currentIndex != index) {
            auto *old = image();
            imageObject = nullptr;
            currentIndex = index;
            KeyframeValue *frame = nullptr;
            frames->getFrame(index, &frame);
            if (frame && frame->object)
                frame->object->query(pointerImageId, &imageObject);
            if (image() && !image()->ready())
                image()->finalize();
            if (old)
                old->release();
        }
    }
    return previous;
}

unsigned char FramePointer::ready() {
    if (loadResourceFlag(deferredRelease) == 1)
        return 1;
    if (!frameSet())
        return 0;
    return frameSet()->ready();
}

KeyframeCollection *FramePointer::keyframe() {
    if (frames)
        frames->retain();
    return frames;
}

// Valid playback uses a nonnegative duration and a position below that
// duration. A zero duration resets playback to the first frame.
int FramePointer::step() {
    if (!frameSet())
        return 0x80004005;
    if (frames) {
        int count = frames->getTime();
        if (!count) {
            position = 0;
            return 0;
        }
        position = (position + 1) % count;
    }
    return 0;
}

// Pending: the original duplicates the store and return on zero duration.
int FramePointer::seek(int value) {
    if (!frameSet())
        return 0x80004005;
    int count = 0;
    if (frames)
        count = frames->getTime();
    int next = 0;
    if (count != 0) {
        while (value < 0)
            value += count;
        next = value % count;
    }
    position = next;
    return 0;
}

int FramePointer::frame() {
    if (!frameSet())
        return -1;
    return position;
}
int FramePointer::totalFrame() {
    return frameSet() && frames ? frames->getTime() : 0;
}
int FramePointer::keyCount() {
    return frameSet() && frames ? frames->frameCount() : 0;
}
int FramePointer::currentKeyframe(IndexedScriptTarget **out) {
    if (!frameSet() || !frames)
        return 0x80004005;
    int index = keyIndex();
    return frames->copyFrame(index, out);
}
int FramePointer::keyIndex() {
    return frameSet() && frames ? frames->findFrame(position) : 0;
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
unsigned framePointerCount;

__declspec(noinline) FramePointer::FramePointer(FrameSet *set, KeyframeCollection *collection)
    : kind(1), deferredRelease(0) {
    ++framePointerCount;
    setObject = static_cast<IUnknown *>(set);
    imageObject = nullptr;
    currentIndex = -1;
    position = 0;
    drawPosition = 0;
    offsetX = 0;
    offsetY = 0;
    frames = collection;
    if (frames)
        frames->retain();
    if (frameSet()) {
        frameSet()->retain();
        slot17(0);
    }
}

__forceinline FramePointer::~FramePointer() {
    --framePointerCount;
    if (frames)
        frames->release();
    if (frameSet())
        frameSet()->release();
}

int FramePointer::slot18() {
    return 0x80004005;
}
int FramePointer::slot20(float, float) {
    return 0;
}

unsigned __stdcall FramePointer::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}

void *FrameSet::create(const char *) {
    return new FramePointer(this, state->frames);
}
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
unsigned frameSetCount;

__declspec(noinline) FrameSet::FrameSet() : kind(1), deferredRelease(0) {
    ++frameSetCount;
    state = new FrameSetState;
    if (state) {
        state->name[0] = 0;
        state->frames = static_cast<KeyframeCollection *>(instance->slot34());
    }
    _InterlockedExchange8(&deferredRelease, 0);
    loaded = 0;
    active = 0;
}

static __forceinline void releaseCollection(KeyframeCollection **slot) {
    if (slot) {
        if (*slot)
            (*slot)->release();
        *slot = nullptr;
    }
}

__forceinline FrameSet::~FrameSet() {
    --frameSetCount;
    if (resourceCache)
        resourceCache->remove(this, true);
    if (state) {
        releaseCollection(&state->frames);
        delete state;
    }
}

int __cdecl loadGif(const char *data, int length, const char *path, IUnknown **out) {
    if (!out || !data || !path)
        return 0x80070057;
    if (resourceCache) {
        if (auto *cached = resourceCache->lookup(path)) {
            *out = cached;
            return 0;
        }
    }
    FrameSet *value = new FrameSet;
    if (!value)
        return 0x80004005;
    if (value->loadGifData(data, length, path) < 0) {
        value->release();
        return 0x80004005;
    }
    *out = value;
    return 0;
}

unsigned __stdcall FrameSet::release() {
    auto *queued = &deferredRelease;
    const char queuedState = *queued;
    _ReadWriteBarrier();
    if (queuedState == 1)
        return 0;

    auto *count = &references;
    const long live = *count;
    _ReadWriteBarrier();
    if (live == 1 && currentThreadId() != interactiveThread) {
        _InterlockedExchange8(queued, 1);
        instance->slot60(this);
        return 0;
    }

    long remaining = _InterlockedDecrement(count);
    if (remaining <= 0) {
        delete static_cast<CompositionReferenceBase *>(this);
        remaining = 0;
    }
    return remaining;
}

int FrameSet::slot18() {
    if (!state || !state->name[0])
        return 0x80004005;
    const bool wasEnabled = enabled;
    enabled = false;
    IUnknown *object = instance->getResource(state->name);
    enabled = wasEnabled;
    if (!object)
        return 0x80004005;
    void *result = nullptr;
    if (object->query(frameSetId, &result) < 0) {
        object->release();
        return 0x80004005;
    }
    auto *resource = static_cast<FrameSet *>(static_cast<IUnknown *>(result));
    FrameSetState *old = state;
    state = resource->state;
    resource->state = old;
    static_cast<FrameSet *>(static_cast<IUnknown *>(result))->release();
    object->release();
    return 0;
}

int FrameSet::slot17(int) {
    return 0;
}
int FrameSet::slot20(float, float) {
    return 0;
}
int FrameSet::slot23() {
    return 0;
}
int FrameSet::slot24(unsigned, unsigned, unsigned) {
    return 0x80004005;
}

// Nesting in other serialized records imposes no alignment on this header.
#pragma pack(push, 1)
struct FrameHeader { unsigned total; Id type; };
#pragma pack(pop)
static_assert(sizeof(FrameHeader) == 20, "outer serialized header");

int FrameSet::slot14(void *out, unsigned capacity) {
    constexpr unsigned headerSize = sizeof(FrameHeader);
    if (!state)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    if (capacity < headerSize)
        return 0x8007007a;
    auto *bytes = static_cast<unsigned char *>(out);
    if (capacity == headerSize) {
        auto *header = ::new(bytes) FrameHeader;
        header->type = frameResourceId;
        header->total = headerSize + sizeof(FrameSetState) + strlen(state->name) + 1;
        return 1;
    }
    // As in Sprite, callers first request the size and then supply a full buffer.
    memcpy(bytes + sizeof(unsigned), &frameSetId, sizeof(Id));
    FrameSetState *value = state;
    value->headerSize = 12;
    value->version = 1;
    value->nameSize = strlen(state->name) + 1;
    value->flags = 0;
    memcpy(bytes + headerSize, value, 12);
    strcpy_s(reinterpret_cast<char *>(bytes + headerSize + 12), sizeof(value->name), state->name);
    return 0;
}

} // namespace Composition
} // namespace AVS

struct _iobuf;
extern "C" void *__cdecl realloc(void *, unsigned);
extern "C" int *__cdecl _errno();
// Mirrors _CRTRESTRICT on both allocation results in corecrt_malloc.h.
extern "C" __declspec(restrict) void *__cdecl malloc(unsigned);
extern "C" __declspec(restrict) void *__cdecl calloc(unsigned, unsigned);
extern "C" int __cdecl fclose(_iobuf *);
extern "C" unsigned __cdecl fread(void *, unsigned, unsigned, _iobuf *);
extern "C" void *__cdecl memmove(void *, const void *, unsigned);
#pragma function(memmove)

namespace AVS {
namespace Composition {
namespace Gif {
// The caller supplies a valid byte buffer and a nonnegative request size.
// Widths and offsets below follow the x86 file and animation structures.
struct Decoder {
    unsigned mode;
    int reserved04, initialBits, clearCode, endCode, nextCode;
    int codeBits, codeLimit, previous, reserved24, stackSize, bitCount;
    unsigned long bits;
    unsigned remaining;
    _iobuf *stream;
    int (__cdecl *read)(File *, Byte *, int);
    unsigned reserved40;
    Byte block[256];
    Byte stack[4095], suffix[4096];
    int prefix[4096];
    unsigned reserved6144;
    bool gif89;
};
static_assert(sizeof(Decoder) == 0x614c, "decoder size");
struct Color { Byte red, green, blue; };
struct Palette {
    int size, bits;
    bool sorted;
    Byte *colors;
};
static_assert(sizeof(Palette) == 16, "GIF color map");
struct Descriptor {
    int left, top, width, height;
    Byte interlaced;
    Palette *palette;
};
struct Block {
    int size;
    Byte *bytes;
    int code;
};
struct Saved {
    Descriptor image;
    Byte *pixels;
    int blockCount;
    Block *blocks;
};
static_assert(sizeof(Saved) == 36, "saved GIF image");
struct File {
    int width, height, resolution, background;
    Byte aspect;
    Palette *palette;
    int imageCount;
    Descriptor image;
    Saved *images;
    int blockCount;
    Block *blocks;
    int error;
    Input *input;
    Decoder *decoder;
};
static_assert(sizeof(File) == 0x4c, "file size");

extern "C" __declspec(noinline) int __cdecl gifRead(File *file, Byte *out, int count) {
    Input *input = file->input;
    const Byte *end = input->bytes + input->length;
    if (input->cursor >= end)
        return -1;
    // A request may extend beyond the buffer. Compare x86 addresses
    // before advancing the cursor, and copy at most the bytes left.
    if (reinterpret_cast<unsigned>(input->cursor) + static_cast<unsigned>(count) >=
        reinterpret_cast<unsigned>(end))
        count = end - input->cursor;
    memmove(out, input->cursor, count);
    input->cursor += count;
    return count;
}

static __forceinline int readBytes(Decoder *decoder, File *file, Byte *out, int count) {
    return decoder->read ? decoder->read(file, out, count)
                         : static_cast<int>(fread(out, 1, count, decoder->stream));
}
static __forceinline int readBytes(File *file, Byte *out, int count) {
    return readBytes(file->decoder, file, out, count);
}
enum Record { Invalid, Screen, Image, Extension, Terminate };
extern "C" __declspec(noinline) int __fastcall gifRecord(File *file, Record *record) {
    if (!(file->decoder->mode & 8)) {
        file->error = 111;
        return 0;
    }
    Byte code;
    if (readBytes(file, &code, 1) != 1) {
        file->error = 102;
        return 0;
    }
    switch (code) {
    case '!': *record = Extension; break;
    case ',': *record = Image; break;
    case ';': *record = Terminate; break;
    default:
        file->error = 107;
        *record = Invalid;
        return 0;
    }
    return 1;
}

extern "C" __declspec(noinline) int __fastcall gifNextBlock(File *file, Byte **out) {
    Decoder *decoder = file->decoder;
    Byte size;
    if (readBytes(file, &size, 1) != 1) {
        file->error = 102;
        return 0;
    }
    if (size) {
        *out = decoder->block;
        (*out)[0] = size;
        if (readBytes(file, *out + 1, size) != size) {
            file->error = 102;
            return 0;
        }
    } else {
        *out = nullptr;
    }
    return 1;
}
static __forceinline int readExtension(File *file, int *label, Byte **out) {
    if (!(file->decoder->mode & 8)) {
        file->error = 111;
        return 0;
    }
    Byte code;
    if (readBytes(file, &code, 1) != 1) {
        file->error = 102;
        return 0;
    }
    *label = code;
    return gifNextBlock(file, out);
}

struct Control {
    int delay, transparentIndex;
};
static __forceinline bool parseControl(const Byte *block, Control *value) {
    if (block[0] != 4)
        return false;
    value->delay = (block[3] << 8) | block[2];
    value->transparentIndex = block[1] & 1 ? block[4] : -1;
    return true;
}

extern "C" __declspec(noinline) int __fastcall gifNextImage(Animation *animation) {
    if (!animation)
        return 0x80004005;
    for (int i = 0; i < 256; ++i) {
        Record record;
        if (!gifRecord(animation->file, &record))
            return 0x80004005;
        switch (record) {
        case Invalid:
        case Terminate: return 0x80004005;
        case Image: return 0;
        case Extension: {
            int label;
            if (!readExtension(animation->file, &label, &animation->extension))
                return 0x80004005;
            while (animation->extension) {
                Byte *block = animation->extension;
                Control control;
                if (label == 0xf9 && parseControl(block, &control)) {
                    animation->transparent = control.transparentIndex != -1;
                    animation->colorIndex = static_cast<Byte>(control.transparentIndex);
                    animation->transparency = control.transparentIndex;
                    animation->delay = static_cast<unsigned short>(control.delay);
                }
                if (gifNextBlock(animation->file, &animation->extension) != 1)
                    break;
            }
            break;
        }
        default: break;
        }
    }
    return 0x80004005;
}

static __forceinline void freePalette(Palette *palette) {
    if (palette) {
        free(palette->colors);
        free(palette);
    }
}
static __forceinline void releasePalette(Palette *&palette) {
    if (palette) {
        freePalette(palette);
        palette = nullptr;
    }
}
static __forceinline void releaseBlocks(int &count, Block *&blocks) {
    if (blocks) {
        for (Block *block = blocks; block < blocks + count; ++block)
            free(block->bytes);
        free(blocks);
        blocks = nullptr;
        count = 0;
    }
}

extern "C" __declspec(noinline) int __fastcall gifClose(File *file, int *error) {
    if (!file || !file->decoder)
        return 0;
    releasePalette(file->image.palette);
    releasePalette(file->palette);
    if (file->images) {
        for (Saved *image = file->images; image < file->images + file->imageCount; ++image) {
            releasePalette(image->image.palette);
            if (image->pixels)
                free(image->pixels);
            releaseBlocks(image->blockCount, image->blocks);
        }
        free(file->images);
        file->images = nullptr;
    }
    releaseBlocks(file->blockCount, file->blocks);
    if (!(file->decoder->mode & 8)) {
        if (error)
            *error = 111;
        free(file->decoder);
        free(file);
        return 0;
    }
    if (file->decoder->stream && fclose(file->decoder->stream) != 0) {
        if (error)
            *error = 110;
        free(file->decoder);
        free(file);
        return 0;
    }
    free(file->decoder);
    free(file);
    if (error)
        *error = 0;
    return 1;
}

static __forceinline int colorBits(int count) {
    int bits;
    for (bits = 1; bits <= 8; ++bits)
        if ((1 << bits) >= count)
            break;
    return bits;
}
template<bool copyColors>
Palette *__fastcall makePalette(int count, const Byte *colors) {
    if (count != (1 << colorBits(count)))
        return nullptr;
    auto *raw = static_cast<Byte *>(malloc(sizeof(Palette)));
    if (!raw)
        return nullptr;
    auto *palette = ::new(raw) Palette;
    palette->colors = static_cast<Byte *>(calloc(count, sizeof(Color)));
    if (!palette->colors) {
        free(palette);
        return nullptr;
    }
    palette->size = count;
    palette->bits = colorBits(count);
    palette->sorted = false;
    if (copyColors && colors)
        memmove(palette->colors, colors, count * sizeof(Color));
    return palette;
}

template __declspec(noinline) Palette *__fastcall makePalette<true>(int, const Byte *);

extern "C" __declspec(noinline) int __fastcall gifCodeBlock(File *file, Byte **out) {
    Decoder *decoder = file->decoder;
    Byte size;
    if (readBytes(file, &size, 1) != 1) {
        file->error = 102;
        return 0;
    }
    if (size) {
        decoder->block[0] = size;
        Decoder *current = file->decoder;
        *out = decoder->block;
        if (readBytes(current, file, *out + 1, size) != size) {
            file->error = 102;
            return 0;
        }
    } else {
        *out = nullptr;
        decoder->block[0] = 0;
        decoder->remaining = 0;
    }
    return 1;
}

extern "C" int __fastcall gifReadDescriptor(File *);
static __forceinline Saved *growImages(Saved *images, unsigned count) {
    if (count >= 0x10000 && ~0u / count < sizeof(Saved)) {
        *_errno() = 12;
        return nullptr;
    }
    if (!count)
        return nullptr;
    return static_cast<Saved *>(realloc(images, count * sizeof(Saved)));
}
extern "C" __declspec(noinline) int __fastcall gifImageDescriptor(File *file) {
    if (!(file->decoder->mode & 8)) {
        file->error = 111;
        return 0;
    }
    if (!gifReadDescriptor(file))
        return 0;
    if (file->images) {
        auto *images = growImages(file->images, static_cast<unsigned>(file->imageCount) + 1);
        if (!images) {
            file->error = 109;
            return 0;
        }
        file->images = images;
    } else {
        file->images = static_cast<Saved *>(malloc(sizeof(Saved)));
        if (!file->images) {
            file->error = 109;
            return 0;
        }
    }
    Saved *saved = &file->images[file->imageCount];
    saved->image = file->image;
    if (auto *map = file->image.palette) {
        saved->image.palette = makePalette<true>(map->size, map->colors);
        if (!saved->image.palette) {
            file->error = 109;
            return 0;
        }
    }
    saved->pixels = nullptr;
    saved->blockCount = 0;
    saved->blocks = nullptr;
    ++file->imageCount;
    return 1;
}
} // namespace Gif
} // namespace Composition
} // namespace AVS

extern "C" int __cdecl strncmp(const char *, const char *, unsigned);
namespace AVS {
namespace Composition {
namespace Gif {
static __forceinline bool readWord(File *file, int *out) {
    Byte pair[2];
    if (readBytes(file, pair, 2) != 2)
        return false;
    *out = (pair[1] << 8) | pair[0];
    return true;
}

extern "C" __declspec(noinline) int __fastcall gifScreen(File *file) {
    if (!(file->decoder->mode & 8)) {
        file->error = 111;
        return 0;
    }
    if (!readWord(file, &file->width) || !readWord(file, &file->height)) {
        file->error = 102;
        return 0;
    }
    Byte fields[3];
    if (readBytes(file, fields, 3) != 3) {
        file->error = 102;
        freePalette(file->palette);
        file->palette = nullptr;
        return 0;
    }
    file->resolution = ((fields[0] >> 4) & 7) + 1;
    bool sorted = (fields[0] & 8) != 0;
    file->background = fields[1];
    file->aspect = fields[2];
    int bits = (fields[0] & 7) + 1;
    if (fields[0] & 0x80) {
        auto *palette = makePalette<false>(1 << bits, nullptr);
        file->palette = palette;
        if (!palette) {
            file->error = 109;
            return 0;
        }
        file->palette->sorted = sorted;
        for (int i = 0; i < file->palette->size; ++i) {
            if (readBytes(file, fields, 3) != 3) {
                freePalette(file->palette);
                file->palette = nullptr;
                file->error = 102;
                return 0;
            }
            file->palette->colors[3 * i] = fields[0];
            file->palette->colors[3 * i + 1] = fields[1];
            file->palette->colors[3 * i + 2] = fields[2];
        }
    } else {
        file->palette = nullptr;
    }
    return 1;
}


extern "C" const char gifVersion[] = "GIFVER";
extern "C" volatile long gifCount = 0;
static __forceinline File *openInput(Input *input, int *error) {
    auto *storage = static_cast<Byte *>(malloc(sizeof(File)));
    if (!storage) {
        if (error)
            *error = 109;
        return nullptr;
    }
    File *file = ::new(storage) File;
    memset(file, 0, sizeof(File));
    auto *data = static_cast<Byte *>(calloc(1, sizeof(Decoder)));
    if (!data) {
        if (error)
            *error = 109;
        free(file);
        return nullptr;
    }
    auto *decoder = ::new(data) Decoder;
    memset(decoder, 0, sizeof(Decoder));
    file->decoder = decoder;
    decoder->mode = 8;
    decoder->read = gifRead;
    file->input = input;
    struct { char signature[6]; char terminator; } header;
    if (gifRead(file, reinterpret_cast<Byte *>(header.signature), 6) != 6) {
        if (error)
            *error = 102;
        free(decoder);
        free(file);
        return nullptr;
    }
    header.terminator = 0;
    if (strncmp(gifVersion, header.signature, 3) != 0) {
        if (error)
            *error = 103;
        free(decoder);
        free(file);
        return nullptr;
    }
    if (!gifScreen(file)) {
        free(decoder);
        free(file);
        if (error)
            *error = 104;
        return nullptr;
    }
    const bool gif89 = header.signature[3] == '9';
    file->error = 0;
    decoder->gif89 = gif89;
    return file;
}

// The mapped callers pass a complete GIF89a record. After the signature
// check the original assumes allocation and screen decoding succeed.
extern "C" __declspec(noinline) Animation *__fastcall gifOpen(const Byte *bytes, unsigned length) {
    if (!bytes || memcmp(bytes, "GIF89a", 6))
        return nullptr;
    auto *animation = new Animation;
    memset(animation, 0, sizeof(Animation));
    animation->size = sizeof(Animation);
    animation->bytes = bytes;
    animation->current = bytes;
    animation->input.length = length;
    animation->input.bytes = bytes;
    animation->input.cursor = bytes;
    animation->error = 0;
    animation->file = openInput(&animation->input, &animation->error);
    animation->transparency = -1;
    animation->colorIndex = 255;
    animation->transparent = 0;
    animation->width = static_cast<unsigned short>(animation->file->width);
    animation->height = static_cast<unsigned short>(animation->file->height);
    _InterlockedIncrement(&gifCount);
    gifNextImage(animation);
    return animation;
}
} // namespace Gif
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
namespace Gif {
// The first byte counts remaining bytes. After taking the first code byte,
// block[1] becomes the index of the next unread byte.
static __forceinline int bufferedInput(File *file, Byte *buffer, Byte *out) {
    if (buffer[0] == 0) {
        if (readBytes(file, buffer, 1) != 1) {
            file->error = 102;
            return 0;
        }
        if (buffer[0] == 0) {
            file->error = 112;
            return 0;
        }
        if (readBytes(file, buffer + 1, buffer[0]) != buffer[0]) {
            file->error = 102;
            return 0;
        }
        *out = buffer[1];
        buffer[1] = 2;
        --buffer[0];
    } else {
        const Byte index = buffer[1];
        *out = buffer[index];
        buffer[1] = index + 1;
        --buffer[0];
    }
    return 1;
}

extern "C" const unsigned short gifCodeMasks[] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255, 511, 1023, 2047, 4095
};
// The sole caller at 0x1ed6 passes the address of its local code word.
extern "C" __declspec(noinline) int __cdecl gifReadCode(File *file, int *code) {
    Decoder *state = file->decoder;
    if (state->codeBits > 12) {
        file->error = 112;
        return 0;
    }
    for (;;) {
        const int available = state->bitCount;
        const int width = state->codeBits;
        if (available >= width) {
            const int value = state->bits & gifCodeMasks[width];
            state->bitCount = available - width;
            *code = value;
            state->bits >>= width;
            if (state->nextCode < 4097 && ++state->nextCode > state->codeLimit && width < 12) {
                state->codeLimit <<= 1;
                state->codeBits = width + 1;
            }
            return 1;
        }
        Byte byte;
        if (!bufferedInput(file, state->block, &byte))
            return 0;
        state->bits |= static_cast<unsigned>(byte) << state->bitCount;
        state->bitCount += 8;
    }
}
} // namespace Gif
} // namespace Composition
} // namespace AVS
namespace AVS {
namespace Composition {
namespace Gif {
static __forceinline int firstByte(const int *prefix, int code, int clear) {
    int i = 0;
    while (code > clear && i++ <= 4095) {
        if (code > 4095)
            return 4098;
        code = prefix[code];
    }
    return code;
}

// Input is a valid GIF LZW stream. The suffix and stack offsets are
// those loaded at 0x1e7e and 0x1eb0, the prefix table starts at +0x2144.
extern "C" __declspec(noinline) int __cdecl gifDecompressLine(File *file, Byte *line, int length) {
    int i = 0, current, key;
    Decoder *state = file->decoder;
    int top = state->stackSize;
    const int &nextCode = state->nextCode;
    int *prefix = state->prefix;
    Byte *stack = state->stack, *suffix = state->suffix;
    int end = state->endCode, clear = state->clearCode, last = state->previous;
    if (top > 4095)
        return 0;
    while (top != 0 && i < length)
        line[i++] = stack[--top];
    while (i < length) {
        if (!gifReadCode(file, &current))
            return 0;
        if (current == end) {
            file->error = 113;
            return 0;
        }
        if (current == clear) {
            for (int j = 0; j <= 4095; ++j)
                prefix[j] = 4098;
            state->nextCode = state->endCode + 1;
            state->codeBits = state->initialBits + 1;
            state->codeLimit = 1 << state->codeBits;
            last = state->previous = 4098;
        } else {
            if (current < clear) {
                line[i++] = static_cast<Byte>(current);
            } else {
                if (prefix[current] == 4098) {
                    key = last;
                    if (current == nextCode - 2) {
                        suffix[nextCode - 2] = stack[top++] =
                            static_cast<Byte>(firstByte(prefix, last, clear));
                    } else {
                        suffix[nextCode - 2] = stack[top++] =
                            static_cast<Byte>(firstByte(prefix, current, clear));
                    }
                } else {
                    key = current;
                }
                while (top < 4095 && key > clear && key <= 4095) {
                    stack[top++] = suffix[key];
                    key = prefix[key];
                }
                if (top >= 4095 || key > 4095) {
                    file->error = 112;
                    return 0;
                }
                stack[top++] = static_cast<Byte>(key);
                while (top != 0 && i < length)
                    line[i++] = stack[--top];
            }
            if (last != 4098 && nextCode - 2 < 4096 &&
                prefix[nextCode - 2] == 4098) {
                prefix[nextCode - 2] = last;
                if (current == nextCode - 2)
                    suffix[nextCode - 2] = static_cast<Byte>(firstByte(prefix, last, clear));
                else
                    suffix[nextCode - 2] = static_cast<Byte>(firstByte(prefix, current, clear));
            }
            last = current;
        }
    }
    state->stackSize = top;
    state->previous = last;
    return 1;
}

extern "C" __declspec(noinline) int __cdecl gifReadLine(File *file, Byte *line, int length) {
    Decoder *state = file->decoder;
    if (!(state->mode & 8)) {
        file->error = 111;
        return 0;
    }
    if (!length)
        length = file->image.width;
    state->remaining -= length;
    if (state->remaining > 0xffff0000u) {
        file->error = 108;
        return 0;
    }
    if (gifDecompressLine(file, line, length) != 1)
        return 0;
    if (!state->remaining) {
        Byte *block;
        do {
            if (!gifCodeBlock(file, &block))
                return 0;
        } while (block);
    }
    return 1;
}
} // namespace Gif
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
namespace Gif {
extern "C" const unsigned gifSteps[] = {8, 8, 4, 2};
extern "C" const unsigned gifOffsets[] = {0, 4, 2, 1};
static __forceinline Byte *allocateLine(unsigned width) {
    ++cacheNameCount;
    if (allocator)
        return static_cast<Byte *>(allocator->allocate(width));
    if (void *line = malloc(width))
        return static_cast<Byte *>(line);
    throw std::bad_alloc();
}
static __forceinline void renderLine(Byte *dest, const Byte *line, unsigned width,
                                     const Palette *map, const Animation *gif) {
    for (unsigned i = 0; i < width; ++i) {
        dest[4*i] = map->colors[3*line[i]+2];
        dest[4*i+1] = map->colors[3*line[i]+1];
        dest[4*i+2] = map->colors[3*line[i]];
        dest[4*i+3] = gif->transparency == line[i] ? 0 : 255;
    }
}
// 0xd7bc skips a complete image. 0xdb47 supplies a full output buffer.
// The interlaced path adds the left offset in bytes. Valid inputs must
// supply every scanline and palette entry and fit the destination.
extern "C" __declspec(noinline) int __cdecl gifDecode(Animation *gif, Byte *dest, Byte skip) {
    if (!gif)
        return 0x80004005;
    if (!skip && !dest)
        return 0x80070057;
    if (!gifImageDescriptor(gif->file))
        return 0x80004005;
    if (skip == 1) {
        while (*gif->input.cursor)
            gif->input.cursor += *gif->input.cursor + 1;
        ++gif->input.cursor;
        return 0;
    }
    Descriptor &image = gif->file->image;
    unsigned width = image.width, height = image.height;
    auto *line = allocateLine(width);
    gif->left = static_cast<unsigned short>(image.left);
    gif->top = static_cast<unsigned short>(image.top);
    gif->frameWidth = static_cast<unsigned short>(image.width);
    gif->frameHeight = static_cast<unsigned short>(image.height);
    Palette *map = image.palette;
    if (!map)
        map = gif->file->palette;
    if (image.interlaced == 1) {
        unsigned top = image.top, left = image.left;
        for (unsigned pass = 0; pass < 4; ++pass) {
            for (unsigned y = top + gifOffsets[pass]; y < top + height; y += gifSteps[pass]) {
                gifReadLine(gif->file, line, width);
                renderLine(dest + 4 * (y * gif->width) + left, line, width, map, gif);
            }
        }
    } else {
        for (unsigned y = 0; y < height; ++y) {
            gifReadLine(gif->file, line, width);
            renderLine(dest + 4 * (y * gif->width), line, width, map, gif);
        }
    }
    if (line) {
        --cacheNameCount;
        if (allocator)
            allocator->deallocate(line);
        else
            free(line);
    }
    return 0;
}
} // namespace Gif
} // namespace Composition
} // namespace AVS
