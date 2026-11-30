#!/usr/bin/env python3
"""Validate binding profiles and the community index.

No third-party dependencies: the schema is small and fixed, so the checks
mirror bindings/schema.json directly.

    python3 scripts/validate_bindings.py            # check
    python3 scripts/validate_bindings.py --update   # refresh index.json (ids, hashes)

Exit code 1 on any error.
"""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINDINGS = ROOT / "bindings"

BUTTONS = {
    "cross", "circle", "square", "triangle", "up", "down", "left", "right",
    "l1", "r1", "l2", "r2", "l3", "r3", "options", "create", "ps", "touchpad",
}

KEY_NAMES = set("abcdefghijklmnopqrstuvwxyz0123456789")
KEY_NAMES |= {
    "enter", "escape", "backspace", "tab", "space", "minus", "equal",
    "lbracket", "rbracket", "backslash", "semicolon", "quote", "grave",
    "comma", "period", "slash", "caps", "insert", "home", "pageup",
    "delete", "end", "pagedown", "right", "left", "down", "up",
    "lctrl", "lshift", "lalt", "rctrl", "rshift", "ralt",
}
KEY_NAMES |= {f"f{i}" for i in range(1, 13)}

ID_RE = re.compile(r"^[a-z0-9][a-z0-9._-]{1,63}$")
TITLE_RE = re.compile(r"^(\*|[A-Za-z0-9]{4,16})$")
HEX_KEY_RE = re.compile(r"^0[xX][0-9a-fA-F]{1,2}$")


def is_num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def check_keys(obj, allowed, where, errs):
    unknown = set(obj) - set(allowed)
    for k in sorted(unknown):
        errs.append(f"{where}: unknown field '{k}'")


def check_range(obj, key, lo, hi, where, errs):
    if key not in obj:
        return
    v = obj[key]
    if not is_num(v):
        errs.append(f"{where}.{key}: expected a number")
    elif not (lo <= v <= hi):
        errs.append(f"{where}.{key}: out of range ({v})")


def key_name_ok(name):
    return isinstance(name, str) and (name in KEY_NAMES or bool(HEX_KEY_RE.match(name)))


