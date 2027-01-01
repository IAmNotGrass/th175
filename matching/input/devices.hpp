#pragma once
#ifdef AVS_INPUT_LINK
#define INPUT_API(result, slot, entry, args) __declspec(dllimport) result __stdcall entry args
#define INPUT_LABEL(name) labels.name
#define inputTime timeGetTime
#define xinputGetState XInputGetState
#define xinputSetState XInputSetState
#define xinputEnable XInputEnable
#define callWindowProc CallWindowProcA
#else
#define INPUT_API(result, slot, entry, args) result(__stdcall *slot) args
#define INPUT_LABEL(name) name
#endif
namespace AVS {
namespace GameInput {

// Slot order follows the native device tables. Unused signatures remain provisional.
struct __declspec(novtable) IDevice : IUnknown {
    virtual int readState(void *) = 0;
    // A pressed predicate and a state value are distinct; do not assume that their mappings coincide.
    virtual bool pressed(unsigned char) = 0;
    virtual unsigned short keyState(unsigned char) = 0;
    virtual bool enable(bool) = 0;
    virtual int poll() = 0;
    virtual unsigned char firstKey() = 0;
    virtual int read(void *, unsigned) = 0;
    virtual int vibrate(int, int) = 0;
    virtual ~IDevice() {}
    virtual int unsupported(int) = 0;
};
extern int deviceCount;
extern IDevice *devices[256];
extern "C" INPUT_API(unsigned, inputTime, timeGetTime, ());

struct __declspec(novtable) IMapper : IUnknown {
    virtual int add(unsigned char, unsigned short) = 0;
    virtual int remove(unsigned char, unsigned short) = 0;
    virtual short read(unsigned char) = 0;
    virtual unsigned short pressed(unsigned char) = 0;
    virtual short last() = 0;
    virtual void clear() = 0;
    virtual void removeAll(unsigned char) = 0;
    virtual int unused10(int) = 0;
    virtual int unused11(int) = 0;
    virtual ~IMapper() {}
};
struct IDeviceManager : IUnknown {
    virtual int count() = 0;
    virtual int read(short, void *, unsigned) = 0;
    virtual unsigned short firstKey(short) = 0;
    virtual bool pressed(unsigned short) = 0;
    virtual int vibrate(short, int, int, unsigned) = 0;
};
} // namespace GameInput
} // namespace AVS

class InputMapper : public AVS::GameInput::IMapper {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int add(unsigned char, unsigned short) override;
    int remove(unsigned char, unsigned short) override;
    short read(unsigned char) override;
    unsigned short pressed(unsigned char) override;
    short last() override;
    void clear() override;
    void removeAll(unsigned char) override;
    int unused10(int) override {
        return 0x80004005;
    }
    int unused11(int) override {
        return 0x80004005;
    }
    InputMapper();
    ~InputMapper() override;
    long references;
    unsigned short keys[256][16];
    unsigned char counts[256];
    unsigned short deviceReferences[256];
    unsigned short lastKey;
};
static_assert(sizeof(InputMapper) == 0x230c, "input mapper");

namespace AVS {
namespace GameInput {
struct State {
    unsigned short buttons, pad;
    int lx, ly, oldLx, oldLy, rx, oldRx, ry, oldRy;
    int tx, oldTx, ty, oldTy;
    int markers[4];
    char name[256];
};
static_assert(sizeof(State) == 0x144, "state size");

class Keyboard : public IDevice {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    long references;
    bool enabled;
    int readState(void *) override;
    bool pressed(unsigned char) override;
    unsigned short keyState(unsigned char) override;
    bool enable(bool) override;
    int poll() override;
    unsigned char firstKey() override;
    int read(void *, unsigned) override;
    int vibrate(int, int) override;
    int unsupported(int) override {
        return 0x80004005;
    }
    Keyboard();
    ~Keyboard() override;
};
class XInput : public IDevice {
  public:
    long references;
    State state;
    int index;
    bool enabled, initialized;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int readState(void *) override;
    bool pressed(unsigned char) override;
    unsigned short keyState(unsigned char) override;
    bool enable(bool) override;
    int poll() override;
    unsigned char firstKey() override;
    int read(void *, unsigned) override;
    int vibrate(int, int) override;
    int unsupported(int) override {
        return 0x80004005;
    }
    __declspec(noinline) explicit XInput(int);
    ~XInput() override;
};
static_assert(sizeof(XInput) == 0x154, "xinput size");
struct KeyName {
    const char *text;
    int length;
};

} // namespace GameInput
} // namespace AVS
