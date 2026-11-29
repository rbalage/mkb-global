<p align="center">
  <img src="docs/assets/hero.svg" alt="mkb-global" width="100%">
</p>

<h1 align="center">mkb-global</h1>

<p align="center">
  <b>Mouse + keyboard for every game on a jailbroken PS5 — one payload, one virtual DualSense.</b><br>
  No game patches. No system-code patches. No firmware changes.
</p>

<p align="center">
  <img alt="license" src="https://img.shields.io/badge/license-GPL--3.0--or--later-38e1c6">
  <a href="https://github.com/rbalage/mkb-global/actions/workflows/build.yml"><img alt="build" src="https://github.com/rbalage/mkb-global/actions/workflows/build.yml/badge.svg"></a>
  <img alt="status" src="https://img.shields.io/badge/status-S0%20probe-8b7cff">
  <img alt="platform" src="https://img.shields.io/badge/platform-PS5%20(11.20)-1f2a45">
  <img alt="language" src="https://img.shields.io/badge/language-C11-555">
</p>

---

## Why

A PS5 does not let a game use a mouse and keyboard unless the developer implemented it. GTA VI
does not. Hardware adapters solve this by pretending to be a controller — we do the same thing,
in software, at the system level.

The console exposes a virtual-device interface on `/dev/hid`. A payload can register a controller
there and feed it input. **The system treats it as a real DualSense**, so the input reaches the
system UI and every game, without touching game or system code.

| Rejected approach | Why not |
|---|---|
| Patch the shared `libScePad` module | kernel text patch → panic risk, affects system UI |
| Inject code into each game | not global, per-title work |
| Hardware adapter | out of scope (software only) |

## How it works

<p align="center">
  <img src="docs/assets/architecture.svg" alt="Architecture: USB HID → ugen → mapping → /dev/hid virtual pad → every game" width="100%">
</p>

1. **Input** — USB mouse/keyboard appear as FreeBSD `ugen` nodes (`/dev/usb/…`). The PS5 has no
   `/dev/uhid`, so the payload detaches Sony's HID driver for the devices on its own VID:PID list,
   claims the interface and reads the interrupt endpoint.
2. **Mapping** — keys become pad buttons, mouse motion becomes the right stick, with sensitivity,
   ADS multiplier, deadzone, response curve and per-title profiles.
3. **Output** — the payload registers a virtual DualSense via `/dev/hid` ioctls and injects a
   report at 60 Hz. On exit it removes the pad and reattaches the USB driver.

Result: the console sees a normal controller. Everything downstream is unchanged.

## Status

| ID | Milestone | State |
|---|---|---|
| **S0** | Toolchain + probe payload (`/dev` inventory) | ✅ built · ⏳ not yet run on hardware |
| **S1** | Create / destroy a virtual DualSense | 🟡 code written (`--vpad-test`) · ⏳ not tested |
| **S2** | Inject a button press (navigate the UI) | 🟡 code written (`--vpad-press`) · ⏳ not tested |
| **S3** | Read USB mouse/keyboard over ugen | 🟡 transport + `--hid-probe` written · ⏳ not tested |
| **S4** | Mouse → right stick, keys → buttons (GTA VI) | ⬜ |
| **S5** | Profiles, curves, hot-reload config | ✅ engine, profiles, change detection (title detection pending) |
| **S6** | Stability (1 h), packaging, autoload | ⬜ |

Nothing here is hardware-verified yet; unverified behaviour is labelled **NOT TESTED** in the docs.

## Safety

This project is deliberately boring where it matters: it runs in RAM, writes nothing to
`/system*`, `app.db` or `/user/app`, patches no code, removes its virtual pad on exit, and ships no
persistent installer. Worst realistic case is a kernel panic and a reboot. Full threat/rollback
matrix: [`docs/SAFETY.md`](docs/SAFETY.md). Runtime guards release a stuck button, send a
neutral frame when the input link goes quiet, and re-register the pad if injection starts failing.

## Repository layout

```
mkb-global/
├── AGENTS.md            project rules + safety contract
├── CREDITS.md           prior art and tooling attribution
├── Dockerfile           Ubuntu 24.04 + clang-18/lld-18 + PS5 payload SDK
├── docs/
│   ├── ARCH.md          architecture and open questions
│   ├── HID.md           report formats and transport notes
│   ├── ROADMAP.md       what can be built before the console is available
│   ├── SAFETY.md        risk matrix, rollback, emergency steps
│   ├── VDI.md           /dev/hid virtual-device interface notes
│   ├── TESTPLAN.md      S0…S6 with pass criteria
│   └── HANDOFF.md       current state, next step, incidents
├── scripts/             build / deploy / log fetch
├── src/probe/           S0 probe payload
├── src/payload/         S1/S2 payload (virtual pad modes)
├── src/{vpad,mapping,input,config,common}/   modules
├── tests/host/          pure-module unit tests (no SDK)
├── tests/golden/        aim-pipeline fixtures and expected output
├── tools/sim/           host simulator (golden-file checks)
└── config.example.ini   sample configuration
```

## Quick start

Requires Docker (or colima on macOS) and a PS5 with a payload loader.

```bash
./scripts/build.sh                       # starts colima on demand, stops it afterwards
PS5_IP=<console-ip> ./scripts/deploy.sh --ftp
PS5_IP=<console-ip> ./scripts/fetch-logs.sh
```

Native build against a local SDK:

```bash
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
make -C src/probe
```

## Documentation

| File | Contents |
|---|---|
| [docs/ARCH.md](docs/ARCH.md) | components, threading, config, research list |
| [docs/HID.md](docs/HID.md) | report formats, ugen transport, testing without hardware |
| [docs/ROADMAP.md](docs/ROADMAP.md) | what can be built before the console is available |
| [docs/SAFETY.md](docs/SAFETY.md) | what can go wrong, revert protocol, recovery |
| [docs/VDI.md](docs/VDI.md) | `/dev/hid` API, report fields, unknowns |
| [docs/TESTPLAN.md](docs/TESTPLAN.md) | milestone-by-milestone test plan |
| [docs/HANDOFF.md](docs/HANDOFF.md) | live project state |
| [docs/REVIEW-2026-11-29.md](docs/REVIEW-2026-11-29.md) | code review findings and known limitations |
| [docs/FIRST-RUN.md](docs/FIRST-RUN.md) | step-by-step first hardware session |
| [CONTRIBUTING.md](CONTRIBUTING.md) | build, style, PR rules |

## Tests

The pure modules (mapping, HID decoders, config) run on any host:

```bash
make -C tests/host test        # 7 suites, no SDK needed
make -C tests/host clean test SAN=1   # ASan + UBSan
make -C tools/sim check        # aim-pipeline golden output
```

Hardware-facing code (virtual pad, ugen transport) is exercised by the S0–S6 plan.

## Credits

Virtual-pad research and implementations come from the community: **FGG-XSense** (interface
discovery), **AnyController**, **PoorDS4 / Ghostcontrol** and **Ghostpad**. Build tooling:
**ps5-payload-sdk**, **elfldr**, **ftpsrv**. See [CREDITS.md](CREDITS.md).

## License

GPL-3.0-or-later — see [LICENSE](LICENSE).

> Single-player, own-console use. No online play, no cheating in multiplayer, no Sony code or keys.
