/*
 * mapping.h — HID input to pad input translation (pure, host-testable)
 * License: GPL-3.0-or-later
 */
#ifndef MKB_MAPPING_H
#define MKB_MAPPING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/pad.h"

typedef struct {
    float sensitivity;    /* stick units per mouse count at full speed */
    float ads_multiplier; /* multiplier while aiming (right mouse / L2) */
    float curve;          /* 1.0 linear … 3.0 strong acceleration */
    float deadzone_counts;/* ignore accumulated movement below this */
    float max_step;       /* max stick deflection change per frame (0..127) */
    float smoothing;      /* 0 = snappy, 1 = heavy glide (0..1) */
    float y_ratio;        /* vertical sensitivity percent (50..200) */
    bool  invert_y;
} mouse_cfg_t;

typedef struct {
    float ax, ay;         /* accumulated counts since the last step */
} mouse_acc_t;

typedef struct {
    float x, y;           /* smoothed stick deflection in units, 0 = centre */
} mouse_smooth_t;

typedef struct {
    uint8_t  usage;       /* HID keyboard usage id */
    uint32_t button;      /* PAD_BUTTON_* */
} key_bind_t;

void mouse_cfg_defaults(mouse_cfg_t *cfg);

/* Applies one frame: consumes the accumulator, writes stick values (0..255).
 * Stateless: a frame without movement snaps back to centre. */
void mouse_step(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                uint8_t *out_x, uint8_t *out_y);

/* Same, but with an attack/release filter so the stick glides instead of
 * snapping. Use this in the payload loop. */
void mouse_step_smooth(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                       mouse_smooth_t *st, uint8_t *out_x, uint8_t *out_y);

/* Velocity model (counts per millisecond), frame-rate independent, with
 * radial stick shaping and a dead-zone lift. Recommended for the payload. */
void mouse_step_velocity(mouse_acc_t *acc, const mouse_cfg_t *cfg, bool ads,
                         float dt_ms, mouse_smooth_t *st,
                         uint8_t *out_x, uint8_t *out_y);

typedef struct {
    float gain;       /* stick units per mouse count */
    float max_units;  /* radius limit */
    float gate;       /* per-frame movement below this is noise (counts) */
    float settle_ms;  /* still for this long -> lock the position (0 = off) */
    float unlock;     /* one-frame movement that releases the lock (counts) */
} mouse_hold_cfg_t;

typedef struct {
    float x, y;           /* absolute stick position in units, 0 = centre */
    float pending_x, pending_y; /* sub-gate movement not applied yet */
    float idle_ms;
    bool  locked;
} mouse_hold_t;

void mouse_hold_defaults(mouse_hold_cfg_t *c);

/* Absolute "stick hold" model. Some mini-games need the stick to stay at a
 * position (GTA VI hotwiring, lockpicking, drills), which a velocity model
 * cannot do: the stick would spring back as soon as the mouse stops.
 *
 * While `active`, mouse deltas accumulate into a clamped vector. Movement
 * below `gate` is treated as sensor/hand noise and discarded; after
 * `settle_ms` without real movement the vector is locked, so the stick is
 * pixel-stable while a mini-game meter fills. A deliberate flick (>= unlock
 * counts in one frame) releases the lock. */
void mouse_step_hold(mouse_acc_t *acc, const mouse_cfg_t *cfg,
                     const mouse_hold_cfg_t *hc, float dt_ms, bool active,
                     mouse_hold_t *h, uint8_t *out_x, uint8_t *out_y);

/* Moves a held vector by a fixed amount (keyboard nudge), clamps the radius
 * and releases the settle lock. */
void mouse_hold_nudge(mouse_hold_t *h, const mouse_hold_cfg_t *hc,
                      float dx, float dy, uint8_t *out_x, uint8_t *out_y);

/* Builds a button bitmask from the 6-key rollover array + modifier byte. */
uint32_t mapping_buttons(const uint8_t keys[6], uint8_t modifiers,
                         const key_bind_t *binds, size_t count);

/* Same, with profile-defined modifier buttons (0 = ignore that modifier). */
uint32_t mapping_buttons_ex(const uint8_t keys[6], uint8_t modifiers,
                            const key_bind_t *binds, size_t count,
                            uint32_t mod_shift, uint32_t mod_ctrl,
                            uint32_t mod_alt);

/* Maps HID modifier bitmask (0x02 shift, 0x11 ctrl, 0x44 alt) to buttons. */
uint32_t mapping_modifiers(uint8_t modifiers);

/* WASD → left stick (8-way, diagonal compensated). Returns true if any key
 * contributed; writes 0..255 values either way. */
bool mapping_left_stick(const uint8_t keys[6], uint8_t *out_x, uint8_t *out_y);

/* Same, with profile-defined movement keys (AZERTY, custom layouts). */
bool mapping_left_stick_ex(const uint8_t keys[6], uint8_t up, uint8_t down,
                           uint8_t left, uint8_t right,
                           uint8_t *out_x, uint8_t *out_y);

#endif /* MKB_MAPPING_H */