def validate_profile(p, path):
    errs = []
    where = path.name
    if not isinstance(p, dict):
        return [f"{where}: top level must be an object"]
    check_keys(p, ["schema", "id", "name", "author", "description", "game",
                   "mouse", "keys", "modifiers", "mouse_buttons", "vehicle",
                   "movement", "tags"],
               where, errs)
    for req in ("schema", "id", "name", "keys"):
        if req not in p:
            errs.append(f"{where}: missing '{req}'")
    if p.get("schema") != 1:
        errs.append(f"{where}: schema must be 1")
    if not isinstance(p.get("id"), str) or not ID_RE.match(p.get("id", "")):
        errs.append(f"{where}: invalid id")
    if not isinstance(p.get("name"), str) or not 1 <= len(p.get("name", "")) <= 80:
        errs.append(f"{where}: invalid name")
    if "author" in p and (not isinstance(p["author"], str) or len(p["author"]) > 80):
        errs.append(f"{where}: invalid author")
    if "description" in p and (not isinstance(p["description"], str) or len(p["description"]) > 400):
        errs.append(f"{where}: invalid description")

    game = p.get("game")
    if game is not None:
        if not isinstance(game, dict):
            errs.append(f"{where}: game must be an object")
        else:
            check_keys(game, ["title_id", "name", "versions"], where + ".game", errs)
            tid = game.get("title_id")
            if tid is not None and (not isinstance(tid, str) or not TITLE_RE.match(tid)):
                errs.append(f"{where}: invalid game.title_id")
            versions = game.get("versions")
            if versions is not None and (not isinstance(versions, list) or
                                         not all(isinstance(v, str) for v in versions)):
                errs.append(f"{where}: game.versions must be an array of strings")

    mouse = p.get("mouse")
    if mouse is not None:
        if not isinstance(mouse, dict):
            errs.append(f"{where}: mouse must be an object")
        else:
            check_keys(mouse, ["sensitivity", "ads_multiplier", "curve", "deadzone",
                               "max_step", "y_ratio", "smoothing", "invert_y"],
                       where + ".mouse", errs)
            check_range(mouse, "sensitivity", 0.1, 10, where + ".mouse", errs)
            check_range(mouse, "ads_multiplier", 0.1, 1, where + ".mouse", errs)
            check_range(mouse, "curve", 1, 3, where + ".mouse", errs)
            check_range(mouse, "deadzone", 0, 8, where + ".mouse", errs)
            check_range(mouse, "max_step", 1, 127, where + ".mouse", errs)
            check_range(mouse, "y_ratio", 20, 300, where + ".mouse", errs)
            check_range(mouse, "smoothing", 0, 1, where + ".mouse", errs)
            if "invert_y" in mouse and not isinstance(mouse["invert_y"], bool):
                errs.append(f"{where}: mouse.invert_y must be a boolean")

    keys = p.get("keys")
    if keys is not None:
        if not isinstance(keys, list):
            errs.append(f"{where}: keys must be an array")
        else:
            if len(keys) > 32:
                errs.append(f"{where}: keys has more than 32 entries")
            for i, entry in enumerate(keys):
                w = f"{where}.keys[{i}]"
                if not isinstance(entry, dict):
                    errs.append(f"{w}: must be an object")
                    continue
                check_keys(entry, ["key", "button", "note"], w, errs)
                if not key_name_ok(entry.get("key")):
                    errs.append(f"{w}.key: unknown HID usage")
                if entry.get("button") not in BUTTONS:
                    errs.append(f"{w}.button: unknown button")

    mods = p.get("modifiers")
    if mods is not None:
        if not isinstance(mods, dict):
            errs.append(f"{where}: modifiers must be an object")
        else:
            check_keys(mods, ["shift", "ctrl", "alt"], where + ".modifiers", errs)
            for k, v in mods.items():
                if v not in BUTTONS:
                    errs.append(f"{where}.modifiers.{k}: unknown button")

    mb = p.get("mouse_buttons")
    if mb is not None:
        if not isinstance(mb, dict):
            errs.append(f"{where}: mouse_buttons must be an object")
        else:
            check_keys(mb, ["left", "right", "middle", "side1", "side2"],
                       where + ".mouse_buttons", errs)
            for name, val in mb.items():
                w = f"{where}.mouse_buttons.{name}"
                if not isinstance(val, dict):
                    errs.append(f"{w}: must be an object")
                    continue
                check_keys(val, ["pad", "analog"], w, errs)
                if val.get("pad") not in BUTTONS:
                    errs.append(f"{w}.pad: unknown button")
                if "analog" in val and (not isinstance(val["analog"], int) or
                                        not 0 <= val["analog"] <= 255):
                    errs.append(f"{w}.analog: must be 0..255")

    veh = p.get("vehicle")
    if veh is not None:
        if not isinstance(veh, dict):
            errs.append(f"{where}: vehicle must be an object")
        else:
            check_keys(veh, ["throttle", "brake", "steer_left", "steer_right"],
                       where + ".vehicle", errs)
            for k, v in veh.items():
                if not key_name_ok(v):
                    errs.append(f"{where}.vehicle.{k}: unknown HID usage")

    movement = p.get("movement")
    if movement is not None:
        if not isinstance(movement, dict):
            errs.append(f"{where}: movement must be an object")
        else:
            check_keys(movement, ["up", "down", "left", "right"],
                       where + ".movement", errs)
            for k, v in movement.items():
                if not key_name_ok(v):
                    errs.append(f"{where}.movement.{k}: unknown HID usage")

    tags = p.get("tags")
    if tags is not None:
        if not isinstance(tags, list) or len(tags) > 8 or \
                not all(isinstance(t, str) and len(t) <= 24 for t in tags):
            errs.append(f"{where}: invalid tags")

    return errs


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load(path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception as e:                       # noqa: BLE001
        return e


def profile_files():
    return sorted(p for p in BINDINGS.glob("*.json")
                  if p.name not in ("index.json", "schema.json"))


def validate():
    errs = []
    profiles = {}
    for path in profile_files():
        p = load(path)
        if isinstance(p, Exception):
            errs.append(f"{path.name}: invalid JSON ({p})")
            continue
        errs += validate_profile(p, path)
        if isinstance(p, dict) and p.get("id"):
            if p["id"] in profiles:
                errs.append(f"{path.name}: duplicate id '{p['id']}'")
            profiles[p["id"]] = (p, path)

    index_path = BINDINGS / "index.json"
    index = load(index_path)
    if isinstance(index, Exception):
        errs.append(f"index.json: invalid JSON ({index})")
        return errs

    listed = set()
    for entry in index.get("profiles", []):
        pid = entry.get("id")
        fname = entry.get("file")
        if not pid or not fname:
            errs.append("index.json: entry without id/file")
            continue
        if pid in listed:
            errs.append(f"index.json: duplicate entry '{pid}'")
        listed.add(pid)
        path = BINDINGS / fname
        if not path.exists():
            errs.append(f"index.json: missing file '{fname}'")
            continue
        if entry.get("sha256") != sha256(path):
            errs.append(f"index.json: checksum mismatch for '{fname}'")
        if pid in profiles and profiles[pid][0].get("id") != pid:
            errs.append(f"index.json: id mismatch for '{fname}'")

    for pid, (_, path) in profiles.items():
        if pid not in listed:
            errs.append(f"{path.name}: not listed in index.json")

    return errs


def update_index():
    index_path = BINDINGS / "index.json"
    index = load(index_path)
    if isinstance(index, Exception):
        index = {"schema": 1, "updated": "", "profiles": []}
    entries = {e.get("id"): e for e in index.get("profiles", []) if e.get("id")}

    for path in profile_files():
        p = load(path)
        if not isinstance(p, dict) or not p.get("id"):
            continue
        pid = p["id"]
        e = entries.get(pid, {})
        e.update({
            "id": pid,
            "name": p.get("name", pid),
            "title_id": (p.get("game") or {}).get("title_id", "*"),
            "author": p.get("author", ""),
            "version": e.get("version", "1.0.0"),
            "file": path.name,
            "sha256": sha256(path),
        })
        entries[pid] = e

    # drop entries whose file is gone
    files = {p.name for p in profile_files()}
    entries = {k: v for k, v in entries.items() if v.get("file") in files}

    index["profiles"] = [entries[k] for k in sorted(entries)]
    index_path.write_text(json.dumps(index, indent=2, ensure_ascii=False) + "\n",
                          encoding="utf-8")
    print(f"index.json updated: {len(entries)} profiles")


def main():
    if "--update" in sys.argv:
        update_index()
        return 0
    errs = validate()
    if errs:
        for e in errs:
            print("ERROR", e)
        return 1
    print(f"bindings: OK ({len(profile_files())} profiles)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
