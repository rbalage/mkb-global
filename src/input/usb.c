/*
 * usb.c — ugen enumeration, driver detach/claim, interrupt endpoint reads
 *
 * Origin: the ioctl sequence (USB_GET_DEVICE_DESC, USB_IFACE_DRIVER_DETACH,
 * USB_CLAIM_INTERFACE, USB_SET_RX_SHORT_XFER) was cross-checked against the
 * FreeBSD ugen API as used by the GPL-3.0 AnyController project. This is an
 * independent implementation.
 *
 * License: GPL-3.0-or-later
 * ⚠ NOT TESTED on 11.20 hardware.
 */
#include "usb.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <dev/usb/usb.h>
#include <dev/usb/usb_ioctl.h>

#include "common/log.h"

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static int parse_hex(const char *s, unsigned len, uint16_t *out)
{
    unsigned v = 0;
    for (unsigned i = 0; i < len; i++) {
        char c = s[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return -1;
    }
    *out = (uint16_t)v;
    return 0;
}

bool usb_vidpid_matches(const char *spec, uint16_t vid, uint16_t pid)
{
    uint16_t a, b;
    if (!spec || strlen(spec) != 9 || spec[4] != ':') return false;
    if (parse_hex(spec, 4, &a) != 0 || parse_hex(spec + 5, 4, &b) != 0) return false;
    return a == vid && b == pid;
}

static int read_descriptor(const char *name, uint16_t *vid, uint16_t *pid)
{
    char path[64];
    snprintf(path, sizeof(path), "/dev/usb/%s.0", name);

    int fd = open(path, O_RDWR);
    if (fd < 0) return -errno;

    struct usb_device_descriptor dd;
    memset(&dd, 0, sizeof(dd));
    if (ioctl(fd, USB_GET_DEVICE_DESC, &dd) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }
    close(fd);

    *vid = le16(dd.idVendor);
    *pid = le16(dd.idProduct);
    return 0;
}

int usb_scan(usb_dev_t *out, size_t max)
{
    DIR *d = opendir("/dev");
    if (!d) return -errno;

    size_t count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && count < max) {
        if (strncmp(e->d_name, "ugen", 4) != 0) continue;

        usb_dev_t *dev = &out[count];
        memset(dev, 0, sizeof(*dev));
        dev->ctrl_fd = -1;
        dev->in_fd = -1;
        snprintf(dev->name, sizeof(dev->name), "%s", e->d_name + 4);

        if (read_descriptor(dev->name, &dev->vid, &dev->pid) != 0) {
            log_debug("usb %s: descriptor read failed (node busy?)", dev->name);
            continue;
        }
        log_debug("usb %s: %04x:%04x", dev->name, dev->vid, dev->pid);
        count++;
    }
    closedir(d);
    return (int)count;
}

int usb_open(usb_dev_t *dev)
{
    if (!dev) return -EINVAL;

    char path[64];
    snprintf(path, sizeof(path), "/dev/usb/%s.0", dev->name);

    int cfd = open(path, O_RDWR);
    if (cfd < 0) return -errno;

    int iface = 0;
    if (ioctl(cfd, USB_IFACE_DRIVER_DETACH, &iface) != 0)
        log_warn("usb %s: driver detach failed errno=%d", dev->name, errno);

    iface = 0;
    if (ioctl(cfd, USB_CLAIM_INTERFACE, &iface) != 0) {
        log_warn("usb %s: claim interface failed errno=%d (driver detached; reboot restores it)",
                 dev->name, errno);
        close(cfd);
        return -errno;
    }

    int in_fd = -1, in_ep = -1;
    for (int ep = 1; ep <= USB_MAX_ENDPOINT; ep++) {
        snprintf(path, sizeof(path), "/dev/usb/%s.%d", dev->name, ep);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) { in_fd = fd; in_ep = ep; break; }
    }

    if (in_fd < 0) {
        log_warn("usb %s: no readable endpoint", dev->name);
        close(cfd);
        return -ENODEV;
    }

    int one = 1;
    ioctl(in_fd, USB_SET_RX_SHORT_XFER, &one);

    dev->ctrl_fd = cfd;
    dev->in_fd = in_fd;
    dev->in_ep = in_ep;
    dev->claimed = true;

    log_info("usb %s: claimed %04x:%04x (IN ep%d)", dev->name, dev->vid, dev->pid, in_ep);
    return 0;
}

int usb_read(usb_dev_t *dev, uint8_t *buf, size_t len)
{
    if (!dev || dev->in_fd < 0) return -EBADF;

    ssize_t n = read(dev->in_fd, buf, len);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        return -errno;
    }
    return (int)n;
}

void usb_close(usb_dev_t *dev)
{
    if (!dev) return;

    if (dev->in_fd >= 0) { close(dev->in_fd); dev->in_fd = -1; }
    if (dev->ctrl_fd >= 0) { close(dev->ctrl_fd); dev->ctrl_fd = -1; }

    if (dev->claimed)
        log_info("usb %s: released (driver reattaches on next enumeration)", dev->name);
    dev->claimed = false;
}
