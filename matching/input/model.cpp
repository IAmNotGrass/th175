extern "C" void _ReadWriteBarrier();
#pragma intrinsic(_ReadWriteBarrier)
#ifdef AVS_INPUT_LINK
#define AVS_MESSAGES_HEADER "constants.hpp"
#endif
#include "avs_abi.hpp"
#include "joystick.hpp"
#include "devices.hpp"
#ifndef AVS_INPUT_LINK
namespace AVS {
namespace GameInput {
#define INPUT_TEXT(name, value) extern const char name[] = value;
#define INPUT_ID(name, ...) extern const Id name = __VA_ARGS__;
#include "values.hpp"
#undef INPUT_ID
#undef INPUT_TEXT

extern const Id directSystemId = {{0xbf798030, 0x4da2483a, 0x645d99aa, 0x009736ed}};
extern const Id directDeviceId = {{0x54d41080, 0x4833dc15, 0x8f741ba4, 0x7981a373}};
} // namespace GameInput
} // namespace AVS
#endif
extern "C" void *__cdecl memset(void *, int, unsigned);
#pragma intrinsic(memset)
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
extern "C" unsigned __cdecl strlen(const char *);
extern "C" char *__cdecl strcpy(char *, const char *);
#pragma intrinsic(memcpy, strlen, strcpy)

// Establish the observed bad_alloc path. The allocation wrapper is not scored.
void *operator new(unsigned size) {
    return allocateStorage(size);
}

using namespace AVS::GameInput;
class DeviceManager : public IDeviceManager {
  public:
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    int count() override;
    int read(short, void *, unsigned) override;
    unsigned short firstKey(short) override;
    bool pressed(unsigned short) override;
    int vibrate(short, int, int, unsigned) override;
    DeviceManager();
    virtual ~DeviceManager();

    long references;
    unsigned deadline[256];
    bool active[256];
};
static_assert(sizeof(DeviceManager) == 0x508, "input device timers");
DeviceManager::~DeviceManager() {}

