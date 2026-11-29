/*
 * vpad.h — virtual DualSense over /dev/hid
 *
 * Origin: interface shape and ioctl constants cross-checked against public GPL-3.0
 * work (FGG-XSense discovery; AnyController `include/vpad.h`; PoorDS4). This file is
 * an independent re-implementation for mkb-global.
 *
 * License: GPL-3.0-or-later
 *
 * ⚠ NOT TESTED on 11.20 hardware yet. Constants and offsets must be validated in S1.
 */
#ifndef MKB_VPAD_H
#define MKB_VPAD_H

#include <stdbool.h>
#include <stdint.h>

#include "common/pad.h"

/* /dev/hid ioctls (Linux-style _IOWR('H', n, size) encoding used by the console). */
#define HID_ADD_DEVICE   0xC018482AUL
#define HID_INSERT_DATA  0x8018482CUL
#define HID_DEL_DEVICE   0x80104850UL

#define HID_CMD_ADD      3u
#define HID_CMD_DEL      5u

/* Device descriptor handed to HID_ADD_DEVICE. */
#define VDEV_DESC_SIZE   168u
#define VDEV_PROTO_OFF   0x00u
#define VDEV_USER_OFF    0x1Cu
#define VDEV_CLASS_OFF   0x20u
#define VDEV_PROTO       3u
#define VDEV_CLASS_PAD   1u

#define VPAD_DEFAULT_USER 1u

typedef struct {
    uint32_t cmd;        /* HID_CMD_ADD, or the handle for an insert */
    uint32_t reserved;
    void    *data;       /* descriptor (add) / report (insert) */
    void    *out;        /* int32_t handle (add) */
} hid_request_t;

typedef struct {
    uint8_t  cmd;        /* HID_CMD_DEL */
    uint8_t  pad[7];
    uint32_t handle;
    uint32_t pad2;
} hid_del_request_t;

/* Layout the kernel copies from; sticks 0..255, centre 128, Y downwards. */
typedef struct __attribute__((packed)) {
    uint8_t  reserved0[0x0C];
    uint32_t buttons;        /* 0x0C */
    uint8_t  left_x;         /* 0x10 */
    uint8_t  left_y;         /* 0x11 */
    uint8_t  right_x;        /* 0x12 */
    uint8_t  right_y;        /* 0x13 */
    uint8_t  l2;             /* 0x14 */
    uint8_t  r2;             /* 0x15 */
    uint8_t  reserved1;      /* 0x16 */
    uint8_t  active;         /* 0x17 */
    uint8_t  reserved2[0x60];
    float    orient_x;       /* 0x78 */
    float    orient_y;
    float    orient_z;
    float    orient_w;
    float    motion_rest[4];
    uint8_t  reserved3[0x08];
} vpad_report_t;

_Static_assert(sizeof(vpad_report_t) == 0xA0, "kernel expects a 0xA0-byte report");

typedef struct {
    int32_t       handle;
    uint32_t      user_id;
    bool          active;
    vpad_report_t report;
} vpad_t;

/* Opens /dev/hid. 0 on success, -errno otherwise. */
int vpad_init(void);

/* Registers a pad for user_id. NULL on failure (errno set). */
vpad_t *vpad_create(uint32_t user_id);

/* Copies one frame into the kernel. 0 on success. */
int vpad_submit(vpad_t *pad, const pad_input_t *in);

/* Removes the pad. A pad left registered outlives the payload. */
void vpad_destroy(vpad_t *pad);

/* Destroys all known pads and closes the fd. */
void vpad_shutdown(void);

#endif /* MKB_VPAD_H */
