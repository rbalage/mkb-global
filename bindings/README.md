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

## Review checklist (maintainers)

- [ ] JSON validates against `schema.json`
- [ ] `id` == file name, `game.title_id` is plausible
- [ ] `keys` only use button names from the schema
- [ ] No duplicates that shadow an existing id
- [ ] `description` says what the profile is for and any known caveats

## How the client will consume it (planned)

The payload ships with a small index (`index.json`) and reads profiles from
`/data/mkb/bindings/`. A later release adds download-by-title-id from this repository's
raw URLs, with a checksum check and an offline cache.
