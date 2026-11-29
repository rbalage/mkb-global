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

/* Captured from real dongles (see docs/HID.md). */
static int test_auto_parsers(void)
{
    /* Keychron dongle: 9-byte, report id 1, mods then keys at offset 3. */
    const uint8_t kbd[9] = { 0x01, 0x00, 0x00, 0x4F, 0x00, 0x00, 0x00, 0x00, 0x00 };
    hid_kbd_state_t ks;
    CHECK(hid_kbd_parse_auto(kbd, sizeof(kbd), &ks) == 0);
    CHECK(ks.modifiers == 0x00);
    CHECK(ks.keys[0] == 0x4F);

    /* plain boot keyboard still works */
    const uint8_t boot[8] = { 0x02, 0x00, 0x04, 0, 0, 0, 0, 0 };
    CHECK(hid_kbd_parse_auto(boot, sizeof(boot), &ks) == 0);
    CHECK(ks.modifiers == 0x02 && ks.keys[0] == 0x04);

    /* non-zero boot reserved byte is not a keyboard report */
    const uint8_t bogus[8] = { 0x00, 0x7F, 0x04, 0, 0, 0, 0, 0 };
    CHECK(hid_kbd_parse_auto(bogus, sizeof(bogus), &ks) != 0);

    /* Razer dongle: 8-byte, buttons at 0, int16 LE deltas at 4 and 6. */
    const uint8_t mouse8[8] = { 0x01, 0x00, 0x00, 0x00, 0xF6, 0xFF, 0xFF, 0xFF };
    hid_mouse_state_t ms;
    int16_t dx = 0, dy = 0;
    CHECK(hid_mouse_parse_auto(mouse8, sizeof(mouse8), &ms, &dx, &dy) == 0);
    CHECK(ms.buttons == 0x01);
    CHECK(dx == -10);
    CHECK(dy == -1);

    /* boot mouse falls through to the 3-byte decoder */
    const uint8_t mouse3[3] = { 0x02, 0x05, 0xFB };
    CHECK(hid_mouse_parse_auto(mouse3, sizeof(mouse3), &ms, &dx, &dy) == 0);
    CHECK(ms.buttons == 0x02 && dx == 5 && dy == -5);
    return 0;
}

int main(void)
{
    if (test_keyboard()) return 1;
    if (test_keyboard_short()) return 1;
    if (test_mouse()) return 1;
    if (test_mouse_short()) return 1;
    if (test_auto_parsers()) return 1;
    printf("test_hid: OK\n");
    return 0;
}
