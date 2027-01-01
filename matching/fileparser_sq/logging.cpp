// Local view of the logger vtable. Only the observed methods are called.
struct LogService {
    virtual void slot0();
    virtual void slot1();
    virtual void slot2();
    virtual void slot3();
    virtual void slot4();
    virtual void slot5();
    virtual void slot6();
    virtual void slot7();
    virtual void slot8();
    virtual void slot9();
    virtual void slot10();
    virtual void slot11();
    virtual void __cdecl error(const char *, const char *, ...);
    virtual void __cdecl warning(const char *, const char *, ...);
    virtual void __cdecl info(const char *, const char *, ...);
};
extern "C" {
extern LogService *logger;
__declspec(selectany) extern const char moduleName[] = "fileparser_sq(DEBUG)";
__declspec(selectany) extern const char format[] = "%s: %s";
void __cdecl error(const char *message) {
    if (logger)
        logger->error(format, moduleName, message);
}
void __cdecl info(const char *message) {
    if (logger)
        logger->info(format, moduleName, message);
}
void __cdecl warn(const char *message) {
    if (logger)
        logger->warning(format, moduleName, message);
}
}
