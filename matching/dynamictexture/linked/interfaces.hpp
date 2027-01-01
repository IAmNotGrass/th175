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
namespace DynamicTexture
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
class Ripple;
struct __declspec(novtable) IDynamicTextureAPI : ::IUnknown
{
    virtual Ripple *create(int, int) = 0;
    virtual ~IDynamicTextureAPI()
    {
    }
};
class DynamicTextureAPI : public IDynamicTextureAPI
{
  public:
    DynamicTextureAPI();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    Ripple *create(int, int) override;
    ~DynamicTextureAPI() override
    {
    }
    long references;
};
using Api = DynamicTextureAPI;
using Vm = void *;
using Callback = int(__cdecl *)(Vm);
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
    virtual int windowWidth() = 0;
    virtual int windowHeight() = 0;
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
    void *reserved0f0[5];
    int(__cdecl *setTypeTag)(Vm, int, void *);
    void *reserved108;
    void(__cdecl *releaseHook)(Vm, int, Callback);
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
struct Plotter;
struct Services
{
    ScriptService *script;
    Unknown *graphics;
    Registry *registry;
    Plotter *plotter;
};
extern Api *instance;
extern Allocator *memoryService;
extern int screenWidth;
struct Application
{
    GameApp *gameApp;
    int screenHeight;
    Unknown *composition;
    Logger *logService;
    ScriptObject scriptClass;
    void *rippleTag;
};
extern unsigned __int64 allocationCount;
struct Constants
{
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
    alignas(4) char module[15];
    alignas(4) char format[7];
    alignas(4) char noGameApp[25];
    alignas(4) char module2[15];
    alignas(4) char format2[7];
    alignas(4) char noComposition[24];
    alignas(4) char noGraphics[21];
    alignas(4) char noPlotter[28];
    alignas(4) char allocationError[42];
    alignas(4) char noScript[20];
    alignas(4) char initError[31];
    alignas(4) char ready[13];
    alignas(4) char refError[46];
    alignas(4) char stopped[10];
    Id logId, allocId, registryId, graphicsId, scriptId, windowId, compositionId, plotterId, apiId;
    alignas(4) char typeName[28];
    Id rippleId, textureId, imageId, resourceId;
    alignas(4) char createName[30];
    alignas(4) char createError[76];
    alignas(4) char getName[5];
    alignas(4) char stepName[5];
    alignas(4) char widthName[6];
    alignas(4) char heightName[7];
    alignas(4) char tallName[5];
    alignas(4) char indexPrefix[12];
    alignas(4) char indexSuffix[16];
};
extern const Constants labels;
extern Services services;
extern Application app;
int __cdecl getCallback(Vm);
extern "C"
{
    void *__cdecl malloc(unsigned);
    int __cdecl constructCallback(Vm);
    int __cdecl stepCallback(Vm);
}
} // namespace DynamicTexture
} // namespace AVS
namespace avs = AVS::DynamicTexture;
