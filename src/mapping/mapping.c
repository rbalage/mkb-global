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

/* Squared magnitude for the integer sqrt, clamped so an extreme accumulator
 * can never be cast out of range (float→uint32 conversion of huge values is
 * undefined behaviour). */
/* Keeps the direction while bringing an absurdly large vector back into the
 * range where the integer sqrt and float maths stay exact enough. */
static void normalise_huge(float *x, float *y)
{
    float ax = *x < 0 ? -*x : *x;
    float ay = *y < 0 ? -*y : *y;
    float big = ax > ay ? ax : ay;
    if (big > 1.0e6f) {
        float div = big / 30000.0f;   /* diagonal squared stays inside uint32 */
        *x /= div;
        *y /= div;
    }
}

static uint32_t mag2_clamped(float x, float y)
{
    double m2 = (double)x * (double)x + (double)y * (double)y;
    if (m2 > 4294967295.0) return 4294967295u;
    if (m2 < 1.0) return 1u;
    return (uint32_t)m2;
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
    /* Velocity defaults. The payload injects at 125 Hz; these values were
     * tuned on hardware with the counts/ms model (see mouse_step_velocity). */
    cfg->sensitivity = 6.0f;
    cfg->ads_multiplier = 0.45f;
    cfg->curve = 1.0f;
    cfg->deadzone_counts = 0.5f;
    cfg->max_step = 127.0f;
    cfg->smoothing = 0.6f;
    cfg->y_ratio = 100.0f;
    cfg->invert_y = false;
}

static void compute_target(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                           float *tx, float *ty, bool *moved)
{
    float dx = acc->ax;
    float dy = cfg->invert_y ? -acc->ay : acc->ay;
    acc->ax = 0.0f;
    acc->ay = 0.0f;

    float mag = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (mag <= 0.0f || mag < cfg->deadzone_counts) {
        *tx = 0.0f;
        *ty = 0.0f;
        *moved = false;
        return;
    }

    float scale = cfg->sensitivity * (ads ? cfg->ads_multiplier : 1.0f);
    float max_step = clampf(cfg->max_step, 1.0f, 127.0f);

    *tx = shape(clampf((dx * scale) / max_step, -1.0f, 1.0f), cfg->curve) * max_step;
    *ty = shape(clampf((dy * scale) / max_step, -1.0f, 1.0f), cfg->curve) * max_step;
    *moved = true;
}

void mouse_step_smooth(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                       mouse_smooth_t *st, uint8_t *out_x, uint8_t *out_y)
{
    float tx = 0.0f, ty = 0.0f;
    bool moved = false;
    compute_target(acc, cfg, ads, &tx, &ty, &moved);

    float s = clampf(cfg->smoothing, 0.0f, 1.0f);
    float alpha = (0.9f - 0.6f * s) * (moved ? 1.0f : 0.55f); /* release is gentler */
    if (alpha < 0.05f) alpha = 0.05f;

    st->x += (tx - st->x) * alpha;
    st->y += (ty - st->y) * alpha;

    if (!moved && (st->x < 0.35f && st->x > -0.35f)) st->x = 0.0f;
    if (!moved && (st->y < 0.35f && st->y > -0.35f)) st->y = 0.0f;

    *out_x = (uint8_t)(128 + round_i8(st->x));
    *out_y = (uint8_t)(128 + round_i8(st->y));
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
    if (modifiers & 0x22) buttons |= PAD_BUTTON_L3;     /* shift -> sprint (L3) */
    if (modifiers & 0x11) buttons |= PAD_BUTTON_CIRCLE; /* ctrl  -> crouch / headlights */
    return buttons;
}

static int key_held(const uint8_t keys[6], uint8_t usage)
{
    for (int i = 0; i < 6; i++)
        if (keys[i] == usage) return 1;
    return 0;
}

bool mapping_left_stick_ex(const uint8_t keys[6], uint8_t up_key, uint8_t down_key,
                           uint8_t left_key, uint8_t right_key,
                           uint8_t *out_x, uint8_t *out_y)
{
    int up    = key_held(keys, up_key);
    int down  = key_held(keys, down_key);
    int left  = key_held(keys, left_key);
    int right = key_held(keys, right_key);

    int dy = down - up;
    int dx = right - left;
    if (!dx && !dy) { *out_x = 128; *out_y = 128; return false; }

    /* diagonal: scale both axes by 1/sqrt(2) */
    int magnitude = (dx && dy) ? 90 : 127;
    *out_x = (uint8_t)(128 + dx * magnitude);
    *out_y = (uint8_t)(128 + dy * magnitude);
    return true;
}

