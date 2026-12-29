<p align="center">
  <img src="docs/assets/hero.svg" alt="mkb-global — neon key art" width="100%">
</p>

<h1 align="center">
  <img src="docs/assets/icon.svg" alt="" width="44" valign="middle">
  mkb-global
</h1>

<p align="center">
  <b>Mouse and keyboard for any game on a jailbroken PS5.</b><br>
  One payload, one virtual DualSense, no game patches and no firmware changes.
</p>

<p align="center">
  <img alt="version" src="https://img.shields.io/badge/version-0.3.1-ff5ad0">
  <a href="https://github.com/rbalage/mkb-global/actions/workflows/build.yml"><img alt="build" src="https://github.com/rbalage/mkb-global/actions/workflows/build.yml/badge.svg"></a>
  <img alt="license" src="https://img.shields.io/badge/license-GPL--3.0--or--later-2af0ff">
  <img alt="platform" src="https://img.shields.io/badge/platform-PS5-1f2a45">
  <img alt="status" src="https://img.shields.io/badge/status-beta-8b7cff">
  <a href="https://github.com/rbalage/mkb-global/releases"><img alt="downloads" src="https://img.shields.io/github/downloads/rbalage/mkb-global/total?color=ff5ad0"></a>
</p>

---

## What it is

A PS5 payload that registers a **virtual DualSense** through the console's own virtual-device
interface and feeds it from a USB mouse and keyboard. The system sees a normal controller, so
the input reaches **every game** — no per-title patching, no code injection, no firmware edits.

It ships with a **GTA VI profile that loads automatically** and a generic baseline; **any other
game can get a custom profile**, created or imported in the dashboard and activated with one
click. Validated on firmware 11.20; the approach is firmware-agnostic as long as the
virtual-device interface exists.

## Features

