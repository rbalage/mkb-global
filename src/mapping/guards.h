/*
 * guards.h — safety state machines (pure, host-testable)
 *
 * Three guards, all tick driven so they can be tested without hardware:
 *   1. stuck key: a button held longer than max_hold_ms is released
 *   2. link loss: no HID report for link_timeout_ms → caller sends a neutral frame
 *   3. pad loss: N consecutive submit failures → caller re-registers the pad
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_GUARDS_H
#define MKB_GUARDS_H

#include <stdbool.h>
#include <stdint.h>

#define GUARD_BUTTONS 32

typedef struct {
    uint32_t max_hold_ms;     /* 0 disables */
    uint32_t link_timeout_ms; /* 0 disables */
    uint8_t  fail_limit;      /* 0 disables */
} guard_cfg_t;

typedef struct {
    guard_cfg_t cfg;
    uint32_t    held_ms[GUARD_BUTTONS]; /* per button bit index */
    bool        latched[GUARD_BUTTONS]; /* released by the guard, waiting for physical release */
    uint32_t    link_idle_ms;
    uint8_t     failures;
} guard_t;

void guards_init(guard_t *g, const guard_cfg_t *cfg);

/* Applies the stuck-key guard. Returns the buttons to send this frame. */
uint32_t guards_filter(guard_t *g, uint32_t raw_buttons, uint32_t dt_ms);

/* Call on every received HID report. */
void guards_report(guard_t *g);

/* Advances the link guard; true → caller should send a neutral frame.
 * Reserved: the run loop does not call this (HID silence is normal), so the
 * config key defaults to 0. Kept for future device types that heartbeat. */
bool guards_link_lost(guard_t *g, uint32_t dt_ms);

/* Records a submit result; true → caller should re-register the pad. */
bool guards_submit(guard_t *g, bool ok);

#endif /* MKB_GUARDS_H */
