# Payload Manager (pldmgr) source + icon

The payload can be installed and updated from Payload Manager through a small
repository source hosted in this repository:

```
https://raw.githubusercontent.com/rbalage/mkb-global/main/pldmgr/repo.json
```

`pldmgr/repo.json` lists the payload (`mkb.elf`, latest release asset) and points at
`pldmgr/icons.json`, a base64 SVG icon catalog (`icon_key: mkb-global`). Add the URL under
**Payload Manager → Sources → Add source**; the repository entry then shows the mkb logo and
installs/updates the ELF.

The local slot at `/data/pldmgr/payloads/local/mkb-global/` still works; Payload Manager only
supports custom icons for repository entries (its local-slot `meta.json` has no icon field), so
the logo appears in the repository/autoload views.

Update `pldmgr/repo.json` (`version`, `last_update`) when a release is published; the asset URL
uses GitHub's `/releases/latest/download/` redirect.