int __stdcall DeviceManager::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &INPUT_LABEL(inputId), sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall DeviceManager::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall DeviceManager::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
int DeviceManager::count() {
    return deviceCount;
}
int DeviceManager::read(short index, void *out, unsigned size) {
    if (index < 0 || index >= deviceCount || !devices[index])
        return 0x80004005;
    return devices[index]->read(out, size);
}
unsigned short DeviceManager::firstKey(short index) {
    if (index >= 0) {
        if (index < deviceCount && devices[index]) {
            auto key = devices[index]->firstKey();
            if (key != 0xff)
                return (index << 8) | key;
        }
    } else if (index == -1) {
        for (int i = 0; i < deviceCount; ++i) {
            if (!devices[i])
                continue;
            auto previous = devices[i]->enable(true);
            if (i >= 5 && !previous)
                devices[i]->poll();
            auto key = devices[i]->firstKey();
            devices[i]->enable(previous);
            if (key != 0xff)
                return (i << 8) | key;
        }
    }
    return 0;
}
bool DeviceManager::pressed(unsigned short key) {
    int index = key >> 8;
    if (index >= deviceCount || !devices[index])
        return false;
    auto previous = devices[index]->enable(true);
    devices[index]->poll();
    bool result = devices[index]->pressed(static_cast<unsigned char>(key));
    devices[index]->enable(previous);
    return result;
}
int DeviceManager::vibrate(short index, int left, int right, unsigned duration) {
    if (index < 0 || index >= deviceCount || !devices[index] || index > 255)
        return 0x80004005;
    active[index] = true;
    deadline[index] = inputTime() + duration;
    return devices[index]->vibrate(left, right);
}
namespace AVS {
namespace GameInput {
extern DeviceManager *input;
__declspec(noinline) void expireTimers() {
    auto obj = input;
    auto now = inputTime();
    for (int i = 0; i < 256; ++i) {
        if (devices[i] && obj->active[i] == true && now >= obj->deadline[i]) {
            devices[i]->vibrate(0, 0);
            obj->active[i] = false;
        }
    }
}

// Both controller backends test the same 32 logical buttons in order.
template <class Controller> __forceinline unsigned char firstPressed(Controller *pad) {
    if (pad->pressed(0) == true)
        return 0;
    if (pad->pressed(1) == true)
        return 1;
    if (pad->pressed(2) == true)
        return 2;
    if (pad->pressed(3) == true)
        return 3;
    if (pad->pressed(4) == true)
        return 4;
    if (pad->pressed(5) == true)
        return 5;
    if (pad->pressed(6) == true)
        return 6;
    if (pad->pressed(7) == true)
        return 7;
    if (pad->pressed(8) == true)
        return 8;
    if (pad->pressed(9) == true)
        return 9;
    if (pad->pressed(10) == true)
        return 10;
    if (pad->pressed(11) == true)
        return 11;
    if (pad->pressed(12) == true)
        return 12;
    if (pad->pressed(13) == true)
        return 13;
    if (pad->pressed(14) == true)
        return 14;
    if (pad->pressed(15) == true)
        return 15;
    if (pad->pressed(16) == true)
        return 16;
    if (pad->pressed(17) == true)
        return 17;
    if (pad->pressed(18) == true)
        return 18;
    if (pad->pressed(19) == true)
        return 19;
    if (pad->pressed(20) == true)
        return 20;
    if (pad->pressed(21) == true)
        return 21;
    if (pad->pressed(22) == true)
        return 22;
    if (pad->pressed(23) == true)
        return 23;
    if (pad->pressed(24) == true)
        return 24;
    if (pad->pressed(25) == true)
        return 25;
    if (pad->pressed(26) == true)
        return 26;
    if (pad->pressed(27) == true)
        return 27;
    if (pad->pressed(28) == true)
        return 28;
    if (pad->pressed(29) == true)
        return 29;
    if (pad->pressed(30) == true)
        return 30;
    if (pad->pressed(31) == true)
        return 31;
    return 0xff;
}

struct NativeDevice : IUnknown {
    virtual int __stdcall slot3() = 0;
    virtual int __stdcall slot4() = 0;
    virtual int __stdcall slot5() = 0;
    virtual int __stdcall property(unsigned, const void *) = 0;
    virtual int __stdcall acquire() = 0;
    virtual int __stdcall unacquire() = 0;
    virtual int __stdcall readNative(unsigned, void *) = 0;
    virtual int __stdcall slot10() = 0;
    virtual int __stdcall configure(const void *) = 0;
    virtual int __stdcall slot12() = 0;
    virtual int __stdcall cooperate(void *, unsigned) = 0;
    virtual int __stdcall slot14() = 0;
    virtual int __stdcall info(void *) = 0;
    virtual int __stdcall slot16() = 0;
    virtual int __stdcall slot17() = 0;
    virtual int __stdcall slot18() = 0;
    virtual int __stdcall slot19() = 0;
    virtual int __stdcall slot20() = 0;
    virtual int __stdcall slot21() = 0;
    virtual int __stdcall slot22() = 0;
    virtual int __stdcall slot23() = 0;
    virtual int __stdcall slot24() = 0;
    virtual int __stdcall poll() = 0;
};
struct NativeState {
    int axes[8];
    unsigned pov[4];
    unsigned char buttons[32];
};
static_assert(sizeof(NativeState) == 80, "native input state");

class DirectInput : public IDevice {
  public:
    long references;
    State state;
    bool enabled, initialized;
    NativeDevice *device;
    unsigned parameters[4];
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
    __declspec(noinline) explicit DirectInput(IUnknown *);
    ~DirectInput() override;
};
static_assert(sizeof(DirectInput) == 0x164, "DirectInput size");

unsigned short DirectInput::keyState(unsigned char key) {
    if (!device || !enabled)
        return 0;
    switch (key) {
    case 0:
        return static_cast<unsigned short>(state.markers[0]);
    case 1:
        return static_cast<unsigned short>(state.markers[0]);
    case 2:
        return static_cast<unsigned short>(state.markers[0]);
    case 3:
        return static_cast<unsigned short>(state.markers[0]);
    case 4:
        return state.lx;
    case 5:
        return state.ly;
    case 6:
        return state.lx;
    case 7:
        return state.ly;
    case 8:
        return state.rx;
    case 9:
        return state.rx;
    case 10:
        return state.ry;
    case 11:
        return state.ry;
    case 12:
        return state.tx;
    case 13:
        return state.tx;
    case 14:
        return state.ty;
    case 15:
        return state.ty;
    case 16:
        return (state.buttons >> 15) & 1;
    case 17:
        return (state.buttons >> 14) & 1;
    case 18:
        return (state.buttons >> 13) & 1;
    case 19:
        return (state.buttons >> 12) & 1;
    case 20:
        return (state.buttons >> 11) & 1;
    case 21:
        return (state.buttons >> 10) & 1;
    case 22:
        return (state.buttons >> 9) & 1;
    case 23:
        return (state.buttons >> 8) & 1;
    case 24:
        return (state.buttons >> 7) & 1;
    case 25:
        return (state.buttons >> 6) & 1;
    case 26:
        return (state.buttons >> 5) & 1;
    case 27:
        return (state.buttons >> 4) & 1;
    case 28:
        return (state.buttons >> 3) & 1;
    case 29:
        return (state.buttons >> 2) & 1;
    case 30:
        return (state.buttons >> 1) & 1;
    case 31:
        return (state.buttons >> 0) & 1;
    default:
        return 0;
    }
}

// Snapshot these axes before calibration updates the previous positions.
// As in the original model, the signed magnitude tests expect axis values above INT_MIN.
static __forceinline void initializePosition(State &state, bool &initialized, unsigned (&parameters)[4],
                                             int initialTx, int initialTy, int initialRx) {
    state.oldRy = state.ry;
    state.oldLy = state.ly;
    state.oldLx = state.lx;
    initialized = true;
    state.oldRx = initialRx;
    state.oldTx = initialTx;
    state.oldTy = initialTy;
    int minimum = 500;
    if ((initialTx < 0 ? -initialTx : initialTx) >= 1000) {
        int scaled = (int)((static_cast<long long>(initialTx) * 10) / 100);
        parameters[2] = scaled;
        if ((int)parameters[2] < minimum)
            parameters[2] = minimum;
    }
    if ((initialTy < 0 ? -initialTy : initialTy) >= 1000) {
        int scaled = (int)((static_cast<long long>(initialTy) * 10) / 100);
        parameters[3] = scaled;
        if ((int)parameters[3] < minimum)
            parameters[3] = minimum;
    }
    if ((initialRx < 0 ? -initialRx : initialRx) >= 1000) {
        int scaled = (int)((static_cast<long long>(initialRx) * 10) / 100);
        parameters[0] = scaled;
        if ((int)parameters[0] < minimum)
            parameters[0] = minimum;
    }
    if ((state.ry < 0 ? -state.ry : state.ry) >= 1000) {
        int scaled = (int)((static_cast<long long>(state.ry) * 10) / 100);
        parameters[1] = scaled;
        if ((int)parameters[1] < minimum)
            parameters[1] = minimum;
    }
    int a = (int)parameters[2], b = (int)parameters[0];
    if (b < a) {
        parameters[0] = a;
        b = a;
    }
    int c = (int)parameters[3], d = (int)parameters[1];
    if (d < c) {
        parameters[1] = c;
        d = c;
    }
    if (a < b)
        parameters[2] = b;
    if (c < d)
        parameters[3] = d;
}

int DirectInput::poll() {
    if (!device || !enabled)
        return 0x80004005;
    if (device->acquire() < 0)
        return 0x80004005;
    if (device->poll() < 0)
        return 0x80004005;
    NativeState input;
    if (device->readNative(sizeof(input), &input) < 0)
        return 0x80004005;
    state.lx = input.axes[2];
    state.ly = input.axes[5];
    state.rx = input.axes[0];
    state.ry = input.axes[1];
    state.tx = input.axes[3];
    state.ty = input.axes[4];
    auto extra = state.markers;
    extra[0] = input.pov[0];
    extra[1] = input.pov[1];
    extra[2] = input.pov[2];
    extra[3] = input.pov[3];
    unsigned short buttons = 0;
    buttons |= input.buttons[14] ? 0x4000 : 0;
    buttons |= input.buttons[13] ? 0x2000 : 0;
    buttons |= input.buttons[12] ? 0x1000 : 0;
    buttons |= input.buttons[11] ? 0x0800 : 0;
    buttons |= input.buttons[10] ? 0x0400 : 0;
    buttons |= input.buttons[9] ? 0x0200 : 0;
    buttons |= input.buttons[8] ? 0x0100 : 0;
    buttons |= input.buttons[7] ? 0x0080 : 0;
    buttons |= input.buttons[15] ? 0x8000 : 0;
    buttons |= input.buttons[0] ? 1 : 0;
    buttons |= input.buttons[1] ? 2 : 0;
    buttons |= input.buttons[2] ? 4 : 0;
    buttons |= input.buttons[3] ? 8 : 0;
    buttons |= input.buttons[6] ? 0x40 : 0;
    buttons |= input.buttons[5] ? 0x20 : 0;
    buttons |= input.buttons[4] ? 0x10 : 0;
    state.buttons = buttons;
    if (!initialized)
        initializePosition(state, initialized, parameters, state.tx, state.ty, state.rx);
    return 0;
}
bool DirectInput::pressed(unsigned char key) {
    if (!device)
        return false;
    if (!enabled)
        goto fail;
    switch (key) {
    case 0: {
        int v = state.markers[0];
        if (v < 0)
            goto fail;
        if ((unsigned)(v - 4500) <= 8999)
            return true;
        goto fail;
    }
    case 1: {
        int v = state.markers[0];
        if (v < 0)
            goto fail;
        if (v >= 22500)
            goto leftPressed;
        goto fail;
    }
    case 2: {
        int v = state.markers[0];
        if (v < 0)
            goto fail;
        if ((unsigned)(v - 13500) <= 8999)
            return true;
        goto fail;
    }
    case 3: {
        int v = state.markers[0];
        if (v < 0)
            goto fail;
        if (v <= 4500)
            return true;
        if (v >= 31500)
            return true;
        goto fail;
    }
    case 4:
        return (state.lx - state.oldLx) > 500;
    case 5:
        return (state.ly - state.oldLy) > 500;
    case 6:
        return (state.lx - state.oldLx) < -500;
    case 7:
        return (state.ly - state.oldLy) < -500;
    case 8:
        return (state.rx - state.oldRx) > static_cast<int>(parameters[0]);
    case 9:
        return (state.rx - state.oldRx) < -static_cast<int>(parameters[0]);
    case 10:
        return (state.ry - state.oldRy) > static_cast<int>(parameters[1]);
    case 11:
        return (state.ry - state.oldRy) < -static_cast<int>(parameters[1]);
    case 12:
        return (state.tx - state.oldTx) > static_cast<int>(parameters[2]);
    case 13:
        return (state.tx - state.oldTx) < -static_cast<int>(parameters[2]);
    case 14:
        return (state.ty - state.oldTy) > static_cast<int>(parameters[3]);
    case 15:
        return (state.ty - state.oldTy) < -static_cast<int>(parameters[3]);
    case 16:
        return (state.buttons & (1u << 0)) != 0;
    case 17:
        return (state.buttons & (1u << 1)) != 0;
    case 18:
        return (state.buttons & (1u << 2)) != 0;
    case 19:
        return (state.buttons & (1u << 3)) != 0;
    case 20:
        return (state.buttons & (1u << 4)) != 0;
    case 21:
        return (state.buttons & (1u << 5)) != 0;
    case 22:
        return (state.buttons & (1u << 6)) != 0;
    case 23:
        return (state.buttons & (1u << 7)) != 0;
    case 24:
        return (state.buttons & (1u << 8)) != 0;
    case 25:
        return (state.buttons & (1u << 9)) != 0;
    case 26:
        return (state.buttons & (1u << 10)) != 0;
    case 27:
        return (state.buttons & (1u << 11)) != 0;
    case 28:
        return (state.buttons & (1u << 12)) != 0;
    case 29:
        return (state.buttons & (1u << 13)) != 0;
    case 30:
        return (state.buttons & (1u << 14)) != 0;
    case 31:
        return (state.buttons & (1u << 15)) != 0;
    default:
        break;
    }
fail: // Keep the disabled path separate in MSVC. This is a compiler barrier only.
    if (!enabled)
        _ReadWriteBarrier();
    return false;
leftPressed:
    return true;
}

extern void *keyboardWindow;

struct RangeProperty {
    unsigned size, headerSize, object, how;
    int low, high;
};
struct NativeInfo {
    unsigned size;
    unsigned char prefix[36];
    char instance[260];
    char product[260];
    unsigned char tail[20];
};
static_assert(sizeof(NativeInfo) == 0x244, "device information");

DirectInput::DirectInput(IUnknown *host) : references(1), enabled(false), initialized(false) {
    memset(&state, 0, sizeof(state));
    parameters[0] = 500;
    // Capture the COM output slot between the threshold stores to preserve instruction scheduling.
    NativeDevice **target = &device;
    parameters[1] = 500;
    parameters[2] = 500;
    parameters[3] = 500;
    *target = nullptr;
    if (!host || host->query(directDeviceId, reinterpret_cast<void **>(target)) < 0)
        return;
    if (device->configure(&c_dfDIJoystick) != 0) {
        device->release();
        device = nullptr;
        return;
    }
    if (device->cooperate(keyboardWindow, 10) != 0) {
        device->release();
        device = nullptr;
        return;
    }
    RangeProperty range = {sizeof(RangeProperty)};
    alignas(4) NativeState initial;
    NativeInfo info;
    range.headerSize = 16;
    range.how = 1;
    range.low = -1000;
    range.high = 1000;
    range.object = 0;
    device->property(4, &range);
    // Select the second axis by byte offset, keeping the addressing mode unchanged.
    range.object = 4;
    device->property(4, &range);
    device->acquire();
    memset(reinterpret_cast<unsigned char *>(&info) + sizeof(info.size), 0, sizeof(info) - sizeof(info.size));
    info.size = sizeof(NativeInfo);
    device->info(&info);
    strcpy(state.name, info.product);
    device->acquire();
    device->poll();
    device->readNative(sizeof(initial), &initial);
    state.oldLx = initial.axes[2];
    state.oldLy = initial.axes[5];
}

DirectInput::~DirectInput() {
    if (device) {
        device->release();
        device = nullptr;
    }
}
int DirectInput::readState(void *out) {
    if (!device || !enabled)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    *static_cast<State *>(out) = state;
    return 0;
}
bool DirectInput::enable(bool value) {
    bool old = enabled;
    enabled = value;
    if (!old && (unsigned char)value == 1)
        initialized = old;
    return old;
}
int DirectInput::vibrate(int, int) {
    return 0x80004005;
}

unsigned char DirectInput::firstKey() {
    return firstPressed(this);
}
int DirectInput::read(void *out, unsigned size) {
    if (!out)
        return 0x80070057;
    auto name = state.name;
    if (size < strlen(name) + 1)
        return 0x80004005;
    strcpy(static_cast<char *>(out), name);
    return 0;
}
int __stdcall DirectInput::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &INPUT_LABEL(directInputId), sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall DirectInput::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall DirectInput::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
} // namespace GameInput
} // namespace AVS

