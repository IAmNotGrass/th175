// Keep the module globals in one archive contribution following the CRT.
struct Allocator;
struct Registry;
struct IUnknown;
struct Logger;
namespace AVS {
namespace System {
struct Squirrel;
class SystemAPI;
Squirrel *g_squirrel;
SystemAPI *g_system;
Registry *registry;
} // namespace System
} // namespace AVS
Allocator *allocator;
namespace AVS {
namespace System {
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
unsigned gameWindow;
IUnknown *service44;
struct ScriptObject {
    int type;
    void *value;
};
ScriptObject iteratorClass;
} // namespace System
} // namespace AVS
