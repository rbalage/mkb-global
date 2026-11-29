/*
 * hid.c — boot-protocol report decoders
 * License: GPL-3.0-or-later
 */
#include "hid.h"

#include <string.h>

int hid_kbd_parse(const uint8_t *buf, size_t len, hid_kbd_state_t *out)
{
    if (!buf || !out || len < 8) return -1;

    out->modifiers = buf[0];
    memcpy(out->keys, buf + 2, 6);
    return 0;
}

int hid_mouse_parse(const uint8_t *buf, size_t len, hid_mouse_state_t *out)
{
    if (!buf || !out || len < 3) return -1;

    out->buttons = buf[0];
    out->dx = (int8_t)buf[1];
    out->dy = (int8_t)buf[2];
    out->wheel = len >= 4 ? (int8_t)buf[3] : 0;
    return 0;
}

int hid_kbd_parse_auto(const uint8_t *buf, size_t len, hid_kbd_state_t *out)
{
    if (!buf || !out) return -1;

    if (len == 9 && buf[0] == 0x01) {          /* report-id prefixed boot layout */
        if (buf[2] != 0) return -1;            /* boot reserved byte */
        out->modifiers = buf[1];
        memcpy(out->keys, buf + 3, 6);
        return 0;
    }
    /* Boot reports have a zero reserved byte. Rejecting others keeps a
     * composite dongle's consumer/mouse reports from becoming phantom keys. */
    if (len >= 8 && buf[1] != 0) return -1;
    return hid_kbd_parse(buf, len, out);
}

int hid_mouse_parse_auto(const uint8_t *buf, size_t len, hid_mouse_state_t *out,
                         int16_t *dx, int16_t *dy)
{
    if (!buf || !out) return -1;

    if (len >= 8) {                            /* 8-byte vendor layout: int16 deltas */
        out->buttons = buf[0];
        *dx = (int16_t)(buf[4] | (buf[5] << 8));
        *dy = (int16_t)(buf[6] | (buf[7] << 8));
        out->wheel = 0;
        return 0;
    }

    if (hid_mouse_parse(buf, len, out) != 0) return -1;
    *dx = out->dx;
    *dy = out->dy;
    return 0;
}

int hid_kbd_has_key(const hid_kbd_state_t *st, uint8_t usage)
{
    if (!st || usage == 0) return 0;
    for (int i = 0; i < 6; i++)
        if (st->keys[i] == usage) return 1;
    return 0;
}
