# bindings/ — community profiles

One JSON file per profile. The format is defined by [`schema.json`](schema.json);
[`ps5-default.json`](ps5-default.json) is the reference profile that matches the
current firmware defaults.

## Naming

```
<game-or-scope>-<variant>.json
ps5-default.json
gta6-onfoot.json
gta6-vehicle.json
```

`id` inside the file must match the file name without `.json`.

## Rules for submission

1. **Title id:** use the real PS5 title id (`PPSA…`) — no game files, no copyrighted
   content, only the mapping.
2. **Tested versions:** fill `game.versions` with the versions you actually tested.
3. **No personal data:** no names, addresses, emails, account ids or screenshots with
   personal content.
4. **One profile per file**, valid against the schema, UTF-8, 2-space indent.
5. **Nothing else:** a profile is data; it must not contain code, URLs to executables,
   or instructions to download anything.

## Submission and review flow

1. **Submit** through the *Binding submission* issue (paste the JSON) or open a PR that adds
   `bindings/<id>.json` and updates `index.json`.
2. **CI** runs `scripts/validate_bindings.py` on every push and pull request: schema checks,
   duplicate ids, index checksums.
3. **Maintainer review** uses the checklist below; ask for the game version and firmware when
   missing.
4. **Publish:** merge to `main`; the dashboard's Community card reads `index.json` and the files
   directly. For a local refresh use `python3 scripts/validate_bindings.py --update`.
5. **Broken binding:** open the *Broken binding* issue with the profile id, game version and the
   log excerpt. Fix → PR; if the game changed, bump the profile `version` and note it.

## Review checklist (maintainers)

- [ ] JSON validates against `schema.json`
- [ ] `id` == file name, `game.title_id` is plausible
- [ ] `keys` only use button names from the schema
- [ ] No duplicates that shadow an existing id
- [ ] `description` says what the profile is for and any known caveats

## How the client consumes it

The payload reads profiles from `/data/mkb/bindings/<id>.json` (or `<title_id>.json` for
automatic selection). The dashboard's **Community** card fetches `index.json` and the profile
files from this repository in the browser, verifies the SHA-256 from the index, and installs
them through `PUT /api/bindings/<id>` — the payload itself needs no TLS client.

Run the same checks locally before opening a PR:

```bash
python3 scripts/validate_bindings.py
```

After adding or editing a profile, refresh the index (ids and hashes):

```bash
python3 scripts/validate_bindings.py --update
```

Naming note: auto-selection first tries `<title_id>.json`, then scans the store for a profile
whose `game.title_id` matches the running title, so descriptive names like `gta6.json` work.
