# BINDINGS — profiles, community hub, and the future menu

> This document is the product spec for configuration. Pieces marked **planned** are not
> implemented yet; the current firmware uses a single INI file (`config.example.ini`).

## 1. Today (implemented)

- `config.ini` under `/data/mkb/` with `[mouse]`, `[usb]`, `[safety]`, `[analog]`, `[bindings]`
  sections
- per-title overrides via `[profile:<TITLE_ID>]`
- hot reload within one second, no restart
- **JSON binding profiles**: `/data/mkb/bindings/<id>.json`, validated against
  `bindings/schema.json`, loaded by the input loop. `[bindings] active = <id>` selects one;
  empty means the built-in layout. Edits to the active file are picked up within a second.
- **Movement keys** are part of the profile (`movement.up/down/left/right`), so AZERTY (`z/q/s/d`)
  and other layouts work without touching the firmware.
- **Mouse buttons** left/right/middle/side1/side2 can be mapped to any pad button (with an analog
  value for triggers).
- Shipped profiles: `gta6.json` (tuned on GTA VI, auto-selected for `PPSA38500`) and
  `ps5-default.json` (generic GTA-oriented baseline). Any game can have a custom profile; create
  or import it in the dashboard and activate it. The Profiles card has a new-profile wizard,
  movement-key capture, mouse-button mapping and per-key rows. Automatic selection for titles other than GTA VI
  is planned.
- The dashboard lists profiles and can activate, edit, delete and import them
  (`GET/PUT/DELETE /api/bindings/<id>`, `POST /api/bindings/<id>/activate`)
- Built-in default key table (`space`=Cross, `e`=Square, `f`=Triangle, `c`=R1,
  arrows = d-pad, `g`=R3, `shift`=L3, `ctrl`=Circle, `tab`=Touchpad, `esc`=Options)

## 2. Profile format (implemented as a spec)

See `bindings/schema.json` and `bindings/ps5-default.json`. A profile is pure data:

```json
{
  "schema": 1,
  "id": "gta6-onfoot",
  "name": "GTA VI — on foot",
  "game": { "title_id": "PPSA38500", "versions": ["01.002.001"] },
  "mouse": { "sensitivity": 3.0, "ads_multiplier": 0.45 },
  "keys": [{ "key": "space", "button": "cross" }],
  "modifiers": { "shift": "l3", "ctrl": "circle" },
  "movement": { "up": "w", "down": "s", "left": "a", "right": "d" }
}
```

Resolution order when a game starts:

```
bundled defaults
  → [bindings] active = <id>                (implemented; dashboard/API)
  → [bindings] auto: <title_id>.json, or any profile whose game.title_id matches
                                              (implemented for all titles; hardware test pending)
  → community profile installed via the UI  (implemented; browser + SHA-256)
  → /data/mkb/config.ini [profile:<title_id>] (legacy, still honoured)
```

Creating a profile for another game: copy `ps5-default.json`, set `id`, `game.title_id` and the
keys/movement, import it in the dashboard and press **use**. The payload applies it immediately.

## 3. Community hub (planned)

A `bindings/` folder in this repository is the hub:

- `index.json` — id, name, title id, author, version, checksum
- one file per profile, validated by CI against `schema.json`
- submissions arrive as pull requests or through the “Binding submission” issue form
- the payload can fetch `index.json` and a profile by id, verify the checksum and cache it
  under `/data/mkb/bindings/cache/`
- “Report a broken binding” is a first-class issue type

Why a repository and not a server: zero infrastructure, reviewable diffs, and the same
content works offline after the first download.

## 4. Configuration UI (planned, in two stages)

**Stage A — local web UI (recommended first).** The payload already runs an HTTP-friendly
loop; adding a tiny web server on the console (port configurable) gives a full editor from
phone or PC:

- live preview of the current pad state (sticks, buttons)
- drag-and-drop key binding, sensitivity sliders with immediate effect
- “save as profile”, “export JSON”, “share to hub” (opens a prefilled PR)
- no graphics hooks, no GPU risk, works while the game runs in the background

**Stage B — in-game overlay.** An on-screen menu rendered by a sprite/GPU overlay is what
mod menus do today. It is possible (see the prior art) but it is firmware-specific and the
riskiest part of the whole project: a bad DCB/flip hook can fault the GPU. It should come
after Stage A, not before.

## 5. Per-game automation (planned)

- **Profile switch by title id:** read the foreground app's title id (SceSystemStateMgr or
  SceShellCoreUtil) and load `<title_id>.json` automatically.
- **Vehicle detection:** requires reading a game-specific flag; it is game research, not a
  generic feature. Keep the manual toggle as the fallback and document the limitation.

## 6. Data hygiene

- Profiles contain no personal data, no copyrighted assets, no executables.
- The client never executes downloaded data: JSON only, strict schema, size limit.
- Every downloaded profile is checksum-verified and cached; a failed check falls back to
  the local default.
