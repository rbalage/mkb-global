# HANDOFF — current state

> Last updated: 2026-11-29 (pre-hardware development pass 2)

## Status

| Area | State |
|---|---|
| Documentation | ✅ README, AGENTS, ARCH, HID, ROADMAP, SAFETY, VDI, TESTPLAN, HANDOFF, CREDITS, CONTRIBUTING |
| License / repo | ✅ GPL-3.0-or-later · public · CI: host tests → payload build → artifacts |
| Build environment | ✅ colima + docker, VM starts/stops on demand |
| `src/probe` (S0) | ✅ builds → `mkb-probe.elf` (~116 KiB) |
| `src/payload` | ✅ builds → `mkb.elf` (~161 KiB) |
| Modes | `--vpad-test`, `--vpad-press`, `--hid-probe [s]`, `--dry-run`, `--cleanup`, `--config`, `--verbose` |
| Pure modules | ✅ mapping, guards, HID decoders, INI config — **4 host test suites green** |
| USB transport (S3) | ✅ written (`ugen` scan, descriptor read, detach/claim, endpoint read) · ⏳ NOT TESTED |
| Payload loader | ⏳ `elfldr` v0.28 staged locally (`tools/elfldr/`), not installed |
| On-hardware test | ❌ nothing yet |

## Latest local checks

```text
make -C tests/host test      -> test_mapping / test_hid / test_config / test_guards: OK
./scripts/build.sh src/probe   -> mkb-probe.elf 116K
./scripts/build.sh src/payload -> mkb.elf       161K
```

## Next step when the console is free

1. Install/run `elfldr` (payload manager entry `elfldr_v0.28`).
2. S0: `ELF=src/probe/mkb-probe.elf PS5_IP=<console-ip> ./scripts/deploy.sh --elfldr` → `probe.log`.
3. S1: `mkb.elf --vpad-test` → controller appears in the UI, disappears after 10 s.
4. S2: `mkb.elf --vpad-press cross` → UI reacts.
5. S3: set the allow-list in `/data/mkb/config.ini`, then `mkb.elf --hid-probe 30` → raw reports.
6. Record results here, tick `docs/VDI.md`.

## Done without hardware

- Virtual-pad module (ioctl interface, 0xA0-byte report layout, create/submit/destroy)
- CLI modes so every milestone is one command
- Mapping engine (curve, deadzone, ADS, invert, clamp, key→button table)
- Safety guards: stuck-key release, link-loss neutral frame, pad re-registration after failures
- HID boot-protocol decoders + `--hid-probe` raw report dump
- USB transport over ugen (scan, descriptor, detach/claim, endpoint read, allow-list match)
- INI config parser, `config.example.ini`
- 4 host test suites + CI job that runs them before every payload build
- Release workflow (tag → ELFs + SHA256SUMS)

## Blockers

- Console busy → no hardware actions.
- `force_bind` requirement unknown until S1/S2.

## Decisions

| ID | Decision | Why |
|---|---|---|
| D-101 | Virtual DualSense over `/dev/hid` | no code patches → safe and global |
| D-102 | Hardware adapter excluded | owner's decision |
| D-103 | Input from USB HID over ugen | software-only end product |
| D-104 | GPL-3.0-or-later, public repository | prior art + open access |
| D-105 | Pure modules kept SDK-free | host-testable in CI without hardware |
| D-106 | Allow-list required before detaching any USB device | never touch the system's own keyboard/mouse |

## Incidents

_(none yet)_
