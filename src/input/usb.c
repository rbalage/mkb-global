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

    /* Detach and claim every interface we can (dongles expose several). */
    int claimed_any = 0;
    for (int iface = 0; iface < 4; iface++) {
        int arg = iface;
        (void)ioctl(cfd, USB_IFACE_DRIVER_DETACH, &arg);
        arg = iface;
        if (ioctl(cfd, USB_CLAIM_INTERFACE, &arg) == 0)
            claimed_any++;
    }
    if (!claimed_any) {
        log_warn("usb %s: could not claim any interface (driver detached; reboot restores it)",
                 dev->name);
        close(cfd);
        return -EBUSY;
    }

    /* ugen splits endpoints per direction; open every readable node. */
    dev->in_count = 0;
    dev->errors = 0;
    for (int ep = 1; ep <= USB_MAX_ENDPOINT; ep++) {
        snprintf(path, sizeof(path), "/dev/usb/%s.%d", dev->name, ep);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        int one = 1;
        ioctl(fd, USB_SET_RX_SHORT_XFER, &one);

        dev->in_fds[dev->in_count] = fd;
        dev->in_eps[dev->in_count] = ep;
        dev->ep_errs[dev->in_count] = 0;
        dev->in_count++;
    }

    if (dev->in_count == 0) {
        log_debug("usb %s: no readable endpoint yet", dev->name);
        close(cfd);
        return -ENODEV;
    }

    dev->in_fd = dev->in_fds[0];
    dev->in_ep = dev->in_eps[0];

    dev->ctrl_fd = cfd;
    dev->claimed = true;

    log_info("usb %s: claimed %04x:%04x (%d endpoint(s), first ep%d)",
             dev->name, dev->vid, dev->pid, dev->in_count, dev->in_ep);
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

int usb_read_any(usb_dev_t *dev, int *ep, uint8_t *buf, size_t len)
{
    if (!dev || dev->in_count <= 0) return -EBADF;

    int alive = 0;
    for (int i = 0; i < dev->in_count; i++) {
        if (dev->in_fds[i] < 0) continue;
        alive++;

        ssize_t n = read(dev->in_fds[i], buf, len);
        if (n > 0) {
            dev->ep_errs[i] = 0;
            if (ep) *ep = dev->in_eps[i];
            return (int)n;
        }
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            /* Some endpoints exist but never carry data (control/vendor);
             * retire them after a few errors instead of blaming the device. */
            if (++dev->ep_errs[i] >= 3) {
                log_debug("usb %s: retiring endpoint %d after errors", dev->name, dev->in_eps[i]);
                close(dev->in_fds[i]);
                dev->in_fds[i] = -1;
                alive--;
            }
        }
    }

    if (alive == 0) {
        dev->in_count = 0;
        dev->errors = 1;
    }
    return 0;
}

void usb_close(usb_dev_t *dev)
{
    if (!dev) return;

    for (int i = 0; i < dev->in_count; i++) {
        if (dev->in_fds[i] >= 0) { close(dev->in_fds[i]); dev->in_fds[i] = -1; }
    }
    dev->in_count = 0;
    if (dev->in_fd >= 0) { dev->in_fd = -1; }
    if (dev->ctrl_fd >= 0) { close(dev->ctrl_fd); dev->ctrl_fd = -1; }

    if (dev->claimed)
        log_info("usb %s: released (driver reattaches on next enumeration)", dev->name);
    dev->claimed = false;
}
