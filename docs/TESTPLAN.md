# TESTPLAN — S0 to S6

> Each step has an "Evidence" column: that is what gets copied into `docs/HANDOFF.md`.
> If a step does not produce the expected result, **stop** — do not move on.

## S0 — Toolchain + probe

| | |
|---|---|
| Goal | the build chain works and we can see what `/dev` offers on the console |
| Prerequisite | build environment (docker/colima or native Linux SDK), a payload loader |
| Steps | `./scripts/build.sh` → deploy → run → `./scripts/fetch-logs.sh` |
| Expected | `probe.log`: whether `/dev/hid` exists and opens; `/dev/usb/*` node list; build banner |
| Evidence | first 50 lines of `probe.log` |
| Rollback | none needed (read-only) |

## S1 — Create / destroy a virtual DualSense

| | |
|---|---|
| Goal | `HID_ADD_DEVICE` returns a handle, the pad appears in the UI, then disappears |
| Steps | payload `--vpad-test`: add → wait 10 s → delete |
| Expected | a new "DualSense" in the controller list (or a user picker), gone after 10 s |
| Evidence | UI photo + log (`handle=…`) |
| Rollback | rerun with `--cleanup` / reboot |

## S2 — Inject a button press

| | |
|---|---|
| Goal | the virtual pad presses **Cross** and the system UI navigates |
| Steps | add → 1 s → Cross for 200 ms → release → 5 s → delete |
| Expected | one UI action happens |
| Evidence | 5 s video + log |
| Rollback | delete + reboot if stuck |

## S3 — Read USB mouse/keyboard

| | |
|---|---|
| Goal | the payload can read HID reports over ugen |
| Steps | `--hid-probe 30` — lists ugen nodes, then reads raw reports from allow-listed devices |
| Expected | `ugen devices: N` line + `report <hex>` lines while the device is used |
| Evidence | log: VID:PID, endpoint, 10 report hex dumps |
| Rollback | reattach + reboot if it fails |

## S3b — Mini-game stick hold

| | |
|---|---|
| Goal | a stick position can be held still (GTA VI hotwiring) |
| Steps | start GTA VI → enter an unstarted vehicle → hold `Left Alt` → sweep the mouse → stop → nudge with the arrow keys → release |
| Expected | both sticks move together, freeze exactly after ~160 ms (log `locked`), arrows step them, release recentres; dashboard shows `analog` |
| Evidence | log lines + dashboard state |
| Rollback | release the key (sticks recentre) |

## S3c — Binding profiles

| | |
|---|---|
| Goal | a JSON profile changes the pad without a rebuild |
| Steps | put `bindings/gta6.json` at `/data/mkb/bindings/PPSA38500.json` → start GTA VI → dashboard → Profiles |
| Expected | log `bindings: auto-selected 'gta6' for PPSA38500`; keys/modifiers/mouse buttons/vehicle keys match the profile; editing the file updates within ~1 s; `use` switches instantly |
| Evidence | log lines + dashboard screenshot |
| Rollback | set `[bindings] active` empty (or `auto = 0`) and restart |

## S4 — Mapping (mouse → right stick, keys → buttons)

| | |
|---|---|
| Goal | camera turns with the mouse and buttons work in a real game |
| Steps | combine S1 + S2 + S3, default curve |
| Expected | playable movement, no double input |
| Evidence | 60 s video + notes |
| Rollback | toggle key / stop payload |

## S5 — Profiles, curves, config

| | |
|---|---|
| Goal | hot-reload config, per-title profile, toggle |
| Expected | editing `config.ini` takes effect within 1 s |
| Evidence | log + video of a curve change |

## S6 — Stability + packaging

| | |
|---|---|
| Goal | one hour of gameplay without a crash, clean cleanup, documented deploy |
| Expected | no panic, no ghost pad after reboot |
| Evidence | `debug.log`, 1 h session notes |

## Regression checklist (after every step)

- [ ] System UI navigates normally
- [ ] A physical DualSense still works
- [ ] Games can be started and exited
- [ ] No extra controller after reboot
- [ ] `kstuff` / `ShadowMount` logs show no new errors