int InputMapper::add(unsigned char key, unsigned short mapped) {
    unsigned char n = counts[key];
    if (n >= 15)
        return 0x80004005;
    keys[key][n] = mapped;
    ++counts[key];
    unsigned char index = mapped >> 8;
    if (++deviceReferences[index] && devices[index])
        devices[index]->enable(true);
    return 0;
}
int InputMapper::remove(unsigned char key, unsigned short mapped) {
    auto n = counts[key];
    if (!n)
        return 0x80004005;
    for (unsigned char i = 0; i < n; ++i) {
        if (keys[key][i] != mapped)
            continue;
        unsigned char index = mapped >> 8;
        if (static_cast<short>(deviceReferences[index]) >= 1) {
            if (!--deviceReferences[index] && devices[index])
                devices[index]->enable(false);
        }
        keys[key][i] = keys[key][counts[key] - 1];
        --counts[key];
        break;
    }
    return 0;
}
short InputMapper::read(unsigned char key) {
    unsigned short result = 0;
    unsigned char original = key;
    for (unsigned char i = 0; i < counts[original]; ++i) {
        auto mapped = keys[original][i];
        key = static_cast<unsigned char>(mapped >> 8);
        if (key > deviceCount || !devices[key])
            continue;
        if (devices[key]->pressed(static_cast<unsigned char>(mapped))) {
            lastKey = key;
            ++result;
        }
    }
    return result;
}
unsigned short InputMapper::pressed(unsigned char key) {
    unsigned char original = key;
    unsigned char *count = counts + original;
    for (unsigned char i = 0; i < *count; ++i) {
        auto mapped = keys[original][i];
        key = static_cast<unsigned char>(mapped);
        unsigned char index = mapped >> 8;
        if (index > deviceCount || !devices[index])
            continue;
        if (devices[index]->pressed(key)) {
            lastKey = index;
            return devices[index]->keyState(key);
        }
    }
    return 0;
}
short InputMapper::last() {
    return lastKey;
}
void InputMapper::clear() {
    memset(counts, 0, sizeof(counts) + sizeof(deviceReferences));
}
void InputMapper::removeAll(unsigned char key) {
    while (counts[key] > 0) {
        auto mapped = keys[key][0];
        remove(key, mapped);
    }
}
int __stdcall InputMapper::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &INPUT_LABEL(mapperId), sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall InputMapper::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall InputMapper::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}

