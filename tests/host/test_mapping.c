/*
 * test_mapping.c — host tests for the mapping engine
 * License: GPL-3.0-or-later
 */
#include <stdio.h>

#include "mapping/mapping.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

#define CHECK_RANGE(v, lo, hi) do { \
    int _v = (int)(v); \
    if (_v < (lo) || _v > (hi)) { \
        fprintf(stderr, "FAIL %s:%d  %s=%d not in [%d,%d]\n", __FILE__, __LINE__, #v, _v, (lo), (hi)); \
        return 1; \
    } \
} while (0)

static int test_defaults(void)
{
    mouse_cfg_t cfg;
    mouse_cfg_defaults(&cfg);
    CHECK(cfg.sensitivity > 0.0f);
    CHECK(cfg.max_step >= 1.0f && cfg.max_step <= 127.0f);
    CHECK(cfg.curve >= 1.0f && cfg.curve <= 3.0f);
    return 0;
}

static int test_neutral_on_no_motion(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    mouse_acc_t acc = { 0 };
    uint8_t x = 0, y = 0;
    mouse_step(&acc, &cfg, false, &x, &y);
    CHECK(x == 128 && y == 128);
    return 0;
}

static int test_deadzone(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    cfg.deadzone_counts = 3.0f;
    mouse_acc_t acc = { .ax = 1.0f, .ay = 1.0f };
    uint8_t x, y;
    mouse_step(&acc, &cfg, false, &x, &y);
    CHECK(x == 128 && y == 128);
    /* accumulator must be consumed even when inside the deadzone */
    CHECK(acc.ax == 0.0f && acc.ay == 0.0f);
    return 0;
}

static int test_positive_and_negative(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    cfg.max_step = 40.0f;
    mouse_acc_t acc = { .ax = 100.0f, .ay = -100.0f };
    uint8_t x, y;
    mouse_step(&acc, &cfg, false, &x, &y);
    CHECK_RANGE(x, 129, 255);
    CHECK_RANGE(y, 0, 127);
    return 0;
}

static int test_clamp(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    cfg.sensitivity = 10.0f;
    cfg.max_step = 127.0f;
    mouse_acc_t acc = { .ax = 100000.0f, .ay = 100000.0f };
    uint8_t x, y;
    mouse_step(&acc, &cfg, false, &x, &y);
    CHECK(x == 255 || x == 254);
    CHECK(y == 255 || y == 254);
    return 0;
}

static int test_ads_reduces(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    cfg.max_step = 127.0f;
    cfg.ads_multiplier = 0.5f;

    mouse_acc_t a = { .ax = 30.0f };
    mouse_acc_t b = { .ax = 30.0f };
    uint8_t x1, y1, x2, y2;
    mouse_step(&a, &cfg, false, &x1, &y1);
    mouse_step(&b, &cfg, true, &x2, &y2);
    CHECK((x2 - 128) < (x1 - 128));
    return 0;
}

static int test_invert_y(void)
{
    mouse_cfg_t cfg; mouse_cfg_defaults(&cfg);
    cfg.invert_y = true;
    mouse_acc_t acc = { .ay = 50.0f };
    uint8_t x, y;
    mouse_step(&acc, &cfg, false, &x, &y);
    CHECK(y < 128);
    return 0;
}

static int test_buttons(void)
{
    static const key_bind_t binds[] = {
        { 0x2C, PAD_BUTTON_CROSS },   /* space */
        { 0xE0, PAD_BUTTON_L1 },      /* left ctrl (also via modifiers) */
    };
    uint8_t keys[6] = { 0x2C, 0, 0, 0, 0, 0 };
    uint32_t b = mapping_buttons(keys, 0, binds, 2);
    CHECK((b & PAD_BUTTON_CROSS) != 0);

    keys[0] = 0x04; /* 'a', unmapped */
    b = mapping_buttons(keys, 0, binds, 2);
    CHECK(b == 0);

    /* shift modifier -> L3 (sprint) */
    b = mapping_buttons(keys, 0x02, binds, 2);
    CHECK((b & PAD_BUTTON_L3) != 0);
    /* ctrl modifier -> Circle */
    b = mapping_buttons(keys, 0x01, binds, 2);
    CHECK((b & PAD_BUTTON_CIRCLE) != 0);
    return 0;
}

static int test_left_stick(void)
{
    uint8_t x = 0, y = 0;

    uint8_t none[6] = { 0 };
    CHECK(mapping_left_stick(none, &x, &y) == false);
    CHECK(x == 128 && y == 128);

    uint8_t w[6] = { 0x1A, 0, 0, 0, 0, 0 };
    CHECK(mapping_left_stick(w, &x, &y) == true);
    CHECK(y < 128 && x == 128);

    uint8_t wd[6] = { 0x1A, 0x07, 0, 0, 0, 0 };
    CHECK(mapping_left_stick(wd, &x, &y) == true);
    CHECK(x > 128 && y < 128);
    CHECK((x - 128) < 127); /* diagonal is shorter than a full axis push */
    return 0;
}

