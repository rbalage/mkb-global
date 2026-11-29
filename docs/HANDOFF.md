# HANDOFF — current state

> Last updated: 2026-11-29 (pre-hardware pass 3 + full code review)

## Status

| Area | State |
|---|---|
| Documentation | ✅ including `docs/REVIEW-2026-11-29.md` |
| License / repo | ✅ GPL-3.0-or-later · public · milestones S0–S6 · open issues #1–#4 |
| Build environment | ✅ colima + docker, on demand |
| `src/probe` (S0) | ✅ builds → `mkb-probe.elf` (~116 KiB) |
| `src/payload` | ✅ builds → `mkb.elf` (~187 KiB) |
| Modes | `--vpad-test`, `--vpad-press`, `--hid-probe [s]`, `--dry-run`, `--cleanup`, `--config`, `--verbose` |
| Pure modules | ✅ mapping, guards, HID decoders, HID descriptor parser, config/profiles |
| Tests | ✅ 7 host suites + aim golden test + ASan/UBSan in CI |
| USB transport (S3) | ✅ written · ⏳ NOT TESTED |
| HID descriptor parser | ✅ parsed/decoded + tested · not wired to the transport (issue #4) |
| Aim simulator | ✅ `tools/sim` golden output |
| On-hardware test | ❌ nothing yet |

## Latest local checks

```text
make -C tests/host test        -> 7 suites OK
make -C tests/host clean test SAN=1 -> 7 suites OK
make -C tools/sim check        -> sim golden: OK
./scripts/build.sh src/probe   -> mkb-probe.elf 116K
./scripts/build.sh src/payload -> mkb.elf       187K
```

## Next step when the console is free

1. Install/run `elfldr` (payload manager entry `elfldr_v0.28`).
2. S0: `ELF=src/probe/mkb-probe.elf PS5_IP=<console-ip> ./scripts/deploy.sh --elfldr`, read `probe.log`.
3. S1: `mkb.elf --vpad-test` → controller appears/disappears; then `--cleanup`; then **reboot** and
   confirm no ghost pad.
4. S2: `mkb.elf --vpad-press cross`.
5. S3: allow-list in `/data/mkb/config.ini`, then `mkb.elf --hid-probe 30` (use a **spare** device).

## Open issues

| # | Title |
|---|---|
| #1 | S1/S2 validation on hardware |
| #2 | S3 validation with a real mouse/keyboard |
| #3 | `--run` loop: 60 Hz + guards + hot reload |
| #4 | Wire the HID descriptor parser into `--hid-probe` |

## Review summary

Full findings: `docs/REVIEW-2026-11-29.md`. Nine fixes landed (slot reuse, stuck-key latch,
pad heartbeat, log double-open, option order, same-second config edits, NULL submit, USB claim
warning, probe clamp). Key limitation: **no attach ioctl** — a detached USB device returns only
on replug/reboot, hence the allow-list and "spare device" rule.

## Decisions

| ID | Decision | Why |
|---|---|---|
| D-101 | Virtual DualSense over `/dev/hid` | no code patches → safe and global |
| D-102 | Hardware adapter excluded | owner's decision |
| D-103 | Input from USB HID over ugen | software-only end product |
| D-104 | GPL-3.0-or-later, public repository | prior art + open access |
| D-105 | Pure modules kept SDK-free | host-testable in CI without hardware |
| D-106 | Allow-list required before detaching any USB device | never touch the system's own keyboard/mouse |
| D-107 | Golden-file aim tests instead of hand-tuned expectations | regression safety while tuning |

## Incidents

_(none yet)_
