# AGENTS.md — project rules for mkb-global

> This file is the working contract for this repository. If anything contradicts it, this wins.
> Last updated: 2026-11-29

## What this project is

A **global** PS5 payload that provides mouse + keyboard input by presenting a **virtual DualSense**
to the console. It does not patch games and does not patch system modules.

## 🔒 Safety contract (non-negotiable)

1. **RAM only.** Writing to `/system`, `/system_ex`, `/system_data`, `app.db`, `/user/app`, flash,
   NAND or syscon is forbidden. The payload may only use `/dev/hid` ioctls, `/dev/usb/*` ugen
   nodes, and its own log directory under `/data/mkb/`.
2. **No kernel text patching.** Any idea that needs it requires an explicit decision record
   (`D-xxx` in `docs/HANDOFF.md`); default is rejected.
3. **Everything reversible.** The virtual pad must be removed on exit (`HID_CMD_DEL`) and detached
   USB interfaces reattached.
4. **Watchdog.** On a fatal error or SIGINT/SIGTERM: cleanup, then exit.
5. **Never touch firmware.** Auto-update must stay disabled on the test console.
6. **Test protocol:** back up before testing, verify afterwards that the virtual pad is gone, and
   never yank power during a panic-triggered hang.
7. **Recovery plan:** Safe Mode + a recovery PUP matching the console firmware, kept on a USB drive.

## Development rules

- Language: **C11**; `-Wall -Wextra` clean build is mandatory.
- One commit = one logical step; update `docs/HANDOFF.md` after each step.
- Any behaviour not verified on hardware is labelled **NOT TESTED** in the docs. Never claim
  success without evidence.
- Third-party code: GPL-3.0-compatible sources only, with provenance noted in the file header
  (`Origin: <project>, <file>, GPL-3.0`).
- No automatic persistent installation; running the payload is always an explicit action.

## Build

```bash
./scripts/build.sh          # docker/colima, VM starts and stops on demand
# or natively, with a Linux SDK:
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
make -C src/probe
```

## Deploy (development)

```bash
PS5_IP=<console-ip> ./scripts/deploy.sh --ftp     # copy under /data/mkb/
PS5_IP=<console-ip> ./scripts/deploy.sh --elfldr  # send to port 9021 if a loader runs
```

## Never

- Never run the payload while a save is in progress.
- Never detach USB devices that are not on our known VID:PID list (a keyboard may belong to the
  system UI).
- Never modify kstuff / ShadowMount / OnionHEN files.
- Never leave claims in the docs without on-hardware evidence.
