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

int hid_kbd_has_key(const hid_kbd_state_t *st, uint8_t usage)
{
    if (!st || usage == 0) return 0;
    for (int i = 0; i < 6; i++)
        if (st->keys[i] == usage) return 1;
    return 0;
}
