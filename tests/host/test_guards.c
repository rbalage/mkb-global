/*
 * test_guards.c — host tests for the safety state machines
 * License: GPL-3.0-or-later
 */
#include <stdio.h>

#include "mapping/guards.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int test_stuck_key(void)
{
    guard_t g;
    guard_cfg_t cfg = { .max_hold_ms = 100, .link_timeout_ms = 0, .fail_limit = 0 };
    guards_init(&g, &cfg);

    uint32_t b = 1u << 3;
    /* 6 frames x 16 ms = 96 ms → still held */
    for (int i = 0; i < 6; i++) CHECK(guards_filter(&g, b, 16) == b);
    /* 7th frame → 112 ms, released */
    CHECK(guards_filter(&g, b, 16) == 0);
    /* while still physically held, the guard keeps it released (latched) */
    CHECK(guards_filter(&g, b, 16) == 0);
    CHECK(guards_filter(&g, b, 16) == 0);
    /* physical release clears the latch; a new press works again */
    CHECK(guards_filter(&g, 0, 16) == 0);
    CHECK(guards_filter(&g, b, 16) == b);
    return 0;
}

static int test_disabled_hold(void)
{
    guard_t g;
    guard_cfg_t cfg = { .max_hold_ms = 0, .link_timeout_ms = 0, .fail_limit = 0 };
    guards_init(&g, &cfg);
    uint32_t b = 1u << 5;
    for (int i = 0; i < 1000; i++) CHECK(guards_filter(&g, b, 16) == b);
    return 0;
}

static int test_link_loss(void)
{
    guard_t g;
    guard_cfg_t cfg = { .max_hold_ms = 0, .link_timeout_ms = 100, .fail_limit = 0 };
    guards_init(&g, &cfg);

    CHECK(guards_link_lost(&g, 50) == false);
    CHECK(guards_link_lost(&g, 40) == false);
    CHECK(guards_link_lost(&g, 20) == true);

    guards_report(&g);
    CHECK(guards_link_lost(&g, 10) == false);
    return 0;
}

static int test_pad_loss(void)
{
    guard_t g;
    guard_cfg_t cfg = { .max_hold_ms = 0, .link_timeout_ms = 0, .fail_limit = 3 };
    guards_init(&g, &cfg);

    CHECK(guards_submit(&g, false) == false);
    CHECK(guards_submit(&g, false) == false);
    CHECK(guards_submit(&g, true) == false);   /* reset */
    CHECK(guards_submit(&g, false) == false);
    CHECK(guards_submit(&g, false) == false);
    CHECK(guards_submit(&g, false) == true);   /* limit reached */
    return 0;
}

int main(void)
{
    if (test_stuck_key()) return 1;
    if (test_disabled_hold()) return 1;
    if (test_link_loss()) return 1;
    if (test_pad_loss()) return 1;
    printf("test_guards: OK\n");
    return 0;
}
