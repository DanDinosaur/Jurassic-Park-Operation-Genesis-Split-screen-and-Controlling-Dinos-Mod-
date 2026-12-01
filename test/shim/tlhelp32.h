#pragma once
typedef void* HANDLE;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define TH32CS_SNAPPROCESS 2
struct PROCESSENTRY32W { DWORD dwSize; wchar_t szExeFile[260]; };
inline HANDLE CreateToolhelp32Snapshot(DWORD, DWORD){ return INVALID_HANDLE_VALUE; }
inline BOOL Process32FirstW(HANDLE, PROCESSENTRY32W*){ return 0; }
inline BOOL Process32NextW(HANDLE, PROCESSENTRY32W*){ return 0; }
inline BOOL CloseHandle(HANDLE){ return 1; }
