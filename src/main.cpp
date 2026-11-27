#include "platform.h"
#include "shared.h"
#include "proclaunch.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <signal.h>
#endif

static const char *LOG_NAME = "lab3.log";

static std::atomic<bool> stop{false};

static pl_process child[2];
static int running[2];

/* Вызывается ТОЛЬКО под замком, сама замок не берёт */
static void log_line(const char *fmt, ...) {
    char t[64];
    time_str(t, sizeof t);
    FILE *f = fopen(LOG_NAME, "a");
    if (!f) return;
    fprintf(f, "%s ", t);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\n");
    fflush(f);
    fclose(f);
}

static void reap_copies() {
    for (int i = 0; i < 2; i++) {
        if (!running[i]) continue;
        int code = 0;
        if (pl_poll(&child[i], &code) != 0) running[i] = 0;
    }
}

static void spawn_copies() {
    for (int i = 0; i < 2; i++) {
        int code = 0;
        if (running[i] && pl_poll(&child[i], &code) == 0) {
            shared_lock();
            log_line("copy %d (pid %lld) is still running, not started",
                     i + 1, (long long)child[i].pid);
            shared_unlock();
            continue;
        }
        const char *args[] = { self_path(), i == 0 ? "--copy1" : "--copy2", NULL };
        running[i] = (pl_start(args, &child[i]) == 0);
        if (!running[i]) {
            shared_lock();
            log_line("failed to start copy %d", i + 1);
            shared_unlock();
        }
    }
}

static void timer_thread() {
    int64_t tick = mono_ms() + 300;
    int64_t next_log = mono_ms() + 1000;
    int64_t next_copy = mono_ms() + 3000;
    while (!stop.load()) {
        int64_t left = tick - mono_ms();
        if (left > 0) { sleep_ms((int)left); continue; }
        tick += 300;                        /* от расписания, а не от текущего времени */

        reap_copies();

        int64_t now = mono_ms();
        bool leader = false, do_copy = false;

        shared_lock();
        SharedData *d = shared_data();
        d->counter += 1;
        if (d->leader_pid == my_pid()) {
            d->leader_beat = now;
        } else if (d->leader_pid == 0 || now - d->leader_beat > 1000) {
            d->leader_pid = my_pid();
            d->leader_beat = now;
            log_line("pid %lld became the leader", (long long)my_pid());
        }
        leader = (d->leader_pid == my_pid());
        if (leader && now >= next_log)
            log_line("pid %lld counter %lld", (long long)my_pid(), (long long)d->counter);
        if (leader && now >= next_copy) do_copy = true;
        shared_unlock();

        while (next_log <= now) next_log += 1000;
        while (next_copy <= now) next_copy += 3000;

        if (do_copy) spawn_copies();
    }
}

#ifdef _WIN32
static BOOL WINAPI on_ctrl(DWORD type) {
    if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT) return FALSE;
    stop.store(true);
    CloseHandle(GetStdHandle(STD_INPUT_HANDLE));   /* fgets вернёт NULL */
    Sleep(3000);                                    /* даём основному потоку убраться */
    return TRUE;
}
#else
static void on_sigint(int) { stop.store(true); }
#endif

int main(int argc, char *argv[]) {
    /* Режим копии: без таймера и без ввода */
    if (argc >= 2 && strcmp(argv[1], "--copy1") == 0) {
        if (!shared_open("lab3")) return 1;
        shared_lock();
        log_line("pid %lld start (copy 1)", (long long)my_pid());
        shared_data()->counter += 10;
        log_line("pid %lld exit (copy 1)", (long long)my_pid());
        shared_unlock();
        shared_close();
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "--copy2") == 0) {
        if (!shared_open("lab3")) return 1;
        shared_lock();
        log_line("pid %lld start (copy 2)", (long long)my_pid());
        shared_data()->counter *= 2;
        shared_unlock();
        sleep_ms(2000);                             /* замок НЕ держим во время паузы */
        shared_lock();
        shared_data()->counter /= 2;
        log_line("pid %lld exit (copy 2)", (long long)my_pid());
        shared_unlock();
        shared_close();
        return 0;
    }

    if (!shared_open("lab3")) {
        fprintf(stderr, "shared_open failed\n");
        return 1;
    }
    shared_lock();
    log_line("pid %lld start", (long long)my_pid());
    shared_unlock();

#ifdef _WIN32
    SetConsoleCtrlHandler(on_ctrl, TRUE);
    std::thread timer(timer_thread);
#else
    sigset_t set, old;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    pthread_sigmask(SIG_BLOCK, &set, &old);         /* сигнал придёт в основной поток */
    std::thread timer(timer_thread);
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    struct sigaction sa = {};
    sa.sa_handler = on_sigint;                      /* без SA_RESTART: fgets прервётся */
    sigaction(SIGINT, &sa, NULL);
#endif

    char line[128];
    while (!stop.load() && fgets(line, sizeof line, stdin)) {
        if (line[0] == 'q' || line[0] == 'Q') break;
        char *end = NULL;
        long long v = strtoll(line, &end, 10);
        if (end != line) {
            shared_lock();
            shared_data()->counter = v;
            log_line("pid %lld counter set to %lld from keyboard",
                     (long long)my_pid(), v);
            shared_unlock();
        }
    }

    stop.store(true);
    timer.join();

    for (int i = 0; i < 2; i++) {
        if (running[i]) { int code = 0; pl_wait(&child[i], &code); running[i] = 0; }
    }

    shared_lock();
    if (shared_data()->leader_pid == my_pid()) shared_data()->leader_pid = 0;
    log_line("pid %lld exit", (long long)my_pid());
    shared_unlock();

    shared_close();
    return 0;
}