static int test_smoothing(void)
{
    mouse_cfg_t cfg;
    mouse_cfg_defaults(&cfg);
    cfg.max_step = 127.0f;

    uint8_t x, y;
    mouse_smooth_t snap = { 0 };
    mouse_smooth_t glide = { 0 };

    cfg.smoothing = 0.0f;
    mouse_acc_t a = { .ax = 40.0f };
    mouse_step_smooth(&a, &cfg, false, &snap, &x, &y);
    int snappy = (int)x - 128;

    cfg.smoothing = 1.0f;
    mouse_acc_t b = { .ax = 40.0f };
    mouse_step_smooth(&b, &cfg, false, &glide, &x, &y);
    int smoothed = (int)x - 128;

    CHECK(snappy > 0);
    CHECK(smoothed > 0);
    CHECK(snappy > smoothed);          /* heavy smoothing reacts later */
    CHECK(snap.x > glide.x);

    /* a released stick must glide back and settle exactly on centre */
    mouse_acc_t rest = { 0 };
    for (int i = 0; i < 80; i++) mouse_step_smooth(&rest, &cfg, false, &glide, &x, &y);
    CHECK(x == 128 && y == 128);
    return 0;
}

static int test_velocity(void)
{
    mouse_cfg_t cfg;
    mouse_cfg_defaults(&cfg);
    cfg.smoothing = 0.0f;      /* most responsive */
    cfg.deadzone_counts = 0.0f;

    uint8_t x, y;
    mouse_smooth_t st = { 0 };
    mouse_acc_t a = { .ax = 16.0f };  /* 1 count/ms over 16 ms */
    mouse_step_velocity(&a, &cfg, false, 16.0f, &st, &x, &y);
    int right = (int)x - 128;
    CHECK(right > 20 && right < 127);
    CHECK(y == 128);

    /* same total motion in a longer frame is slower per-ms */
    mouse_smooth_t st2 = { 0 };
    mouse_acc_t b = { .ax = 16.0f };
    mouse_step_velocity(&b, &cfg, false, 32.0f, &st2, &x, &y);
    int right_slow = (int)x - 128;
    CHECK(right_slow < right);

    /* radial shaping: a diagonal keeps its direction and a sane magnitude */
    mouse_smooth_t st3 = { 0 };
    mouse_acc_t c = { .ax = 16.0f, .ay = 16.0f };
    mouse_step_velocity(&c, &cfg, false, 16.0f, &st3, &x, &y);
    CHECK(x > 128 && y > 128);
    CHECK(((int)x - 128) > 10 && ((int)y - 128) > 10);

    /* releasing glides back to centre */
    mouse_acc_t rest = { 0 };
    for (int i = 0; i < 120; i++) mouse_step_velocity(&rest, &cfg, false, 16.0f, &st3, &x, &y);
    CHECK(x == 128 && y == 128);
    return 0;
}

static int test_hold(void)
{
    mouse_cfg_t cfg;
    mouse_cfg_defaults(&cfg);

    uint8_t x, y;
    mouse_hold_t h = { 0 };

    /* Accumulates: small movements add up into a held deflection. */
    mouse_acc_t a = { .ax = 60.0f, .ay = 0.0f };
    mouse_step_hold(&a, &cfg, 0.5f, 110.0f, true, &h, &x, &y);
    int first = (int)x - 128;
    CHECK(first > 20 && first < 45);

    /* No new movement: the position is kept (not recentred). */
    mouse_acc_t none = { 0 };
    for (int i = 0; i < 30; i++) mouse_step_hold(&none, &cfg, 0.5f, 110.0f, true, &h, &x, &y);
    CHECK((int)x - 128 == first);
    CHECK(y == 128);

    /* Radial clamp: long sweeps cannot exceed max_units. */
    for (int i = 0; i < 50; i++) {
        mouse_acc_t big = { .ax = 100.0f, .ay = 100.0f };
        mouse_step_hold(&big, &cfg, 0.5f, 60.0f, true, &h, &x, &y);
    }
    float m = (float)((int)x - 128) * (float)((int)x - 128) +
              (float)((int)y - 128) * (float)((int)y - 128);
    CHECK(m <= 62.0f * 62.0f);
    CHECK(x > 128 && y > 128);

    /* Release: glides back to centre. */
    for (int i = 0; i < 30; i++) mouse_step_hold(&none, &cfg, 0.5f, 110.0f, false, &h, &x, &y);
    CHECK(x == 128 && y == 128);

    /* invert_y is honoured. */
    mouse_hold_t h2 = { 0 };
    mouse_acc_t up = { .ay = -40.0f };
    cfg.invert_y = true;
    mouse_step_hold(&up, &cfg, 0.5f, 110.0f, true, &h2, &x, &y);
    CHECK(y > 128);
    return 0;
}

int main(void)
{
    if (test_defaults()) return 1;
    if (test_neutral_on_no_motion()) return 1;
    if (test_deadzone()) return 1;
    if (test_positive_and_negative()) return 1;
    if (test_clamp()) return 1;
    if (test_ads_reduces()) return 1;
    if (test_invert_y()) return 1;
    if (test_buttons()) return 1;
    if (test_left_stick()) return 1;
    if (test_smoothing()) return 1;
    if (test_velocity()) return 1;
    if (test_hold()) return 1;
    printf("test_mapping: OK\n");
    return 0;
}
