// The native numeric status getters use the existing script interface.
struct ScriptStatusApi {
    unsigned char prefix[0xb0];
    void (__cdecl *pushFloat)(void *, float);
    void (__cdecl *pushInteger)(void *, int);
};
static_assert(__builtin_offsetof(ScriptStatusApi, pushFloat) == 0xb0 &&
              __builtin_offsetof(ScriptStatusApi, pushInteger) == 0xb4,
              "x86 script status interface");
extern "C" int audioLoopCount;

extern "C" int __cdecl audioGetLoopTimes(void *vm) {
    reinterpret_cast<ScriptStatusApi *>(xaAa4)->pushInteger(vm, audioLoopCount);
    return 1;
}
extern "C" int __cdecl audioGetPosition(void *vm) {
    reinterpret_cast<ScriptStatusApi *>(xaAa4)->pushFloat(vm, Resource::currentStream);
    return 1;
}
