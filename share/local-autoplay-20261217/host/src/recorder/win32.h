/* Minimal Win32 declarations for the th175 recorder.
 * Built freestanding with clang --target=i686-pc-windows-msvc; no SDK headers. */
#pragma once

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef int BOOL;
typedef unsigned int UINT;
typedef unsigned long long ULONGLONG;
typedef void *HANDLE, *HMODULE, *HWND, *HINSTANCE, *LPVOID;
typedef const char *LPCSTR;
typedef const unsigned short *LPCWSTR;
typedef unsigned short WCHAR;
typedef unsigned long SIZE_T;
typedef unsigned long ULONG_PTR;
typedef void *FARPROC;

#define WINAPI __stdcall
#define IMPORT __declspec(dllimport)
#define NULL ((void *)0)

typedef union { struct { DWORD LowPart; LONG HighPart; } u; long long QuadPart; } LARGE_INTEGER;
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct { LONG x, y; } POINT;
typedef struct { DWORD cbSize, flags; HANDLE hCursor; POINT ptScreenPos; } CURSORINFO;

typedef struct {
    DWORD cb; WCHAR *lpReserved, *lpDesktop, *lpTitle;
    DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    WORD wShowWindow, cbReserved2; BYTE *lpReserved2; HANDLE hStdInput, hStdOutput, hStdError;
} STARTUPINFOW;
typedef struct { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; } PROCESS_INFORMATION;

typedef struct {
    DWORD ContextFlags, Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;
    BYTE FloatSave[112];
    DWORD SegGs, SegFs, SegEs, SegDs, Edi, Esi, Ebx, Edx, Ecx, Eax, Ebp, Eip, SegCs, EFlags, Esp, SegSs;
    BYTE ExtendedRegisters[512];
} CONTEXT;
#define CONTEXT_CONTROL 0x10001
#define CONTEXT_INTEGER 0x10002

typedef struct { void *DebugInfo; LONG LockCount, RecursionCount; HANDLE OwningThread, LockSemaphore; ULONG_PTR SpinCount; } CRITICAL_SECTION;

typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(void *);

#define CREATE_SUSPENDED 0x4
#define PAGE_READWRITE 0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_COPY_ALLOWED 2
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#define MB_OK 0
#define MB_ICONERROR 0x10
#define MB_ICONWARNING 0x30
#define MB_ICONINFORMATION 0x40
#define FILE_ATTRIBUTE_NORMAL 0x80
#define INFINITE 0xFFFFFFFFu
#define STD_ERROR_HANDLE ((DWORD)-12)
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG)-1)
#define DLL_PROCESS_ATTACH 1
#define DLL_PROCESS_DETACH 0

