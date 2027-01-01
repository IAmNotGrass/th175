#include "interfaces.hpp"

// Model the MSVC x86 exception ABI without pulling in the C++ headers.
namespace std
{
struct Message
{
    const char *text;
    bool owned;
};

extern "C" void __cdecl __std_exception_copy(const Message *, Message *) noexcept;
extern "C" void __cdecl __std_exception_destroy(Message *) noexcept;

class exception
{
  public:
    exception(const exception &) noexcept;
    virtual ~exception() noexcept
    {
        __std_exception_destroy(&message);
    }
    virtual const char *what() const noexcept;

  protected:
    explicit exception(const char *literal) noexcept : message{}
    {
        message.text = literal;
    }
    Message message;
};

inline exception::exception(const exception &source) noexcept : message{}
{
    __std_exception_copy(&source.message, &message);
}

inline const char *exception::what() const noexcept
{
    return message.text ? message.text : avs::labels.unknownException;
}

class bad_alloc : public exception
{
  public:
    bad_alloc() noexcept;
    bad_alloc(const bad_alloc &) noexcept;
};

inline bad_alloc::bad_alloc() noexcept : exception(avs::labels.badAllocation)
{
}
inline bad_alloc::bad_alloc(const bad_alloc &source) noexcept : exception(source)
{
}

static_assert(sizeof(Message) == 8 && sizeof(exception) == 12 && sizeof(bad_alloc) == 12, "x86 only");
} // namespace std

// Placement new uses the supplied storage. The caller selects the host allocator or malloc.
inline void operator delete(void *, void *) noexcept
{
}
inline void *operator new(unsigned, void *storage) noexcept
{
    return storage;
}

void *operator new(unsigned size)
{
    ++avs::allocationCount;
    if (avs::memoryService)
        return avs::memoryService->allocate(size);
    void *result = avs::malloc(size);
    if (result)
        return result;
    throw std::bad_alloc();
}

namespace AVS
{
namespace DynamicTexture
{
Api *instance;
// Keep C4297 visible. The fallback can throw despite the C linkage and /EHsc.
extern "C" int __stdcall avs_initialize_instance(Unknown *host)
{
    host->query(labels.allocId, (void **)&memoryService);
    if (host->query(labels.registryId, (void **)&services.registry) < 0 ||
        host->query(labels.logId, (void **)&app.logService) < 0)
        return 0x80004005;
    if (host->query(labels.windowId, (void **)&app.gameApp) < 0)
    {
        app.logService->error(labels.format2, labels.module2, labels.noGameApp);
        return 0x80004005;
    }
    screenWidth = app.gameApp->windowWidth();
    app.screenHeight = app.gameApp->windowHeight();
    if (host->query(labels.compositionId, (void **)&app.composition) < 0)
    {
        if (app.logService)
            app.logService->error(labels.format, labels.module, labels.noComposition);
        return 0x80004005;
    }
    if (host->query(labels.graphicsId, (void **)&services.graphics) < 0)
    {
        if (app.logService)
            app.logService->error(labels.format, labels.module, labels.noGraphics);
        return 0x80004005;
    }
    if (host->query(labels.plotterId, (void **)&services.plotter) < 0)
    {
        if (app.logService)
            app.logService->error(labels.format, labels.module, labels.noPlotter);
        return 0x80004005;
    }
    ++allocationCount;
    Api *api;
    if (memoryService)
        api = static_cast<Api *>(memoryService->allocate(sizeof(Api)));
    else
    {
        api = static_cast<Api *>(malloc(sizeof(Api)));
        if (!api)
            throw std::bad_alloc();
    }
    if (api)
        instance = new (api) Api;
    else
    {
        instance = nullptr;
        if (app.logService)
            app.logService->error(labels.format, labels.module, labels.allocationError);
        return 0x80004005;
    }
    services.registry->add(instance);
    if (host->query(labels.scriptId, (void **)&services.script) < 0)
    {
        if (app.logService)
            app.logService->warn(labels.format, labels.module, labels.noScript);
    }
    else
    {
        Vm vm = services.script->vm();
        services.script->pushRoot(vm);
        services.script->pushString(vm, labels.createName, -1);
        services.script->closure(vm, constructCallback, 0);
        services.script->newSlot(vm, -3, 0);
        services.script->pop(vm, 1);
        services.script->newTable(vm, 0);
        services.script->pushString(vm, labels.getName, -1);
        services.script->closure(vm, getCallback, 0);
        services.script->newSlot(vm, -3, 0);
        services.script->pushString(vm, labels.stepName, -1);
        services.script->closure(vm, stepCallback, 0);
        services.script->newSlot(vm, -3, 0);
        app.rippleTag = &app.rippleTag;
        services.script->setTypeTag(vm, -1, &app.rippleTag);
        services.script->getStackObject(vm, -1, &app.scriptClass);
        services.script->addRef(vm, &app.scriptClass);
        services.script->pop(vm, 1);
    }
    if (app.logService)
        app.logService->info(labels.format, labels.module, labels.ready);
    return 0;
}

template <class T> void drop(T *&p)
{
    if (p)
    {
        p->release();
        p = nullptr;
    }
}

extern "C" int __stdcall avs_release_instance()
{
    if (instance)
    {
        if (services.registry)
            services.registry->remove(instance);
        if (instance->release() && app.logService)
            app.logService->warn(labels.format, labels.module, labels.refError);
    }
    // The instance pointer is not cleared by this entry point.
    drop(services.script);
    drop(services.registry);
    drop(memoryService);
    if (app.logService)
        app.logService->info(labels.format, labels.module, labels.stopped);
    drop(app.logService);
    return 0;
}
} // namespace DynamicTexture
} // namespace AVS

extern "C" void __cdecl free(void *);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned);
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
#pragma intrinsic(memcmp, _InterlockedIncrement, _InterlockedDecrement)

void __cdecl operator delete(void *storage) noexcept
{
    --avs::allocationCount;
    if (avs::memoryService)
        avs::memoryService->deallocate(storage);
    else
        free(storage);
}

namespace AVS
{
namespace DynamicTexture
{

static int queryFor(Unknown *object, const Id &key, const Id &id, void **out)
{
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &key, sizeof(Id)))
        return 0x80004002;
    *out = object;
    object->retain();
    return 0;
}

int __stdcall Api::query(const Id &id, void **out)
{
    return queryFor(this, labels.apiId, id, out);
}
unsigned __stdcall Api::retain()
{
    _InterlockedIncrement(&references);
    return references;
}

template <class T> unsigned dropReference(T *object)
{
    long remaining = _InterlockedDecrement(&object->references);
    if (!remaining)
    {
        delete object;
        return 0;
    }
    return object->references;
}

unsigned __stdcall Api::release()
{
    return dropReference(this);
}
} // namespace DynamicTexture
} // namespace AVS
