// Link-only placeholders for the LTCG probe. Compiled separately without /GL.
// The generated DLL has no entry point and is never loaded.
#include "interfaces.hpp"

namespace avs {
extern "C" {
Allocator* allocator;
Registry* registry;
Logger* logService;
ScriptService* script;
ScriptObject scriptClass;
const char creatorName[] = "", standardName[] = "", mtName[] = "", constructorError[] = "";
const char seedName[] = "", nextName[] = "", callName[] = "", seedError[] = "", nextError[] = "";
Api* instance;
const Id allocId{}, registryId{}, logId{}, scriptId{}, mtId{}, lcgId{}, apiId{};
const char module[] = "", format[] = "", allocationError[] = "", noScript[] = "";
const char initError[] = "", ready[] = "", refError[] = "", stopped[] = "";
void __cdecl free(void*) {}
void* __cdecl malloc(unsigned) { return nullptr; }
}
} // namespace avs

extern "C" {
void* typeInfoTable;
int __cdecl __CxxFrameHandler3(...) { return 0; }
void __cdecl __std_terminate() {}
int __cdecl _purecall() { return 0; }
void __cdecl __std_exception_copy(const void*, void*) {}
void __cdecl __std_exception_destroy(void*) {}
__declspec(noreturn) void __stdcall throwPlaceholder(void*,void*) { __debugbreak(); for (;;) {} }
}
#pragma comment(linker, "/alternatename:??_7type_info@@6B@=_typeInfoTable")
#pragma comment(linker, "/alternatename:__CxxThrowException@8=_throwPlaceholder@8")
