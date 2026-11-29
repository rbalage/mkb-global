# HANDOFF — current state

> Last updated: 2026-11-29 (build environment + scaffold)

## Status

| Area | State |
|---|---|
| Project scaffold | ✅ `~/CODE/PS5/mkb-global` |
| Documentation | ✅ README, AGENTS, ARCH, SAFETY, VDI, TESTPLAN, HANDOFF, CREDITS, CONTRIBUTING |
| License | ✅ GPL-3.0-or-later (`LICENSE`) |
| CI | ✅ GitHub Actions builds the probe on every push |
| Build environment | ✅ colima + docker; `scripts/build.sh` starts and stops the VM on demand |
| S0 probe | ✅ compiles → `mkb-probe.elf` (~116 KiB, x86-64 PIE) |
| Payload loader | ⏳ `elfldr` v0.28 staged locally (`tools/elfldr/`, git-ignored) — **not installed** |
| On-hardware test | ❌ nothing yet |

## Next step (S0)

1. ~~Build environment~~ ✅
2. Deploy **only when the console is idle**:
   - run `elfldr` from the payload manager (repo entry `elfldr_v0.28`), or
   - `PS5_IP=<console-ip> ./scripts/deploy.sh --ftp`, then run it from the payload manager
3. `PS5_IP=<console-ip> ./scripts/fetch-logs.sh` → inspect `probe.log`:
   - does `/dev/hid` exist and open?
   - which `/dev/usb/*` nodes are present?
4. Record the result here and tick the boxes in `docs/VDI.md`.

## Blockers / dependencies

- The console is busy downloading a game → run nothing on it until that finishes.
- No ELF loader on port 9021 yet → installing `elfldr` is the first console action.

## Decisions

| ID | Decision | Why |
|---|---|---|
| D-101 | Virtual DualSense over `/dev/hid` is the primary approach | no code patches → safe and global |
| D-102 | Hardware adapter excluded | owner's decision |
| D-103 | Input comes from USB HID over ugen | software-only end product; network input is a dev stepping stone at most |
| D-104 | GPL-3.0-or-later, public repository | prior art licensing and open access |

## Incidents

_(none yet)_

## Related

- Design notes in the personal vault (not part of this repository).
