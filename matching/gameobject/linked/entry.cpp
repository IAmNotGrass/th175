// Initialize the script index with the CRT before the first host call.
extern "C" void __cdecl initIndex();
#pragma section(".CRT$XCU", read)
extern "C" __declspec(allocate(".CRT$XCU")) void (__cdecl *const initializeScriptIndex)() = initIndex;
