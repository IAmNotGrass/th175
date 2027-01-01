#include "interfaces.hpp"
namespace AVS {
namespace Steam {
struct InputContext {
    void(__cdecl *find)(SteamInput **);
    unsigned counter;
    SteamInput *pointer;
};
void __cdecl findInput(SteamInput **output) {
    *output = static_cast<SteamInput *>(
        SteamInternal_FindOrCreateUserInterface(SteamAPI_GetHSteamUser(), "SteamInput005"));
}
InputContext context = {findInput, 0, nullptr};
SteamInput *getInput() {
    return *static_cast<SteamInput **>(SteamInternal_ContextInit(&context));
}
__declspec(noinline) void logError(const char *message) {
    if (services.logger)
        services.logger->error("%s: %s", "steam_api", message);
}

} // namespace Steam
} // namespace AVS
