# FIRST RUN — checklist

For the first hardware session. Use a **spare** keyboard/mouse. Nothing here writes to the
> system; the only lasting effect is a detached USB device until replug/reboot.

## 0. Before you start

- **Turn off / unplug the physical DualSense.** Otherwise the game follows it and ignores the
  virtual pad.

- [ ] Console idle (no download, no save in progress)
- [ ] `elfldr` available (payload manager entry or `/data/pldgr`… whichever manager you use)
- [ ] Latest artifacts: `dist/mkb.elf`, `dist/mkb-probe.elf` (or build locally)
- [ ] Recovery PUP on a USB stick, just in case (Safe Mode path)
- [ ] Know your console address; use it as `PS5_IP` (or read it from the startup notification,
      which shows the dashboard URL and token)

## 1. S0 — environment probe

```bash
PS5_IP=<console-ip> ELF=src/probe/mkb-probe.elf ./scripts/deploy.sh --elfldr
PS5_IP=<console-ip> ./scripts/fetch-logs.sh
```

Look for in `probe.log`:

```
=== mkb-global S0 probe ===
[dir] /dev ...
[open] /dev/hid   RDWR  -> OK fd=..   (or HIBA errno=..)
```

**Pass:** `/dev/hid` opens. **Fail:** note the errno; that decides whether S1 is possible at all.

## 2. S1 — virtual pad appears

```bash
# deploy mkb.elf the same way, then on the console:
mkb.elf --vpad-test
```

Expected: `virtual pad registered: handle=…`, a controller in the UI for 10 s, then
`virtual pad removed`.

Then:

```bash
mkb.elf --cleanup
```

Reboot and confirm the controller list is clean.

## 3. S2 — one button press

```bash
mkb.elf --vpad-press cross
```

Expected: the system UI reacts once.

## 4. S3 — raw HID reports

Put the device ids into `/data/mkb/config.ini`:

```ini
[usb]
keyboard_vid_pid = 046d:c31c
mouse_vid_pid = 046d:c077
```

Then:

```bash
mkb.elf --hid-probe 30
```

Expected: `ugen devices: N`, your device listed, then `report <hex>` lines while you move/press.

## Failure triage

| Symptom | Check |
|---|---|
| `/dev/hid` open fails | errno in `probe.log`; is the payload really root? |
| `HID_ADD_DEVICE failed` | S1 blocks everything — capture the log, open issue #1 |
| Pad appears but no button press | S2: try another button; check `mkb.log` for insert errors |
| `--hid-probe`: no devices | ugen nodes may be named differently; attach `ls /dev` output |
| `--hid-probe`: no matching device | VID:PID typo; `--hid-probe` logs every device it sees |
| Pad stuck after crash | reboot (no cleanup handle survives) |

## After the session

- [ ] Reboot, confirm no ghost controller
- [ ] Attach `probe.log` / `mkb.log` excerpts to the matching issue (#1/#2)
- [ ] Update `docs/HANDOFF.md` with the result
