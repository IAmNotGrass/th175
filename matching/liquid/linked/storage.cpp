#include "types.hpp"
struct IUnknown;
struct Allocator;
struct Registry;
struct Logger;
namespace AVS {
namespace Liquid {
class Particle;
struct Manager;
class Engine;
struct Signal;
struct Thread;
struct WorkThread;
// Zero-initialized storage, in observed address order. Linker may insert alignment.
float sqrtTable[200001];
IUnknown *servicedea3c, *servicedea40;
bool paused;
bool updating;
Registry *registry;
IUnknown *servicedea4c, *servicedea50;
} // namespace Liquid
} // namespace AVS
Allocator *allocator;
namespace AVS {
namespace Liquid {
int kind2Count;
IUnknown *servicedea5c;
unsigned long long neighborQueries;
Thread *thread;
Logger *logger;
} // namespace Liquid
} // namespace AVS
extern "C" {
long long peakQueries;
}
namespace AVS {
namespace Liquid {
int kind1Count;
IUnknown *instance;
} // namespace Liquid
} // namespace AVS
extern "C" {
int resetQueries;
}
namespace AVS {
namespace Liquid {
Particle *staticHead;
Command commands[4096];
unsigned processedRequests;
int margin;
Particle *dynamicHead;
float areaX, areaY, screenWidth, screenHeight;
Manager *manager;
Engine *engine;
int screenX;
unsigned readPosition;
int screenY;
unsigned updateRequests, writePosition;
Mutex mutexStorage;
} // namespace Liquid
} // namespace AVS
long long bufferAllocationCount;
long long allocationCount;
namespace AVS {
namespace Liquid {
Signal *workSignal;
WorkThread *workThread;
unsigned neighborOffsets[36], neighborCount;
unsigned long long particleCount;
} // namespace Liquid
} // namespace AVS
