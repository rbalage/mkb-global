/*
 * pad.h — shared pad definitions (button bits + neutral input struct)
 *
 * Button bit values follow the console's ScePadData layout. They are facts of the
 * interface, not copied code. Provenance note: cross-checked against public
 * GPL-3.0 projects (AnyController, PoorDS4).
 */
#ifndef MKB_PAD_H
#define MKB_PAD_H

#include <stdint.h>

#define PAD_BUTTON_L3        0x00000002u
#define PAD_BUTTON_R3        0x00000004u
#define PAD_BUTTON_OPTIONS   0x00000008u
#define PAD_BUTTON_UP        0x00000010u
#define PAD_BUTTON_RIGHT     0x00000020u
#define PAD_BUTTON_DOWN      0x00000040u
#define PAD_BUTTON_LEFT      0x00000080u
#define PAD_BUTTON_L2        0x00000100u
#define PAD_BUTTON_R2        0x00000200u
#define PAD_BUTTON_L1        0x00000400u
#define PAD_BUTTON_R1        0x00000800u
#define PAD_BUTTON_TRIANGLE  0x00001000u
#define PAD_BUTTON_CIRCLE    0x00002000u
#define PAD_BUTTON_CROSS     0x00004000u
#define PAD_BUTTON_SQUARE    0x00008000u
#define PAD_BUTTON_PS        0x00010000u
#define PAD_BUTTON_TOUCHPAD  0x00100000u
#define PAD_BUTTON_CREATE    0x00200000u

/* One frame of input, engine-agnostic (no SDK headers). */
typedef struct {
    uint32_t buttons;      /* PAD_BUTTON_* bitmask */
    uint8_t  left_x, left_y;
    uint8_t  right_x, right_y;
    uint8_t  l2, r2;
} pad_input_t;

static inline pad_input_t pad_input_neutral(void)
{
    pad_input_t in = {
        .buttons = 0,
        .left_x = 128, .left_y = 128,
        .right_x = 128, .right_y = 128,
        .l2 = 0, .r2 = 0,
    };
    return in;
}

#endif /* MKB_PAD_H */
