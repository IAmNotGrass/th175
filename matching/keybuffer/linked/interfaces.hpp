#pragma once

struct Id { unsigned words[4]; };
// Allow the abstract base table here. Suppressing it changes CRT object order.
struct IUnknown {
    virtual int __stdcall query(const Id&, void**) = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
};
namespace AVS { namespace KeyBuffer {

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
struct __declspec(novtable) IKeyBufferAPI : ::IUnknown {
    virtual int clear() = 0;
    virtual char get() = 0;
    virtual int push(char) = 0;
    virtual int getKey() = 0;
    virtual ~IKeyBufferAPI() {}
};
class KeyBufferAPI : public IKeyBufferAPI {
public:
    KeyBufferAPI();
    int __stdcall query(const Id&, void**) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int clear() override;
    char get() override;
    int push(char) override;
    int getKey() override;
    ~KeyBufferAPI() override {}
    long references;
};
using Api = KeyBufferAPI;
// Two 256-slot rings. The event write index is a separate global.
struct Buffers {
    unsigned read;
    char bytes[256];
    unsigned write;
    unsigned keyRead;
    unsigned keys[256];
};
extern "C" long __stdcall windowProc(void*, unsigned, unsigned, long);

static_assert(sizeof(Api) == 8 && sizeof(Buffers) == 0x50c, "x86 only");

struct WindowService : Unknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual void* handle() = 0;
};
using Vm = void*;
using Callback = int (__cdecl *)(Vm);
struct ScriptService : Unknown {
    virtual void reserved3() = 0;
    virtual Vm vm() = 0;
    void* reserved004[25];
    void (__cdecl *pop)(Vm, int);
    void* reserved06c[2];
    int (__cdecl *top)(Vm);
    void* reserved078[8];
    void (__cdecl *closure)(Vm, Callback, unsigned);
    void* reserved09c[4];
    void (__cdecl *pushString)(Vm, const char*, int);
    void* reserved0b0;
    void (__cdecl *pushInteger)(Vm, unsigned);
    void* reserved0b8[41];
    void (__cdecl *pushRoot)(Vm);
    void* reserved160[4];
    int (__cdecl *newSlot)(Vm, int, int);
    void* reserved174[26];
    int (__cdecl *error)(Vm, const char*);
};
static_assert(sizeof(ScriptService) == 0x1e0, "script API layout");

struct Constants {
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
    alignas(4) char module[14];
    alignas(4) char format[7];
    alignas(4) char allocationError[40];
    alignas(4) char noScript[20];
    alignas(4) char initError[36];
    alignas(4) char ready[13];
    alignas(4) char refError[41];
    alignas(4) char stopped[10];
    Id logId, allocId, registryId, scriptId, windowId, apiId;
    alignas(4) char flushName[17];
    alignas(4) char getCharName[19];
    alignas(4) char enableImeName[24];
    alignas(4) char getEventName[20];
    alignas(4) char flushError[48];
    alignas(4) char getCharError[50];
    alignas(4) char getEventError[51];
};
static_assert(sizeof(Constants) == 560, "constant layout");

struct Services {
    ScriptService* script;
    Registry* registry;
    Allocator* allocator;
};
extern Api* instance;
extern Logger* logService;
extern Buffers buffers;
extern unsigned keyWrite;
extern long previousProc;
extern const Constants labels;
extern Services services;
extern "C" {
void* __cdecl malloc(unsigned);
int __cdecl bindScript();
}
} } // namespace AVS::KeyBuffer
namespace avs = AVS::KeyBuffer;
