/*
 * state.h — shared runtime state between the input loop and the web UI
 * License: GPL-3.0-or-later
 */
#ifndef MKB_STATE_H
#define MKB_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "common/pad.h"

typedef struct {
    uint32_t buttons;
    uint8_t  lx, ly, rx, ry, l2, r2;
} state_pad_t;

typedef struct {
    bool     vehicle_mode;
    bool     analog_mode;
    bool     have_keyboard;
    bool     have_mouse;
    uint32_t frames;
    uint32_t reports;
    uint32_t submit_fail;
    float    fps;
    char     kb_name[24];
    char     ms_name[24];
} state_stats_t;

void state_init(void);
void state_set_pad(const pad_input_t *in);
void state_set_mode(bool vehicle);
void state_set_analog(bool on);
void state_set_devices(bool kbd, bool mouse, const char *kb_name, const char *ms_name);
void state_set_counters(uint32_t frames, uint32_t reports, uint32_t submit_fail, float fps);

/* Copies a consistent snapshot. */
void state_snapshot(state_pad_t *pad, state_stats_t *stats);

#endif /* MKB_STATE_H */
