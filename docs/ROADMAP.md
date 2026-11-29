# ROADMAP

> What can be built **without the console**, what needs hardware, and what needs research.
> Keep this honest: an item moves to done only with evidence.

## No hardware needed

| Item | Why it matters | State |
|---|---|---|
| Virtual-pad module (`src/vpad`) | core of the whole approach | ✅ written, NOT TESTED |
| CLI modes (`--vpad-test`, `--vpad-press`, `--cleanup`, `--dry-run`) | first two milestones are one command each | ✅ written |
| Mapping engine (curve, deadzone, clamp, ADS, invert) | aim feel; tunable offline | ✅ written + unit tests |
| HID decoders (boot keyboard/mouse) | input path foundation | ✅ written + unit tests |
| INI config + profiles | user tuning without recompiling | ✅ parser, per-title profiles, change detection |
| Host test harness + CI job | catches regressions without a console | ✅ 7 suites + sanitizers in CI |
| Architecture diagrams + docs | onboarding, review | ✅ |
| Host aim simulator + golden files | tune curves without a console | ✅ |
| GitHub milestones + issues | project board | ✅ |
| Release pipeline (tag → ELF + sha256) | reproducible builds | ✅ workflow ready |
| Payload Manager metadata | one-click install later | ⬜ format research |
| HID descriptor parser (non-boot devices) | support more keyboards/mice | ✅ parser + tests, not wired to transport |
| Safety guards (stuck key, link loss, pad loss) | prevents stuck input | ✅ written + unit tests |
| USB layer (`ugen` enum, detach/claim/read) | **the** input transport | ✅ written, NOT TESTED |
| Frame loop (60 Hz inject + reader thread) | real end-to-end | ⬜ can be written, cannot be validated |
| Robustness sweep (random reports, random configs) under ASan/UBSan | catches malformed input early | ✅ |
| Latency instrumentation | later tuning | ⬜ |
| Log rotation + crash breadcrumbs | field debugging | ⬜ |

## Needs the console

| Item | Milestone |
|---|---|
| Does `/dev/hid` exist and open on 11.20? | S0 |
| `HID_ADD_DEVICE` handle + UI visibility | S1 |
| One injected button press | S2 |
| ugen read of a real mouse/keyboard | S3 |
| End-to-end: mouse turns the camera in a game | S4 |
| Profiles hot-reload under load | S5 |
| One-hour stability | S6 |

## Research questions

1. Is `force_bind` to the foreground user required, or does the descriptor user id suffice?
2. Which pad API variant do games read (and does the virtual pad satisfy all of them)?
3. Does the console keep the virtual pad after a payload crash? (assume yes until disproven)
4. Behaviour with a physical DualSense connected at the same time.
5. Rate limits above 60 Hz.
6. HID report descriptors for common budget keyboards/mice.

## Explicitly out of scope

- Patching games or system modules
- Firmware modification, NAND/syscon writes
- Online/multiplayer use
- Hardware adapters (owner decision)
