// Partial independent ABI model. Names describe observed behavior. Original symbols are unknown.
#ifdef AVS_LIQUID_LINK
#define AVS_MESSAGES_HEADER "constants.hpp"
#include "settings.hpp"
#endif
#include "avs_abi.hpp"
#include "types.hpp"
extern "C" void *__cdecl memset(void *, int, unsigned);

extern long long bufferAllocationCount;
namespace AVS {
namespace Liquid {
#ifdef AVS_LIQUID_LINK
#define LIQUID_VALUE(name) labels.name
#else
#define LIQUID_VALUE(name) name
#define LIQUID_TEXT(name, value) extern const char name[] = value;
#define LIQUID_ID(name, ...) extern const Id name = __VA_ARGS__;
#define LIQUID_PARAMETERS
#include "values.hpp"
#undef LIQUID_TEXT
#undef LIQUID_ID
#undef LIQUID_PARAMETERS
#endif

struct Signal {
    virtual void reserved0() = 0;
    virtual void reserved1() = 0;
    virtual void reserved2() = 0;
    virtual void wait() = 0;
    virtual void signal() = 0;
};
struct Thread : IUnknown {
    virtual long long ticks() = 0;
    virtual void reserved4() = 0;
    virtual void sleep(int) = 0;
    virtual void yield() = 0;
};
#ifdef AVS_LIQUID_LINK
class Particle;
#else
struct Particle;
#endif
struct Neighbors {
    Particle **entries;
    int capacity, count;
    float *values;
    __declspec(noinline) void append(Particle *, float);
    __declspec(noinline) Neighbors();
    ~Neighbors();
};
#ifdef AVS_LIQUID_LINK
extern unsigned long long particleCount;
#else
unsigned long long particleCount;
#endif
// Counter names follow the observed constructor and destructor discriminants.
extern int kind2Count, kind1Count;
struct Manager;
extern Manager *manager;
extern float sqrtTable[200001];
extern "C" double __cdecl sqrt(double);
#pragma intrinsic(sqrt)
__forceinline float fastRoot(float square) {
    if (square <= 200.0)
        return sqrtTable[static_cast<unsigned>(square * 1000.f)];
    return static_cast<float>(sqrt(static_cast<double>(square)));
}
struct Velocity {
    float x, y;
    __forceinline float magnitude() const {
        float square = y * y;
        square += x * x;
        return fastRoot(square);
    }
    void operator*=(float k) {
        x *= k;
        y *= k;
    }
};
static_assert(sizeof(Velocity) == 8, "two velocity components");
#ifdef AVS_LIQUID_LINK
class Particle {
  public:
#else
struct Particle {
#endif
    // The direct allocation path keeps the constructor cleanup separate
    // from the lock guard in createStatic.
    static __forceinline void *operator new(unsigned size) {
        ++allocationCount;
        if (allocator)
            return allocator->allocate(size);
        if (auto result = malloc(size))
            return result;
        throw std::bad_alloc();
    }

