/*
 * test_hid.c — host tests for boot-protocol HID decoders
 * License: GPL-3.0-or-later
 */
#include <stdio.h>

#include "input/hid.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int test_keyboard(void)
{
    /* shift + space, held */
    const uint8_t report[8] = { 0x02, 0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x00 };
    hid_kbd_state_t st;
    CHECK(hid_kbd_parse(report, sizeof(report), &st) == 0);
    CHECK(st.modifiers == 0x02);
    CHECK(st.keys[0] == 0x2C);
    CHECK(hid_kbd_has_key(&st, 0x2C) == 1);
    CHECK(hid_kbd_has_key(&st, 0x04) == 0);
    return 0;
}

static int test_keyboard_short(void)
{
    const uint8_t report[4] = { 0x00, 0x00, 0x2C, 0x00 };
    hid_kbd_state_t st;
    CHECK(hid_kbd_parse(report, sizeof(report), &st) != 0);
    CHECK(hid_kbd_parse(NULL, 8, &st) != 0);
    return 0;
}

static int test_mouse(void)
{
    const uint8_t report[3] = { 0x01, 0x05, 0xFB };
    hid_mouse_state_t st;
    CHECK(hid_mouse_parse(report, sizeof(report), &st) == 0);
    CHECK(st.buttons == 0x01);
    CHECK(st.dx == 5);
    CHECK(st.dy == -5);
    CHECK(st.wheel == 0);

    const uint8_t with_wheel[4] = { 0x02, 0x00, 0x02, 0xFF };
    CHECK(hid_mouse_parse(with_wheel, sizeof(with_wheel), &st) == 0);
    CHECK(st.buttons == 0x02);
    CHECK(st.wheel == -1);
    return 0;
}

static int test_mouse_short(void)
{
    const uint8_t report[2] = { 0x00, 0x01 };
    hid_mouse_state_t st;
    CHECK(hid_mouse_parse(report, sizeof(report), &st) != 0);
    return 0;
}

int main(void)
{
    if (test_keyboard()) return 1;
    if (test_keyboard_short()) return 1;
    if (test_mouse()) return 1;
    if (test_mouse_short()) return 1;
    printf("test_hid: OK\n");
    return 0;
}
