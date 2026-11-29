/*
 * gta6.c — process discovery and flag reads for GTA VI
 *
 * License: GPL-3.0-or-later
 */
#include "gta6.h"

#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "common/log.h"
#include <errno.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

/* Declared by the payload SDK's libkernel stubs; not in the public headers. */
extern int sceKernelGetAppInfo(pid_t pid, void *info);

#define APP_INFO_LEN 0x100

static int g_pid_min = 50;
static int g_pid_max = 2000;

void gta6_set_pid_range(int min_pid, int max_pid)
{
    if (min_pid > 0) g_pid_min = min_pid;
    if (max_pid >= g_pid_min) g_pid_max = max_pid;
}

static int g_scan_candidates;
static int g_scan_reads;

static int read_mem(uint32_t pid, uint64_t va, void *buf, size_t len)
{
    if (mdbg_copyout((pid_t)pid, (intptr_t)va, buf, len) == 0)
        return 0;
    if (kernel_proc_copyout((pid_t)pid, (intptr_t)va, buf, len) == 0)
        return 0;
    return -1;
}

int gta6_find(uint32_t *pid_out, uint64_t *base_out)
{
    if (!pid_out || !base_out) return -1;

    /* The launched title is the only process exposing "eboot.bin"; verify the
     * mapping really is an ELF image before trusting it. */
    g_scan_candidates = 0;
    g_scan_reads = 0;

    for (int pid = g_pid_min; pid <= g_pid_max; pid++) {
        uint32_t handle = 0;
        if (kernel_dynlib_handle((pid_t)pid, "eboot.bin", &handle) != 0) continue;

        intptr_t base = kernel_dynlib_mapbase_addr((pid_t)pid, handle);
        if (base <= 0) continue;

        g_scan_candidates++;

        uint8_t magic[4] = { 0 };
        if (read_mem(pid, (uint64_t)base, magic, sizeof(magic)) == 0)
            g_scan_reads++;

        /* Identify the title, not just the executable name: many system
         * processes also load an "eboot.bin". */
        uint8_t info[APP_INFO_LEN];
        memset(info, 0, sizeof(info));
        if (sceKernelGetAppInfo((pid_t)pid, info) != 0) continue;

        int is_target = 0;
        for (size_t i = 0; i + sizeof(GTA6_TITLE_ID) - 1 <= sizeof(info); i++) {
            if (memcmp(info + i, GTA6_TITLE_ID, sizeof(GTA6_TITLE_ID) - 1) == 0) {
                is_target = 1;
                break;
            }
        }
        if (!is_target) continue;

        *pid_out = pid;
        *base_out = (uint64_t)base;
        return 0;
    }
    return -1;
}

int gta6_vehicle_flag(uint32_t pid, uint64_t base, uint8_t *out)
{
    if (!out) return -1;

    uint64_t director = 0;
    if (read_mem(pid, base + GTA6_DIRECTOR_RVA, &director, sizeof(director)) != 0)
        return -1;
    if (director < 0x1000 || director == UINT64_MAX) return -1;

    uint8_t flag = 0;
    if (read_mem(pid, director + GTA6_VEHICLE_OFFSET, &flag, 1) != 0)
        return -1;
    if (flag > 1) return -1;

    *out = flag;
    return 0;
}


/* ---- background watcher -------------------------------------------------- */

static pthread_t       g_thread;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile int    g_stop;
static bool            g_running;
static bool            g_valid;
static uint8_t         g_flag;
static bool            g_title_valid;
static char            g_title[16];

static void sleep_ms(unsigned ms)
{
    struct timespec ts = { .tv_sec = (time_t)(ms / 1000u),
                           .tv_nsec = (long)(ms % 1000u) * 1000000L };
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) { }
}

/* Stop-aware sleep: gta6_watch_stop() joins the thread from the input loop, so
 * a 10 s back-off must not block it. */
static void sleep_stop(unsigned ms)
{
    while (ms > 0 && !g_stop) {
        unsigned step = ms > 50 ? 50 : ms;
        sleep_ms(step);
        ms -= step;
    }
}

static void *watch_thread(void *arg)
{
    (void)arg;

    uint32_t pid = 0;
    uint64_t base = 0;
    bool found = false;
    unsigned fails = 0;

    while (!g_stop) {
        if (!found) {
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            if (gta6_find(&pid, &base) == 0) {
                found = true;
                fails = 0;
                pthread_mutex_lock(&g_lock);
                g_title_valid = true;
                snprintf(g_title, sizeof(g_title), "%s", GTA6_TITLE_ID);
                pthread_mutex_unlock(&g_lock);
                log_info("gta6: game found (pid=%u base=0x%llx)", pid,
                         (unsigned long long)base);
            } else {
                pthread_mutex_lock(&g_lock);
                g_valid = false;
                g_title_valid = false;
                pthread_mutex_unlock(&g_lock);
                clock_gettime(CLOCK_MONOTONIC, &t1);
                long ms = (t1.tv_sec - t0.tv_sec) * 1000L + (t1.tv_nsec - t0.tv_nsec) / 1000000L;
                log_info("gta6: scan %d..%d took %ld ms, not found (candidates=%d readable=%d)",
                         g_pid_min, g_pid_max, ms, g_scan_candidates, g_scan_reads);
                sleep_stop(10000);
                continue;
            }
        }

        uint8_t flag = 0;
        if (gta6_vehicle_flag(pid, base, &flag) == 0) {
            fails = 0;
            pthread_mutex_lock(&g_lock);
            g_valid = true;
            g_flag = flag;
            pthread_mutex_unlock(&g_lock);
        } else if (++fails > 8) {
            found = false;
            fails = 0;
            pthread_mutex_lock(&g_lock);
            g_valid = false;
            g_title_valid = false;
            pthread_mutex_unlock(&g_lock);
            log_warn("gta6: lost the game process, rescanning");
        }

        sleep_stop(250);
    }
    return NULL;
}

int gta6_watch_start(void)
{
    if (g_running) return 0;
    g_stop = 0;
    if (pthread_create(&g_thread, NULL, watch_thread, NULL) != 0) return -1;
    g_running = true;
    return 0;
}

void gta6_watch_stop(void)
{
    if (!g_running) return;
    g_stop = 1;
    pthread_join(g_thread, NULL);
    g_running = false;
}

bool gta6_watch_get(uint8_t *flag)
{
    bool valid;
    pthread_mutex_lock(&g_lock);
    valid = g_valid;
    if (flag) *flag = g_flag;
    pthread_mutex_unlock(&g_lock);
    return valid;
}

bool gta6_watch_title(char out[16])
{
    bool valid;
    pthread_mutex_lock(&g_lock);
    valid = g_title_valid;
    if (valid && out) memcpy(out, g_title, 16);
    pthread_mutex_unlock(&g_lock);
    return valid;
}
