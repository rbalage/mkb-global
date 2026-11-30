# ROADMAP

> Product plan. “Done” means implemented **and** covered by tests or hardware evidence.

## v0.2 — core (shipped)

- [x] Virtual DualSense over `/dev/hid`
- [x] USB HID input over `ugen` with allow-list
- [x] Keyboard/mouse decoders (boot + dongle layouts)
- [x] HID descriptor parser
- [x] Mapping engine: sticks, keys, modifiers, ADS, curves, vehicle mode
- [x] Safety guards and clean teardown
- [x] INI config, per-title profiles, hot reload
- [x] Host test suites, sanitizers, golden aim files, CI
- [x] Documentation, safety contract, binding schema

## v0.3 — configuration surface (shipped 2026-11-29)

**Goal:** configure everything without a rebuild, from a phone or PC.

- [x] Local web UI served by the payload (default port, opt-in)
  - live pad preview (sticks/buttons), sliders with instant effect
  - **how-to card** with controls, vehicle mode, hotwire steps, troubleshooting
  - **startup notification** with the dashboard address (~8 s)
- [x] Aim controls: velocity model, radial shaping, ADS, dead zone, vertical ratio, smoothing
- [x] Analog (mini-game) controls: gain, max, gate, settle lock, step, rate, mirror
- [x] Payload Manager local slot
- [x] Bindings loader: JSON profiles from `/data/mkb/bindings/`
- [x] Key capture and profile import/export
- [ ] Key-name parsing (`space`, `e`, `up`, `0x2C`) and validation
- [ ] Mobile layout, Hungarian + English strings

**Why before the overlay:** it delivers most of the value with zero graphics risk.

## v0.4 — profiles for every game (implemented; hardware validation pending)

- [x] `bindings/index.json` with id, title id, author, version, checksum
- [x] Browser-side download + SHA-256 verification + install (no TLS in the payload)
- [x] Movement keys in the profile (`movement.*`) for AZERTY and custom layouts
- [x] Mouse side buttons (side1/side2) in the profile
- [x] **Generic per-title auto-selection**: reads the running app title id
      (`sceSystemServiceGetAppIdOfRunningBigApp` + `GetAppTitleId`) and loads `<title_id>.json`
      or a matching `game.title_id` profile; GTA VI watcher remains a fallback.
      Hardware test pending — [#9](https://github.com/rbalage/mkb-global/issues/9)
- [x] **Full dashboard editor**: movement + mouse-button sections, per-key rows, new-profile
      wizard — [#10](https://github.com/rbalage/mkb-global/issues/10) (hardware UI test pending)
- [x] Seed profiles for common genres (third-person, shooter, racing)
- [x] Submission + review flow (issue form → PR, CI schema validation)
- [x] “Report a broken binding” path (issue form)

## v0.5 — automation and feel

- [ ] Per-game “mode” presets (on foot / vehicle / menu)
- [x] **Replace the temporary manual `V` toggle with automatic vehicle detection** — shipped in
      v0.3.0 for GTA VI (title-id lookup + flag read); `V` remains as fallback
      - approach A: read the game's vehicle state (title-specific memory research, like the FPS patch)
      - approach B: infer from game output (trigger effects / haptics) if exposed to a virtual pad
      - acceptance: no key press needed when entering or leaving a vehicle; `V` remains as fallback
      - verified on hardware; tracked in [#5](https://github.com/rbalage/mkb-global/issues/5)
- [ ] **Pause / map layer** — switch to a menu layer automatically (WASD / d-pad navigation) when
      the game pauses or the map opens, instead of staying in the on-foot layer
      (community request, see feedback table below)
- [ ] **Mouse-as-left-stick** option: walk/steer with the mouse (community request)
      — [#11](https://github.com/rbalage/mkb-global/issues/11)
- [ ] **Gyro aiming research**: translate mouse motion into the virtual DualSense motion report,
      so games with gyro support can use it — [#8](https://github.com/rbalage/mkb-global/issues/8)
- [ ] Latency instrumentation and a published measurement method
- [ ] USB_FS transport / force_bind spike (hardware validation; removes the replug and
      controller-slot limitations)

## v1.0 — in-game overlay menu

- [ ] Overlay render path (prior art: GPU/DCB flip hook used by community mod menus)
- [ ] Controller-and-mouse navigable menu, rendered over the game
- [ ] Same profile model as the web UI (one source of truth)

**Risk:** firmware-specific GPU hooks; a bad DCB write can fault the display path. This is
deliberately last, and gated behind the web UI plus a rollback switch.

## Research backlog (no promise)

- [ ] Non-boot keyboards/mice: descriptor-driven decoding wired to the transport
- [ ] Multiple mice/keyboards, hot-plug while the loop runs
- [ ] Per-device DPI compensation
- [ ] Touchpad gestures from the mouse
- [ ] Motion/gyro assist
- [ ] PS4 title support on PS5
- [ ] Localisation of the docs (HU first, then DE/ES)

## Community feedback

Source: the v0.2.0 announcement thread on r/PS5_Jailbreak (2026-11-29).

| Request / comment | Author | Decision |
|---|---|---|
| Raw 1:1 mouse aim without stick dead-zone/acceleration | u/Secret_Ad7968 | **declined** — it writes camera memory, which breaks the no-patch contract |
| Automatic on-foot / vehicle / pause-map layer switching | u/Secret_Ad7968 | vehicle shipped in v0.3.0; pause/map planned in v0.5 |
| "Can I play COD online?" | u/Mysterious-Pay-517 | **No** — online/competitive use is out of scope (ban risk) |
| Aiming with a mouse instead of a controller | u/FrizzIeFry | core use case, no action |
| Universal remap: right stick + triggers to the mouse, other controls to keys | u/dushyantdk | core mapping exists; full editor in v0.4 (#10) |
| Key customization for AZERTY and other layouts | u/dozhwal | movement keys added (profile `movement.*`); editor section in v0.4 |
| Gyro aiming with a controller | u/beansontoast907 | research backlog (#8) |
| Mouse for walking/steering, not just aiming | u/user41600 | planned option (#11) |

## Explicitly out of scope

- Patching games or system modules
- **Writing game memory or code** — camera/raw-aim patches, FOV writes, anything beyond the
  read-only vehicle flag. Reads only, and only with a safe fallback
- Online or competitive play, including requests to use it in shooters such as COD
- Firmware modification, NAND/syscon writes
- Online or competitive use
- Hardware adapters
