#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "shared.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static const uint32_t MAGIC = 0x4C414233u;   /* "LAB3" */

static SharedData *data = nullptr;

#ifdef _WIN32
static HANDLE mutex_h = NULL;
static HANDLE mapping = NULL;
#else
static sem_t *sem = SEM_FAILED;
static char shm_name[64];
#endif

bool shared_open(const char *name) {
#ifdef _WIN32
    (void)name;
    mutex_h = CreateMutexA(NULL, FALSE, "Local\\lab3_mutex");
    if (!mutex_h) return false;
    /* WAIT_ABANDONED - прежний владелец погиб, но замок получен: не ошибка */
    WaitForSingleObject(mutex_h, INFINITE);

    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                                 0, (DWORD)sizeof(SharedData), "Local\\lab3_shm");
    if (!mapping) { ReleaseMutex(mutex_h); CloseHandle(mutex_h); mutex_h = NULL; return false; }

    data = (SharedData *)MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedData));
    if (!data) {
        CloseHandle(mapping); mapping = NULL;
        ReleaseMutex(mutex_h); CloseHandle(mutex_h); mutex_h = NULL;
        return false;
    }

    if (data->magic != MAGIC) {
        memset(data, 0, sizeof *data);
        data->magic = MAGIC;
    }
    data->attached++;
    ReleaseMutex(mutex_h);
    return true;
#else
    char sem_name[64];
    snprintf(shm_name, sizeof shm_name, "/%s_shm", name);
    snprintf(sem_name, sizeof sem_name, "/%s_sem", name);

    sem = sem_open(sem_name, O_CREAT, 0600, 1);   /* 1 = свободен */
    if (sem == SEM_FAILED) return false;

    sem_wait(sem);
    int fd = shm_open(shm_name, O_CREAT | O_RDWR, 0600);
    if (fd < 0) { sem_post(sem); sem_close(sem); sem = SEM_FAILED; return false; }
    if (ftruncate(fd, (off_t)sizeof(SharedData)) != 0) {
        close(fd); sem_post(sem); sem_close(sem); sem = SEM_FAILED; return false;
    }
    data = (SharedData *)mmap(NULL, sizeof(SharedData),
                              PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);                                    /* отображение остаётся */
    if (data == MAP_FAILED) {
        data = nullptr; sem_post(sem); sem_close(sem); sem = SEM_FAILED; return false;
    }
    if (data->magic != MAGIC) {                   /* мы первые */
        memset(data, 0, sizeof *data);
        data->magic = MAGIC;
    }
    data->attached++;
    sem_post(sem);
    return true;
#endif
}

void shared_close() {
    if (!data) return;
#ifdef _WIN32
    WaitForSingleObject(mutex_h, INFINITE);
    data->attached--;
    UnmapViewOfFile(data);
    data = nullptr;
    CloseHandle(mapping); mapping = NULL;
    ReleaseMutex(mutex_h);
    CloseHandle(mutex_h); mutex_h = NULL;
#else
    sem_wait(sem);
    data->attached--;
    if (data->attached == 0) shm_unlink(shm_name);
    munmap(data, sizeof(SharedData));
    data = nullptr;
    sem_post(sem);
    sem_close(sem);
    /* sem_unlink НЕ делаем: иначе следующий процесс создаст ДРУГОЙ семафор */
    sem = SEM_FAILED;
#endif
}

void shared_lock() {
#ifdef _WIN32
    WaitForSingleObject(mutex_h, INFINITE);
#else
    sem_wait(sem);
#endif
}

void shared_unlock() {
#ifdef _WIN32
    ReleaseMutex(mutex_h);
#else
    sem_post(sem);
#endif
}

SharedData *shared_data() {
    return data;
}
