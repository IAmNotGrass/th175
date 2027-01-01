#pragma once

struct Id
{
    unsigned words[4];
};
// Keep the abstract base table for the x86 ABI model.
struct IUnknown
{
    virtual int __stdcall query(const Id &, void **) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
namespace AVS
{
namespace DynamicShape
{

using Unknown = ::IUnknown;
struct Allocator : Unknown
{
    virtual void *allocate(unsigned) = 0;
    virtual void reserved4() = 0;
    virtual void deallocate(void *) noexcept = 0;
};
struct Registry : Unknown
{
    virtual void add(void *) = 0;
    virtual void remove(void *) = 0;
};
struct Logger : Unknown
{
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
class Trail;
struct __declspec(novtable) IDynamicShapeAPI : ::IUnknown
{
    virtual Trail *create(int, float, Unknown *) = 0;
    virtual ~IDynamicShapeAPI()
    {
    }
};
class DynamicShapeAPI : public IDynamicShapeAPI
{
  public:
    DynamicShapeAPI();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    Trail *create(int, float, Unknown *) override;
    ~DynamicShapeAPI() override
    {
    }
    long references;
};
using Api = DynamicShapeAPI;
using Vm = void *;
using Callback = int(__cdecl *)(Vm);
using ReleaseHook = int(__cdecl *)(Unknown *, int);
struct ScriptObject
{
    unsigned type;
    void *value;
};
struct GameApp : Unknown
{
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void reserved7() = 0;
    virtual int window() = 0;
    virtual int device() = 0;
};
// Unknown VM slots retain their observed x86 byte offsets.
struct ScriptService : Unknown
{
    virtual void reserved3() = 0;
    virtual Vm vm() = 0;
    void *reserved004[25];
    void(__cdecl *pop)(Vm, int);
    void *reserved06c;
    void(__cdecl *remove)(Vm, int);
    int(__cdecl *top)(Vm);
    void *reserved078[8];
    void(__cdecl *closure)(Vm, Callback, unsigned);
    void *reserved09c[4];
    void(__cdecl *pushString)(Vm, const char *, int);
    void *reserved0b0;
    void(__cdecl *pushInteger)(Vm, int);
    void *reserved0b8[12];
    int(__cdecl *getString)(Vm, int, const char **);
    int(__cdecl *integer)(Vm, int, int *);
    int(__cdecl *getFloat)(Vm, int, float *);
    void *reserved0f4[4];
    int(__cdecl *setTypeTag)(Vm, int, void *);
    void *reserved108;
    void(__cdecl *releaseHook)(Vm, int, ReleaseHook);
    void *reserved110[6];
    int(__cdecl *setInstance)(Vm, int, void *);
    int(__cdecl *getInstance)(Vm, int, void **, void *);
    void *reserved130;
    void(__cdecl *newTable)(Vm, int);
    int(__cdecl *newInstance)(Vm, int);
    void *reserved13c[8];
    void(__cdecl *pushRoot)(Vm);
    void *reserved160[4];
    int(__cdecl *newSlot)(Vm, int, int);
    void *reserved174[26];
    int(__cdecl *error)(Vm, const char *);
    void *reserved1e0[3];
    int(__cdecl *getStackObject)(Vm, int, ScriptObject *);
    void(__cdecl *pushObject)(Vm, ScriptObject);
    void(__cdecl *addRef)(Vm, ScriptObject *);
};
struct Constants
{
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
    alignas(4) char module[13];
    alignas(4) char format[7];
    alignas(4) char noGameApp[25];
    alignas(4) char module2[13];
    alignas(4) char format2[7];
    alignas(4) char noComposition[24];
    alignas(4) char noGraphics[21];
    alignas(4) char noPlotter[28];
    alignas(4) char allocationError[40];
    alignas(4) char noScript[20];
    alignas(4) char initError[31];
    alignas(4) char ready[13];
    alignas(4) char refError[44];
    alignas(4) char stopped[10];
    Id logId, allocId, registryId, graphicsId, scriptId, windowId, compositionId, plotterId, apiId;
    Id trailId, textureId, resourceId;
    alignas(4) char createName[27];
    alignas(4) char createError[83];
    alignas(4) char pushName[5];
    alignas(4) char resetName[6];
};
extern const Constants labels;
struct Services
{
    GameApp *gameApp;
    ScriptService *scriptService;
    Unknown *graphicsService;
    Registry *registryService;
    Unknown *plotterService;
};
struct Remaining
{
    Allocator *allocatorService;
    int screenWidth;
    int screenHeight;
    Unknown *compositionService;
    Logger *logService;
    ScriptObject scriptValue;
    void *scriptTypeTag;
};
extern Services services;
extern Api *apiInstance;
extern Remaining remaining;
extern "C"
{
    void *__cdecl malloc(unsigned);
    int __cdecl createTrail(Vm);
    int __cdecl push(Vm);
    int __cdecl reset(Vm);
    int __cdecl releaseTrail(Unknown *, int);
}
} // namespace DynamicShape
} // namespace AVS
namespace avs = AVS::DynamicShape;
