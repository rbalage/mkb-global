# VDI — virtual DualSense over `/dev/hid`

> **Provenance:** the interface was discovered by **FGG-XSense** and is implemented in public
> GPL-3.0 projects: `BallerIsLeet/AnyController` (`src/vpad.c`), `a-ddr/PoorDS4` (`gc_main.c`),
> `AssPayload/Ghostpad` (`payload/`). This note records **our** understanding; we do not copy code
> without a provenance header.

## 1. What it is

The PS5 kernel HID layer exposes a character device (`/dev/hid`) through which a **virtual
controller** can be registered and fed input. `libScePad` uses this path, and the system treats the
virtual device as a **real DualSense**. The ioctl does **not** verify the caller's identity.

## 2. API shape (from prior art)

```c
int fd = open("/dev/hid", O_RDWR);

HidRequest req = {0};
req.cmd  = HID_CMD_ADD;       /* add device                    */
req.data = descriptor;        /* protocol + user id + class    */
req.out  = &handle;           /* returned handle               */
ioctl(fd, HID_ADD_DEVICE, &req);

/* at 60 Hz: */
req.cmd  = (uint32_t)handle;
req.data = &report;           /* ScePadData-like struct        */
ioctl(fd, HID_INSERT_DATA, &req);

/* on exit: */
req.cmd  = HID_CMD_DEL;
req.data = &handle;
ioctl(fd, HID_DEL_DEVICE, &req);
```

Descriptor (byte array with fixed offsets, per prior art):

| Offset | Content |
|---|---|
| `VDEV_PROTO_OFF` | protocol (DualSense) |
| `VDEV_USER_OFF` | `uint32` user id |
| `VDEV_CLASS_OFF` | device class (`VDEV_CLASS_PAD`) |

## 3. Report fields used by prior art

| Field | Type | Notes |
|---|---|---|
| `buttons` | `uint32` bitmask | `SCE_PAD_BUTTON_*` constants |
| `left_stick_x/y` | `uint8` | 128 = centre |
| `right_stick_x/y` | `uint8` | 128 = centre |
| `l2_analog`, `r2_analog` | `uint8` | 0–255 |
| `active` | `uint8` | 1 = live |
| `orient_x/y/z/w` | `float` | default `w = 1.0` |

## 4. To be established on 11.20

- [ ] Exact ioctl numbers: `HID_ADD_DEVICE`, `HID_INSERT_DATA`, `HID_DEL_DEVICE`,
      `HID_CMD_ADD`, `HID_CMD_DEL`.
- [ ] Descriptor size and `VDEV_*` offsets.
- [ ] Full report layout (touchpad, timestamp, motion — is any of it required?).
- [ ] Is a **force_bind** to the foreground user required (ShellUI MBus), or is the descriptor user
      id enough?
- [ ] Behaviour with a physical DualSense also connected (user picker, two pads).
- [ ] Rate limiting: what happens above 60 Hz?

## 5. First experiment (S1)

1. Does `open("/dev/hid")` succeed on 11.20 (exists, permissions)?
2. Does `HID_ADD_DEVICE` return a handle?
3. Does the UI show a new controller (or a user picker)?
4. Does the delete command remove it?

If 1–4 hold, the global approach is technically proven and input work can start.

## 6. Ethics / license

- Prior art is **GPL-3.0**; any borrowed code keeps that license and provenance headers.
- The virtual pad is for single-player use on owned hardware.