    __declspec(noinline) Particle(float, float, int, Manager *);
    virtual ~Particle();
    __declspec(noinline) void limitVelocity();
    __declspec(noinline) void computeWeights();
    bool disabled;
    struct Position {
        float x, y;
    };
    static_assert(sizeof(Position) == 8, "two position components");
    Position origin;
    float auxX, auxY;
    Position displayed;
    Velocity velocity;
    float state28, value2c, value30, state34, state38, state3c, state40;
    int type;
    bool state48;
    float state4c, state50;
    Particle *next, *previous;
    Particle *nextInCell;
    Particle *previousInCell;
    Manager *owner;
    unsigned generation;
    Neighbors near, weights;
};
static_assert(sizeof(Particle) == 0x8c, "particle allocation");
extern Signal *workSignal;
extern Thread *thread;
extern unsigned updateRequests;
extern bool paused;
extern bool updating;
extern int screenX, screenY, margin;
#ifdef AVS_LIQUID_LINK
extern Particle *dynamicHead, *staticHead;
#else
Particle *dynamicHead, *staticHead;
#endif
struct Plotter;
struct PlotImage;
#ifdef AVS_LIQUID_LINK
struct IEngine : IUnknown {};
class Engine : public IEngine {
#else
class Engine : public IUnknown {
#endif
  public:
    __declspec(noinline) int hitQuery(float, float, float, float, int, bool);
    Engine();
    __declspec(noinline) int step();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int update();
    virtual int plot(Plotter *, PlotImage *);
    virtual int dynamic(float, float, float, float);
    virtual int createStatic(float, float);
    virtual int queueClear();
    virtual int clear();
    virtual int remove(Particle *);
    virtual int setSpace(int, int, int);
    virtual ~Engine();
    long references;
};
struct Manager {
    Manager();
    __declspec(noinline) int resize(int, int);
    __declspec(noinline) void positionNeighbors(Neighbors *, float, float);
    __declspec(noinline) void nearby(Neighbors *, Particle *);
    __declspec(noinline) void insertParticle(Particle *);
    ~Manager() {
        resize(0, 0);
    }
    static void *operator new(unsigned);
    struct Grid {
        unsigned generation;
        Particle **cells;
    };
    Grid staticGrid, dynamicGrid;
    int width, height, size;
    unsigned short *density, *hits;
};
static_assert(sizeof(Manager) == 0x24, "manager allocation");
extern Manager *manager;
extern Engine *engine;
void clearDynamic() {
    for (auto p = dynamicHead; p;) {
        auto next = p->next;
        engine->remove(p);
        p = next;
    }
    auto m = manager;
    memset(m->dynamicGrid.cells, 0, m->width * m->height * 4);
    ++m->dynamicGrid.generation;
}
extern Mutex mutexStorage;
// Static initialization and atexit callback for the module-wide mutex.
extern "C" void __cdecl _Mtx_init_in_situ(Mutex *, int);
extern "C" void __cdecl _Mtx_destroy_in_situ(Mutex *);
extern "C" int __cdecl atexit(void(__cdecl *)());
#ifdef AVS_LIQUID_LINK
extern "C" __declspec(code_seg(".text$yd")) void __cdecl destroyMutex() {
#else
extern "C" void __cdecl destroyMutex() {
#endif
    _Mtx_destroy_in_situ(&mutexStorage);
}
#ifdef AVS_LIQUID_LINK
extern "C" __declspec(code_seg(".text$di")) void __cdecl initializeMutex() {
#else
extern "C" void __cdecl initializeMutex() {
#endif
    _Mtx_init_in_situ(&mutexStorage, 2);
    atexit(destroyMutex);
}
struct Guard {
    Mutex &mutex;
    Guard(Mutex &m) : mutex(m) {
        m.lock();
    }
    ~Guard();
};
int Engine::clear() {
    Guard guard(mutexStorage);
    for (auto p = staticHead; p;) {
        auto next = p->next;
        engine->remove(p);
        p = next;
    }
    auto m = manager;
    memset(m->staticGrid.cells, 0, m->width * m->height * 4);
    ++m->staticGrid.generation;
    updating = true;
    return 0;
}
Guard::~Guard() {
    mutex.unlock();
}
// Preserve the standalone destructor handler and the inlined cleanup in both area operations.
__declspec(nothrow) __forceinline void releaseNeighborBuffer(void *address) {
    if (address) {
        --bufferAllocationCount;
        if (allocator)
            static_cast<AllocationService *>(allocator)->deallocate(address);
        else
            free(address);
    }
}
Neighbors::~Neighbors() {
    releaseNeighborBuffer(entries);
    releaseNeighborBuffer(values);
}
Particle::~Particle() {
    --particleCount;
    if (type == 2)
        --kind2Count;
    else if (type == 1)
        --kind1Count;
}
Engine::~Engine() {
    if (manager) {
        delete manager;
        manager = nullptr;
    }
}
int __stdcall Engine::query(const Id &, void **) {
    return 0x80004002;
}
unsigned __stdcall Engine::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall Engine::release() {
    long remaining = _InterlockedDecrement(&references);
    if (!remaining) {
        delete this;
        return 0;
    }
    return references;
}
int Engine::update() {
    ++updateRequests;
    workSignal->signal();
    return 0;
}
int Engine::remove(Particle *p) {
    auto next = p->next;
    auto previous = p->previous;
    if (next)
        next->previous = previous;
    if (previous)
        previous->next = next;
    dynamicHead = dynamicHead == p ? next : dynamicHead;
    staticHead = staticHead == p ? next : staticHead;
    p->next = nullptr;
    p->previous = nullptr;
    delete p;
    return 0;
}
int Engine::setSpace(int x, int y, int edge) {
    if (!paused && updating == true) {
        workSignal->signal();
        for (int i = 0; i < 100; ++i) {
            if (!updating)
                break;
            thread->yield();
        }
    }
    screenX = x;
    screenY = y;
    margin = edge;
    updating = true;
    return 0;
}
} // namespace Liquid
} // namespace AVS

namespace AVS {
namespace Liquid {
extern IUnknown *instance, *servicedea5c, *servicedea4c, *servicedea3c, *servicedea50, *servicedea40;
extern Registry *registry;
extern Logger *logger;
extern "C" int __stdcall avs_release_instance() {
    if (instance) {
        if (registry)
            registry->remove(instance);
        if (instance->release() && logger)
            logger->warn(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(refError));
    }
    drop(thread);
    drop(servicedea5c);
    drop(servicedea4c);
    drop(servicedea3c);
    drop(servicedea50);
    drop(servicedea40);
    drop(registry);
    drop(allocator);
    if (logger)
        logger->info(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(stopped));
    drop(logger);
    return 0;
}
} // namespace Liquid
} // namespace AVS

void *__cdecl operator new(unsigned size) {
    return allocateStorage(size);
}
void *__cdecl operator new[](unsigned size) {
    ++bufferAllocationCount;
    if (allocator)
        return allocator->allocate(size);
    if (auto p = malloc(size))
        return p;
    throw std::bad_alloc();
}
void __cdecl operator delete[](void *p) noexcept {
    --bufferAllocationCount;
    if (allocator)
        allocator->deallocate(p);
    else
        free(p);
}
namespace AVS {
namespace Liquid {
struct App : IUnknown {
    virtual void r3() = 0;
    virtual void r4() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void r7() = 0;
    virtual int width() = 0;
    virtual int height() = 0;
};
struct CounterService : IUnknown {
    virtual IUnknown *create(const char *) = 0;
};
struct WorkThread : IUnknown {
    virtual void start() = 0;
};
int __stdcall worker(Engine *);
struct ThreadService : IUnknown {
    virtual WorkThread *create(int(__stdcall *)(Engine *), Engine *) = 0;
    virtual Signal *signal() = 0;
};
extern WorkThread *workThread;
extern int defaultWidth, defaultHeight;
#ifdef AVS_LIQUID_LINK
int defaultWidth = 1920;
#endif
extern float areaX, areaY;
extern float screenWidth, screenHeight;
extern unsigned neighborOffsets[36], neighborCount;
inline void *Manager::operator new(unsigned size) {
    if (allocator)
        return allocator->allocate(size);
    if (auto p = malloc(size))
        return p;
    throw std::bad_alloc();
}
inline Manager::Manager() {
    width = 0;
    height = 0;
    size = 0;
    staticGrid.cells = nullptr;
    staticGrid.generation = 0;
    dynamicGrid.cells = nullptr;
    dynamicGrid.generation = 0;
    memset(neighborOffsets, 0, sizeof(neighborOffsets));
    neighborCount = 0;
    density = nullptr;
    hits = nullptr;
}
inline Engine::Engine() : references(0) {
    ++allocationCount;
    engine = this;
    dynamicHead = nullptr;
    staticHead = nullptr;
    kind1Count = 0;
    kind2Count = 0;
    manager = new Manager;
    setSpace(defaultWidth, defaultHeight, 128);
    screenWidth = (float)defaultWidth;
    screenHeight = (float)defaultHeight;
    areaX = 0;
    areaY = 0;
}
int registerScript();
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(LIQUID_VALUE(allocatorId), reinterpret_cast<void **>(&allocator));
    if (host->query(LIQUID_VALUE(registryId), reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    host->query(LIQUID_VALUE(loggerId), reinterpret_cast<void **>(&logger));
    App *app = nullptr;
    host->query(LIQUID_VALUE(appId), reinterpret_cast<void **>(&app));
    if (app) {
        defaultWidth = app->width();
        defaultHeight = app->height();
        app->release();
    }
    host->query(LIQUID_VALUE(counterId), reinterpret_cast<void **>(&servicedea50));
    if (servicedea50) {
        servicedea3c = static_cast<CounterService *>(servicedea50)->create(LIQUID_VALUE(staticCounterName));
        servicedea4c = static_cast<CounterService *>(servicedea50)->create(LIQUID_VALUE(dynamicCounterName));
    }
    host->query(LIQUID_VALUE(threadServiceId), reinterpret_cast<void **>(&servicedea5c));
    if (!servicedea5c)
        return 0x80004005;
    host->query(LIQUID_VALUE(threadId), reinterpret_cast<void **>(&thread));
    if (!thread)
        return 0x80004005;
    Engine *created = new Engine;
    if (!created) {
        instance = created;
        if (logger)
            logger->error(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(allocationFailure));
        return 0x80004005;
    }
    workThread = static_cast<ThreadService *>(servicedea5c)->create(worker, created);
    workSignal = static_cast<ThreadService *>(servicedea5c)->signal();
    workThread->start();
    instance = created;
    registry->add(created);
    instance->retain();
    if (host->query(LIQUID_VALUE(scriptId), reinterpret_cast<void **>(&servicedea40)) < 0) {
        if (logger)
            logger->warn(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(missingScript));
    } else if (registerScript() < 0) {
        if (logger)
            logger->error(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(bindingFailure));
    }
    // The comparison is unsigned, but convert the signed index to float.
    for (int i = 0; i <= 200000u; ++i)
        sqrtTable[i] = (float)sqrt(i / 1000.0f);
    if (logger)
        logger->info(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(started));
    return 0;
}

int Manager::resize(int w, int h) {
    width = w * 3;
    height = h * 3;
    size = width * height;
    if (staticGrid.cells) {
        delete[] staticGrid.cells;
        staticGrid.cells = nullptr;
    }
    if (size) {
        staticGrid.cells = new Particle *[size];
        memset(staticGrid.cells, 0, width * height * sizeof(Particle *));
        ++staticGrid.generation;
    }
    ++staticGrid.generation;
    if (dynamicGrid.cells) {
        delete[] dynamicGrid.cells;
        dynamicGrid.cells = nullptr;
    }
    if (size) {
        dynamicGrid.cells = new Particle *[size];
        memset(dynamicGrid.cells, 0, width * height * sizeof(Particle *));
        ++dynamicGrid.generation;
    }
    ++dynamicGrid.generation;
    memset(neighborOffsets, 0, sizeof(neighborOffsets));
    neighborCount = 0;
    for (long long row = -3; row <= 3; ++row)
        for (long long col = -3; col <= 3; ++col) {
            if (sqrt((double)(row * row + col * col)) <= 3.0)
                neighborOffsets[neighborCount++] = (unsigned)(row * width + col);
        }
    if (density)
        delete[] density;
    if (hits)
        delete[] hits;
    if (size) {
        density = new unsigned short[size];
        memset(density, 0, size * sizeof(unsigned short));
        hits = new unsigned short[size];
        memset(hits, 0, size * sizeof(unsigned short));
    }
    return 0;
}
} // namespace Liquid
} // namespace AVS

namespace AVS {
namespace Liquid {
extern Command commands[4096];
extern unsigned readPosition, writePosition;
int Engine::queueClear() {
    for (int i = 0; i < 500; ++i) {
        if (((writePosition + 1) & 0xfff) != readPosition)
            break;
        workSignal->signal();
        thread->sleep(1);
    }
    if (((writePosition + 1) & 0xfff) == readPosition) {
        if (logger)
            logger->warn(LIQUID_VALUE(logFormat), LIQUID_VALUE(moduleName), LIQUID_VALUE(queueOverflow));
        return 0x80004005;
    }
    auto command = &commands[writePosition];
    writePosition = (writePosition + 1) & 0xfff;
    command->type = 4;
    command->callback.clear = clearDynamic;
    return 0;
}

void __stdcall createDynamic(float, float, float, float);
int Engine::dynamic(float x, float y, float vx, float vy) {
    unsigned next = (writePosition + 1) & 0xfff;
    if (next != readPosition) {
        auto command = &commands[writePosition];
        writePosition = next;
        command->type = 1;
        command->payload[0] = x;
        command->payload[1] = y;
        command->payload[2] = vx;
        command->payload[3] = vy;
        command->callback.dynamic = createDynamic;
    }
    return 0;
}

struct PlotImage : IUnknown {
    virtual void imageReserved3() = 0;
    virtual void imageReserved4() = 0;
    virtual void imageReserved5() = 0;
    virtual void imageReserved6() = 0;
    virtual void imageReserved7() = 0;
    virtual void imageReserved8() = 0;
    virtual void imageReserved9() = 0;
    virtual void imageReserved10() = 0;
    virtual void imageReserved11() = 0;
    virtual void imageReserved12() = 0;
    virtual int getSize(float *, float *, float *) = 0;
};
struct Plotter : IUnknown {
    virtual void plotterReserved3() = 0;
    virtual int useImage(PlotImage *) = 0;
    virtual void plotterReserved5() = 0;
    virtual void plotterReserved6() = 0;
    virtual void plotterReserved7() = 0;
    virtual int apply(int, float) = 0;
    virtual void plotterReserved9() = 0;
    virtual void plotterReserved10() = 0;
    virtual void plotterReserved11() = 0;
    virtual int move(float, float, float) = 0;
};
int Engine::plot(Plotter *plotter, PlotImage *image) {
    if (!dynamicHead || !plotter || !image)
        return 0x80004005;
    auto p = dynamicHead;
    float w, h, z;
    image->getSize(&w, &h, &z);
    w *= -0.5;
    h *= -0.5;
    for (; p; p = p->next) {
        if (!p->disabled) {
            plotter->useImage(image);
            plotter->move(p->displayed.x + w - margin, p->displayed.y + h - margin, 0.f);
            plotter->apply(2, 1.f);
        }
    }
    return 0;
}

extern float initialParticleValue;
Neighbors::Neighbors() {
    entries = new Particle *[32];
    values = new float[32];
    capacity = 32;
    count = 0;
}
Particle::Particle(float initialX, float initialY, int kind, Manager *context) {
    ++particleCount;
    origin.x = initialX;
    origin.y = initialY;
    disabled = false;
    type = kind;
    velocity.y = 0.f;
    velocity.x = 0.f;
    state28 = 0.f;
    value2c = initialParticleValue;
    value30 = 0.f;
    state38 = 0.f;
    state34 = 0.f;
    state40 = 0.f;
    state3c = 0.f;
    state48 = false;
    state50 = 0.f;
    state4c = 0.f;
    displayed.x = 0.f;
    displayed.y = 0.f;
    auxX = 0.f;
    auxY = 0.f;
    owner = context;
    generation = 0;
    next = nullptr;
    previous = nullptr;
    nextInCell = nullptr;
    previousInCell = nullptr;
    if (kind == 2) {
        ++kind2Count;
        value30 = 7.5f;
    } else if (kind == 1) {
        ++kind1Count;
    }
}
void __stdcall createDynamic(float x, float y, float vx, float vy) {
    auto p = new Particle(x + margin, y + margin, 1, manager);
    auto first = dynamicHead;
    dynamicHead = p;
    p->next = first;
    if (first)
        first->previous = p;
    p->velocity.x += vx;
    p->velocity.y += vy;
}
int Engine::createStatic(float x, float y) {
    Guard guard(mutexStorage);
    auto p = new Particle(x + margin, y + margin, 2, manager);
    auto first = staticHead;
    staticHead = p;
    p->next = first;
    if (first)
        first->previous = p;
    updating = true;
    return 0;
}

extern unsigned processedRequests;
#ifdef AVS_LIQUID_LINK
#define iterationScale solver.iterationScale
#define velocityLimit solver.velocityLimit
extern float pressureScale;
#else
extern float iterationScale, velocityLimit, pressureScale;
#endif
extern "C" void *__cdecl memcpy(void *, const void *, unsigned);
int __stdcall worker(Engine *engine) {
    for (;;) {
        workSignal->wait();
        Guard guard(mutexStorage);
        while (readPosition != writePosition) {
            auto command = &commands[readPosition];
            readPosition = (readPosition + 1) & 0xfff;
            unsigned callbackBits;
            memcpy(&callbackBits, &command->callback, sizeof(callbackBits));
            if (callbackBits) {
                switch (command->type) {
                case 1:
                    command->callback.dynamic(command->payload[0], command->payload[1], command->payload[2],
                                              command->payload[3]);
                    break;
                case 2:
                    command->callback.pair(command->payload[0], command->payload[1]);
                    break;
                case 4:
                case 5:
                    command->callback.clear();
                    break;
                case 7:
                    command->callback.six(command->payload[0], command->payload[1], command->payload[2],
                                          command->payload[3], command->payload[4], command->payload[5]);
                    break;
                case 8:
                    command->callback.five(command->optionPayload.values[0], command->optionPayload.values[1],
                                           command->optionPayload.values[2], command->optionPayload.values[3],
                                           command->optionPayload.option);
                    break;
                }
                command->type = 0;
                command->callback.clear = nullptr;
            }
        }
        if (kind1Count == 0) {
            auto m = manager;
            if (m->hits && m->density) {
                memcpy(m->density, m->hits, m->size * 2);
                memset(m->hits, 0, m->size * 2);
            }
            if (updating == true)
                engine->step();
        } else if (!paused) {
            unsigned count = updateRequests - processedRequests;
            if (count > 4) {
                processedRequests = updateRequests - 3;
                count = 3;
            }
            iterationScale = float(4 - count);
            if (iterationScale < 2.f)
                iterationScale = 2.f;
            pressureScale = float(count - 1) * 1.25f + 1.5f;
            velocityLimit = float(count) * 2.5f;
            initialParticleValue = float(count) * 0.045f;
            engine->step();
            if (updateRequests % 3 == 0)
                engine->step();
            processedRequests += count;
        }
    }
}
extern const float interactionRadius;
void Neighbors::append(Particle *p, float weight) {
    if (count >= capacity) {
        int growth = capacity;
        if (growth > 1024)
            growth = 1024;
        auto nextEntries = new Particle *[capacity + growth];
        auto nextValues = new float[capacity + growth];
        memcpy(nextEntries, entries, capacity * sizeof(*entries));
        memcpy(nextValues, values, capacity * sizeof(*values));
        capacity += growth;
        delete[] entries;
        entries = nextEntries;
        delete[] values;
        values = nextValues;
    }
    entries[count] = p;
    values[count] = weight;
    ++count;
}
// The second distance still uses different SSE registers in this pending method.
void Particle::computeWeights() {
    if (type != 1)
        return;
    owner->nearby(&near, this);
    float total = 0.f;
    for (int i = 0; i < near.count; ++i) {
        auto p = near.entries[i];
        float dx = origin.x - p->origin.x;
        float dy = origin.y - p->origin.y;
        float distance = fastRoot(dx * dx + dy * dy);
        float weight =
            distance != 0.f && distance < interactionRadius ? interactionRadius / distance - 1.f : 0.f;
        total += weight;
    }
    weights.count = 0;
    state4c = 0.f;
    for (int i = 0; i < near.count; ++i) {
        auto p = near.entries[i];
        float dx = origin.x - p->origin.x;
        float dy = origin.y - p->origin.y;
        float distance = fastRoot(dx * dx + dy * dy);
        float weight =
            0.f != distance && distance < interactionRadius ? interactionRadius / distance - 1.f : 0.f;
        weights.append(p, weight);
        state4c += weight;
    }
    state50 = (total - 1.4f) * -0.033f * 20.f * 1.4f / (pressureScale * pressureScale * 1.4f * 2.f * 1.5f);
    state48 = total < 1.4f * 1.4f;
    if (state48)
        value30 = 0.f;
}

// Both coordinate and particle searches count queries separately from allocations.
#ifdef AVS_LIQUID_LINK
extern unsigned long long neighborQueries;
#else
unsigned long long neighborQueries;
#endif
extern "C" double __cdecl floor(double);
__declspec(noinline) void Manager::nearby(Neighbors *result, Particle *particle) {
    ++neighborQueries;
    result->count = 0;
    int col = (int)floor((double)(particle->origin.x * 3.f / interactionRadius));
    int row = (int)floor((double)(particle->origin.y * 3.f / interactionRadius));
    if (col < 0 || col > width - 1 || row < 0 || row > height - 1)
        return;
    int cell = row * width + col;
    for (int i = 0; i < (int)neighborCount; ++i) {
        int index = cell + (int)neighborOffsets[i];
        if (index < 0 || index >= size)
            continue;
        for (auto p = dynamicGrid.cells[index]; p; p = p->nextInCell)
            if (p->disabled != true && particle != p && p->generation == dynamicGrid.generation)
                result->append(p, 0.f);
        for (auto p = staticGrid.cells[index]; p; p = p->nextInCell)
            if (p->disabled != true && particle != p && p->generation == staticGrid.generation)
                result->append(p, 0.f);
    }
}

__declspec(noinline) void Manager::positionNeighbors(Neighbors *result, float x, float y) {
    ++neighborQueries;
    auto m = manager;
    result->count = 0;
    int col = (int)floor((double)(x * 3.f / interactionRadius));
    int row = (int)floor((double)(y * 3.f / interactionRadius));
    if (col < 0 || col > m->width - 1 || row < 0 || row > m->height - 1)
        return;
    int cell = row * m->width + col;
    for (int i = 0; i < (int)neighborCount; ++i) {
        int index = cell + (int)neighborOffsets[i];
        if (index < 0 || index >= m->size)
            continue;
        // Cell membership uses the link at +0x5c, independent of the global list.
        for (auto p = m->dynamicGrid.cells[index]; p; p = p->nextInCell)
            if (p->disabled != true && p->generation == m->dynamicGrid.generation)
                result->append(p, 0.f);
        for (auto p = m->staticGrid.cells[index]; p; p = p->nextInCell)
            if (p->disabled != true && p->generation == m->staticGrid.generation)
                result->append(p, 0.f);
    }
}

#if defined(_MSC_VER) && !defined(__clang__)
// These register-only SSE2 intrinsics use the natural alignment of their lanes.
// No vector is loaded from or stored to memory.
typedef union __declspec(intrin_type) __m128i { int lanes[4]; } __m128i;
typedef union __declspec(intrin_type) __m128 { float lanes[4]; } __m128;
extern "C" __m128i _mm_cvtsi32_si128(int);
extern "C" __m128 _mm_cvtepi32_ps(__m128i);
extern "C" float _mm_cvtss_f32(__m128);
#pragma intrinsic(_mm_cvtsi32_si128, _mm_cvtepi32_ps, _mm_cvtss_f32)
#endif

static __forceinline int readGridDepth(Manager *m, int columnIndex, float row, bool clear) {
    unsigned short *density = m->density;
#if defined(_MSC_VER) && !defined(__clang__)
    const float column = _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(columnIndex)));
#else
    const float column = float(columnIndex);
#endif
    if (!density)
        return 0;
    const int u = int(floor(double(column * 3.f / interactionRadius)));
    const int v = int(floor(double(row)));
    if (u < 0)
        return 0;
    const int w = m->width;
    if (u > w - 1 || v < 0 || v > m->height - 1)
        return 0;
    const int index = v * w + u;
    const unsigned short old = density[index];
    if (clear == 1) {
        density[index] = 0;
        m->hits[index] = 0;
    }
    return static_cast<short>(old);
}

// Used by both the read-only and clearing script callbacks.
__declspec(noinline) int Engine::hitQuery(float x, float y, float a, float b, int mode, bool clear) {
    int result = 0;
    x += margin;
    y += margin;
    float cx = x, cy = y;
    float halfA = a * .5f, halfB = b * .5f;
    float centerX = cx + halfA, centerY = cy + halfB;
    float ratio = halfB / halfA;
    int y0 = int(cy), y1 = int(cy + b);
    for (int i = y0; i < y1; i += 4) {
        int j = int(cx);
        if (j >= int(cx + a))
            continue;
        const float fi = float(i);
        const float row = fi * 3.f / interactionRadius;
        for (; j < int(cx + a); j += 4) {
            auto m = manager;
            if (mode == 2) {
                float dx = float(j) - centerX;
                float dy = (fi - centerY) * ratio;
                if (dy * dy + dx * dx > halfA * halfA)
                    continue;
            }
            result += readGridDepth(m, j, row, clear);
        }
    }
    return result;
}

// The grid advances by converting each floating-point step back to an integer.
void __stdcall externalVelocity(float x, float y, float width, float height, float vx, float vy) {
    Neighbors neighbors;
    float baseX = margin + x;
    float baseY = margin + y;
    int row = (int)baseY, bottom = (int)(baseY + height);

    for (; row < bottom; row = (int)((float)row + interactionRadius)) {
        for (int col = int(baseX); col < int(baseX + width); col = (int)((float)col + interactionRadius)) {
            manager->positionNeighbors(&neighbors, (float)col, (float)row);
            for (int i = 0; i < neighbors.count; ++i) {
                auto p = neighbors.entries[i];
                if (p && p->type == 1) {
                    p->velocity.x = vx + p->velocity.x;
                    p->velocity.y = vy + p->velocity.y;
                    p->limitVelocity();
                }
            }
        }
    }
}
void Particle::limitVelocity() {
    float speed = velocity.magnitude();
    if (speed > velocityLimit)
        velocity *= velocityLimit / speed;
}

void __stdcall killArea(float x, float y, float a, float b, int mode) {
    Neighbors neighbors;
    float cx = float(margin) + x, cy = float(margin) + y;
    float right = cx + a;
    float halfA = a * .5f;
    float bottom = cy + b;
    float halfB = b * .5f;
    float centerX = cx + halfA, centerY = cy + halfB;
    float ratio = halfB / halfA;
    int y0 = int(cy), y1 = int(bottom);
    int x1 = 0;
    if (y0 < y1)
        x1 = int(right);
    for (int row = y0; row < y1; row = int(float(row) + interactionRadius)) {
        for (int col = int(cx); col < x1; col = int(float(col) + interactionRadius)) {
            manager->positionNeighbors(&neighbors, float(col), float(row));
            for (int i = 0; i < neighbors.count; ++i) {
                auto p = neighbors.entries[i];
                if (p && p->type == 1 && p->disabled != true) {
                    if (mode == 2) {
                        float dx = p->displayed.x - centerX;
                        float dy = (p->displayed.y - centerY) * ratio;
                        if (dy * dy + dx * dx < halfA * halfA)
                            p->disabled = true;
                    } else if (p->displayed.x >= cx && p->displayed.y >= cy && p->displayed.x < right &&
                               p->displayed.y < bottom) {
                        p->disabled = true;
                    }
                }
            }
        }
    }
}
} // namespace Liquid
} // namespace AVS

#include "bindings.hpp"

namespace AVS {
namespace Liquid {
struct FrameCounter : IUnknown {
    virtual void record(int) = 0;
};
extern "C" long long peakQueries;
extern "C" int resetQueries;
extern "C" int __stdcall avs_interactive() {
    if (instance)
        static_cast<Engine *>(instance)->update();
    if (servicedea4c)
        static_cast<FrameCounter *>(servicedea4c)->record(kind1Count);
    if (servicedea3c)
        static_cast<FrameCounter *>(servicedea3c)->record(kind2Count);
    static long long lastTime = thread->ticks();
    auto now = thread->ticks();
    if (resetQueries >= 0) {
        neighborQueries = 0;
        peakQueries = 0;
    }
    if (now - lastTime > 1000) {
        if (peakQueries < (long long)neighborQueries)
            peakQueries = neighborQueries;
        neighborQueries = 0;
        lastTime = now;
    }
    return 0;
}
} // namespace Liquid
} // namespace AVS

namespace AVS {
namespace Liquid {
void Manager::insertParticle(Particle *p) {
    auto m = this;
    int col = (int)floor((double)(p->origin.x * 3.f / interactionRadius));
    int row = (int)floor((double)(p->origin.y * 3.f / interactionRadius));
    if (col < 0 || col > m->width - 1 || row < 0 || row > m->height - 1)
        return;
    int index = row * m->width + col;
    Manager::Grid *grid = nullptr;
    if (p->type & 1)
        grid = &m->dynamicGrid;
    else if (p->type & 2)
        grid = &m->staticGrid;
    if (!grid)
        return;
    if (p->generation != grid->generation) {
        p->nextInCell = nullptr;
        p->previousInCell = nullptr;
    }
    auto old = grid->cells[index];
    grid->cells[index] = p;
    if (old)
        old->previousInCell = p;
    p->nextInCell = old;
    p->previousInCell = nullptr;
    p->generation = grid->generation;
    ++m->hits[index];
}

extern "C" double __cdecl ceil(double);
// Pending. The floating-point passes still have different scheduling and stack slots.
int Engine::step() {
    if (!manager)
        return 0x80004005;
    if (updating == true) {
        resetQueries = 10;
        manager->resize(int(ceil((screenX + 2 * margin) / interactionRadius)),
                        int(ceil((screenY + 2 * margin) / interactionRadius)));
        for (auto p = staticHead; p; p = p->next)
            manager->insertParticle(p);
        updating = false;
    }
    for (auto particle = dynamicHead; particle; particle = particle->next) {
        particle->owner->nearby(&particle->near, particle);
        float sumX = 0.f;
        float sumY = 0.f;
        for (int i = 0; i < particle->near.count; ++i) {
            auto neighbor = particle->near.entries[i];
            float dx = particle->origin.x - neighbor->origin.x;
            float dy = particle->origin.y - neighbor->origin.y;
            float distance = fastRoot(dy * dy + dx * dx);
            float weight =
                distance != 0.f && distance < interactionRadius ? interactionRadius / distance - 1.f : 0.f;
            float vx = neighbor->velocity.x - particle->velocity.x;
            float vy = neighbor->velocity.y - particle->velocity.y;
            sumX = vx * weight + sumX;
            sumY = vy * weight + sumY;
        }
        particle->state34 = sumX * 0.1071428656578064f;
        particle->state38 = sumY * 0.1071428656578064f;
    }

    for (auto p = dynamicHead; p; p = p->next) {
        float vy = (p->state38 * .25f + p->value2c) * pressureScale + p->velocity.y;
        float vx = (p->state34 * .25f + p->state28) * pressureScale + p->velocity.x;
        p->velocity.y = vy;
        p->velocity.x = vx;
        float speed = p->velocity.magnitude();
        if (speed > velocityLimit) {
            float scale = velocityLimit / speed;
            vx = p->velocity.x *= scale;
            vy = p->velocity.y *= scale;
        }
        p->auxX = p->origin.x;
        p->auxY = p->origin.y;
        p->origin.x = vx * pressureScale + p->origin.x;
        p->origin.y = vy * pressureScale + p->origin.y;
    }
    for (auto p = dynamicHead; p;) {
        auto next = p->next;
        float x = p->origin.x, y = p->origin.y;
        bool discard = p->disabled == true || x < 0.f || x >= float(screenX + 2 * margin) ||
                       y < 0.f || y >= float(screenY + 2 * margin);
        if (!discard) {
            // The x86 path reads width and height separately after the lower bounds.
            const float left = areaX;
            if (x < left)
                discard = true;
            else {
                const float top = areaY;
                discard = y < top || x > static_cast<const volatile float &>(screenWidth) + left ||
                          y > static_cast<const volatile float &>(screenHeight) + top;
            }
        }
        if (discard)
            remove(p);
        p = next;
    }

    auto m = manager;
    memset(m->dynamicGrid.cells, 0, m->width * m->height * sizeof(Particle *));
    ++m->dynamicGrid.generation;

    for (auto p = dynamicHead; p; p = p->next)
        manager->insertParticle(p);

    for (auto p = dynamicHead; p; p = p->next)
        p->computeWeights();

    auto head = dynamicHead;
    int iterations = static_cast<int>(iterationScale);
    for (int i = 0; i < iterations; ++i) {
        for (auto p = dynamicHead; p; p = p->next) {
            if (p->state48)
                continue;
            if (p->type != 1) {
                p->value30 = 7.5f;
                continue;
            }
            float sum = 0.f;
            for (int j = 0; j < p->weights.count; ++j)
                sum += p->weights.entries[j]->value30 * p->weights.values[j];
            float value = (sum - p->state50) / p->state4c;
            p->value30 = value;
            if (value >= 7.f)
                p->disabled = true;
            if (value > 2.5f)
                p->value30 = 2.5f;
        }
    }

    for (auto particle = dynamicHead; particle; particle = particle->next) {
        float minimum = particle->value30;
        for (int j = 0; j < particle->near.count; ++j) {
            float v = particle->near.entries[j]->value30;
            minimum = v < minimum ? v : minimum;
        }
        const int count = particle->near.count;
        float correctionX = 0.f;
        float correctionY = 0.f;
        Particle **entry = particle->near.entries;
        // The reverse difference refreshes Y for the next pass through this loop.
        Particle::Position current = particle->origin;
        for (int i = 0; i < count; ++i) {
            Particle *neighbor = particle->near.entries[i];
            const float neighborX = neighbor->origin.x;
            current.x = particle->origin.x;
            float dx = current.x - neighborX;
            float dy = current.y - neighbor->origin.y;
            float square = dy * dy;
            square += dx * dx;
            float distance = fastRoot(square);
            float weight = distance != 0.f && distance < interactionRadius
                               ? interactionRadius / distance - 1.f
                               : 0.f;
            float reverseX = neighborX - particle->origin.x;
            current.y = particle->origin.y;
            // Only X survives the distance calculation. Re-read the entry for Y and pressure.
            neighbor = entry[i];
            float reverseY = neighbor->origin.y - current.y;
            float coefficient = (neighbor->value30 - minimum) / square;
            float contributionX = reverseX * coefficient;
            float contributionY = reverseY * coefficient;
            contributionX *= weight;
            contributionY = weight * contributionY;
            correctionX = contributionX + correctionX;
            correctionY = contributionY + correctionY;
        }
        particle->state3c = correctionX * 1.0714285373687744f;
        particle->state40 = correctionY * 1.0714285373687744f;
    }

    if (head) {
        float negativeScale = -pressureScale;
        for (auto p = head; p; p = p->next) {
            float oldX = p->velocity.x;
            float oldY = p->velocity.y;
            float nextX = negativeScale * p->state3c / 1.1f + oldX;
            float nextY = negativeScale * p->state40 / 1.1f + oldY;
            p->velocity.x = nextX;
            p->velocity.y = nextY;
            float speed = p->velocity.magnitude();
            if (speed > velocityLimit) {
                float scale = velocityLimit / speed;
                nextY = p->velocity.y * scale;
                nextX = p->velocity.x * scale;
                p->velocity.x = nextX;
                p->velocity.y = nextY;
            }
            float deltaX = nextX - oldX;
            float deltaY = nextY - oldY;
            float posX = deltaX * pressureScale + p->origin.x;
            float posY = deltaY * pressureScale + p->origin.y;
            p->origin.x = posX;
            p->origin.y = posY;
            p->displayed = p->origin;
        }
    }
    if (resetQueries >= 0)
        --resetQueries;
    m = manager;
    if (m->hits && m->density) {
        memcpy(m->density, m->hits, m->size * 2);
        memset(m->hits, 0, m->size * 2);
    }
    return 0;
}
} // namespace Liquid
} // namespace AVS

#ifdef AVS_LIQUID_LINK
#pragma section(".CRT$XCU", read)
extern "C" __declspec(allocate(".CRT$XCU")) void (__cdecl *const initializeLiquid)() = AVS::Liquid::initializeMutex;
#endif
