# Contributing

Thanks for taking a look. This is an early-stage, hardware-adjacent project: correctness and safety
matter more than features.

## Ground rules

- Read [`AGENTS.md`](AGENTS.md) — the safety contract is not negotiable.
- **C11**, `-Wall -Wextra` clean. No new dependencies without discussion.
- One commit = one logical change. Update [`docs/HANDOFF.md`](docs/HANDOFF.md) when state changes.
- Anything not tested on hardware is labelled **NOT TESTED**. Do not claim success without evidence.
- Third-party code must be GPL-3.0-compatible and carry a provenance header.

## Build

```bash
./scripts/build.sh                 # docker/colima; the VM starts and stops on demand
# or
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
make -C src/probe
```

## Testing

Follow [`docs/TESTPLAN.md`](docs/TESTPLAN.md). For hardware results, include:

- console model and firmware,
- what you ran (commit hash),
- expected vs. actual,
- logs (`probe.log`, relevant system logs) with secrets/IPs removed,
- whether a reboot left a ghost controller.

## Pull requests

1. Keep the diff focused.
2. Explain *what was measured*, not only what changed.
3. If you add a hardware-dependent path, mark it NOT TESTED until someone confirms it.

## Reporting issues

Use the issue templates. **Never paste IP addresses, account ids, tokens or full filesystem dumps.**
