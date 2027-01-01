#include "../../fileparser_sq/file_index_script.hpp"
struct ScriptObject { unsigned type, value; };
static_assert(sizeof(FileIndexScriptApi) == 0x1f4);
static_assert(__builtin_offsetof(FileIndexScriptApi, remove) == 0x70);
static_assert(__builtin_offsetof(FileIndexScriptApi, top) == 0x74);
static_assert(__builtin_offsetof(FileIndexScriptApi, pushString) == 0xac);
static_assert(__builtin_offsetof(FileIndexScriptApi, pushInteger) == 0xb4);
static_assert(__builtin_offsetof(FileIndexScriptApi, getString) == 0xe8);
static_assert(__builtin_offsetof(FileIndexScriptApi, getInteger) == 0xec);
static_assert(__builtin_offsetof(FileIndexScriptApi, setReleaseHook) == 0x10c);
static_assert(__builtin_offsetof(FileIndexScriptApi, setInstance) == 0x128);
static_assert(__builtin_offsetof(FileIndexScriptApi, getInstance) == 0x12c);
static_assert(__builtin_offsetof(FileIndexScriptApi, createInstance) == 0x138);
static_assert(__builtin_offsetof(FileIndexScriptApi, raiseError) == 0x1dc);
static_assert(__builtin_offsetof(FileIndexScriptApi, pushObject) == 0x1f0);
static_assert(__is_same(decltype(FileIndexScriptApi::getString), int (__cdecl *)(Vm*,int,const char**)));
static_assert(__is_same(decltype(FileIndexScriptApi::getInstance), int (__cdecl *)(Vm*,int,void**,void*)));
static_assert(__is_same(decltype(FileIndexScriptApi::setReleaseHook), void (__cdecl *)(Vm*,int,ReleaseHook)));
static_assert(__is_same(decltype(FileIndexScriptApi::pushObject), void (__cdecl *)(Vm*,ScriptObject)));
