/*
 * hid.h — boot-protocol HID report decoders (pure, host-testable)
 *
 * Only the simple boot reports are handled here. Report-descriptor parsing and
 * non-boot devices are separate work items (docs/HID.md).
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_HID_H
#define MKB_HID_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t modifiers;   /* bit0 LCTRL … bit7 RGUI */
    uint8_t keys[6];     /* usage ids, 0 = empty */
} hid_kbd_state_t;

typedef struct {
    uint8_t buttons;     /* bit0 left, bit1 right, bit2 middle */
    int8_t  dx;
    int8_t  dy;
    int8_t  wheel;
} hid_mouse_state_t;

/* Boot keyboard report: [mods][reserved][k1..k6]. Needs len >= 8. */
int hid_kbd_parse(const uint8_t *buf, size_t len, hid_kbd_state_t *out);

/* Boot mouse report: [buttons][dx][dy] (wheel optional). Needs len >= 3. */
int hid_mouse_parse(const uint8_t *buf, size_t len, hid_mouse_state_t *out);

/* True if the 6-key array contains usage. */
int hid_kbd_has_key(const hid_kbd_state_t *st, uint8_t usage);

/* Device-tolerant variants used by the run loop. They accept both the plain
 * boot report and the report-id-prefixed form observed on real dongles:
 *   keyboard: 8-byte boot  [mods][rsv][k1..k6]
 *             9-byte        [id=1][mods][rsv][k1..k6]
 *   mouse:    3/4-byte boot [btn][dx][dy]([wheel]) with int8 deltas
 *             8-byte        [btn][..][int16 dx][int16 dy]  (Razer-style)
 */
int hid_kbd_parse_auto(const uint8_t *buf, size_t len, hid_kbd_state_t *out);
int hid_mouse_parse_auto(const uint8_t *buf, size_t len, hid_mouse_state_t *out, int16_t *dx, int16_t *dy);

#endif /* MKB_HID_H */
