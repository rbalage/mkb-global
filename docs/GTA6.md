# GTA6 — automatic vehicle detection

> Title-specific integration for **Grand Theft Auto VI** (`PPSA38500`).
> Version-locked to game build **01.002.001**. Offsets and the flag semantics were published by
> **soldsawn** in [ps5-gta6-rawaim](https://github.com/soldsawn/ps5-gta6-rawaim) (`HANDOFF.md`);
> this project only reads the flag, it does not patch anything.

## Why

Vehicle mode needs different bindings (throttle/brake on the triggers, steering on the left
stick, mouse for the camera). A manual toggle (`V`) works but is clumsy. The game already knows
whether the player is on foot or in a vehicle, so we read that state instead of guessing.

## How it works

| Step | Mechanism |
|---|---|
| Find the game | iterate pids, `kernel_dynlib_handle(pid, "eboot.bin")`, then confirm the title with `sceKernelGetAppInfo` (many system processes load an `eboot.bin` too) |
| Resolve the base | `kernel_dynlib_mapbase_addr(pid, handle)` (ASLR-aware) |
| Read the flag | `mdbg_copyout(pid, base + 0x0adb8a30, &ptr, 8)`, then `mdbg_copyout(pid, ptr + 0x0c1c, &flag, 1)` |
| Apply | `0` → on foot, `1` → in vehicle; the run loop switches the mapping layer |

Offsets (`PPSA38500 v01.002.001`):

```
g_camGameplayDirector  RVA 0x0adb8a30   // *(uint64_t*)(base + RVA) = director
vehicle flag           dir + 0x0c1c     // uint8_t: 0 = on foot, 1 = in vehicle
```

Polling is 250 ms; a change resets the aim filter so the stick does not glide into the new mode.

## Configuration

```ini
[vehicle]
auto = 1   # 1 = read the game flag, 0 = manual V toggle only
```

Pressing `V` always toggles manually and **disables auto for the session** (the log says so), so
the fallback never fights the automatic path.

## Hotwiring and other stick mini-games

GTA VI hotwiring needs **both sticks held at a spot** inside a highlighted arc while meters
fill. A mouse-to-stick rate control cannot do that: the stick springs back to centre as soon as
the mouse stops, and in vehicle mode the left stick is steering only (W/S are the pedals).

**Hold `Left Alt`** while doing the mini-game:

- the mouse becomes an **absolute** stick: it stays where you leave it, no spring-back;
- the **left stick mirrors** it, so sweeping the mouse moves both sticks as the game expects;
- after 160 ms without real movement the position **locks**: hand tremor and 1–3 count sensor
  noise are ignored, so the contact stays perfectly constant while the meters fill;
- a deliberate flick releases the lock, and the **arrow keys nudge** the stick in exact steps
  (`analog.step`, 5 units) without any mouse jitter;
- release `Left Alt` and everything recentres, normal aiming resumes.

Tuning (`[analog]` in `config.ini`, hot-reloads):

```ini
[analog]
enabled = 1
key = lalt      # lalt, ralt, alt (either), f7, f8, caps, none
gain = 0.45     # stick units per mouse count (higher = less mouse travel)
max = 110       # radius limit; lower it if you overshoot the arc
gate = 3        # per-frame movement below this is treated as noise
settle_ms = 160 # still for this long -> the position locks
unlock = 12     # one-frame flick that releases the lock (lower = easier to adjust)
step = 5        # arrow-key nudge in stick units
mirror = 1      # 1 = mirrored left stick, 2 = mirror both axes, 0 = left stick on WASD
kb_scale = 0.7  # left stick scale when mirror = 0
```

The dashboard shows `analog` as the mode while the key is held, and the log writes
`run: analog stick mode ON/OFF`.

## Failure modes

- Game not running, or the version does not match → the read fails, auto stays idle, `V` works.
- A wrong-but-readable pointer is rejected by range checks (`director >= 0x1000`) and the flag
  must be exactly `0` or `1`; otherwise nothing changes.
- A game update invalidates the RVAs; the feature silently falls back to manual mode. The offset
  table lives here so a new build can be supported in one place.

## Credits

- **soldsawn** — `g_camGameplayDirector` RVA and the `+0x0c1c` flag, raw-aim research.
- **ps5debug-NG** lineage for the memory-copy primitives exposed by the payload SDK.
