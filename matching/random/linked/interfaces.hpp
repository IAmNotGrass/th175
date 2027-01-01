#pragma once

struct Id { unsigned words[4]; };
// Allow the abstract base table here. Suppressing it changes CRT object order.
struct IUnknown {
    virtual int __stdcall query(const Id&, void**) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
namespace AVS { namespace Random {

using Unknown = ::IUnknown;
struct Allocator : Unknown {
    virtual void* allocate(unsigned) = 0;
    virtual void reserved4() = 0;
    virtual void deallocate(void*) noexcept = 0;
};
struct Registry : Unknown {
    virtual void add(void*) = 0;
    virtual void remove(void*) = 0;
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
    virtual void error(const char*, ...) = 0;
    virtual void warn(const char*, ...) = 0;
    virtual void info(const char*, ...) = 0;
};
struct IGenerator;
using Generator = IGenerator;
struct __declspec(novtable) IRandomAPI : Unknown {
    virtual Generator* create(unsigned) = 0;
    virtual ~IRandomAPI() {}
};
class RandomAPI : public IRandomAPI {
public:
    RandomAPI();
    int __stdcall query(const Id&, void**) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    Generator* create(unsigned) override;
    ~RandomAPI() override {}
    long references;
};
using Api = RandomAPI;
static_assert(sizeof(Api) == 8, "32-bit API header");

struct __declspec(novtable) IGenerator : Unknown {
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int seed(unsigned) = 0;
    virtual unsigned next() = 0;
    virtual ~IGenerator() {}
    long references;
};
struct MtEngine {
    void seed(unsigned);
    unsigned generate();
    unsigned index;
    unsigned state[1248];
    unsigned mask;
};
class GeneratorMT19937 : public Generator {
public:
    GeneratorMT19937();
    ~GeneratorMT19937() override {}
    int __stdcall query(const Id&, void**) override;
    int seed(unsigned) override;
    unsigned next() override;
    MtEngine engine;
};
class GeneratorStd : public Generator {
public:
    GeneratorStd();
    ~GeneratorStd() override {}
    int __stdcall query(const Id&, void**) override;
    int seed(unsigned) override;
    unsigned next() override;
    unsigned state;
};
using Mt = GeneratorMT19937;
using Lcg = GeneratorStd;
static_assert(sizeof(Mt) == 0x1390 && sizeof(Lcg) == 12, "sized delete operands");

// The host exposes virtual methods followed by a table of cdecl callbacks.
using Vm = void*;
using Callback = int (__cdecl *)(Vm);
struct ScriptObject { unsigned type, value; };
struct ScriptService : Unknown {
    virtual void reserved3() = 0;
    virtual Vm vm() = 0;
    void* reserved004[25];
    void (__cdecl *pop)(Vm, int);  // 0x068
    void* reserved06c[1];
    void (__cdecl *remove)(Vm, int);  // 0x070
    int (__cdecl *top)(Vm);  // 0x074
    void* reserved078[8];
    void (__cdecl *closure)(Vm, Callback, unsigned);  // 0x098
    void* reserved09c[4];
    void (__cdecl *pushString)(Vm, const char*, int);  // 0x0ac
    void* reserved0b0[1];
    void (__cdecl *pushInteger)(Vm, unsigned);  // 0x0b4
    void* reserved0b8[13];
    int (__cdecl *integer)(Vm, int, unsigned*);  // 0x0ec
    void* reserved0f0[7];
    void (__cdecl *releaseHook)(Vm, int, Callback);  // 0x10c
    void* reserved110[6];
    int (__cdecl *setInstance)(Vm, int, Generator*);  // 0x128
    int (__cdecl *getInstance)(Vm, int, Generator**, void*);  // 0x12c
    void* reserved130[1];
    int (__cdecl *newClass)(Vm, int);  // 0x134
    int (__cdecl *newInstance)(Vm, int);  // 0x138
    void* reserved13c[8];
    void (__cdecl *pushRoot)(Vm);  // 0x15c
    void* reserved160[1];
    void (__cdecl *pushConstants)(Vm);  // 0x164
    void* reserved168[2];
    int (__cdecl *newSlot)(Vm, int, int);  // 0x170
    void* reserved174[4];
    int (__cdecl *set)(Vm, int);  // 0x184
    void* reserved188[21];
    int (__cdecl *error)(Vm, const char*);  // 0x1dc
    void* reserved1e0[3];
    int (__cdecl *getObject)(Vm, int, ScriptObject*);  // 0x1ec
    void (__cdecl *pushObject)(Vm, ScriptObject);  // 0x1f0
    void (__cdecl *addRef)(Vm, ScriptObject*);  // 0x1f4
};
static_assert(sizeof(ScriptService) == 0x1f8, "script API layout");

// Fields follow the observed order. The linker chooses all addresses.
struct Constants {
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
    alignas(4) char module[11];
    alignas(4) char format[12];  // Next message begins at an 8-byte boundary.
    alignas(4) char allocationError[34];
    alignas(4) char noScript[20];
    alignas(4) char initError[31];
    alignas(4) char ready[13];
    alignas(4) char refError[38];
    alignas(4) char stopped[10];
    Id logId;
    Id allocId;
    Id registryId;
    Id scriptId;
    Id mtId;
    Id lcgId;
    Id apiId;
    alignas(4) char creatorName[25];
    alignas(4) char standardName[21];
    alignas(4) char mtName[32];  // Same alignment for the long usage string.
    alignas(4) char constructorError[75];
    alignas(4) char seedName[6];
    alignas(4) char nextName[5];
    alignas(4) char callName[6];
    alignas(4) char seedError[17];
    alignas(4) char nextError[17];
};
static_assert(sizeof(Constants) == 552, "constant block layout");

struct Services {
    Registry* registry;
    Allocator* allocator;
    Logger* logService;
    ScriptObject scriptClass;
};
extern const Constants labels;
extern Services services;
extern ScriptService* script;
extern Api* instance;
extern "C" {
void* __cdecl malloc(unsigned);
int __cdecl bindScript();
}

} } // namespace AVS::Random
namespace avs = AVS::Random;
