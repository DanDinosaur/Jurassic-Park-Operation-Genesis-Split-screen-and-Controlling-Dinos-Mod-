#pragma once
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>
typedef uint16_t WORD; typedef uint32_t DWORD; typedef uint8_t BYTE; typedef int16_t SHORT; typedef int BOOL;
#define MAX_PATH 260
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
struct CRITICAL_SECTION { pthread_mutex_t m; };
inline void InitializeCriticalSection(CRITICAL_SECTION* c){ pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&c->m,&a);}
inline void EnterCriticalSection(CRITICAL_SECTION* c){ pthread_mutex_lock(&c->m);}
inline void LeaveCriticalSection(CRITICAL_SECTION* c){ pthread_mutex_unlock(&c->m);}
inline DWORD GetTickCount(){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (DWORD)(t.tv_sec*1000+t.tv_nsec/1000000);}
inline DWORD GetModuleFileNameA(void*, char* o, DWORD n){ strncpy(o,"/tmp/game\\SimJP.exe",n); return 1;}
inline DWORD GetFileAttributesA(const char*){ return INVALID_FILE_ATTRIBUTES; }
inline void Sleep(DWORD ms){ usleep(ms*1000); }
