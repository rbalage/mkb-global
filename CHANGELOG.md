# Changelog

All notable changes to this project are documented here.
Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) · Versioning: [SemVer](https://semver.org/).

## [0.3.1] — 2026-11-29

### Fixed
- **Golden aim test** now runs the production velocity model (the simulator used the legacy
  delta model); golden output regenerated
- **Dashboard wizard**: id length matches the server limit, stale `game.name`/`versions` are
  cleared for a new title, and movement capture refuses to run without a loaded profile
- **Hub metadata**: the `binding` issue label exists; audit/README statements about title
  auto-selection updated
- **HTTP:** read the full `Content-Length` body (profile PUTs split across TCP segments were
  truncated); headers are no longer parsed from the body; 413 for oversized bodies, 400 for
  incomplete ones; constant-time token compare; `shutdown()` before `close()` on stop
- **Input:** losing a device no longer leaves stale keys/mouse buttons pressed; the loop uses the
  measured frame time for aim and guards instead of a fixed 8 ms
- **Config:** a content hash detects same-size edits within the same mtime second; `nan`/`inf`
  are rejected by both JSON and INI parsing
- **Mapping:** extreme mouse deltas no longer cause out-of-range float→integer conversions or
  diagonal saturation distortion
- **GTA VI watcher:** `gta6_watch_stop()` no longer blocks the input loop for up to 10 s
- **Bindings:** id validation on every API route, id check on activate, size-limited profile
  reads, bounded list building, description/tags/note/versions validation, duplicate HID usages
  rejected
- **HID:** boot keyboard reports require a zero reserved byte (no phantom keys from composite
  dongles); 16-bit X/Y fields keep their range
- **HTTP UI:** LAN bind without a token falls back to loopback; `allow_write` is atomic and
  reloads; dashboard defaults match the firmware; oversized JSON/config responses are bounded
- **Payload:** mode-file strings are copied out of the stack buffer before use; early failures
  release the instance lock and close devices
- **HTTP thread stack:** the first `/api/bindings` request overflowed the small payload thread
  stack (25 KB `cfg_t` + list locals) and killed the payload. The server now gets a 256 KB stack,
  the handlers use a shared static config scratch, the binding JSON arena moved to the heap, and
  a 64 KB-stack regression test guards it
- **Audit:** 500k randomized parser inputs under ASan/UBSan, CI fuzz target, report in
  `docs/AUDIT-2026-11-29.md`

### Changed
- **Default aim sensitivity 6.0** (was 2.0/3.0; the GTA VI profile no longer resets it to 3.0)
- **Vehicle mouse mapping:** LMB = fire (R1), RMB = aim/draw (L1), middle = weapon wheel (L1).
  Previously all three were ignored in a vehicle except middle = L3 horn
- **Manual `V` is temporary:** with auto detection on, a manual toggle lasts 8 s and then auto
  resumes; it no longer disables auto for the whole session (which left the payload in vehicle
  mode on foot)

### Added
- **Seed profiles**: `third-person`, `shooter`, `racing` (plus `ps5-default` and `gta6`) in the
  hub index
- **Hub review flow**: binding-submission and broken-binding issue forms, CI validation and a
  maintainer checklist in `bindings/README.md`
- **Generic per-title profile auto-selection**: the payload reads the running big-app title id
  (read-only system service) and loads the matching profile for **any** game; the GTA VI watcher
  remains a fallback. Manual `[bindings] active` still wins. Hardware validation pending.
- **Auto-by-title button** in the dashboard: clears the explicit active profile and returns to
  automatic selection for the running game
- **Dashboard profile editor**: new-profile wizard (id/name/title, starts from the current profile
  or the default), movement key capture, mouse-button mapping with analog values, per-key rows with
  delete, plus the existing raw JSON view and key capture
- **Movement keys in binding profiles** (`movement.up/down/left/right`): AZERTY (`z/q/s/d`) and
  arbitrary layouts; used for the on-foot left stick and the analog-mode coarse push
- **Mouse side buttons** (`side1`/`side2`) are applied at runtime (five-button profiles)
- **Config notifications:** saving a setting on the dashboard shows a PS5 system notification with
  only the values that actually changed (e.g. `sensitivity 7.8`)
- **Payload Manager source + logo:** `pldmgr/repo.json` and `pldmgr/icons.json` (base64 SVG), so the
  payload appears with its logo in the repository/autoload views
- **Dashboard from a bare URL:** read requests (`/`, `/api/state`, `/api/config`, binding GETs)
  no longer require the token, so entering the address shows the dashboard. Mutating requests
  still require it by default; the UI has a **Write token** field and remembers it in
  `localStorage`. On a trusted LAN `[webui] protect_writes = 0` removes that requirement (the
  tested console uses it), and the UI hides the token field
- **`[bindings] apply_mouse`:** set 0 to keep `[mouse]`/dashboard sensitivity authoritative when
  a profile is activated or auto-selected (profiles no longer reset the tuned value on restart)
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

## [Unreleased]

### Planned
- In-game overlay menu (after the local web UI)
- Community hub download/cache for clients without a browser
- Automatic profile switch for titles beyond GTA VI
- Full binding editor (per-action rows)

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
