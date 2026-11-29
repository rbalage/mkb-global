/*
 * usb.h — USB device access over FreeBSD ugen nodes
 *
 * The console has no /dev/uhid. Devices appear as ugen nodes:
 *   control:    /dev/usb/<bus>.<addr>.0
 *   endpoints:  /dev/usb/<bus>.<addr>.<ep>
 * Directory entries in /dev are named "ugen<bus>.<addr>".
 *
 * ⚠ NOT TESTED on 11.20. The ioctl sequence follows the FreeBSD ugen API used by
 * public GPL-3.0 projects (AnyController). See docs/HID.md.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_USB_H
#define MKB_USB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define USB_MAX_DEVICES  8
#define USB_MAX_ENDPOINT 15
#define USB_NAME_LEN     16

typedef struct {
    char     name[USB_NAME_LEN]; /* "bus.addr" */
    uint16_t vid;
    uint16_t pid;
    bool     claimed;
    int      ctrl_fd;            /* control node, kept open while claimed */
    int      in_fd;              /* first open IN endpoint (compat) */
    int      in_ep;
    int      in_fds[USB_MAX_ENDPOINT + 1]; /* all readable endpoint nodes */
    int      in_eps[USB_MAX_ENDPOINT + 1];
    int      in_count;
    unsigned ep_errs[USB_MAX_ENDPOINT + 1];
    unsigned errors;             /* hard read errors since open (device level) */
} usb_dev_t;

/* Fills out[] with the devices it can identify. Returns the count, or -errno. */
int usb_scan(usb_dev_t *out, size_t max);

/* Detaches the kernel HID driver, claims interface 0 and opens an IN endpoint.
 * Returns 0 on success, -errno otherwise. */
int usb_open(usb_dev_t *dev);

/* Non-blocking read. >0 bytes, 0 = nothing pending, <0 = gone. */
int usb_read(usb_dev_t *dev, uint8_t *buf, size_t len);

/* Non-blocking read across every open endpoint of the device.
 * On data: returns bytes and stores the endpoint number in *ep. */
int usb_read_any(usb_dev_t *dev, int *ep, uint8_t *buf, size_t len);

/* Closes endpoint + control node (the driver reattaches on next enumeration or
 * reboot; ugen does not provide an explicit reattach). */
void usb_close(usb_dev_t *dev);

/* Parses "vvvv:pppp" (hex, lowercase or upper). Returns true on match. */
bool usb_vidpid_matches(const char *spec, uint16_t vid, uint16_t pid);

#endif /* MKB_USB_H */
