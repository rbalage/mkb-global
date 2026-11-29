# Changelog

All notable changes to this project are documented here.
Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) · Versioning: [SemVer](https://semver.org/).

## [Unreleased]

### Added
- **Binding profiles as data**: nested JSON parser, schema-1 validation, a
  `/data/mkb/bindings/<id>.json` store, `GET /api/bindings`, `GET/PUT/DELETE
  /api/bindings/<id>` and `POST /api/bindings/<id>/activate`
- Dashboard **Profiles** card: list, activate, edit, delete, import/paste JSON
- The input loop uses the active profile for key bindings, modifier buttons, mouse buttons,
  vehicle keys and (at activation) the mouse parameters; the file is hot-reloaded when edited
- Built-in layout and `bindings/ps5-default.json` share one table (`binding_builtin_keys`)
- **Key capture** in the dashboard: focus the field, press a key, choose a pad button, add it to
  the profile JSON in the editor
- **Community card**: reads `bindings/index.json` from GitHub, downloads a profile in the browser,
  verifies its SHA-256, installs and optionally activates it (no HTTP/TLS client in the payload)
- **GTA VI seed profile** (`bindings/gta6.json`, `PPSA38500`) and an updated hub index
- **Automatic profile by title**: with `[bindings] auto = 1` and no explicit active profile, the
  GTA VI title loads `<title_id>.json` when the game is found (vehicle watcher title)
- `scripts/validate_bindings.py`: schema mirror, duplicate ids, index checksums; wired into CI

### Planned
- In-game overlay menu (after the local web UI)
- Community binding hub: `bindings/index.json`, download + checksum cache
- Automatic profile switch by title id
- Binding editor in the UI (v0.3 W3/W4)

## [0.3.0] — 2026-11-29

### Added
- Automatic vehicle detection for GTA VI (title/version-locked flag read, manual `V` fallback):
  background watcher, bounded pid scan, 250 ms flag polling
- Single-instance lock so duplicate payloads cannot starve the input loop
- ugen endpoint retirement for nodes that never carry input data
- Local web dashboard: embedded page, `GET /api/version`, `GET /api/state` (live pad, counters,
  devices), optional LAN bind with token authentication
- **Startup notification** with the dashboard address, shown at launch and again after 4 s
- Dashboard **How to use** card: controls, vehicle mode, hotwire steps, troubleshooting
- HTTP server module with a request parser, JSON escaping and host tests
- Configuration API: `GET/PUT /api/config` with type/range validation, atomic save and hot apply
- Dashboard: smoothed stick animation (8 Hz polling interpolated at 60 fps)
- Aim: velocity-based model (counts/ms, frame-rate independent), radial stick shaping with a
  dead-zone lift, vertical ratio (`mouse.y_ratio`), attack/release filter (`mouse.smoothing`)
- **Absolute stick mode** for mini-games: hold `Left Alt` and the mouse holds a stick position
  instead of returning to centre; configurable in `[analog]`, hot-reloads, shown as `analog` in
  the dashboard. A noise gate plus a settle lock keeps the right stick perfectly still while a
  meter fills; the left stick is independent (WASD coarse, arrows fine) because GTA VI picks a
  separate spot for each stick. The default gain is deliberately low (0.10) so a normal mouse
  movement can reach the target ring instead of pinning the stick to the rim
- Payload Manager local slot installer (`/data/pldmgr/payloads/local/mkb-global/`)
- Injection rate raised to 125 Hz (8 ms) to reduce sampling jitter

### Changed
- Physical controllers must be off while using mouse + keyboard (documented; the virtual pad is
  not controller 1 when a real pad is connected)
- Vehicle watcher scans a wider pid range and identifies the game by title id
  (`sceKernelGetAppInfo`) instead of an `eboot.bin` name match
- The payload logs the dashboard URL and repeats the notification after 4 s

### Fixed
- Stale instance lock after a reboot no longer blocks the payload (boot id in the lock file)
- `stop` resets the mode file to `run`, so the next launch always starts
- Dashboard sliders looked up unprefixed config keys and never populated; the Save button also
  sent `mouse.*` for every slider. Both fixed; an **Analog gain** slider was added
- Manual `V` toggle debounced (400 ms) so one key press is one switch

## [0.2.0] — 2026-11-29

### Added
- Virtual DualSense output via `/dev/hid` (`HID_ADD_DEVICE` / `HID_INSERT_DATA`)
- USB HID input over FreeBSD `ugen`: multi-interface claim, all-endpoint read,
  device descriptor probe, VID:PID allow-list
- Keyboard decoders: boot report and report-id-prefixed dongle layout
- Mouse decoders: boot report and 8-byte int16-delta dongle layout
- HID report-descriptor parser and report decoder (keyboard arrays, mouse fields,
  composite report ids)
- Mapping engine: rate-control stick output, curve, deadzone, ADS multiplier, invert,
  WASD left stick, key and modifier bindings, vehicle mode
- Safety guards: stuck-key latch, pad re-registration after failed injections
- INI configuration with per-title profiles and change detection
- Host test suite (7 C suites + aim golden files) and sanitizer job in CI
- Aim simulator (`tools/sim`) with golden output
- Documentation set: architecture, safety, VDI, HID, bindings, test plan, roadmap
- Community binding schema, reference profile, submission rules

### Changed
- Stuck-key guard latches until physical release (prevents auto-repeat)
- Link-loss neutral frame only on device read errors, not on input silence

### Fixed
- Virtual pad slot reuse could overwrite an active pad
- Long button holds were released after the link timeout (broke cutscene skip)
- Options placed after a mode were ignored

## [0.1.0] — 2026-11-29

### Added
- Repository scaffold, safety contract, S0 environment probe payload
