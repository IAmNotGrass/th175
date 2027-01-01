// Keep the globals in one ordinary archive contribution after CRT storage.
struct IUnknown;
struct Registry;
struct Allocator;
struct Logger;
namespace AVS {
namespace TileMap {
struct ScriptService;
struct GameApp;
class TileMapAPI;
struct ScriptObject {
    unsigned type, value;
};
ScriptService *script;
IUnknown *service2262c, *service22630;
Registry *registry;
IUnknown *service22638;
} // namespace TileMap
} // namespace AVS
Allocator *allocator;
namespace AVS {
namespace TileMap {
GameApp *gameApp;
IUnknown *service22644;
Logger *logger;
IUnknown *service2264c;
TileMapAPI *instance;
ScriptObject chipClass, chipsClass, layerClass, layersClass;
long long scratchAllocationCount;
} // namespace TileMap
} // namespace AVS
long long allocationCount;
namespace AVS {
namespace TileMap {
long long chipResourceCount, layerCount;
__declspec(align(8)) unsigned interactiveCount;
} // namespace TileMap
} // namespace AVS
extern "C" {
unsigned long long printfFlags;
}
