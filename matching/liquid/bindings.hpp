// Squirrel callbacks share the same host table as the registration routine.
namespace AVS {
namespace Liquid {
using Vm = void *;
using ScriptCallback = int(__cdecl *)(Vm);
struct ScriptService : IUnknown {
    virtual void reserved3() = 0;
    virtual Vm rootVm() = 0;
    void *reserved004[25];
    void(__cdecl *pop)(Vm, int);
    void *reserved06c[2];
    int(__cdecl *top)(Vm);
    void *reserved078[8];
    void(__cdecl *pushClosure)(Vm, ScriptCallback, int);
    void *reserved09c[4];
    void(__cdecl *pushString)(Vm, const char *, int);
    void(__cdecl *pushFloat)(Vm, float);
    void(__cdecl *pushInteger)(Vm, int);
    void(__cdecl *pushBool)(Vm, int);
    void *reserved0bc[12];
    int(__cdecl *getInteger)(Vm, int, int *);
    int(__cdecl *getFloat)(Vm, int, float *);
    int(__cdecl *getBool)(Vm, int, int *);
    void *reserved0f8[13];
    int(__cdecl *getInstance)(Vm, int, IUnknown **, int);
    void *reserved130[11];
    void(__cdecl *pushRoot)(Vm);
    void *reserved160[4];
    int(__cdecl *newSlot)(Vm, int, int);
    void *reserved174[26];
    int(__cdecl *error)(Vm, const char *);
};
__forceinline ScriptService *scriptApi() {
    return static_cast<ScriptService *>(servicedea40);
}
__forceinline void bind(Vm vm, const char *name, ScriptCallback callback) {
    scriptApi()->pushRoot(vm);
    scriptApi()->pushString(vm, name, -1);
    scriptApi()->pushClosure(vm, callback, 0);
    scriptApi()->newSlot(vm, -3, 0); // Status ignored; failure may leave registration operands.
    scriptApi()->pop(vm, 1);
}

void __stdcall externalVelocity(float, float, float, float, float, float);
int __cdecl plotCallback(Vm);
int __cdecl generateDynamicCallback(Vm);
int __cdecl generateStaticCallback(Vm);
int __cdecl hitTestCallback(Vm);
int __cdecl hitCountCallback(Vm);
int __cdecl externalVelocityCallback(Vm);
int __cdecl killCallback(Vm);
int __cdecl setWorldMetricsCallback(Vm);
int __cdecl clearDynamicsCallback(Vm);
int __cdecl clearStaticsCallback(Vm);
int __cdecl getDynamicCountCallback(Vm);
int __cdecl getStaticCountCallback(Vm);
int __cdecl setActiveAreaCallback(Vm);
int __cdecl setPauseCallback(Vm);
// The current return value cannot signal bind failure to the initializer.
int registerScript() {
    auto vm = scriptApi()->rootVm();
    bind(vm, LIQUID_VALUE(plotName), plotCallback);
    bind(vm, LIQUID_VALUE(generateDynamicName), generateDynamicCallback);
    bind(vm, LIQUID_VALUE(generateStaticName), generateStaticCallback);
    bind(vm, LIQUID_VALUE(hitTestName), hitTestCallback);
    bind(vm, LIQUID_VALUE(hitCountName), hitCountCallback);
    bind(vm, LIQUID_VALUE(externalVelocityName), externalVelocityCallback);
    bind(vm, LIQUID_VALUE(killName), killCallback);
    bind(vm, LIQUID_VALUE(setWorldMetricsName), setWorldMetricsCallback);
    bind(vm, LIQUID_VALUE(clearDynamicsName), clearDynamicsCallback);
    bind(vm, LIQUID_VALUE(clearStaticsName), clearStaticsCallback);
    bind(vm, LIQUID_VALUE(getDynamicCountName), getDynamicCountCallback);
    bind(vm, LIQUID_VALUE(getStaticCountName), getStaticCountCallback);
    bind(vm, LIQUID_VALUE(setActiveAreaName), setActiveAreaCallback);
    bind(vm, LIQUID_VALUE(setPauseName), setPauseCallback);
    return 0;
}

int __cdecl plotCallback(Vm vm) {
    if (scriptApi()->top(vm) != 3)
        return scriptApi()->error(vm, LIQUID_VALUE(plotError));
    IUnknown *source = nullptr;
    Plotter *plotter = nullptr;
    scriptApi()->getInstance(vm, 2, &source, 0);
    if (source)
        source->query(LIQUID_VALUE(plotterId), reinterpret_cast<void **>(&plotter));
    IUnknown *target = nullptr;
    PlotImage *image = nullptr;
    scriptApi()->getInstance(vm, 3, &target, 0);
    if (target)
        target->query(LIQUID_VALUE(plotImageId), reinterpret_cast<void **>(&image));
    static_cast<Engine *>(instance)->plot(plotter, image);
    if (plotter)
        plotter->release();
    if (image)
        image->release();
    return 0;
}

int __cdecl generateDynamicCallback(Vm vm) {
    int count = scriptApi()->top(vm) - 1;
    if (count != 2 && count != 4)
        return scriptApi()->error(vm, LIQUID_VALUE(dynamicError));
    float x, y, a = 0, b = 0;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    if (count == 4) {
        scriptApi()->getFloat(vm, 4, &a);
        scriptApi()->getFloat(vm, 5, &b);
    }
    static_cast<Engine *>(instance)->dynamic(x, y, a, b);
    return 0;
}

int __cdecl generateStaticCallback(Vm vm) {
    if (scriptApi()->top(vm) != 3)
        return scriptApi()->error(vm, LIQUID_VALUE(staticError));
    float x, y;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    static_cast<Engine *>(instance)->createStatic(x, y);
    return 0;
}

int __cdecl clearDynamicsCallback(Vm vm) {
    if (scriptApi()->top(vm) - 1 != 0)
        return scriptApi()->error(vm, LIQUID_VALUE(clearDynamicsError));
    static_cast<Engine *>(instance)->queueClear();
    return 0;
}

int __cdecl clearStaticsCallback(Vm vm) {
    if (scriptApi()->top(vm) - 1 != 0)
        return scriptApi()->error(vm, LIQUID_VALUE(clearStaticsError));
    static_cast<Engine *>(instance)->clear();
    return 0;
}

void __stdcall killArea(float, float, float, float, int);
int __cdecl hitCountCallback(Vm vm) {
    int count = scriptApi()->top(vm) - 1;
    if (count != 4 && count != 5)
        return scriptApi()->error(vm, LIQUID_VALUE(hitCountError));
    float x, y, a, b;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    scriptApi()->getFloat(vm, 4, &a);
    scriptApi()->getFloat(vm, 5, &b);
    int mode = 0;
    if (count == 5)
        scriptApi()->getInteger(vm, 6, &mode);
    int result = engine->hitQuery(x, y, a, b, mode, false);
    scriptApi()->pushInteger(vm, result);
    return 1;
}

int __cdecl killCallback(Vm vm) {
    int count = scriptApi()->top(vm);
    if (count != 5 && count != 6)
        return scriptApi()->error(vm, LIQUID_VALUE(killError));
    float x, y, a, b;
    int mode = 0;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    scriptApi()->getFloat(vm, 4, &a);
    scriptApi()->getFloat(vm, 5, &b);
    if (count == 6)
        scriptApi()->getInteger(vm, count, &mode);
    unsigned next = (writePosition + 1) & 0xfff;
    int result;
    if (next == readPosition)
        result = 0;
    else {
        auto command = &commands[writePosition];
        command->type = 8;
        command->optionPayload.values[0] = x;
        command->optionPayload.values[1] = y;
        command->optionPayload.values[2] = a;
        command->optionPayload.values[3] = b;
        command->optionPayload.option = mode;
        command->callback.five = killArea;
        writePosition = next;
        result = engine->hitQuery(x, y, a, b, mode, true);
    }
    scriptApi()->pushInteger(vm, result);
    return 1;
}

int __cdecl externalVelocityCallback(Vm vm) {
    if (scriptApi()->top(vm) != 7)
        return scriptApi()->error(vm, LIQUID_VALUE(velocityError));
    float a, b, c, d, e, f;
    scriptApi()->getFloat(vm, 2, &a);
    scriptApi()->getFloat(vm, 3, &b);
    scriptApi()->getFloat(vm, 4, &c);
    scriptApi()->getFloat(vm, 5, &d);
    scriptApi()->getFloat(vm, 6, &e);
    scriptApi()->getFloat(vm, 7, &f);
    unsigned next = (writePosition + 1) & 0xfff;
    if (next != readPosition) {
        auto command = &commands[writePosition];
        writePosition = next;
        command->payload[0] = a;
        command->payload[1] = b;
        command->payload[2] = c;
        command->payload[3] = d;
        command->payload[4] = e;
        command->type = 7;
        command->payload[5] = f;
        command->callback.six = externalVelocity;
    }
    return 0;
}

int __cdecl setWorldMetricsCallback(Vm vm) {
    if (scriptApi()->top(vm) != 4)
        return scriptApi()->error(vm, LIQUID_VALUE(worldMetricsError));
    float x, y, z;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    scriptApi()->getFloat(vm, 4, &z);
    static_cast<Engine *>(instance)->setSpace(int(x), int(y), int(z));
    return 0;
}

int __cdecl getDynamicCountCallback(Vm vm) {
    scriptApi()->pushInteger(vm, kind1Count);
    return 1;
}

int __cdecl getStaticCountCallback(Vm vm) {
    scriptApi()->pushInteger(vm, kind2Count);
    return 1;
}
// Arity alone does not establish valid float writes, integer range, or synchronization with worker reads.
int __cdecl setActiveAreaCallback(Vm vm) {
    if (scriptApi()->top(vm) != 5)
        return scriptApi()->error(vm, LIQUID_VALUE(activeAreaError));
    float x, y, width, height;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    scriptApi()->getFloat(vm, 4, &width);
    scriptApi()->getFloat(vm, 5, &height);
    areaX = float(int(x) + margin);
    areaY = float(int(y) + margin);
    screenWidth = float(int(width));
    screenHeight = float(int(height));
    return 0;
}

int __cdecl setPauseCallback(Vm vm) {
    if (scriptApi()->top(vm) != 2)
        return scriptApi()->error(vm, LIQUID_VALUE(pauseError));
    int value;
    scriptApi()->getBool(vm, 2, &value);
    paused = value == 1;
    return 0;
}
} // namespace Liquid
} // namespace AVS

