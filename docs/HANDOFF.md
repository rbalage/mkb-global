# HANDOFF — current state

> Last updated: 2026-11-29 · version 0.3.1

## Status

| Area | State |
|---|---|
| Version | 0.3.1 (tag `v0.3.1`) |
| Core payload | ✅ virtual pad + ugen input + mapping + guards |
| Input devices validated | ✅ one USB keyboard dongle and one mouse dongle (VID:PID allow-list) |
| Test suites | ✅ 10 host suites, ASan/UBSan, aim golden files |
| CI | ✅ host tests → payload build → artifacts; release workflow on tags |
| Docs | ✅ architecture, safety, HID, VDI, bindings, test plan, roadmap, review |
| Bindings schema + reference profile | ✅ `bindings/` |
| Web dashboard | ✅ live on port 8099, token auth, how-to card, startup notification |
| Configuration API (write) | ✅ v0.3 W2: validated, atomic, hot-applied |
| Overlay menu | 🧭 v1.0 |

## Verified on hardware

- `/dev/hid` exists and opens read-write.
- Virtual pad registers and removes cleanly; the console treats it as a controller
  (button input reached the system UI and a game).
- 15-minute continuous session: 54 035 frames at 60.03 Hz, zero failed injections.
- Keyboard, mouse buttons, sticks and the vehicle toggle all reach the game.
- GTA VI automatic vehicle mode verified in game (flag read, ON on entering, OFF on exit).
- Absolute stick mode (`Left Alt`) reaches the game as both sticks; used for mini-games.
- v0.3.1 feedback round: auto vehicle detection, hotwire, on-foot mouse buttons, vehicle mouse
  mapping (LMB = R1 fire, RMB = L1 aim, middle = L1 wheel), dashboard reads/writes, PS5 config
  notification, 6.0 default sensitivity (7.8 tuned on the test console) — all confirmed by the
  user. GTA VI profile mouse override disabled (`apply_mouse = 0`) so the setting survives restarts.
- `/api/bindings` stack-overflow crash found and fixed on hardware; 64 KB-stack regression test.
- Payload Manager source added on the console (id `source_6e1153cf`) with the SVG icon catalog.
- Frame-rate unlock (external payload) coexisted with the loop.

## Known limits

1. No attach ioctl: a detached USB device returns only on replug or reboot. The allow-list
   is mandatory.
2. Vehicle mode: automatic for GTA VI (flag read, `docs/GTA6.md`); `V` is a temporary 8-second
   override there. Other titles keep the manual mode until `V` is pressed again.
3. Sprint is `L3`; the game treats it as a click-toggle, so a second tap is needed for
   sprint.
4. The HID descriptor parser is tested but not yet wired to the transport.

## Runtime hardening

- **Single instance:** `run` takes `/data/mkb/lock` (pid + liveness check). A second launch exits
  with a clear message — this fixed duplicate payloads fighting over the web port and starving
  the input loop.
- **Vehicle watcher:** runs in its own thread, bounded pid scan (50…2000 by default) with a 10 s
  back-off when the game is absent, publishes the flag; the 8 ms input loop only reads it.
  The game is identified by title id (`sceKernelGetAppInfo`), not by an `eboot.bin` name match.
- **Endpoint retirement:** ugen nodes that never carry data are closed after a few errors instead
  of being treated as a lost device.

## Camera feel

Right-stick output is filtered with an attack/release curve (`mouse.smoothing`, default 0.6) and
injected at 125 Hz. A frame without new mouse reports no longer snaps the stick to centre — that
was the main source of the "robotic" feel.

## Launching after a reboot

The payload is installed as a Payload Manager local slot:
`/data/pldmgr/payloads/local/mkb-global/{mkb.elf,meta.json}` → appears as **mkb-global** in the
local payload list. Its behaviour comes from `/data/mkb/mode` (`run` = until stopped) and
`/data/mkb/config.ini`; both survive reboots. No `elfldr` needed.

## Mini-games

A velocity model cannot hold a stick position, so GTA VI hotwiring (both sticks held inside an
arc) was impossible. `[analog]` solves it: hold `Left Alt`, the mouse becomes an absolute **right**
stick and locks after 160 ms (noise gate + settle lock), while the **left** stick is independent
(WASD coarse, arrows fine). GTA VI picks a separate spot for each stick, so mirroring was not
enough. Gain is deliberately low (0.10) so the target ring is reachable. See `docs/GTA6.md`.

