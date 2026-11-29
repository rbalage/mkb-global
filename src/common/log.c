/*
 * log.c — tiny logging helper
 * License: GPL-3.0-or-later
 */
#include "log.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static FILE *g_fp;
static bool  g_verbose;

static void emit(const char *level, const char *fmt, va_list ap)
{
    char line[1024];
    vsnprintf(line, sizeof(line), fmt, ap);

    pthread_mutex_lock(&g_lock);
    fprintf(stdout, "[%s] %s\n", level, line);
    fflush(stdout);
    if (g_fp) {
        fprintf(g_fp, "[%s] %s\n", level, line);
        fflush(g_fp);
    }
    pthread_mutex_unlock(&g_lock);
}

void log_init(const char *dir, bool verbose)
{
    g_verbose = verbose;
    if (g_fp) { fclose(g_fp); g_fp = NULL; }
    if (!dir) return;

    char path[512];
    snprintf(path, sizeof(path), "%s/mkb.log", dir);
    g_fp = fopen(path, "a");
}

void log_close(void)
{
    if (g_fp) fclose(g_fp);
    g_fp = NULL;
}

void log_info(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); emit("info", fmt, ap); va_end(ap);
}

void log_warn(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); emit("warn", fmt, ap); va_end(ap);
}

void log_err(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); emit("error", fmt, ap); va_end(ap);
}

void log_debug(const char *fmt, ...)
{
    if (!g_verbose) return;
    va_list ap; va_start(ap, fmt); emit("debug", fmt, ap); va_end(ap);
}
