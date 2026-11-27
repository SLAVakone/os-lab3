#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <ctime>
#include <unistd.h>
#endif

void time_str(char *buf, size_t size) {
#ifdef _WIN32
    SYSTEMTIME t;
    GetLocalTime(&t);
    snprintf(buf, size, "%04u-%02u-%02u %02u:%02u:%02u.%03u",
             (unsigned)t.wYear, (unsigned)t.wMonth, (unsigned)t.wDay,
             (unsigned)t.wHour, (unsigned)t.wMinute, (unsigned)t.wSecond,
             (unsigned)t.wMilliseconds);
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm;
    localtime_r(&ts.tv_sec, &tm);
    char date[32];
    strftime(date, sizeof date, "%Y-%m-%d %H:%M:%S", &tm);
    snprintf(buf, size, "%s.%03ld", date, ts.tv_nsec / 1000000);
#endif
}

int64_t mono_ms(void) {
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}

void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

int64_t my_pid(void) {
#ifdef _WIN32
    return (int64_t)GetCurrentProcessId();
#else
    return (int64_t)getpid();
#endif
}

const char *self_path(void) {
    static char path[512];
    static bool ready = false;
    if (ready) return path;
#ifdef _WIN32
    GetModuleFileNameA(NULL, path, (DWORD)sizeof path);
#else
    ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    if (n < 0) path[0] = '\0';
    else path[n] = '\0';
#endif
    ready = true;
    return path;
}
