# WEBUI — local configuration UI (v0.3)

> Design for the first configuration surface. Implemented incrementally; this document is the
> contract for endpoints and data, so the future overlay can reuse it.

## Why a web UI first

The payload already runs a 60 Hz loop and a config loader. Adding a tiny HTTP server gives a full
editor from a phone or laptop **without touching the render path** — no GPU hooks, no firmware
specific offsets, nothing that can fault the display. The overlay menu (v1.0) can then reuse the
same endpoints and JSON model.

## Security model

- **Bind address** is configurable. Default `127.0.0.1` (console only). `0.0.0.0` is opt-in.
- **Reads are open on the LAN, writes require the token.** The dashboard must load from a bare
  URL (`http://<ip>:8099/`); `GET /api/state`, `/api/config` and binding GETs are therefore
  tokenless. Every mutating request (`PUT`/`POST`/`DELETE`) requires the token from `config.ini`
  (`[webui] token = …`), sent as `X-Mkb-Token` or `?token=`.
- **No secrets in reads.** `/api/config` exposes only the editable numeric/boolean keys, never the
  token.
- **Read-only by default.** Mutating endpoints require `[webui] allow_write = 1` and, unless
  `[webui] protect_writes = 0`, the token. The dashboard has a “Write token” field and remembers
  it in `localStorage`. `protect_writes = 0` is an explicit trusted-LAN opt-out (the UI hides the
  token field); keep it at 1 on shared networks.
- No file browsing, no shell, no path parameters except binding ids validated by pattern.
- Request cap 8 KiB, one request per connection, 2 s socket timeouts, `Connection: close`.
- The server never logs tokens or full bodies.

## Endpoints

| Method | Path | Purpose |
|---|---|---|
| GET | `/` | embedded single-page UI |
| GET | `/api/version` | payload version, protocol schema, device list |
| GET | `/api/state` | live pad snapshot + counters (poll 5–10 Hz) |
| GET | `/api/config` | effective configuration (secrets redacted) |
| PUT | `/api/config` | patch configuration keys (write mode) |
| GET | `/api/bindings` | list profiles (id, name, title id, size) + active id |
| GET | `/api/bindings/<id>` | raw profile JSON |
| PUT | `/api/bindings/<id>` | validate and save a profile (id must match) |
| DELETE | `/api/bindings/<id>` | remove a profile |
| POST | `/api/bindings/<id>/activate` | set `[bindings] active` and hot-apply |
| POST | `/api/bindings/auto` | clear `[bindings] active` (automatic selection by title) |

### `GET /api/state`

```json
{
  "mode": "on_foot|vehicle|analog",
  "pad": { "buttons": 16384, "lx": 128, "ly": 128, "rx": 140, "ry": 120 },
  "input": { "keyboard": true, "mouse": true, "reports": 1234 },
  "stats": { "frames": 54035, "fps": 60.0, "submit_fail": 0 },
  "devices": [ { "name": "1.2", "vid": "3434", "pid": "d026" } ]
}
```

### `PUT /api/config`

Body: JSON object with dotted keys, e.g.

```json
{ "mouse.sensitivity": 3.2, "mouse.ads_multiplier": 0.4, "webui.allow_write": true }
```

Applied immediately through the existing hot-reload path. Unknown keys are rejected with 400 and
a list of accepted keys.

### `PUT /api/bindings/<id>`

Body: a profile valid against `bindings/schema.json`. Written to
`/data/mkb/bindings/<id>.json` atomically (temp file + rename). Invalid JSON, unknown buttons,
unknown fields or an id that does not match the path → 400 with the field path.

The input loop re-reads the active profile when the file's mtime changes, and switches when
`[bindings] active` changes. Activation also applies the profile's `mouse` block; afterwards the
dashboard sliders win until the profile is activated again.

## Startup notification

When the HTTP server is up, the payload sends a system notification with the dashboard address
and token, and repeats it after 4 seconds (roughly 8 seconds of visibility). The LAN address is
resolved with a connected UDP socket, so no traffic is sent and no DNS is needed; a bind address
other than `0.0.0.0` is used as-is. The same text goes to `mkb.log`.

## UI (single page, no build step)

- **Dashboard:** device status, current mode, live pad visualisation, fps/frames.
- **Aim:** sensitivity, ADS multiplier, curve, deadzone, vertical ratio, smoothing, analog gain —
  sliders with instant apply.
- **Profiles:** list / activate / edit / delete, a JSON editor, and key capture (press a key,
  choose a pad button, it is appended to the profile).
- **Community:** reads the repository's `bindings/index.json`, downloads a profile in the browser,
  verifies its SHA-256 and installs it (`PUT /api/bindings/<id>`), optionally activating it. The
  payload needs no TLS stack; the browser does the fetch.
- **How to use:** a full card with the controls, vehicle mode, hotwire steps and troubleshooting
  (no input in game / "no controller connected").
- **Bindings:** key capture (“press a key”), per-action rows, vehicle section, save/export.
- **Profiles:** list, load, duplicate, export JSON, import JSON.
- Vanilla HTML/CSS/JS, embedded as a string in the payload; ~30 KB, no external requests.

## Non-goals for v0.3

- Editing safety-critical options while a game is running (allow-list changes require restart).
- Downloading from the community hub (v0.4).
- Rendering inside the game (v1.0).

## Delivery plan

**W1 and W2 are implemented (v0.3.0)**: embedded dashboard with smoothed stick animation (poll 8 Hz,
interpolated at 60 fps), live state, token enforcement, and a validated configuration API
(`GET/PUT /api/config`). Writes are atomic (`config.ini.tmp` + rename) and are hot-applied by the
input loop within a second. Tests cover the parser, routes, JSON shape, ranges and the 403 path.

| Step | Deliverable |
|---|---|
| W1 | ✅ HTTP server module + request parser + `/api/version`, `/api/state`, read-only dashboard |
| W2 | ✅ `/api/config` read/write, range/type validation, atomic save, hot apply |
| W3 | `/api/bindings` list/save with schema validation |
| W4 | 🟡 dashboard, aim + analog sliders, how-to card done; key capture and profile import/export next |
