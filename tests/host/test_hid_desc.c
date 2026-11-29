/*
 * test_hid_desc.c — descriptor parsing and report decoding tests
 * License: GPL-3.0-or-later
 */
#include <stdio.h>

#include "input/hid_desc.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

/* Boot keyboard: 8 modifier bits, 1 reserved byte, 6-byte key array. */
static const uint8_t desc_kbd[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,
    0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x15, 0x00, 0x25, 0x65,
    0x75, 0x08, 0x95, 0x06, 0x81, 0x00,
    0xC0
};

/* Boot mouse: 3 button bits + 5 pad bits, X/Y/wheel as 8-bit relative. */
static const uint8_t desc_mouse[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,
    0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38,
    0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0xC0, 0xC0
};

/* Composite: report id 1 = keyboard, report id 2 = mouse. */
static const uint8_t desc_composite[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,
    0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x15, 0x00, 0x25, 0x65,
    0x75, 0x08, 0x95, 0x06, 0x81, 0x00,
    0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38,
    0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0xC0
};

static int test_keyboard(void)
{
    hid_desc_t d;
    CHECK(hid_desc_parse(desc_kbd, sizeof(desc_kbd), &d) == 0);
    CHECK(d.count >= 3);

    /* [mods][reserved][k1..k6] */
    const uint8_t report[8] = { 0x02, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00 };
    hid_decoded_t r;
    CHECK(hid_desc_decode(&d, report, sizeof(report), &r) == 0);
    CHECK(r.has_keys);
    CHECK(r.key_count == 1);
    CHECK(r.keys[0] == 0x04);
    return 0;
}

static int test_keyboard_empty(void)
{
    hid_desc_t d;
    CHECK(hid_desc_parse(desc_kbd, sizeof(desc_kbd), &d) == 0);
    const uint8_t report[8] = { 0 };
    hid_decoded_t r;
    CHECK(hid_desc_decode(&d, report, sizeof(report), &r) == 0);
    CHECK(!r.has_keys);
    CHECK(r.key_count == 0);
    return 0;
}

static int test_mouse(void)
{
    hid_desc_t d;
    CHECK(hid_desc_parse(desc_mouse, sizeof(desc_mouse), &d) == 0);

    const uint8_t report[4] = { 0x02, 0x05, 0xFB, 0x01 }; /* right button, dx=5, dy=-5, wheel=1 */
    hid_decoded_t r;
    CHECK(hid_desc_decode(&d, report, sizeof(report), &r) == 0);
    CHECK(r.has_mouse);
    CHECK(r.buttons == 0x02);
    CHECK(r.dx == 5);
    CHECK(r.dy == -5);
    CHECK(r.wheel == 1);
    return 0;
}

static int test_composite(void)
{
    hid_desc_t d;
    CHECK(hid_desc_parse(desc_composite, sizeof(desc_composite), &d) == 0);

    const uint8_t kbd_report[7] = { 0x01, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x00 };
    hid_decoded_t r;
    CHECK(hid_desc_decode(&d, kbd_report, sizeof(kbd_report), &r) == 0);
    CHECK(r.has_keys);
    CHECK(r.keys[0] == 0x2C);

    const uint8_t mouse_report[5] = { 0x02, 0x01, 0x03, 0xFE, 0x00 };
    CHECK(hid_desc_decode(&d, mouse_report, sizeof(mouse_report), &r) == 0);
    CHECK(r.has_mouse);
    CHECK(r.buttons == 0x01);
    CHECK(r.dx == 3);
    CHECK(r.dy == -2);
    return 0;
}

static int test_malformed(void)
{
    hid_desc_t d;
    const uint8_t truncated[] = { 0x05, 0x01, 0x09 }; /* dangling item */
    CHECK(hid_desc_parse(truncated, sizeof(truncated), &d) != 0);
    CHECK(hid_desc_parse(NULL, 0, &d) != 0);

    const uint8_t no_fields[] = { 0xC0 }; /* end collection only */
    CHECK(hid_desc_parse(no_fields, sizeof(no_fields), &d) != 0);
    return 0;
}

static int test_sixteen_bit(void)
{
    static const uint8_t desc[] = {
        0x05, 0x01,        /* usage page: generic desktop */
        0x09, 0x30,        /* usage: X */
        0x09, 0x31,        /* usage: Y */
        0x15, 0x00,        /* logical min 0 */
        0x26, 0xFF, 0x7F,  /* logical max 32767 */
        0x75, 0x10,        /* report size 16 */
        0x95, 0x02,        /* report count 2 */
        0x81, 0x06,        /* input: data, variable, relative */
    };
    hid_desc_t d;
    CHECK(hid_desc_parse(desc, sizeof(desc), &d) == 0);

    static const uint8_t report[] = { 0x2C, 0x01, 0x9C, 0xFF }; /* +300, -100 */
    hid_decoded_t r;
    CHECK(hid_desc_decode(&d, report, sizeof(report), &r) == 0);
    CHECK(r.dx == 300);
    CHECK(r.dy == -100);
    return 0;
}

int main(void)
{
    if (test_keyboard()) return 1;
    if (test_keyboard_empty()) return 1;
    if (test_mouse()) return 1;
    if (test_composite()) return 1;
    if (test_malformed()) return 1;
    if (test_sixteen_bit()) return 1;
    printf("test_hid_desc: OK\n");
    return 0;
}