bool mapping_left_stick(const uint8_t keys[6], uint8_t *out_x, uint8_t *out_y)
{
    /* HID usages: W=0x1A, A=0x04, S=0x16, D=0x07 */
    return mapping_left_stick_ex(keys, 0x1A, 0x16, 0x04, 0x07, out_x, out_y);
}

uint32_t mapping_buttons_ex(const uint8_t keys[6], uint8_t modifiers,
                            const key_bind_t *binds, size_t count,
                            uint32_t mod_shift, uint32_t mod_ctrl,
                            uint32_t mod_alt)
{
    uint32_t buttons = 0;
    if (modifiers & 0x22) buttons |= mod_shift;
    if (modifiers & 0x11) buttons |= mod_ctrl;
    if (modifiers & 0x44) buttons |= mod_alt;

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

uint32_t mapping_buttons(const uint8_t keys[6], uint8_t modifiers,
                         const key_bind_t *binds, size_t count)
{
    return mapping_buttons_ex(keys, modifiers, binds, count,
                              PAD_BUTTON_L3, PAD_BUTTON_CIRCLE, 0);
}


/* ---- velocity model ----------------------------------------------------- */

static uint32_t isqrt32(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}

void mouse_step_velocity(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                         float dt_ms, mouse_smooth_t *st,
                         uint8_t *out_x, uint8_t *out_y)
{
    float dx = acc->ax;
    float dy = cfg->invert_y ? -acc->ay : acc->ay;
    acc->ax = 0.0f;
    acc->ay = 0.0f;

    if (dt_ms <= 0.0f) dt_ms = 16.0f;

    /* counts per millisecond */
    float vx = dx / dt_ms;
    float vy = dy / dt_ms * clampf(cfg->y_ratio, 20.0f, 300.0f) / 100.0f;

    float mag = (vx < 0 ? -vx : vx) + (vy < 0 ? -vy : vy);
    if (mag < cfg->deadzone_counts * 0.001f || mag <= 0.0f) {
        /* no movement: glide back to centre */
        float s = clampf(cfg->smoothing, 0.0f, 1.0f);
        float alpha = (0.9f - 0.6f * s) * 0.55f;
        if (alpha < 0.05f) alpha = 0.05f;
        st->x += (0.0f - st->x) * alpha;
        st->y += (0.0f - st->y) * alpha;
        if (st->x < 0.35f && st->x > -0.35f) st->x = 0.0f;
        if (st->y < 0.35f && st->y > -0.35f) st->y = 0.0f;
        *out_x = (uint8_t)(128 + round_i8(st->x));
        *out_y = (uint8_t)(128 + round_i8(st->y));
        return;
    }

    /* stick units: 16 units per (count/ms) per sensitivity step */
    float scale = cfg->sensitivity * (ads ? cfg->ads_multiplier : 1.0f) * 16.0f;
    float sx = vx * scale;
    float sy = vy * scale;

    /* radial magnitude, dead-zone lift and optional low-speed curve */
    normalise_huge(&sx, &sy);
    float m = (float)isqrt32(mag2_clamped(sx, sy));
    if (m < 1.0f) m = 1.0f;

    float dz = clampf(cfg->deadzone_counts, 0.0f, 40.0f);
    float mn = m;
    if (mn > 127.0f) mn = 127.0f;

    float shaped = mn;
    if (cfg->curve > 0.0f) {
        /* blend toward sqrt for fine control at low speed */
        float sq = (float)isqrt32((uint32_t)(mn * 127.0f));
        shaped = mn + (sq - mn) * clampf((cfg->curve - 1.0f) / 2.0f, 0.0f, 1.0f);
    }

    float out_mag = dz + shaped * (127.0f - dz) / 127.0f;
    float tx = sx / m * out_mag;
    float ty = sy / m * out_mag;

    float s = clampf(cfg->smoothing, 0.0f, 1.0f);
    float alpha = 0.9f - 0.6f * s;
    if (alpha < 0.05f) alpha = 0.05f;

    st->x += (tx - st->x) * alpha;
    st->y += (ty - st->y) * alpha;

    *out_x = (uint8_t)(128 + round_i8(st->x));
    *out_y = (uint8_t)(128 + round_i8(st->y));
}

/* ---- absolute hold model (mini-games) ----------------------------------- */

void mouse_hold_defaults(mouse_hold_cfg_t *c)
{
    c->gain = 0.10f;      /* ~1100 counts for full deflection: usable in mini-games */
    c->max_units = 127.0f;
    c->gate = 3.0f;
    c->settle_ms = 160.0f;
    c->unlock = 20.0f;
}

void mouse_step_hold(mouse_acc_t *acc, const mouse_cfg_t *cfg,
                     const mouse_hold_cfg_t *hc, float dt_ms, bool active,
                     mouse_hold_t *h, uint8_t *out_x, uint8_t *out_y)
{
    float dx = acc->ax;
    float dy = cfg->invert_y ? -acc->ay : acc->ay;
    acc->ax = 0.0f;
    acc->ay = 0.0f;

    if (!active) {
        /* released: recentre quickly so normal aiming resumes cleanly */
        h->x *= 0.45f;
        h->y *= 0.45f;
        if (h->x < 0.5f && h->x > -0.5f) h->x = 0.0f;
        if (h->y < 0.5f && h->y > -0.5f) h->y = 0.0f;
        h->pending_x = h->pending_y = 0.0f;
        h->idle_ms = 0.0f;
        h->locked = false;
        *out_x = (uint8_t)(128 + round_i8(h->x));
        *out_y = (uint8_t)(128 + round_i8(h->y));
        return;
    }

    if (dt_ms <= 0.0f) dt_ms = 8.0f;

    float mag = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    float gate = hc->gate > 0.0f ? hc->gate : 0.0f;

    if (h->locked) {
        /* While locked, only a deliberate flick may move the stick: hand
         * tremor is 1-3 counts, a real movement is much larger. */
        if (mag < hc->unlock) {
            h->pending_x = h->pending_y = 0.0f;
            *out_x = (uint8_t)(128 + round_i8(h->x));
            *out_y = (uint8_t)(128 + round_i8(h->y));
            return;
        }
        h->locked = false;
    }

    h->pending_x += dx;
    h->pending_y += dy;

    float pmag = (h->pending_x < 0 ? -h->pending_x : h->pending_x) +
                 (h->pending_y < 0 ? -h->pending_y : h->pending_y);

    if (pmag < gate) {
        /* Below the noise gate: keep the position, count idle time. */
        h->idle_ms += dt_ms;
        if (hc->settle_ms > 0.0f && h->idle_ms >= hc->settle_ms) {
            h->locked = true;
            h->pending_x = h->pending_y = 0.0f;
        }
    } else {
        float gain = hc->gain < 0.005f ? 0.005f : hc->gain;
        h->x += h->pending_x * gain;
        h->y += h->pending_y * gain;
        h->pending_x = h->pending_y = 0.0f;
        h->idle_ms = 0.0f;

        float lim = clampf(hc->max_units, 8.0f, 127.0f);
        float m2 = h->x * h->x + h->y * h->y;
        if (m2 > lim * lim) {
            normalise_huge(&h->x, &h->y);
            float m = (float)isqrt32(mag2_clamped(h->x, h->y));
            if (m < 1.0f) m = 1.0f;
            h->x = h->x / m * lim;
            h->y = h->y / m * lim;
        }
    }

    *out_x = (uint8_t)(128 + round_i8(h->x));
    *out_y = (uint8_t)(128 + round_i8(h->y));
}

void mouse_hold_nudge(mouse_hold_t *h, const mouse_hold_cfg_t *hc,
                      float dx, float dy, uint8_t *out_x, uint8_t *out_y)
{
    h->locked = false;
    h->idle_ms = 0.0f;
    h->pending_x = h->pending_y = 0.0f;
    h->x += dx;
    h->y += dy;

    float lim = clampf(hc->max_units, 8.0f, 127.0f);
    float m2 = h->x * h->x + h->y * h->y;
    if (m2 > lim * lim) {
        normalise_huge(&h->x, &h->y);
        float m = (float)isqrt32(mag2_clamped(h->x, h->y));
        if (m < 1.0f) m = 1.0f;
        h->x = h->x / m * lim;
        h->y = h->y / m * lim;
    }

    if (out_x) *out_x = (uint8_t)(128 + round_i8(h->x));
    if (out_y) *out_y = (uint8_t)(128 + round_i8(h->y));
}
