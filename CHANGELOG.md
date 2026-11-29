# Changelog

All notable changes to this project are documented here.
Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) · Versioning: [SemVer](https://semver.org/).

## [Unreleased]

### Added
- Automatic vehicle detection for GTA VI (title/version-locked flag read, manual `V` fallback):
  background watcher, bounded pid scan, 250 ms flag polling
- Single-instance lock so duplicate payloads cannot starve the input loop
- ugen endpoint retirement for nodes that never carry input data
- Read-only local web dashboard: embedded page, `GET /api/version`, `GET /api/state`
  (live pad, counters, devices), optional LAN bind with token authentication
- HTTP server module with a request parser, JSON escaping and host tests
- Configuration API: `GET/PUT /api/config` with type/range validation, atomic save and hot apply
- Dashboard: smoothed stick animation (8 Hz polling interpolated at 60 fps)
- Aim: velocity-based model (counts/ms, frame-rate independent), radial stick shaping with a
  dead-zone lift, vertical ratio (`mouse.y_ratio`), attack/release filter (`mouse.smoothing`)
- Payload Manager local slot installer (`/data/pldmgr/payloads/local/mkb-global/`)
- Injection rate raised to 125 Hz (8 ms) to reduce sampling jitter
- **Absolute stick mode** for mini-games: hold `Left Alt` and the mouse holds a stick position
  instead of returning to centre; the left stick mirrors it (GTA VI hotwiring). Configurable in
  `[analog]`, hot-reloads, shown as `analog` in the dashboard. A noise gate plus a settle lock
  keeps the right stick perfectly still while a meter fills; the left stick is independent
  (WASD coarse, arrows fine) because GTA VI picks a separate spot for each stick. The default
  gain is deliberately low (0.10) so a normal mouse movement can reach the target ring instead
  of pinning the stick to the rim

### Changed
- Physical controllers must be off while using mouse + keyboard (documented; the virtual pad is
  not controller 1 when a real pad is connected)
- Vehicle watcher scans a wider pid range and reports scan timing when the game is absent

### Planned
- Automatic vehicle detection to replace the **temporary** manual `V` toggle (issue #5)
- In-game overlay menu (after the local web UI)
- Community binding hub: `bindings/index.json`, download + checksum cache
- Automatic profile switch by title id
- Vehicle auto-detection research (game memory), manual toggle stays as fallback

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