## Faster game restarts (testing)

The console also runs **VI-Patch v1.7** (`ZiZc3/VI-Patch`, GPL-3.0) from
`/data/pldmgr/payloads/local/vi-patch/`; config in `/data/vi-patch/vipatch.txt`, log in
`/data/vi-patch/payload.log`. It must be started **before** GTA VI (it waits for the process and
patches at launch). Enabled here: skip intro logos, 60 FPS, 1080p, first person, weather fix,
close-game fix. Memory only — a reboot clears everything. Start order after a reboot:
**VI-Patch → mkb-global → GTA VI**.

## Startup notification

When the web server is up the payload sends a system notification with the dashboard URL and
token, and repeats it after 4 s (~8 s visible). The LAN address comes from a connected UDP
socket; the same text is logged.

## Bindings (in progress)

JSON profiles are live: `/data/mkb/bindings/<id>.json`, schema-1 validation, a nested JSON
parser (`common/json_tree.c`), an atomic file store, `GET/PUT/DELETE /api/bindings/<id>` and
`POST /api/bindings/<id>/activate`, plus a dashboard Profiles card (list / use / edit / delete /
import). The input loop reads keys, modifiers, mouse buttons and vehicle keys from the active
profile, and hot-reloads it when the file or `[bindings] active` changes. Remaining: key capture,
title-based auto-selection (`<title_id>.json`), and the community hub.

## Audit (2026-11-29)

Full review + bug hunt completed offline: 22 findings fixed (HTTP body handling, config reload
hashing, stale input on device loss, watcher stop freeze, NaN handling, extreme-delta UB, HID
report hardening, bindings validation, cleanup paths) and 5 accepted risks documented.
Tests: 12 host suites (plain + ASan/UBSan), 500k parser fuzz inputs, static analyzer, payload
build. Report: `docs/AUDIT-2026-11-29.md`.

## v0.4 (unreleased, 2026-11-30)

Implemented offline: generic per-title auto-selection (`app/title.c`, read-only system API,
2 s poll, GTA VI watcher fallback, explicit active profile wins, auto-by-title button), the
structured dashboard profile editor (new-profile wizard, movement capture, mouse buttons, key
rows), profile movement keys (AZERTY), mouse side buttons, five seed profiles, and the hub
submission/broken-binding issue forms with a review flow. Audit: `docs/AUDIT-2026-11-30.md`.
The new build is **not deployed** (console was off); hardware validation is the next step.

## Next console session

- Upload the new payload (slot + `/data/mkb/`) and the profiles:
  `bindings/gta6.json` → `/data/mkb/bindings/PPSA38500.json` (auto-select),
  `bindings/ps5-default.json` → `/data/mkb/bindings/ps5-default.json`.
- Test key capture, the Profiles card and the Community card (SHA-256 install).
- Test title auto-selection: start GTA VI with `[bindings] active` empty and check
  `bindings: auto-selected 'gta6' for PPSA38500` in the log.

## Next step

v0.4: server-side hub cache (optional), more seed profiles, then the overlay.

## Decisions

| ID | Decision | Why |
|---|---|---|
| D-101 | Virtual DualSense over `/dev/hid` | no code patches, global, safe |
| D-102 | Software only, no hardware adapter | product scope |
| D-103 | USB HID over ugen | only viable software input path |
| D-104 | GPL-3.0-or-later, public repository | prior-art licensing, open access |
| D-105 | Pure modules kept SDK-free | host-testable in CI |
| D-106 | Allow-list before any detach | never touch the system's own input |
| D-107 | Golden-file aim tests | regression safety while tuning |
| D-108 | Web UI before in-game overlay | value with far less risk |
| D-109 | Bindings are data, never code | safe community contributions |

## Incidents

| Date | What | Resolution |
|---|---|---|
| 2026-11-29 | Console became unreachable during a session with the loop and an external FPS patch loaded | Powered off; recovery did not require reinstall. Root cause not isolated; `klogsrv` planned for the next session. |
