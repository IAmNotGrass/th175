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
    if (avs::remaining.allocatorService)
        return avs::remaining.allocatorService->allocate(size);
    void *result = avs::malloc(size);
    if (result)
        return result;
    throw std::bad_alloc();
}

namespace AVS
{
namespace DynamicShape
{
Api *apiInstance;

// Keep C4297 visible. The fallback can throw despite the C linkage and /EHsc.
extern "C" int __stdcall avs_initialize_instance(Unknown *host)
{
    host->query(labels.allocId, (void **)&remaining.allocatorService);
    if (host->query(labels.registryId, (void **)&services.registryService) < 0 ||
        host->query(labels.logId, (void **)&remaining.logService) < 0)
        return 0x80004005;
    if (host->query(labels.windowId, (void **)&services.gameApp) < 0)
    {
        remaining.logService->error(labels.format2, labels.module2, labels.noGameApp);
        return 0x80004005;
    }
    remaining.screenWidth = services.gameApp->window();
    remaining.screenHeight = services.gameApp->device();
    if (host->query(labels.compositionId, (void **)&remaining.compositionService) < 0)
    {
        if (remaining.logService)
            remaining.logService->error(labels.format, labels.module, labels.noComposition);
        return 0x80004005;
    }
    if (host->query(labels.graphicsId, (void **)&services.graphicsService) < 0)
    {
        if (remaining.logService)
            remaining.logService->error(labels.format, labels.module, labels.noGraphics);
        return 0x80004005;
    }
    if (host->query(labels.plotterId, (void **)&services.plotterService) < 0)
    {
        if (remaining.logService)
            remaining.logService->error(labels.format, labels.module, labels.noPlotter);
        return 0x80004005;
    }
    Api *api;
    if (remaining.allocatorService)
        api = static_cast<Api *>(remaining.allocatorService->allocate(sizeof(Api)));
    else
    {
        api = static_cast<Api *>(malloc(sizeof(Api)));
        if (!api)
            throw std::bad_alloc();
    }
    if (api)
        api = new (api) Api;
    else
    {
        apiInstance = nullptr;
        if (remaining.logService)
            remaining.logService->error(labels.format, labels.module, labels.allocationError);
        return 0x80004005;
    }
    services.registryService->add(apiInstance = api);
    if (host->query(labels.scriptId, (void **)&services.scriptService) < 0)
    {
        if (remaining.logService)
            remaining.logService->warn(labels.format, labels.module, labels.noScript);
    }
    else
    {
        Vm vm = services.scriptService->vm();
        services.scriptService->pushRoot(vm);
        services.scriptService->pushString(vm, labels.createName, -1);
        services.scriptService->closure(vm, createTrail, 0);
        services.scriptService->newSlot(vm, -3, 0);
        services.scriptService->pop(vm, 1);
        services.scriptService->newTable(vm, 0);
        services.scriptService->pushString(vm, labels.pushName, -1);
        services.scriptService->closure(vm, push, 0);
        services.scriptService->newSlot(vm, -3, 0);
        services.scriptService->pushString(vm, labels.resetName, -1);
        services.scriptService->closure(vm, reset, 0);
        services.scriptService->newSlot(vm, -3, 0);
        remaining.scriptTypeTag = &remaining.scriptTypeTag;
        services.scriptService->setTypeTag(vm, -1, &remaining.scriptTypeTag);
        services.scriptService->getStackObject(vm, -1, &remaining.scriptValue);
        services.scriptService->addRef(vm, &remaining.scriptValue);
        services.scriptService->pop(vm, 1);
    }
    if (remaining.logService)
        remaining.logService->info(labels.format, labels.module, labels.ready);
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
    if (apiInstance)
    {
        if (services.registryService)
            services.registryService->remove(apiInstance);
        if (apiInstance->release() && remaining.logService)
            remaining.logService->warn(labels.format, labels.module, labels.refError);
    }
    // The apiInstance pointer is not cleared by this entry point.
    drop(services.scriptService);
    drop(services.registryService);
    drop(remaining.allocatorService);
    if (remaining.logService)
        remaining.logService->info(labels.format, labels.module, labels.stopped);
    drop(remaining.logService);
    return 0;
}
} // namespace DynamicShape
} // namespace AVS

extern "C" void __cdecl free(void *);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned);
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
#pragma intrinsic(memcmp, _InterlockedIncrement, _InterlockedDecrement)

void __cdecl operator delete(void *storage) noexcept
{
    if (avs::remaining.allocatorService)
        avs::remaining.allocatorService->deallocate(storage);
    else
        free(storage);
}

namespace AVS
{
namespace DynamicShape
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
} // namespace DynamicShape
} // namespace AVS
