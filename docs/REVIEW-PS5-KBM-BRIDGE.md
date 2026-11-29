# Review — PS5-KBM-Bridge (coru182)

> Reviewed 2026-11-29. Upstream: https://github.com/coru182/PS5-KBM-Bridge
> License: **GPL-3.0** (same as this project). Maturity at review time: **v0.15.1**.

## What it is

A jailbroken-PS5 payload that turns a USB keyboard and mouse into a virtual DualSense. Same
core idea as this repository, but considerably further along in breadth: per-game profiles, a
title database, a settings page, and controller pass-through.

## Comparison

| Area | PS5-KBM-Bridge | This repo (mkb-global) |
|---|---|---|
| Virtual pad | Virtual DualSense via `/dev/hid` (Ghostcontrol lineage) | Virtual DualSense via `/dev/hid` |
| USB input | **`USB_FS_*` ioctls** (init / open / start / completions) | FreeBSD `ugen` nodes, manual detach/claim, endpoint poll |
| Injection rate | **250 Hz** | 125 Hz |
| Aim model | **Velocity based** (counts/ms), frame-rate independent; radial stick shaping, dead-zone lift, optional sqrt curve | Delta per frame, per-axis, attack/release filter |
| Profiles | **53 game profiles**, genre templates, JSON with `actions[]`, per-mode layers, `title_ids` | Single INI + per-title overrides; JSON schema drafted, 1 reference profile |
| Game recognition | Title-ID database (**~24.6k titles**), auto-selects profile | None (no title detection) |
| In-game modes | On foot / car / bike / air **per profile**, manual cycle (`B`) | Manual `V`, **automatic** for GTA VI (memory flag) |
| Settings UI | Web page on **:8099**, key capture, import/export, i18n EN/ES, home-screen icon, `F11` in game | Dashboard + aim sliders on :8099, token auth |
| Extra devices | Wired Xbox controllers (X360/One/Series) | — |
| Tests / CI | Host tests (C), HTTP + UI tests, release tooling | 10 C suites, ASan/UBSan, golden aim, release workflow |
| Online caution | Explicit warning (bans in some games) | Same policy: offline/own console |

## What is better upstream (worth adopting)

1. **`USB_FS_*` transport.** A kernel-supported USB request API instead of raw ugen endpoints.
   Their code arms interrupt transfers, handles stalls and re-arms without the detach dance that
   forces a replug in our build. **Highest-value technical lead** — it may remove our worst
   usability problem.
2. **Velocity-based aim.** Converting counts per millisecond to stick units makes sensitivity
   independent of frame rate and mouse polling, and behaves consistently at high DPI. Our
   per-frame delta approach is frame-rate sensitive by construction.
3. **Radial stick shaping with dead-zone lift.** Diagonals are not stretched, and small inputs
   are lifted over the game's own dead zone.
4. **Profile format + library.** Their JSON (`title_ids`, `mouse`, `sens`, `yratio`,
   `smooth_ms`, `deadzone`, `curve`, `ads_pct`, `actions[]`, per-mode layers) is richer than our
   draft schema and already covers 53 games. Adopting it (with attribution) gives instant value.
5. **Key capture and profile import/export UI.** We have sliders; they have the full loop.
6. **Menu profile** (PS5 UI navigation without a game running) and reserved keys.

## What we do better

1. **Automatic vehicle detection** for GTA VI (reads the game's own flag); upstream cycles modes
   manually with `B`. This is a genuine contribution candidate for a PR.
2. **Single-instance lock** — prevents duplicate payloads starving the input loop.
3. **Endpoint retirement** and hot-plug recovery.
4. **Golden-file aim tests** and sanitizer runs in CI.

## Licensing

GPL-3.0 on both sides. Reusing code or data is allowed **with attribution** and the same license:
`CREDITS.md` must name the project, the files and the author. Profile JSON data is also GPL-3.0
unless a file states otherwise; check `data/PROFILES.md` sources.

## Recommendation

**Short term (low risk, high value):**
1. Replace the aim math with a velocity-based model and radial shaping (keep our filter as an
   additional smoothing stage).
2. Make our profile loader accept **their** JSON schema and import their profiles with a
   `source:` field; credit the project in `CREDITS.md`.
3. Keep our auto-vehicle detection as a differentiator and offer it upstream as a PR.

**Medium term (decisive):**
4. Evaluate `USB_FS_*` and, if it works on 11.20, replace the ugen layer — it removes the
   replug-after-stop problem.
5. Decide the long-term shape: contribute upstream (one project, less duplication) or maintain a
   fork with clear attribution. Doing both silently would split the community's effort.

## Open questions for the maintainer

- Is `USB_FS_*` available and stable on 11.20 (the API is used by their builds on similar FW)?
- Does their profile schema have a stable version field for import validation?
- Would they accept an auto-vehicle-detection PR (GTA VI offsets are version-locked)?
