/*
 * state.c — mutex-protected runtime snapshot
 * License: GPL-3.0-or-later
 */
#include "state.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static state_pad_t     g_pad;
static state_stats_t   g_stats;

void state_init(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_pad, 0, sizeof(g_pad));
    memset(&g_stats, 0, sizeof(g_stats));
    g_pad.lx = g_pad.ly = g_pad.rx = g_pad.ry = 128;
    pthread_mutex_unlock(&g_lock);
}

void state_set_pad(const pad_input_t *in)
{
    if (!in) return;
    pthread_mutex_lock(&g_lock);
    g_pad.buttons = in->buttons;
    g_pad.lx = in->left_x;
    g_pad.ly = in->left_y;
    g_pad.rx = in->right_x;
    g_pad.ry = in->right_y;
    g_pad.l2 = in->l2;
    g_pad.r2 = in->r2;
    pthread_mutex_unlock(&g_lock);
}

void state_set_mode(bool vehicle)
{
    pthread_mutex_lock(&g_lock);
    g_stats.vehicle_mode = vehicle;
    pthread_mutex_unlock(&g_lock);
}

void state_set_analog(bool on)
{
    pthread_mutex_lock(&g_lock);
    g_stats.analog_mode = on;
    pthread_mutex_unlock(&g_lock);
}

void state_set_devices(bool kbd, bool mouse, const char *kb_name, const char *ms_name)
{
    pthread_mutex_lock(&g_lock);
    g_stats.have_keyboard = kbd;
    g_stats.have_mouse = mouse;
    if (kb_name) snprintf(g_stats.kb_name, sizeof(g_stats.kb_name), "%s", kb_name);
    if (ms_name) snprintf(g_stats.ms_name, sizeof(g_stats.ms_name), "%s", ms_name);
    pthread_mutex_unlock(&g_lock);
}

void state_set_counters(uint32_t frames, uint32_t reports, uint32_t submit_fail, float fps)
{
    pthread_mutex_lock(&g_lock);
    g_stats.frames = frames;
    g_stats.reports = reports;
    g_stats.submit_fail = submit_fail;
    g_stats.fps = fps;
    pthread_mutex_unlock(&g_lock);
}

void state_snapshot(state_pad_t *pad, state_stats_t *stats)
{
    pthread_mutex_lock(&g_lock);
    if (pad) *pad = g_pad;
    if (stats) *stats = g_stats;
    pthread_mutex_unlock(&g_lock);
}
