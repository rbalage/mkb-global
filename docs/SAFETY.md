# SAFETY — risks, rollback, emergency

> Principle: **the payload lives in RAM and never writes system areas.** The failure mode is a
> panic and a reboot, not a permanent brick. The real risk is cutting power *during* a panic while
> the filesystem is being written.

## 1. Risk matrix

| Scenario | Consequence | Recovery |
|---|---|---|
| Bad ioctl / struct layout | the payload exits | run it again |
| Virtual pad left registered | a ghost controller in the UI | rerun payload in cleanup mode / reboot |
| Detached the wrong USB device | that device stops working **until replug or reboot** (no attach ioctl exists) | replug / reboot |
| Kernel panic (unplanned path) | black screen, hang | **power off → on** (patches are not persistent) |
| Panic + immediate power cut during a write | soft brick (filesystem damage) | Safe Mode → matching recovery PUP (**data loss**) |
| Firmware update / downgrade attempt | unsupported, risky | do not |
| NAND / syscon writes | real brick | we never do this |

## 2. Why this design is safe

- **No kernel text patches** → there is no half-installed code in memory.
- **No system-file writes** → `app.db`, `/system*`, `/user/app` stay untouched.
- **The virtual pad is temporary** → a reboot leaves no trace.
- The only durable risk is USB driver detach, which has **no ioctl to undo** in the SDK: the
  device comes back on replug or reboot. Hence the allow-list and the "spare device" rule.

## 3. Rollback protocol

1. Before a test: make sure no save is in progress.
2. After a test: the payload removes the virtual pad on SIGINT / toggle.
3. Verify: the controller list in the PS5 UI shows no extra "DualSense".
4. Stuck pad: rerun the payload in `--cleanup` mode, or reboot.

## 4. Emergency steps

| Symptom | First step | If it persists |
|---|---|---|
| Black screen, hang | wait 10 s, then **one** power off | power on |
| Hang during boot | Safe Mode (hold power 7 s) → *Restart PS5* | *Clear Cache and Rebuild Database* |
| System software / database error | Safe Mode → **8. Reinstall System Software** | recovery PUP from USB (**data loss**) |
| Suspicious USB behaviour | unplug the device, reboot | review the detach allow-list |

## 5. Test hygiene

- New build → **30 seconds** in the system UI only.
- Then in a game, max 10 minutes, then extend.
- One variable at a time (e.g. keyboard only, no mouse).
- After every panic, add an entry under "Incidents" in `docs/HANDOFF.md`.
- Never test during an install, update or save operation.

## 6. What the payload never does

- never writes game memory or code (the vehicle flag is a **read** only)
- never writes `/system*`, `/user/app`, `app.db`
- never modifies kstuff / ShadowMount / OnionHEN files
- never starts itself (no persistent install)
- never changes firmware, opens a backdoor, or sends data anywhere

## 7. Scope

Own console, single player, self-built payload. No online or competitive use, and requests to use
it in online shooters (COD and similar) are declined. The test console has no PSN access.
