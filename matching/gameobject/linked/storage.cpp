// This TU has no code. The archive is searched after the static runtime so
// these definitions follow its storage in the ordinary .bss contribution.
#include "script_index.hpp"

struct Allocator;
struct Registry;
struct Logger;
struct IUnknown;

namespace AVS {
namespace GameObject {
struct ScriptService;
struct Counter;
struct GameApp;
class GameObjectAPI;

ScriptService *script;
int otherCount;
Registry *registry;
} // namespace GameObject
} // namespace AVS

Allocator *allocator;

namespace AVS {
namespace GameObject {
Counter *nodeCounter;
IUnknown *service30c;
GameApp *gameApp;
IUnknown *service314, *service318;
Logger *logger;
IUnknown *environment, *service324;
Counter *otherCounter;
GameObjectAPI *instance;
extern "C" {
void *scriptVm2, *scriptVm1, *scriptVm0;
}
ScriptFactoryMap scriptFactories;
} // namespace GameObject
} // namespace AVS

long long allocationCount;
extern "C" {
unsigned long long printfFlags;
char scriptOutput[4096];
}
