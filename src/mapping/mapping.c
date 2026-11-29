/*
 * mapping.c — mouse curve / deadzone / clamp and key→button mapping
 * License: GPL-3.0-or-later
 */
#include "mapping.h"

static float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float shape(float x, float curve)
{
    /* Odd, monotonic, no libm: y = x * (1 + (c-1)x^2), x in [-1,1]. */
    float ax = x < 0.0f ? -x : x;
    float c = clampf(curve, 1.0f, 3.0f);
    float y = x * (1.0f + (c - 1.0f) * ax * ax);
    return clampf(y, -1.0f, 1.0f);
}

static int8_t round_i8(float v)
{
    float r = v >= 0.0f ? v + 0.5f : v - 0.5f;
    if (r > 127.0f) r = 127.0f;
    if (r < -127.0f) r = -127.0f;
    return (int8_t)r;
}

void mouse_cfg_defaults(mouse_cfg_t *cfg)
{
    cfg->sensitivity = 0.35f;
    cfg->ads_multiplier = 0.45f;
    cfg->curve = 1.6f;
    cfg->deadzone_counts = 1.0f;
    cfg->max_step = 48.0f;
    cfg->invert_y = false;
}

void mouse_step(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                uint8_t *out_x, uint8_t *out_y)
{
    float dx = acc->ax;
    float dy = cfg->invert_y ? -acc->ay : acc->ay;
    acc->ax = 0.0f;
    acc->ay = 0.0f;

    float mag = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy); /* cheap magnitude proxy */
    if (mag <= 0.0f || mag < cfg->deadzone_counts) {
        *out_x = 128;
        *out_y = 128;
        return;
    }

    float scale = cfg->sensitivity * (ads ? cfg->ads_multiplier : 1.0f);
    float vx = dx * scale;
    float vy = dy * scale;

    float max_step = clampf(cfg->max_step, 1.0f, 127.0f);
    vx = shape(clampf(vx / max_step, -1.0f, 1.0f), cfg->curve) * max_step;
    vy = shape(clampf(vy / max_step, -1.0f, 1.0f), cfg->curve) * max_step;

    *out_x = (uint8_t)(128 + round_i8(vx));
    *out_y = (uint8_t)(128 + round_i8(vy));
}

uint32_t mapping_modifiers(uint8_t modifiers)
{
    uint32_t buttons = 0;
    if (modifiers & 0x22) buttons |= PAD_BUTTON_L1;  /* shift */
    if (modifiers & 0x11) buttons |= PAD_BUTTON_L2;  /* ctrl  */
    if (modifiers & 0x44) buttons |= PAD_BUTTON_L3;  /* alt   */
    return buttons;
}

uint32_t mapping_buttons(const uint8_t keys[6], uint8_t modifiers,
                         const key_bind_t *binds, size_t count)
{
    uint32_t buttons = mapping_modifiers(modifiers);

    for (size_t k = 0; k < 6; k++) {
        if (keys[k] == 0) continue;
        for (size_t b = 0; b < count; b++) {
            if (binds[b].usage == keys[k]) {
                buttons |= binds[b].button;
                break;
            }
        }
    }
    return buttons;
}
