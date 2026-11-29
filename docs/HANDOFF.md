# HANDOFF — current state

> Last updated: 2026-11-29 (pre-hardware development pass)

## Status

| Area | State |
|---|---|
| Project scaffold | ✅ |
| Documentation | ✅ README, AGENTS, ARCH, HID, ROADMAP, SAFETY, VDI, TESTPLAN, HANDOFF, CREDITS, CONTRIBUTING |
| License / repo | ✅ GPL-3.0-or-later · public · CI with host tests + payload build |
| Build environment | ✅ colima + docker; `scripts/build.sh` starts and stops the VM on demand |
| `src/probe` (S0) | ✅ builds → `mkb-probe.elf` (~116 KiB) |
| `src/payload` (S1/S2) | ✅ builds → `mkb.elf` (~135 KiB); `--vpad-test`, `--vpad-press`, `--dry-run`, `--cleanup` |
| Pure modules | ✅ mapping, HID decoders, INI config — **host unit tests green** |
| USB transport (S3) | ⬜ not written yet |
| Payload loader | ⏳ `elfldr` v0.28 staged locally (`tools/elfldr/`, git-ignored) — not installed |
| On-hardware test | ❌ nothing yet |

## Latest local checks

```text
make -C tests/host test   -> test_mapping: OK / test_hid: OK / test_config: OK
./scripts/build.sh src/probe   -> mkb-probe.elf 116K
./scripts/build.sh src/payload -> mkb.elf       135K
```

## Next step when the console is free

1. Install/run `elfldr` (payload manager entry `elfldr_v0.28`).
2. `PS5_IP=<console-ip> ./scripts/deploy.sh --elfldr` with `ELF=src/probe/mkb-probe.elf` → S0 log.
3. Then `ELF=src/payload/mkb.elf` with `--vpad-test` → S1 (UI should show a controller).
4. `--vpad-press cross` → S2.
5. Record `probe.log` / `mkb.log` results here and tick `docs/VDI.md`.

## Done without hardware (this pass)

- Virtual-pad module with the ioctl interface and report layout
- Explicit CLI modes so every milestone is one command
- Mapping engine: curve, deadzone, ADS multiplier, invert, clamp, key→button table
- HID boot-protocol decoders for keyboard and mouse
- INI config parser with typed getters
- Host test harness (3 suites) and a CI job that runs it before the payload build
- Release workflow (tag → ELF + SHA256SUMS)
- HID and roadmap documentation

## Blockers

- Console busy (game download) → no hardware actions.
- `force_bind` requirement unknown until S1/S2 (affects whether a ShellUI helper is needed).

## Decisions

| ID | Decision | Why |
|---|---|---|
| D-101 | Virtual DualSense over `/dev/hid` | no code patches → safe and global |
| D-102 | Hardware adapter excluded | owner's decision |
| D-103 | Input from USB HID over ugen | software-only end product |
| D-104 | GPL-3.0-or-later, public repository | prior art + open access |
| D-105 | Pure modules kept SDK-free | host-testable in CI without hardware |

## Incidents

_(none yet)_