IMPORT BOOL WINAPI CreateProcessW(LPCWSTR, WCHAR *, void *, void *, BOOL, DWORD, void *, LPCWSTR, STARTUPINFOW *, PROCESS_INFORMATION *);
IMPORT DWORD WINAPI ResumeThread(HANDLE);
IMPORT DWORD WINAPI SuspendThread(HANDLE);
IMPORT BOOL WINAPI GetThreadContext(HANDLE, CONTEXT *);
IMPORT BOOL WINAPI ReadProcessMemory(HANDLE, const void *, void *, SIZE_T, SIZE_T *);
IMPORT BOOL WINAPI WriteProcessMemory(HANDLE, void *, const void *, SIZE_T, SIZE_T *);
IMPORT BOOL WINAPI VirtualProtectEx(HANDLE, void *, SIZE_T, DWORD, DWORD *);
IMPORT LPVOID WINAPI VirtualAllocEx(HANDLE, void *, SIZE_T, DWORD, DWORD);
IMPORT BOOL WINAPI VirtualFreeEx(HANDLE, void *, SIZE_T, DWORD);
IMPORT BOOL WINAPI VirtualFree(void *, SIZE_T, DWORD);
IMPORT HANDLE WINAPI CreateRemoteThread(HANDLE, void *, SIZE_T, LPTHREAD_START_ROUTINE, void *, DWORD, DWORD *);
IMPORT DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
IMPORT BOOL WINAPI GetExitCodeThread(HANDLE, DWORD *);
IMPORT BOOL WINAPI GetExitCodeProcess(HANDLE, DWORD *);
IMPORT BOOL WINAPI CloseHandle(HANDLE);
IMPORT HMODULE WINAPI GetModuleHandleW(LPCWSTR);
IMPORT HMODULE WINAPI GetModuleHandleA(LPCSTR);
IMPORT FARPROC WINAPI GetProcAddress(HMODULE, LPCSTR);
IMPORT HMODULE WINAPI LoadLibraryW(LPCWSTR);
IMPORT HMODULE WINAPI LoadLibraryA(LPCSTR);
IMPORT BOOL WINAPI FlushInstructionCache(HANDLE, const void *, SIZE_T);
IMPORT DWORD WINAPI GetEnvironmentVariableW(LPCWSTR, WCHAR *, DWORD);
IMPORT DWORD WINAPI GetEnvironmentVariableA(LPCSTR, char *, DWORD);
IMPORT void WINAPI ExitProcess(UINT);
IMPORT BOOL WINAPI TerminateProcess(HANDLE, UINT);
IMPORT HANDLE WINAPI GetCurrentProcess(void);
IMPORT void WINAPI Sleep(DWORD);
IMPORT HANDLE WINAPI CreateFileW(LPCWSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
IMPORT BOOL WINAPI MoveFileExW(LPCWSTR, LPCWSTR, DWORD);
IMPORT BOOL WINAPI DeleteFileW(LPCWSTR);
IMPORT DWORD WINAPI GetFileAttributesW(LPCWSTR);
typedef struct { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; } WIN32_FILE_ATTRIBUTE_DATA;
#define GetFileExInfoStandard 0
IMPORT BOOL WINAPI GetFileAttributesExW(LPCWSTR, int, void *);
IMPORT BOOL WINAPI CreateDirectoryW(LPCWSTR, void *);
IMPORT BOOL WINAPI SetCurrentDirectoryW(LPCWSTR);
IMPORT DWORD WINAPI GetFullPathNameW(LPCWSTR, DWORD, WCHAR *, WCHAR **);
IMPORT BOOL WINAPI SetEnvironmentVariableW(LPCWSTR, LPCWSTR);
IMPORT WCHAR *WINAPI GetCommandLineW(void);
IMPORT DWORD WINAPI GetLastError(void);
IMPORT BOOL WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
IMPORT BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
IMPORT DWORD WINAPI GetFileSize(HANDLE, DWORD *);
IMPORT BOOL WINAPI FlushFileBuffers(HANDLE);
IMPORT BOOL WINAPI VirtualProtect(void *, SIZE_T, DWORD, DWORD *);
IMPORT LPVOID WINAPI VirtualAlloc(void *, SIZE_T, DWORD, DWORD);
IMPORT DWORD WINAPI GetCurrentThreadId(void);
IMPORT void WINAPI InitializeCriticalSection(CRITICAL_SECTION *);
IMPORT void WINAPI EnterCriticalSection(CRITICAL_SECTION *);
IMPORT void WINAPI LeaveCriticalSection(CRITICAL_SECTION *);
IMPORT BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *);
IMPORT BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *);
IMPORT DWORD WINAPI GetTickCount(void);
IMPORT ULONGLONG WINAPI GetTickCount64(void);
IMPORT void WINAPI GetSystemTimeAsFileTime(FILETIME *);
IMPORT void WINAPI GetLocalTime(SYSTEMTIME *);
IMPORT void WINAPI GetSystemTime(SYSTEMTIME *);
IMPORT HANDLE WINAPI CreateThread(void *, SIZE_T, LPTHREAD_START_ROUTINE, void *, DWORD, DWORD *);
IMPORT DWORD WINAPI GetModuleFileNameW(HMODULE, WCHAR *, DWORD);
IMPORT HANDLE WINAPI GetStdHandle(DWORD);
IMPORT BOOL WINAPI CreateProcessA(LPCSTR, char *, void *, void *, BOOL, DWORD, void *, LPCSTR, void *, PROCESS_INFORMATION *);
IMPORT BOOL WINAPI DisableThreadLibraryCalls(HMODULE);
IMPORT BOOL WINAPI HeapFree(HANDLE, DWORD, void *);

IMPORT short WINAPI GetAsyncKeyState(int);
IMPORT short WINAPI GetKeyState(int);
IMPORT HWND WINAPI GetForegroundWindow(void);
IMPORT BOOL WINAPI GetCursorPos(POINT *);
IMPORT BOOL WINAPI GetCursorInfo(CURSORINFO *);
IMPORT int WINAPI MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
IMPORT HWND WINAPI CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, void *, HINSTANCE, void *);

IMPORT DWORD WINAPI timeGetTime(void);