namespace AVS {
namespace GameInput {
struct Point {
    long x, y;
};
struct Rect {
    long left, top, right, bottom;
};
extern "C" INPUT_API(short, GetAsyncKeyState, GetAsyncKeyState, (int));
extern "C" INPUT_API(int, GetClientRect, GetClientRect, (void *, Rect *));
extern "C" INPUT_API(int, GetCursorPos, GetCursorPos, (Point *));
extern "C" INPUT_API(int, ScreenToClient, ScreenToClient, (void *, Point *));

extern bool keyboardFocus;
extern bool mouseWheelDown, mouseWheelUp;
extern void *keyboardWindow;

int __stdcall Keyboard::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &INPUT_LABEL(keyboardId), sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall Keyboard::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall Keyboard::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
static_assert(sizeof(Keyboard) == 12, "keyboard object");

int Keyboard::vibrate(int, int) {
    return 0x80004005;
}
int Keyboard::readState(void *out) {
    if (!enabled)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    return 0;
}
unsigned short Keyboard::keyState(unsigned char key) {
    if (!enabled)
        return 0;
    return GetAsyncKeyState(key);
}
bool Keyboard::enable(bool value) {
    bool previous = enabled;
    enabled = value;
    return previous;
}
int Keyboard::poll() {
    if (!enabled)
        return 0x80004005;
    return 0;
}
unsigned char Keyboard::firstKey() {
    if (mouseWheelUp == 1)
        return 0xd9;
    if (mouseWheelDown == 1)
        return 0xd8;
    auto state = GetAsyncKeyState;
    for (int key = 0; key <= 0xb7; ++key) {
        if (key == 0xa4 || key == 0xa5 || key == 0x12)
            continue;
        if (state(key) < 0)
            return static_cast<unsigned char>(key);
    }
    return 0xff;
}
int Keyboard::read(void *out, unsigned size) {
    if (!out)
        return 0x80070057;
    if (size < 9)
        return 0x80004005;
    memcpy(out, INPUT_LABEL(keyboardName), sizeof(INPUT_LABEL(keyboardName)));
    return 0;
}
bool Keyboard::pressed(unsigned char key) {
    if (!enabled || !keyboardFocus)
        return false;
    if (key == 0x0d) {
        if (GetAsyncKeyState(0x12) < 0)
            return false;
    } else if (key == 1 || key == 2 || key == 4) {
        Point pt;
        Rect rect;
        GetClientRect(keyboardWindow, &rect);
        GetCursorPos(&pt);
        ScreenToClient(keyboardWindow, &pt);
        if (pt.x < 0 || pt.y < 0 || pt.x >= rect.right || pt.y >= rect.bottom)
            return false;
    }
    if (key == 0xd9)
        return mouseWheelUp;
    if (key == 0xd8)
        return mouseWheelDown;
    if (key == 0xa4 || key == 0xa5 || key == 0x12)
        return false;
    return GetAsyncKeyState(key) < 0;
}

extern "C" INPUT_API(unsigned, xinputGetState, XInputGetState, (int, void *));
extern "C" INPUT_API(unsigned, xinputSetState, XInputSetState, (int, void *));
int XInput::poll() {
    if (index < 0 || !enabled)
        return 0x80004005;
    struct InputState {
        unsigned packet;
        unsigned short buttons;
        unsigned char left, right;
        short lx, ly, rx, ry;
    } pad = {};
    xinputGetState(index, &pad);
    unsigned rightTrigger = pad.right;
    unsigned leftTrigger = pad.left;
    state.buttons = pad.buttons;
    state.lx = leftTrigger;
    state.ly = rightTrigger;
    state.rx = pad.lx;
    state.ry = pad.ly;
    state.tx = pad.rx;
    state.ty = pad.ry;
    state.markers[0] = -1;
    state.markers[1] = -1;
    state.markers[2] = -1;
    state.markers[3] = -1;
    if (!initialized) {
        state.oldRx = pad.lx;
        initialized = true;
        state.oldRy = pad.ly;
        state.oldTx = pad.rx;
        state.oldTy = pad.ry;
        state.oldLy = pad.right;
        state.oldLx = pad.left;
    }
    return 0;
}

unsigned char XInput::firstKey() {
    return firstPressed(this);
}
int XInput::read(void *out, unsigned size) {
    if (!out)
        return 0x80070057;
    auto name = state.name;
    if (size < strlen(name) + 1)
        return 0x80004005;
    strcpy(static_cast<char *>(out), name);
    return 0;
}

int XInput::readState(void *out) {
    if (index < 0 || !enabled)
        return 0x80004005;
    if (!out)
        return 0x80070057;
    *static_cast<State *>(out) = state;
    return 0;
}
bool XInput::pressed(unsigned char key) {
    if (index < 0 || !enabled)
        return false;
    switch (key) {
    case 0:
        return (state.buttons & (1u << 3)) != 0;
    case 1:
        return (state.buttons & (1u << 2)) != 0;
    case 2:
        return (state.buttons & (1u << 1)) != 0;
    case 3:
        return (state.buttons & (1u << 0)) != 0;
    case 4:
        return (state.lx - state.oldLx) > 200;
    case 5:
        return (state.ly - state.oldLy) > 200;
    case 6:
        return (state.lx - state.oldLx) < -200;
    case 7:
        return (state.ly - state.oldLy) < -200;
    case 8:
        return (state.rx - state.oldRx) > 8000;
    case 9:
        return (state.rx - state.oldRx) < -8000;
    case 10:
        return (state.ry - state.oldRy) > 8000;
    case 11:
        return (state.ry - state.oldRy) < -8000;
    case 12:
        return (state.tx - state.oldTx) > 8000;
    case 13:
        return (state.tx - state.oldTx) < -8000;
    case 14:
        return (state.ty - state.oldTy) > 8000;
    case 15:
        return (state.ty - state.oldTy) < -8000;
    case 16:
        return (state.buttons & (1u << 12)) != 0;
    case 17:
        return (state.buttons & (1u << 13)) != 0;
    case 18:
        return (state.buttons & (1u << 14)) != 0;
    case 19:
        return (state.buttons & (1u << 15)) != 0;
    case 20:
        return (state.buttons & (1u << 8)) != 0;
    case 21:
        return (state.buttons & (1u << 9)) != 0;
    case 22:
        return (state.buttons & (1u << 6)) != 0;
    case 23:
        return (state.buttons & (1u << 7)) != 0;
    case 24:
        return (state.buttons & (1u << 5)) != 0;
    case 25:
        return (state.buttons & (1u << 4)) != 0;
    case 26:
        return false;
    case 27:
        return false;
    case 28:
        return false;
    case 29:
        return false;
    case 30:
        return false;
    case 31:
        return false;
    default:
        return false;
    }
}
unsigned short XInput::keyState(unsigned char key) {
    if (index < 0 || !enabled)
        return 0;
    switch (key) {
    case 0:
        return static_cast<unsigned short>(state.markers[0]);
    case 1:
        return static_cast<unsigned short>(state.markers[0]);
    case 2:
        return static_cast<unsigned short>(state.markers[0]);
    case 3:
        return static_cast<unsigned short>(state.markers[0]);
    case 4:
        return state.lx;
    case 5:
        return state.ly;
    case 6:
        return state.lx;
    case 7:
        return state.ly;
    case 8:
        return state.rx;
    case 9:
        return state.rx;
    case 10:
        return state.ry;
    case 11:
        return state.ry;
    case 12:
        return state.tx;
    case 13:
        return state.tx;
    case 14:
        return state.ty;
    case 15:
        return state.ty;
    case 16:
        return (state.buttons >> 15) & 1;
    case 17:
        return (state.buttons >> 14) & 1;
    case 18:
        return (state.buttons >> 13) & 1;
    case 19:
        return (state.buttons >> 12) & 1;
    case 20:
        return (state.buttons >> 11) & 1;
    case 21:
        return (state.buttons >> 10) & 1;
    case 22:
        return (state.buttons >> 9) & 1;
    case 23:
        return (state.buttons >> 8) & 1;
    case 24:
        return (state.buttons >> 7) & 1;
    case 25:
        return (state.buttons >> 6) & 1;
    case 26:
        return (state.buttons >> 5) & 1;
    case 27:
        return (state.buttons >> 4) & 1;
    case 28:
        return (state.buttons >> 3) & 1;
    case 29:
        return (state.buttons >> 2) & 1;
    case 30:
        return (state.buttons >> 1) & 1;
    case 31:
        return (state.buttons >> 0) & 1;
    default:
        return 0;
    }
}
bool XInput::enable(bool value) {
    bool old = enabled;
    enabled = value;
    if (!old && (unsigned char)value == 1)
        initialized = old;
    return old;
}
int XInput::vibrate(int left, int right) {
    struct Vibration {
        unsigned short left, right;
    } v = {(unsigned short)left, (unsigned short)right};
    xinputSetState(index, &v);
    return 0x80004005;
}
int __stdcall XInput::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &INPUT_LABEL(xinputId), sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall XInput::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall XInput::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}

extern "C" {
extern int wheelDelta;
extern void *previousWindowProc;
extern INPUT_API(int, callWindowProc, CallWindowProcA, (void *, void *, unsigned, unsigned, int));
int __stdcall inputWindowProc(void *window, unsigned message, unsigned value, int param) {
    if (message == 0x20a)
        wheelDelta += static_cast<short>(value >> 16) / 120;
    return callWindowProc(previousWindowProc, window, message, value, param);
}
}
} // namespace GameInput
} // namespace AVS

