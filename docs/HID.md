# HID — report formats and what we decode

> Scope: USB input devices as seen through FreeBSD `ugen` nodes on the console.
> Everything here is generic USB/HID knowledge; the console-specific part is the transport
> (`docs/ARCH.md` §4).

## 1. Why boot protocol first

Most wired and dongle-based keyboards/mice expose a **boot interface** (HID subclass 1,
protocol 1 keyboard / 2 mouse). Its reports are fixed-size and simple, which makes the first
working version small and testable:

| Device | Report | Layout |
|---|---|---|
| Keyboard | 8 bytes | `[modifiers][reserved][k1..k6]` |
| Mouse | 3–4 bytes | `[buttons][dx][dy]([wheel])` |

Modifier bits: `bit0 LCTRL, bit1 LSHIFT, bit2 LALT, bit3 LGUI, bit4 RCTRL, bit5 RSHIFT,
bit6 RALT, bit7 RGUI`.

Key arrays hold **HID usage ids**, not ASCII: `0x04` = `a`, `0x2C` = space, `0x28` = enter,
`0x29` = escape, arrow keys `0x4F`–`0x52`.

Our decoders live in `src/input/hid.c` and are covered by `tests/host/test_hid.c`.

## 2. Non-boot devices

`src/input/hid_desc.c` parses report descriptors (global/local item state, report ids, bit
offsets, usage pages) and decodes input reports for keyboard arrays, mouse buttons and X/Y/wheel.
It is covered by `tests/host/test_hid_desc.c`. Wiring it into the transport is issue #4.


Devices that only expose a report-descriptor interface need a parser: walk the HID report
descriptor, resolve `Usage Page` / `Usage` / `Report ID` / `Report Size` / `Report Count`, and
build a field map. That is a separate module (`hid_desc`, not written yet).

Practical shortcut used by many projects: keep a small per-VID:PID table of known layouts and
fall back to "log raw reports and decode offline" for unknown devices. That is our plan too:
`--hid-probe` mode will dump raw reports with timestamps.

## 3. Transport notes (ugen)

- Node pattern: `/dev/usb/BUS.ADDR.EP`; the control endpoint index is usually the interface number.
- Detach Sony's driver for **our** device only, claim the interface, then read the interrupt
  endpoint in a loop.
- There is **no attach ioctl** in the SDK. A detached device returns on replug or reboot — which is
  exactly why the allow-list exists and why a spare device is recommended.
- `usb_ioctl.h` provides `USB_GET_DEVICE_DESC`, `USB_GET_REPORT_DESC`, and the detach/claim calls
  from the FreeBSD API.

## 4. Report rate and buffering

- 125 Hz (8 ms) and 1000 Hz mice both work; we sample the endpoint and accumulate deltas, then
  emit one pad report per 16 ms frame.
- Deltas are `int8` in boot reports, so fast movement produces several reports per frame; the
  accumulator handles that naturally.
- Never block the inject loop on a USB read: separate threads, single-producer/single-consumer.

## 5. Probing on hardware (`--hid-probe`)

The payload can list and read allow-listed devices without touching anything else:

```bash
./mkb.elf --hid-probe 30      # 30 s of raw reports from allow-listed devices
```

It refuses to detach anything unless `usb.keyboard_vid_pid` / `usb.mouse_vid_pid` are set in
`config.ini`. The first 20 reports are hex-dumped into `mkb.log`, so the descriptor can be
decoded offline and turned into a fixture.

## 6. Testing strategy without hardware

1. Unit tests with captured hex reports (already in place).
2. `--hid-probe` on hardware later: raw dump, then decode offline and add a fixture.
3. A synthetic fixture for each supported device family, so regressions are caught in CI.

## 7. What we do not do

- No driver replacement for the system's own devices.
- No writes to device firmware.
- No sniffing of data beyond the input reports we need.
