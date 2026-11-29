/*
 * vpad.c — virtual DualSense registration and input injection
 *
 * Origin: independent implementation, interface cross-checked against GPL-3.0
 * projects (AnyController, PoorDS4, Ghostpad). See docs/VDI.md.
 * License: GPL-3.0-or-later
 */
#include "vpad.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "common/log.h"

#define VPAD_MAX 4

static int     g_fd = -1;
static vpad_t *g_pads[VPAD_MAX];
static int     g_count;

int vpad_init(void)
{
    if (g_fd >= 0) return 0;

    g_fd = open("/dev/hid", O_RDWR);
    if (g_fd < 0) {
        log_err("open(/dev/hid) failed: errno=%d", errno);
        return -errno;
    }
    log_info("/dev/hid opened (fd=%d)", g_fd);
    return 0;
}

vpad_t *vpad_create(uint32_t user_id)
{
    if (g_fd < 0) { errno = EBADF; return NULL; }
    if (g_count >= VPAD_MAX) { errno = ENOSPC; return NULL; }

    static vpad_t storage[VPAD_MAX];
    vpad_t *pad = &storage[g_count];

    memset(pad, 0, sizeof(*pad));
    pad->handle = -1;
    pad->user_id = user_id;

    uint8_t desc[VDEV_DESC_SIZE];
    memset(desc, 0, sizeof(desc));
    desc[VDEV_PROTO_OFF] = VDEV_PROTO;
    memcpy(desc + VDEV_USER_OFF, &user_id, sizeof(user_id));
    desc[VDEV_CLASS_OFF] = VDEV_CLASS_PAD;

    int32_t handle = -1;
    hid_request_t req;
    memset(&req, 0, sizeof(req));
    req.cmd  = HID_CMD_ADD;
    req.data = desc;
    req.out  = &handle;

    if (ioctl(g_fd, HID_ADD_DEVICE, &req) != 0) {
        log_err("HID_ADD_DEVICE failed: errno=%d", errno);
        return NULL;
    }
    if (handle < 0) {
        log_err("HID_ADD_DEVICE returned handle=%d", handle);
        return NULL;
    }

    pad->handle = handle;
    pad->active = true;

    pad->report.left_x = 128;
    pad->report.left_y = 128;
    pad->report.right_x = 128;
    pad->report.right_y = 128;
    pad->report.active = 1;
    pad->report.orient_w = 1.0f;

    g_pads[g_count++] = pad;
    log_info("virtual pad registered: handle=%d user=%u", handle, user_id);
    return pad;
}

int vpad_submit(vpad_t *pad, const pad_input_t *in)
{
    if (!pad || !pad->active || g_fd < 0) { errno = EINVAL; return -EINVAL; }

    pad->report.buttons = in->buttons;
    pad->report.left_x  = in->left_x;
    pad->report.left_y  = in->left_y;
    pad->report.right_x = in->right_x;
    pad->report.right_y = in->right_y;
    pad->report.l2      = in->l2;
    pad->report.r2      = in->r2;
    pad->report.active  = 1;

    hid_request_t req;
    memset(&req, 0, sizeof(req));
    req.cmd  = (uint32_t)pad->handle;
    req.data = &pad->report;

    if (ioctl(g_fd, HID_INSERT_DATA, &req) != 0) {
        log_err("HID_INSERT_DATA failed: errno=%d", errno);
        return -errno;
    }
    return 0;
}

void vpad_destroy(vpad_t *pad)
{
    if (!pad || !pad->active) return;

    hid_del_request_t req;
    memset(&req, 0, sizeof(req));
    req.cmd    = HID_CMD_DEL;
    req.handle = (uint32_t)pad->handle;

    if (g_fd >= 0 && ioctl(g_fd, HID_DEL_DEVICE, &req) != 0)
        log_warn("HID_DEL_DEVICE failed: errno=%d (reboot clears it)", errno);
    else
        log_info("virtual pad removed: handle=%d", pad->handle);

    pad->active = false;
    pad->handle = -1;
    if (g_count > 0) g_count--;
}

void vpad_shutdown(void)
{
    for (int i = 0; i < g_count; i++)
        if (g_pads[i] && g_pads[i]->active)
            vpad_destroy(g_pads[i]);

    if (g_fd >= 0) {
        close(g_fd);
        g_fd = -1;
    }
    g_count = 0;
}