DeviceManager::DeviceManager() : references(1) {
    memset(deadline, 0, sizeof(deadline) + sizeof(active));
}
namespace AVS {
namespace GameInput {
using Vm = void *;
using Callback = int(__cdecl *)(Vm);
struct ScriptObject {
    unsigned type, value;
};
static_assert(sizeof(ScriptObject) == 8, "two-word script handle");
struct ScriptService : IUnknown {
    virtual void reserved3() = 0;
    virtual Vm rootVm() = 0;
    void *reserved004[25];
    void(__cdecl *popCount)(Vm, int);
    void *reserved06c;
    void(__cdecl *remove)(Vm, int);
    int(__cdecl *getTop)(Vm);
    void(__cdecl *setTop)(Vm, int);
    void *reserved07c[4];
    void(__cdecl *newTable)(Vm);
    void *reserved090[2];
    void(__cdecl *pushClosure)(Vm, Callback, int);
    void *reserved09c[4];
    void(__cdecl *pushString)(Vm, const char *, int);
    void(__cdecl *pushFloat)(Vm, float);
    void(__cdecl *pushInteger)(Vm, int);
    void(__cdecl *pushBool)(Vm, int);
    void *reserved0bc[11];
    int(__cdecl *getString)(Vm, int, const char **);
    int(__cdecl *getInteger)(Vm, int, int *);
    int(__cdecl *getFloat)(Vm, int, float *);
    int(__cdecl *getBool)(Vm, int, int *);
    void *reserved0f8;
    int(__cdecl *getPointer)(Vm, int, void **);
    void *reserved100[10];
    int(__cdecl *setInstance)(Vm, int, void *);
    int(__cdecl *getInstance)(Vm, int, void **, void *);
    void *reserved130;
    int(__cdecl *newClass)(Vm, int);
    int(__cdecl *makeInstance)(Vm, int);
    void *reserved13c[8];
    void(__cdecl *pushRoot)(Vm);
    void *reserved160;
    void(__cdecl *pushConstants)(Vm);
    void *reserved168[2];
    int(__cdecl *newSlot)(Vm, int, int);
    void *reserved174[2];
    int(__cdecl *getSlot)(Vm, int);
    void *reserved180;
    int(__cdecl *setSlot)(Vm, int);
    void *reserved188[9];
    int(__cdecl *setDelegate)(Vm, int);
    void *reserved1b0[11];
    int(__cdecl *raiseError)(Vm, const char *);
    void *reserved1e0[3];
    int(__cdecl *getObject)(Vm, int, ScriptObject *);
    void(__cdecl *pushObject)(Vm, ScriptObject);
    void(__cdecl *addRef)(Vm, ScriptObject *);
};
static_assert(sizeof(ScriptService) == 0x1f8, "interface prefix through addRef");

extern ScriptService *script;
struct GameApp : IUnknown {
    virtual void r3() = 0;
    virtual void r4() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void *window() = 0;
    virtual int width() = 0;
    virtual int height() = 0;
};
struct DeviceInstance {
    unsigned size;
    Id instance;
};
using EnumCallback = int(__stdcall *)(const DeviceInstance *, void *);
struct InputSystem : IUnknown {
    virtual int __stdcall create(const Id &, IUnknown **, void *) = 0;
    virtual int __stdcall enumerate(unsigned, EnumCallback, void *, unsigned) = 0;
};
extern "C" {
extern INPUT_API(void, xinputEnable, XInputEnable, (int));
extern INPUT_API(int, DirectInput8Create, DirectInput8Create,
                 (void *, unsigned, const Id &, InputSystem **, void *));
extern INPUT_API(void *, GetModuleHandleA, GetModuleHandleA, (const char *));
extern INPUT_API(void *, GetWindowLongA, GetWindowLongA, (void *, int));
extern INPUT_API(long, SetWindowLongA, SetWindowLongA, (void *, int, decltype(&inputWindowProc)));
__declspec(noinline) int __stdcall avs_interactive();
}
extern Registry *registry;
extern Logger *logger;
extern IUnknown *optionalService;
extern GameApp *gameApp;
extern InputSystem *directInput;
extern IMapper *mapper;
extern ScriptObject pad1, pad2, pad3, pad4;
struct KeyStatus {
    short current, previous, repeat;
    bool tracked;
    unsigned char padding;
    short timer;
};
static_assert(sizeof(KeyStatus) == 10, "virtual key status");
extern KeyStatus keyStatus[256];
extern int holdGroupMask, holdMaxFrame;
extern int waitRelease[4], invalidPeriod[4];
__declspec(noinline) int registerScript();
__forceinline void makePad(Vm vm, const char *name, ScriptObject &handle) {
    script->pushRoot(vm);
    script->pushString(vm, name, -1);
    script->newTable(vm);
    script->getObject(vm, -1, &handle);
    script->newSlot(vm, -3, 0);
    script->popCount(vm, 1);
}
int __stdcall enumerateDevice(const DeviceInstance *desc, void *) {
    IUnknown *dev;
    if (directInput->create(desc->instance, &dev, nullptr) == 0 && dev) {
        devices[deviceCount++] = new DirectInput(dev);
        dev->release();
    }
    return 1;
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    if (host->query(INPUT_LABEL(allocatorId), reinterpret_cast<void **>(&allocator)) < 0)
        return 0x80004005;
    if (host->query(INPUT_LABEL(registryId), reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(INPUT_LABEL(loggerId), reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    if (host->query(INPUT_LABEL(appId), reinterpret_cast<void **>(&gameApp)) < 0) {
        logger->error(INPUT_LABEL(appFormat), INPUT_LABEL(appName), INPUT_LABEL(appMessage));
        return 0x80004005;
    }
    gameApp->r6();
    keyboardWindow = gameApp->window();
    host->query(INPUT_LABEL(optionalId), reinterpret_cast<void **>(&optionalService));
    auto createdMapper = new InputMapper;
    mapper = createdMapper;
    if (!createdMapper) {
        logger->error(INPUT_LABEL(mapperFormat), INPUT_LABEL(mapperName), INPUT_LABEL(mapperMessage));
        return 0x80004005;
    }
    createdMapper->lastKey = 0;
    registry->add(createdMapper);
    input = new DeviceManager;
    if (!input) {
        logger->error(INPUT_LABEL(managerFormat), INPUT_LABEL(managerName), INPUT_LABEL(managerMessage));
        return 0x80004005;
    }
    registry->add(input);
    if (host->query(INPUT_LABEL(scriptId), reinterpret_cast<void **>(&script)) < 0)
        logger->warn(INPUT_LABEL(scriptFormat), INPUT_LABEL(scriptName), INPUT_LABEL(scriptMessage));
    else if (registerScript() < 0)
        logger->error(INPUT_LABEL(bindingFormat), INPUT_LABEL(bindingName), INPUT_LABEL(bindingMessage));
    else
        logger->info(INPUT_LABEL(boundFormat), INPUT_LABEL(boundName), INPUT_LABEL(boundMessage));
    devices[deviceCount++] = new Keyboard;
    devices[0]->enable(true);
    xinputEnable(1);
    devices[deviceCount++] = new XInput(0);
    devices[deviceCount++] = new XInput(1);
    devices[deviceCount++] = new XInput(2);
    devices[deviceCount++] = new XInput(3);
    previousWindowProc = GetWindowLongA(keyboardWindow, -4);
    SetWindowLongA(keyboardWindow, -4, inputWindowProc);
    logger->info(INPUT_LABEL(readyFormat), INPUT_LABEL(readyName), INPUT_LABEL(readyMessage));
    DirectInput8Create(GetModuleHandleA(nullptr), 0x800, directSystemId, &directInput, nullptr);
    if (directInput)
        directInput->enumerate(4, enumerateDevice, nullptr, 1);
    for (short i = 0; i < deviceCount; ++i)
        if (devices[i])
            devices[i]->enable(true);
    if (script) {
        auto vm = script->rootVm();
        if (vm) {
            makePad(vm, INPUT_LABEL(padName1), pad1);
            makePad(vm, INPUT_LABEL(padName2), pad2);
            makePad(vm, INPUT_LABEL(padName3), pad3);
            makePad(vm, INPUT_LABEL(padName4), pad4);
        } else if (logger)
            logger->error(INPUT_LABEL(padFormat), INPUT_LABEL(padName), INPUT_LABEL(padMessage));
    }
    memset(keyStatus, 0, sizeof(keyStatus));
    avs_interactive();
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    for (short i = 0; i < deviceCount; ++i)
        if (devices[i])
            devices[i]->release();
    xinputEnable(0);
    drop(directInput);
    if (registry) {
        registry->remove(mapper);
        registry->remove(input);
    }
    drop(mapper);
    drop(input);
    drop(optionalService);
    drop(script);
    drop(gameApp);
    drop(registry);
    drop(allocator);
    if (logger) {
        logger->info(INPUT_LABEL(releasedFormat), INPUT_LABEL(releasedName), INPUT_LABEL(releasedMessage));
        drop(logger);
    }
    return 0;
}

struct FocusService : IUnknown {
    virtual void r3() = 0;
    virtual void r4() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void r7() = 0;
    virtual void r8() = 0;
    virtual void r9() = 0;
    virtual void r10() = 0;
    virtual void r11() = 0;
    virtual int state() = 0;
};
extern "C" INPUT_API(void *, GetForegroundWindow, GetForegroundWindow, ());
extern "C" INPUT_API(void *, GetParent, GetParent, (void *));
extern int focusMisses;
extern KeyName keyNames[32];
extern "C" __declspec(noinline) int __stdcall avs_interactive() {
    auto foreground = GetForegroundWindow;
    if (foreground() == keyboardWindow)
        keyboardFocus = true;
    else {
        keyboardFocus = false;
        auto window = foreground();
        auto parent = GetParent;
        while ((window = parent(window))) {
            if (window == keyboardWindow) {
                keyboardFocus = true;
                break;
            }
        }
    }
    if (!optionalService && registry)
        registry->query(INPUT_LABEL(optionalId), reinterpret_cast<void **>(&optionalService));
    bool hadMisses = focusMisses != 0;
    bool focusLost = false;
    if (optionalService) {
        if ((static_cast<FocusService *>(optionalService)->state() & holdGroupMask) != holdGroupMask) {
            ++focusMisses;
            focusLost = true;
        } else
            focusMisses = 0;
    }
    if (wheelDelta < 0) {
        ++wheelDelta;
        mouseWheelUp = true;
    } else
        mouseWheelUp = false;
    if (wheelDelta > 0) {
        --wheelDelta;
        mouseWheelDown = true;
    } else
        mouseWheelDown = false;
    for (short i = 0; i < deviceCount; ++i)
        if (devices[i])
            devices[i]->poll();
    for (unsigned short group = 0; group < 4; ++group) {
        unsigned short base = group << 5;
        bool idle = true;
        for (unsigned short key = 0; key < 32; ++key) {
            int index = base | key;
            int pressed = mapper->read(index);
            auto &status = keyStatus[index];
            unsigned short previous = status.current;
            status.previous = previous;
            unsigned short last = previous;
            if (invalidPeriod[group]) {
                pressed = 0;
                status.current = 0;
                previous = 0;
            }
            unsigned short current = keyboardFocus && pressed ? previous + 1 : 0;
            status.current = current;
            if (key >= 4 && current)
                idle = false;
            if (focusLost == true && status.tracked == true) {
                if (current && status.repeat >= 0)
                    ++status.repeat;
                if (!current && status.repeat < 0)
                    status.repeat = 0;
                if (!last && current)
                    status.timer = static_cast<short>(holdMaxFrame);
                else if (--status.timer <= 0) {
                    status.timer = 0;
                    status.repeat = 0;
                }
            } else {
                if (hadMisses == true && status.repeat > 0)
                    status.current = 1;
                status.repeat = -1;
            }
        }
        if (idle == true)
            waitRelease[group] = 0;
        else if (waitRelease[group] > 0)
            --waitRelease[group];
        if (invalidPeriod[group] > 0)
            --invalidPeriod[group];
    }
    if (script) {
        auto vm = script->rootVm();
        if (vm) {
            for (unsigned short group = 0; group < 4; ++group) {
                unsigned short base = group << 5;
                switch (group) {
                case 0:
                    script->pushObject(vm, pad1);
                    break;
                case 1:
                    script->pushObject(vm, pad2);
                    break;
                case 2:
                    script->pushObject(vm, pad3);
                    break;
                case 3:
                    script->pushObject(vm, pad4);
                    break;
                }
                for (unsigned short key = 0; key < 32; ++key) {
                    int index = base | key;
                    script->pushString(vm, keyNames[key].text, keyNames[key].length);
                    if (key >= 4 && waitRelease[group])
                        script->pushInteger(vm, 0);
                    else
                        script->pushInteger(vm, keyStatus[index].current);
                    script->newSlot(vm, -3, 0);
                }
                script->popCount(vm, 1);
            }
        }
    }
    expireTimers();
    return 0;
}
} // namespace GameInput
} // namespace AVS

#include "bindings.hpp"
#ifndef AVS_INPUT_LINK
#include "constructors.hpp"
#include "names.hpp"
#endif
