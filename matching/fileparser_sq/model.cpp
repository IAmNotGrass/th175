// Inferred service names. Debug instrumentation comes from /JMC and /RTC1.
struct Id {
    unsigned words[4];
};
struct Service {
    virtual int __stdcall query(const Id &, Service **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
};
extern "C" {
extern Service *first, *second, *third, *logger, *squirrel;
void __cdecl info(const char *);
void __cdecl warn(const char *);
void __cdecl error(const char *);
int __cdecl registerBindings();
__declspec(selectany) extern const Id firstId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
__declspec(selectany) extern const Id secondId = {{0xfc873c85, 0x41f23343, 0x41ef2c9d, 0x83136220}};
__declspec(selectany) extern const Id thirdId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
__declspec(selectany) extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x086ef185, 0x7d7e99f5}};
__declspec(selectany) extern const Id squirrelId = {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}};
__declspec(selectany) extern const char missing[] = "squirrel interface not found";
__declspec(selectany) extern const char failed[] = "initialize failure";
__declspec(selectany) extern const char ready[] = "initialized";
__declspec(selectany) extern const char done[] = "released";

int __stdcall avs_initialize_instance(Service *host) {
    int result = 0;
    result = host->query(thirdId, &third);
    result = host->query(firstId, &first);
    if (result < 0)
        return 0x80004005;
    result = host->query(loggerId, &logger);
    if (result < 0)
        return 0x80004005;
    result = host->query(secondId, &second);
    if (result < 0)
        return 0x80004005;
    result = host->query(squirrelId, &squirrel);
    if (result < 0)
        warn(missing);
    else if (registerBindings() < 0)
        error(failed);
    info(ready);
    return 0;
}
int __stdcall avs_release_instance() {
    if (second) {
        second->release();
        second = nullptr;
    }
    if (squirrel) {
        squirrel->release();
        squirrel = nullptr;
    }
    if (first) {
        first->release();
        first = nullptr;
    }
    if (third) {
        third->release();
        third = nullptr;
    }
    info(done);
    if (logger) {
        logger->release();
        logger = nullptr;
    }
    return 0;
}
}
