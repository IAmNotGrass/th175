#pragma once
extern "C" int __cdecl _Mtx_lock(void *);
extern "C" __declspec(noreturn) void __cdecl mutexError(int);
extern "C" int __cdecl _Mtx_unlock(void *);
namespace AVS {
namespace Liquid {
struct Mutex {
    unsigned char storage[48];
    void lock() {
        int result = _Mtx_lock(this);
        if (result)
            mutexError(result);
    }
    void unlock() {
        _Mtx_unlock(this);
    }
};
struct Command {
    unsigned type;
    union {
        void(__cdecl *clear)();
        void(__stdcall *dynamic)(float, float, float, float);
        void(__stdcall *pair)(float, float);
        void(__stdcall *six)(float, float, float, float, float, float);
        void(__stdcall *five)(float, float, float, float, int);
    } callback;
    union {
        float payload[6];
        struct {
            float values[4];
            int option;
            float remaining;
        } optionPayload;
    };
};
static_assert(sizeof(Command) == 32, "command stride");

static_assert(sizeof(Mutex) == 48, "mutex storage");
} // namespace Liquid
} // namespace AVS
