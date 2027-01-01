struct IUnknown;
struct Allocator;
struct Registry;
struct Logger;
class DeviceManager;
namespace AVS {
namespace GameInput {
struct IDevice;
struct InputSystem;
struct IMapper;
struct GameApp;
struct ScriptService;
struct ScriptObject {
    unsigned type, value;
};
struct KeyStatus {
    short current, previous, repeat;
    bool tracked;
    unsigned char padding;
    short timer;
};
int invalidPeriod[4];
ScriptObject pad3;
InputSystem *directInput;
ScriptService *script;
ScriptObject pad1, pad2;
Registry *registry;
int focusMisses;
} // namespace GameInput
} // namespace AVS
Allocator *allocator;
namespace AVS {
namespace GameInput {
bool mouseWheelDown, mouseWheelUp;
IMapper *mapper;
GameApp *gameApp;
ScriptObject pad4;
IUnknown *optionalService;
int deviceCount;
IDevice *devices[256];
int waitRelease[4];
KeyStatus keyStatus[256];
Logger *logger;
extern "C" {
int wheelDelta;
}
void *keyboardWindow;
DeviceManager *input;
} // namespace GameInput
} // namespace AVS
long long allocationCount;
extern "C" {
void *previousWindowProc;
}
