// Non-LTCG definitions for unresolved host services. No support code is scored.
struct _iobuf;
struct Allocator;
struct Logger;
struct Registry;
struct IUnknown;
Allocator *allocator;
extern "C" {
int(__stdcall *FindNextFileA)(void *, void *);
}
namespace AVS {
namespace System {
struct Squirrel;
Squirrel *g_squirrel;
struct ScriptObject {
    int type;
    void *value;
};
ScriptObject iteratorClass;

unsigned gameWindow;
class SystemAPI;
SystemAPI *g_system;
Registry *registry;
struct Display;
Display *g_display;
IUnknown *service2c;
struct Timing;
Timing *timing;
Logger *logger;
struct Environment;
Environment *environment;
struct GameLoop;
GameLoop *gameLoop;
IUnknown *service44;
extern "C" {
void *(__stdcall *FindFirstFileA)(const char *, void *);
unsigned(__stdcall *GetFileAttributesA)(const char *);
int(__stdcall *GetSystemMetrics)(int);
unsigned(__stdcall *timeGetTime)();
void __cdecl _Thrd_yield() {}
_iobuf *__cdecl fopen(const char *, const char *) {
    return nullptr;
}
int __cdecl fclose(_iobuf *) {
    return 0;
}
}
} // namespace System
} // namespace AVS

extern "C" {
int(__stdcall *FindClose)(void *);
}
extern "C" {
int(__stdcall *IsWindow)(unsigned);
int(__stdcall *GetWindowLongA)(unsigned, int);
}
namespace AVS {
namespace System {
struct CursorInfo;
struct Rect;
extern "C" {
int(__stdcall *GetCursorInfo)(CursorInfo *);
int(__stdcall *ShowCursor)(int);
int(__stdcall *SendMessageA)(unsigned, unsigned, unsigned, int);
int(__stdcall *GetClientRect)(unsigned, Rect *);
int(__stdcall *GetWindowRect)(unsigned, Rect *);
int(__stdcall *SetWindowPos)(unsigned, unsigned, int, int, int, int, unsigned);
}
} // namespace System
} // namespace AVS
