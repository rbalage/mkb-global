/*
 * guards.c — stuck-key / link-loss / pad-loss state machines
 *
 * The stuck-key guard latches: a button released by the guard stays released
 * until the physical input is let go, so a held key cannot auto-repeat presses.
 *
 * License: GPL-3.0-or-later
 */
#include "guards.h"

#include <string.h>

void guards_init(guard_t *g, const guard_cfg_t *cfg)
{
    memset(g, 0, sizeof(*g));
    if (cfg) g->cfg = *cfg;
}

uint32_t guards_filter(guard_t *g, uint32_t raw_buttons, uint32_t dt_ms)
{
    uint32_t out = raw_buttons;

    for (int i = 0; i < GUARD_BUTTONS; i++) {
        uint32_t bit = 1u << i;

        if (!(raw_buttons & bit)) {
            g->held_ms[i] = 0;
            g->latched[i] = false;
            continue;
        }

        if (g->latched[i]) {
            out &= ~bit;
            continue;
        }

        g->held_ms[i] += dt_ms;
        if (g->cfg.max_hold_ms && g->held_ms[i] >= g->cfg.max_hold_ms) {
            out &= ~bit;
            g->held_ms[i] = 0;
            g->latched[i] = true;
        }
    }
    return out;
}

void guards_report(guard_t *g)
{
    g->link_idle_ms = 0;
}

bool guards_link_lost(guard_t *g, uint32_t dt_ms)
{
    g->link_idle_ms += dt_ms;
    return g->cfg.link_timeout_ms && g->link_idle_ms >= g->cfg.link_timeout_ms;
}

bool guards_submit(guard_t *g, bool ok)
{
    if (ok) {
        g->failures = 0;
        return false;
    }

    if (g->failures < UINT8_MAX) g->failures++;
    return g->cfg.fail_limit && g->failures >= g->cfg.fail_limit;
}