| Area | Status |
|---|---|
| Virtual DualSense output (`/dev/hid` ioctls) | ✅ |
| USB mouse/keyboard input over `ugen` (multi-endpoint, allow-list) | ✅ |
| Keyboard + mouse decoders (boot protocol and dongle layouts) | ✅ |
| HID report-descriptor parser | ✅ |
| Mouse aim: velocity model (fps-independent), radial shaping, ADS, dead zone, smoothing, vertical ratio | ✅ |
| Absolute stick mode for mini-games (GTA VI hotwiring, lockpicking): hold `Left Alt` | ✅ |
| WASD movement (AZERTY/custom keys via the profile), key + modifier bindings | ✅ |
| Vehicle mode (throttle/brake/steer, mouse look) | ✅ manual (`V`) and **automatic** for GTA VI (experimental) |
| JSON binding profiles + hot reload | ✅ |
| Shipped profiles: GTA VI (auto-selected) + generic baseline | ✅ |
| Safety guards (stuck key, pad re-registration) | ✅ |
| In-game overlay menu | 🧭 planned |
| Community binding hub + download | 🧭 planned |
| Local web dashboard (live pad, stats, how-to, token auth) | ✅ |
| Configuration editing in the UI (aim + analog gain, hot reload) | ✅ v0.3 W2 |
| Binding profiles: JSON store, `GET/PUT/DELETE /api/bindings`, activate, import/edit in the UI | ✅ |
| Key capture + community install (SHA-256 verified) in the UI | ✅ |
| Automatic profile switch by title id (all games) | 🟡 implemented, hardware test pending (#9) |

Roadmap and design notes: [`docs/ROADMAP.md`](docs/ROADMAP.md), [`docs/BINDINGS.md`](docs/BINDINGS.md).

> **Vehicle detection:** for GTA VI the payload reads the game's own on-foot/in-vehicle flag
> ([details](docs/GTA6.md)) and switches automatically; `V` is a temporary 8-second manual
> override. Other titles keep the manual mode until `V` is pressed again.

## See it in action

[![Demo clip](docs/assets/demo-poster.jpg)](https://github.com/rbalage/mkb-global/releases/download/v0.2.0/mkb-global-demo.mp4)

A short clip of aiming, driving and menu input with a mouse and keyboard, captured on firmware
11.20. The video was re-encoded and stripped of all metadata (device, location, timestamps)
before upload.

## Screenshots

Dashboard preview (host build — same UI as on the console; full page:
[`dashboard.png`](docs/assets/dashboard.png)).

![Dashboard](docs/assets/dashboard-top.png)

<p align="center">
  <img src="docs/assets/dashboard-profiles.png" width="31%" alt="Profile editor: movement keys, mouse buttons, key rows">
  <img src="docs/assets/dashboard-community.png" width="31%" alt="Community profiles with checksum install">
  <img src="docs/assets/dashboard-help.png" width="31%" alt="In-dashboard how-to">
</p>

## How it works

<p align="center">
  <img src="docs/assets/architecture.svg" alt="USB HID → ugen → mapping → /dev/hid virtual pad → every game" width="100%">
</p>

1. **Input** — USB devices appear as FreeBSD `ugen` nodes. The PS5 has no `/dev/uhid`, so the
   payload claims only allow-listed devices and reads their interrupt endpoints.
2. **Mapping** — keys become buttons, mouse motion becomes the right stick, with curves and
   per-title profiles.
3. **Output** — a virtual DualSense is registered through `/dev/hid` and injected at 125 Hz.
   On exit the pad is removed; a reboot leaves no trace.

## Profiles: GTA VI by default, any game with a custom profile

Five profiles ship in [`bindings/`](bindings/):

- **`gta6.json`** — tuned on GTA VI (`PPSA38500`), auto-selected when the game is detected.
- **`ps5-default.json`** — the same GTA-oriented layout as a generic baseline (`title_id: *`).
- **`third-person.json`**, **`shooter.json`**, **`racing.json`** — starting points for those genres
  (the racing one uses manual `V` vehicle mode).

Any other game can get its own profile: create/import one in the dashboard (**Profiles** card →
edit JSON or paste a profile), set `game.title_id`, and activate it. The dashboard's key capture
adds keyboard bindings; movement keys (`movement.up/down/left/right`) support AZERTY and other
layouts. Automatic selection by title works for any game through the console's running-app API
(implemented; hardware validation pending); an explicit `[bindings] active` profile always wins.

## Default bindings

| Input | Pad |
|---|---|
| WASD | left stick |
| Mouse | right stick (125 Hz injection, smoothed) |
| Left / right / middle click | R2 (fire) / L2 (aim) / L1 (loadout) |
| Space · E · F · C | Cross · Square · Triangle · R1 |
| Shift · Ctrl | L3 (sprint) · Circle (crouch) |
| Arrows · G | D-pad · R3 (look behind) |
| Tab · Esc | Touchpad (map) · Options (pause) |
| **V** | toggle vehicle mode (W/S throttle, A/D steer, mouse aims) |

Profiles can rebind all of it; see [`bindings/`](bindings/).

## Quick start

```bash
./scripts/build.sh                          # docker or colima, VM on demand
PS5_IP=<console-ip> ./scripts/deploy.sh --ftp
PS5_IP=<console-ip> ./scripts/fetch-logs.sh
```

On the console, `mkb.elf` reads its mode from `/data/mkb/mode` (a payload loader cannot pass
arguments), for example `run 900` or `vpad-test`. At launch the console shows a system
notification with the dashboard address (shown again after 4 s), so you do not have to look up the
console's IP. It can also be dropped into Payload Manager as a
local payload (`/data/pldmgr/payloads/local/mkb-global/`). Step-by-step:
[`docs/FIRST-RUN.md`](docs/FIRST-RUN.md).

Run the tests without any console:

```bash
make -C tests/host test          # 10 suites
make -C tests/host clean test SAN=1
make -C tools/sim check          # aim golden files
```

## Documentation

| File | Contents |
|---|---|
| [docs/ARCH.md](docs/ARCH.md) | components, threading, configuration |
| [docs/HID.md](docs/HID.md) | report formats, ugen transport, probing |
| [docs/GTA6.md](docs/GTA6.md) | automatic vehicle detection (RVAs, safety, credits) |
| [docs/BINDINGS.md](docs/BINDINGS.md) | profile format, community hub, menu plan |
| [docs/WEBUI.md](docs/WEBUI.md) | web UI endpoints, security model, how-to card, delivery plan |
| [docs/ROADMAP.md](docs/ROADMAP.md) | release plan and research items |
| [docs/SAFETY.md](docs/SAFETY.md) | risks, rollback, recovery |
| [docs/VDI.md](docs/VDI.md) | virtual-device interface notes |
| [docs/TESTPLAN.md](docs/TESTPLAN.md) | milestone test matrix |
| [docs/AUDIT-2026-11-29.md](docs/AUDIT-2026-11-29.md) | first full code audit, bug hunt and accepted risks |
| [docs/AUDIT-2026-11-30.md](docs/AUDIT-2026-11-30.md) | v0.4 audit (title auto-select, editor, golden aim) |
| [docs/PAYLOAD-MANAGER.md](docs/PAYLOAD-MANAGER.md) | Payload Manager source URL and logo |
| [docs/HANDOFF.md](docs/HANDOFF.md) | live project state |
| [CHANGELOG.md](CHANGELOG.md) | release history |

## Community

Bindings are data, not code: a JSON profile per game, validated by CI. Submissions go
through the *Binding submission* issue template or a pull request. See [`bindings/README.md`](bindings/README.md).

## Safety

**Turn off physical controllers while using mouse + keyboard.** The console registers a real pad
as controller 1 and games follow it; the virtual pad only takes over when it is the active one.
The payload runs in RAM, patches no code, **writes no game memory**, writes nothing to
`/system*`, `app.db` or `/user/app`, and removes its virtual pad on exit. The only game
interaction is a **read-only** state check (the vehicle flag for GTA VI, and the planned
pause/map layer); camera or FOV memory writes are explicitly out of scope. The one lasting side
effect is that a detached USB device returns only on replug or reboot — hence the strict VID:PID
allow-list. Full matrix: [`docs/SAFETY.md`](docs/SAFETY.md).

**Online and competitive play is not supported.** Use it offline, on your own console. Requests
to use it in online shooters (COD and similar) are declined: ban risk and against the project's
scope.

## Credits and license

Virtual-device research and prior art: **FGG-XSense**, **AnyController**, **PoorDS4 /
Ghostcontrol**, **Ghostpad**. Tooling: **ps5-payload-sdk**, **elfldr**, **ftpsrv**.
See [CREDITS.md](CREDITS.md).

GPL-3.0-or-later — see [LICENSE](LICENSE). Prior art and data credits: [CREDITS.md](CREDITS.md).
Single-player, own-console use only.
