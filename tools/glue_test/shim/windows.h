// just enough of windows.h to build src/game.cpp on Linux, for the test harness
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
typedef int BOOL; typedef unsigned long DWORD; typedef void* HINSTANCE; typedef void* LPVOID; typedef void* HMODULE;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define __declspec(x) __attribute__((visibility("default")))
#define DLL_PROCESS_ATTACH 1
#define DLL_PROCESS_DETACH 0
#define SW_SHOWNORMAL 1
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define MEM_COMMIT 0x1000
#define PAGE_NOACCESS 1
#define PAGE_GUARD 0x100
#define PAGE_READWRITE 4
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_WRITECOPY 8
#define PAGE_EXECUTE_WRITECOPY 0x80
struct MEMORY_BASIC_INFORMATION { void* BaseAddress; size_t RegionSize; DWORD State, Protect; };
inline size_t VirtualQuery(const void* a, MEMORY_BASIC_INFORMATION* m, size_t) { m->BaseAddress = (void*)((uintptr_t)a & ~0xFFFull); m->RegionSize = 1 << 20; m->State = MEM_COMMIT; m->Protect = PAGE_READWRITE; return sizeof *m; }
inline void DisableThreadLibraryCalls(HINSTANCE) {}
inline DWORD GetModuleFileNameA(HINSTANCE, char* p, DWORD n) { const char* s = "./mods/fleet_board/fleet_board.dll"; snprintf(p, n, "%s", s); return (DWORD)strlen(s); }
inline DWORD GetFileAttributesA(const char*) { return INVALID_FILE_ATTRIBUTES; }
inline void* ShellExecuteA(void*, const char*, const char* url, const char*, const char*, int) { printf("[open] %s\n", url); return nullptr; }
struct IMAGE_DOS_HEADER { int32_t e_lfanew; };
struct IMAGE_OPTIONAL_HEADER64 { uint32_t SizeOfImage; };
struct IMAGE_NT_HEADERS64 { IMAGE_OPTIONAL_HEADER64 OptionalHeader; };
struct MLApi; extern const MLApi* (*g_bind)();
inline const MLApi* MLBind() { return g_bind(); }
// mod trucks' files (mod_truck.inl): the fake game has no mods folder, and no data vtable on 5c25
typedef void* HANDLE; constexpr DWORD FILE_ATTRIBUTE_DIRECTORY = 0x10;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
struct WIN32_FIND_DATAA { DWORD dwFileAttributes; char cFileName[MAX_PATH]; };
inline HANDLE FindFirstFileA(const char*, WIN32_FIND_DATAA*) { return INVALID_HANDLE_VALUE; }
inline BOOL FindNextFileA(HANDLE, WIN32_FIND_DATAA*) { return FALSE; }
inline BOOL FindClose(HANDLE) { return TRUE; }
inline HMODULE GetModuleHandleA(const char*) { return nullptr; }
