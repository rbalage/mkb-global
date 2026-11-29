# ARCH — architecture

> 2026-11-29 · Target firmware: 11.20 · Anything marked **NOT TESTED** has not been verified on hardware.

## 1. Big picture

```
┌─────────────────────────── payload (single ELF, single process) ─────────────────────────────┐
│                                                                                              │
│  [input source]                [mapping]                        [output]                     │
│  usb_hid.c  ────────────────►  map.c  ───────────────────────►  vpad.c                       │
│  (ugen, HID reports)           (profiles, curves, toggles)      (/dev/hid ioctls)             │
│                                                                                              │
│  config.c (config.ini under /data/mkb/, hot reload)   watchdog.c (faults → cleanup → exit)    │
└──────────────────────────────────────────────────────────────────────────────────────────────┘
```

Three loosely coupled components. That is deliberate: a delay in USB input work never blocks
validation of the virtual-pad path.

## 2. Components

| Component | Responsibility | External dependency |
|---|---|---|
| `vpad` | create/destroy a virtual DualSense, inject reports | `/dev/hid` ioctls (`HID_ADD_DEVICE`, `HID_INSERT_DATA`, delete) |
| `usb_hid` | read USB mouse/keyboard reports | `/dev/usb/BUS.ADDR.EP` (FreeBSD ugen), `usb_ioctl.h` |
| `mapping` | HID events → pad fields; curves, deadzone, ADS, profiles | none |
| `config` | parse `/data/mkb/config.ini`, hot reload | file I/O |
| `bindings` | JSON binding profiles: bounded nested parser (`json_tree`), schema-1 validation, atomic store, hot reload | file I/O |
| `webui` | dashboard, live state, config and bindings API | `net/http`, `net/json` |
| `watchdog` | fault accounting, cleanup, exit | `pthread`, signals |

## 3. Why nothing is patched

`/dev/hid` is the console's own virtual-device interface; `libScePad` uses it. Because the
**system** registers the pad, no game code and no system module is modified. This is the technical
basis of the safety contract in `SAFETY.md`.

## 4. Why ugen for input

The PS5 exposes **no `/dev/uhid`**. USB devices appear as FreeBSD **ugen** nodes
(`/dev/usb/BUS.ADDR.EP`). Sony's HID driver must be detached from *our* device, the interface
claimed, and the interrupt endpoint read.

Consequences:
- Only devices on our **VID:PID allow-list** are touched.
- Interfaces are reattached on exit.
- Unknown report descriptors are logged as raw bytes and decoded offline first.

## 5. Virtual pad lifecycle

1. `open("/dev/hid", O_RDWR)`
2. `HID_CMD_ADD` with a device descriptor (protocol, user id, class = pad) → `handle`
3. `HID_INSERT_DATA` at 60 Hz on that handle, carrying a `ScePadData`-like report
4. on exit: delete command, close fd

**Open question (S1):** whether the pad must be bound to the foreground user (the community uses a
`force_bind` step over ShellUI MBus) or whether the descriptor's user id is enough. S1/S2 decide.

## 6. Threading

- 1 thread: blocking HID read from the interrupt endpoint
- 1 thread: fixed 60 Hz injection loop (avoid frame-time jitter)
- 1 thread: config hot reload (1 Hz)
- main thread: watchdog + signal handling

Shared state between read and inject is a single "latest input" struct; 60 Hz makes lock-free
double buffering sufficient.

## 7. Configuration (planned)

```ini
[general]
enabled = 1
toggle_key = scrolllock

[usb]
keyboard_vid_pid = 046d:c31c
mouse_vid_pid = 046d:c077

[mouse]
sensitivity = 0.35
ads_multiplier = 0.45
curve = 1.6
deadzone = 0.08
max_turn_rate = 6.0

[keys]
cross = space

[profile:PPSA00000]
sensitivity = 0.30
```

Per-title profiles key off the foreground title id (foreground detection is an S5 research item).

## 8. Unknowns (research list)

1. Exact ioctl numbers and struct layouts for 11.20.
2. `VpadReport` field layout (buttons bitmask, sticks, triggers, orientation) and descriptor offsets.
3. Whether `force_bind` is required, and how (ShellUI MBus) — or descriptor user id is enough.
4. HID report descriptors for common keyboard/mouse models.
5. Real latency: ugen read → inject → rendered frame.
6. Behaviour when a physical DualSense is also connected (two pads, user picker).
