#ifndef _MSC_VER
#define __cdecl __attribute__((cdecl))
#define __stdcall __attribute__((stdcall))
#endif
#include "script_api.hpp"
static_assert(__builtin_offsetof(ScriptApi, pop) == 104);
static_assert(__builtin_offsetof(ScriptApi, remove) == 112);
static_assert(__builtin_offsetof(ScriptApi, top) == 116);
static_assert(__builtin_offsetof(ScriptApi, closure) == 152);
static_assert(__builtin_offsetof(ScriptApi, pushString) == 172);
static_assert(__builtin_offsetof(ScriptApi, pushInteger) == 180);
static_assert(__builtin_offsetof(ScriptApi, getString) == 232);
static_assert(__builtin_offsetof(ScriptApi, getInteger) == 236);
static_assert(__builtin_offsetof(ScriptApi, setReleaseHook) == 268);
static_assert(__builtin_offsetof(ScriptApi, setInstance) == 296);
static_assert(__builtin_offsetof(ScriptApi, getInstance) == 300);
static_assert(__builtin_offsetof(ScriptApi, newClass) == 308);
static_assert(__builtin_offsetof(ScriptApi, createInstance) == 312);
static_assert(__builtin_offsetof(ScriptApi, pushRoot) == 348);
static_assert(__builtin_offsetof(ScriptApi, newSlot) == 368);
static_assert(__builtin_offsetof(ScriptApi, error) == 476);
static_assert(__builtin_offsetof(ScriptApi, getObject) == 492);
static_assert(__builtin_offsetof(ScriptApi, pushObject) == 496);
static_assert(__builtin_offsetof(ScriptApi, addRef) == 500);
static_assert(__is_same(decltype(ScriptApi::getString), int(__cdecl *)(Vm *, int, const char **)));
static_assert(__is_same(decltype(ScriptApi::newSlot), int(__cdecl *)(Vm *, int, int)));
static_assert(__is_same(decltype(ScriptApi::getInstance), int(__cdecl *)(Vm *, int, void **, void *)));
static_assert(__is_same(decltype(ScriptApi::getObject), int(__cdecl *)(Vm *, int, ScriptObject *)));
static_assert(__is_same(decltype(&ScriptApi::getState), int(ScriptApi::*)()));