extern "C" double __cdecl floor(double);
namespace AVS {
namespace Liquid {
// Pending. The rectangular column conversion still uses a separate input register.
static __forceinline bool sampleGrid(float x, double row) {
    const auto density = manager->density;
    if (!density)
        return false;
    const int u = int(floor(double(x * 3.f / interactionRadius)));
    const int v = int(floor(row));
    if (u < 0)
        return false;
    const int width = manager->width;
    return u <= width - 1 && v >= 0 && v <= manager->height - 1
           && density[v * width + u] != 0;
}
__forceinline int scanHit(float x, float y, float a, float b, int mode) {
    float cx = float(margin) + x, cy = float(margin) + y;
    float halfA = a * .5f, halfB = b * .5f;
    float centerX = cx + halfA, centerY = cy + halfB;
    float ratio = halfB / halfA;
    int y0 = int(cy), y1 = int(cy + b);
    int right = 0;
    if (y0 < y1)
        right = int(cx + a);
    for (int i = y0; i < y1; i += 4) {
        for (int j = int(cx); j < right; j += 4) {
            float fi = float(i);
            double gridY = double(fi * 3.f / interactionRadius);
            float column;
            if (mode == 2) {
                float dy = fi;
                dy -= centerY;
                column = float(j);
                dy *= ratio;
                float dx = column - centerX;
                dy *= dy;
                dy += dx * dx;
                if (dy > halfA * halfA)
                    continue;
            } else {
#if defined(_MSC_VER) && !defined(__clang__)
                column = _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(j)));
#else
                column = float(j);
#endif
            }
            if (sampleGrid(column, gridY))
                goto hit;
        }
    }
    return 0;
hit:
    return 1;
}
int __cdecl hitTestCallback(void *vm) {
    int count = scriptApi()->top(vm) - 1;
    if (count != 4 && count != 5)
        return scriptApi()->error(vm, LIQUID_VALUE(hitTestError));
    float x, y, a, b;
    scriptApi()->getFloat(vm, 2, &x);
    scriptApi()->getFloat(vm, 3, &y);
    scriptApi()->getFloat(vm, 4, &a);
    scriptApi()->getFloat(vm, 5, &b);
    int mode = 0;
    if (count == 5)
        scriptApi()->getInteger(vm, 6, &mode);
    int result = scanHit(x, y, a, b, mode);
    scriptApi()->pushBool(vm, result);
    return 1;
}
} // namespace Liquid
} // namespace AVS
