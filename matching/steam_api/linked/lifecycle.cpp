#include "interfaces.hpp"
#include <thread>
#include <cstdlib>

namespace AVS {
namespace Steam {

struct CallbackWorker {
    __declspec(noinline) void operator()() const {
        for (;;) {
            if (services.overlay.load() == true)
                SteamAPI_RunCallbacks();
            Sleep(100);
        }
    }
};
extern "C" int __stdcall avs_initialize_instance(Unknown *host) {
    if (host->query(labels.allocId, (void **)&services.allocator) < 0)
        return 0x80004005;
    if (host->query(labels.registryId, (void **)&services.registry) < 0)
        return 0x80004005;
    if (host->query(labels.logId, (void **)&services.logger) < 0)
        return 0x80004005;

    if (host->query(labels.windowId, (void **)&services.gameApp) < 0) {
        if (services.logger)
            services.logger->error("%s: %s", "steam_api", labels.noGameApp);
        return 0x80004005;
    }
    services.windowHandle = services.gameApp->window();

    if (host->query(labels.loopId, (void **)&services.loop) < 0) {
        if (services.logger)
            services.logger->error("%s: %s", "steam_api", labels.noLoop);
        return 0x80004005;
    }

    if (!SteamAPI_Init()) {
        logError(labels.noSteam);
        std::exit(0);
    }
    services.initialized = true;

    SteamInput *input = getInput();
    if (input)
        input->init(true);

    std::thread worker(CallbackWorker{});
    worker.detach();

    if (services.logger)
        services.logger->info("%s: %s", "steam_api", labels.ready);
    return 0;
}

template <class T> void drop(T *&service) {
    if (service) {
        service->release();
        service = nullptr;
    }
}

extern "C" int __stdcall avs_release_instance() {
    if (services.initialized == true)
        SteamAPI_Shutdown();
    drop(services.unused);
    drop(services.loop);
    drop(services.gameApp);
    drop(services.registry);
    drop(services.allocator);
    if (services.logger)
        services.logger->info("%s: %s", "steam_api", labels.stopped);
    drop(services.logger);
    return 0;
}

extern "C" int __stdcall avs_interactive() {
    if (!services.overlay.load()) {
        SteamAPI_RunCallbacks();
        SteamInput *input = getInput();
        if (input) {
            input->runFrame(true);
            unsigned long long controllers[128];
            input->getConnectedControllers(controllers);
        }
    }
    return 0;
}

} // namespace Steam
} // namespace AVS
