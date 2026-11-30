/*
 * bindings.c — JSON binding profiles: validation and conversion
 * License: GPL-3.0-or-later
 */
#include "bindings.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "common/json_tree.h"
#include "common/pad.h"

#define BINDING_FILE_MAX (64 * 1024)

/* ---- name tables -------------------------------------------------------- */

typedef struct { const char *name; uint8_t usage; } key_name_t;

static const key_name_t k_key_names[] = {
    { "a", 0x04 }, { "b", 0x05 }, { "c", 0x06 }, { "d", 0x07 }, { "e", 0x08 },
    { "f", 0x09 }, { "g", 0x0A }, { "h", 0x0B }, { "i", 0x0C }, { "j", 0x0D },
    { "k", 0x0E }, { "l", 0x0F }, { "m", 0x10 }, { "n", 0x11 }, { "o", 0x12 },
    { "p", 0x13 }, { "q", 0x14 }, { "r", 0x15 }, { "s", 0x16 }, { "t", 0x17 },
    { "u", 0x18 }, { "v", 0x19 }, { "w", 0x1A }, { "x", 0x1B }, { "y", 0x1C },
    { "z", 0x1D },
    { "1", 0x1E }, { "2", 0x1F }, { "3", 0x20 }, { "4", 0x21 }, { "5", 0x22 },
    { "6", 0x23 }, { "7", 0x24 }, { "8", 0x25 }, { "9", 0x26 }, { "0", 0x27 },
    { "enter", 0x28 }, { "escape", 0x29 }, { "backspace", 0x2A }, { "tab", 0x2B },
    { "space", 0x2C }, { "minus", 0x2D }, { "equal", 0x2E },
    { "lbracket", 0x2F }, { "rbracket", 0x30 }, { "backslash", 0x31 },
    { "semicolon", 0x33 }, { "quote", 0x34 }, { "grave", 0x35 },
    { "comma", 0x36 }, { "period", 0x37 }, { "slash", 0x38 },
    { "caps", 0x39 },
    { "f1", 0x3A }, { "f2", 0x3B }, { "f3", 0x3C }, { "f4", 0x3D },
    { "f5", 0x3E }, { "f6", 0x3F }, { "f7", 0x40 }, { "f8", 0x41 },
    { "f9", 0x42 }, { "f10", 0x43 }, { "f11", 0x44 }, { "f12", 0x45 },
    { "insert", 0x49 }, { "home", 0x4A }, { "pageup", 0x4B },
    { "delete", 0x4C }, { "end", 0x4D }, { "pagedown", 0x4E },
    { "right", 0x4F }, { "left", 0x50 }, { "down", 0x51 }, { "up", 0x52 },
    { "lctrl", 0xE0 }, { "lshift", 0xE1 }, { "lalt", 0xE2 },
    { "rctrl", 0xE4 }, { "rshift", 0xE5 }, { "ralt", 0xE6 },
};

typedef struct { const char *name; uint32_t mask; } button_name_t;

static const button_name_t k_button_names[] = {
    { "cross", PAD_BUTTON_CROSS },       { "circle", PAD_BUTTON_CIRCLE },
    { "square", PAD_BUTTON_SQUARE },     { "triangle", PAD_BUTTON_TRIANGLE },
    { "up", PAD_BUTTON_UP },             { "down", PAD_BUTTON_DOWN },
    { "left", PAD_BUTTON_LEFT },         { "right", PAD_BUTTON_RIGHT },
    { "l1", PAD_BUTTON_L1 },             { "r1", PAD_BUTTON_R1 },
    { "l2", PAD_BUTTON_L2 },             { "r2", PAD_BUTTON_R2 },
    { "l3", PAD_BUTTON_L3 },             { "r3", PAD_BUTTON_R3 },
    { "options", PAD_BUTTON_OPTIONS },   { "create", PAD_BUTTON_CREATE },
    { "ps", PAD_BUTTON_PS },             { "touchpad", PAD_BUTTON_TOUCHPAD },
};

#define KEY_NAME_COUNT    (sizeof(k_key_names) / sizeof(k_key_names[0]))
#define BUTTON_NAME_COUNT (sizeof(k_button_names) / sizeof(k_button_names[0]))

const key_bind_t *binding_builtin_keys(size_t *count)
{
    static const key_bind_t k_builtin[] = {
        { 0x2C, PAD_BUTTON_CROSS },      /* space  */
        { 0x08, PAD_BUTTON_SQUARE },     /* e      */
        { 0x09, PAD_BUTTON_TRIANGLE },   /* f      */
        { 0x06, PAD_BUTTON_R1 },         /* c      */
        { 0x28, PAD_BUTTON_CREATE },     /* enter  */
        { 0x29, PAD_BUTTON_OPTIONS },    /* escape */
        { 0x2B, PAD_BUTTON_TOUCHPAD },   /* tab    */
        { 0x10, PAD_BUTTON_PS },         /* m      */
        { 0x52, PAD_BUTTON_UP },         /* up     */
        { 0x51, PAD_BUTTON_DOWN },       /* down   */
        { 0x50, PAD_BUTTON_LEFT },       /* left   */
        { 0x4F, PAD_BUTTON_RIGHT },      /* right  */
        { 0x0A, PAD_BUTTON_R3 },         /* g      */
    };
    if (count) *count = sizeof(k_builtin) / sizeof(k_builtin[0]);
    return k_builtin;
}

static int name_eq(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == '\0' && *b == '\0';
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int binding_key_usage(const char *name)
{
    if (!name || !*name) return -1;

    if (name[0] == '0' && (name[1] == 'x' || name[1] == 'X')) {
        int v = 0, digits = 0;
        for (const char *p = name + 2; *p; p++) {
            int h = hexval(*p);
            if (h < 0 || digits >= 2) return -1;
            v = v * 16 + h;
            digits++;
        }
        return (digits > 0 && v <= 0xFF) ? v : -1;
    }

    for (size_t i = 0; i < KEY_NAME_COUNT; i++)
        if (name_eq(name, k_key_names[i].name)) return k_key_names[i].usage;
    return -1;
}

const char *binding_key_name(uint8_t usage)
{
    for (size_t i = 0; i < KEY_NAME_COUNT; i++)
        if (k_key_names[i].usage == usage) return k_key_names[i].name;
    return NULL;
}

uint32_t binding_button_mask(const char *name)
{
    if (!name) return 0;
    for (size_t i = 0; i < BUTTON_NAME_COUNT; i++)
        if (name_eq(name, k_button_names[i].name)) return k_button_names[i].mask;
    return 0;
}

const char *binding_button_name(uint32_t mask)
{
    for (size_t i = 0; i < BUTTON_NAME_COUNT; i++)
        if (k_button_names[i].mask == mask) return k_button_names[i].name;
    return NULL;
}

bool binding_id_valid(const char *id)
{
    if (!id) return false;
    size_t n = strlen(id);
    if (n < 2 || n >= BINDING_ID_MAX) return false;
    if (!islower((unsigned char)id[0]) && !isdigit((unsigned char)id[0])) return false;
    for (size_t i = 0; i < n; i++) {
        char c = id[i];
        if (!(islower((unsigned char)c) || isdigit((unsigned char)c) ||
              c == '.' || c == '_' || c == '-'))
            return false;
    }
    return true;
}

/* ---- defaults ----------------------------------------------------------- */

void binding_defaults(binding_t *b)
{
    memset(b, 0, sizeof(*b));
    snprintf(b->id, sizeof(b->id), "%s", "ps5-default");
    snprintf(b->name, sizeof(b->name), "%s", "PS5 default (on foot + vehicle)");
    snprintf(b->title_id, sizeof(b->title_id), "%s", "*");
    b->has_title = true;

    mouse_cfg_defaults(&b->mouse);
    b->has_mouse = true;

    size_t n = 0;
    const key_bind_t *keys = binding_builtin_keys(&n);
    if (n > BINDING_MAX_KEYS) n = BINDING_MAX_KEYS;
    memcpy(b->keys, keys, n * sizeof(b->keys[0]));
    b->key_count = n;

    b->mod_shift = PAD_BUTTON_L3;
    b->mod_ctrl  = PAD_BUTTON_CIRCLE;

    b->mb[0].pad = PAD_BUTTON_R2; b->mb[0].analog = 255;  /* left */
    b->mb[1].pad = PAD_BUTTON_L2; b->mb[1].analog = 255;  /* right */
    b->mb[2].pad = PAD_BUTTON_L1;                          /* middle */

    b->vehicle.throttle    = 0x1A;  /* w */
    b->vehicle.brake       = 0x16;  /* s */
    b->vehicle.steer_left  = 0x04;  /* a */
    b->vehicle.steer_right = 0x07;  /* d */

    b->movement.up    = 0x1A;  /* w */
    b->movement.down  = 0x16;  /* s */
    b->movement.left  = 0x04;  /* a */
    b->movement.right = 0x07;  /* d */
}

/* ---- validation helpers ------------------------------------------------- */

static int fail(char *err, size_t errlen, const char *field, const char *what)
{
    if (err && errlen)
        snprintf(err, errlen, "%s: %s", field, what);
    return -1;
}

static int check_keys(const jt_doc_t *d, int obj, const char *const *allowed,
                      const char *owner, char *err, size_t errlen)
{
    for (int i = d->node[obj].first; i >= 0; i = d->node[i].next) {
        const char *k = jt_key(d, i);
        bool ok = false;
        for (const char *const *a = allowed; *a; a++) {
            if (k && !strcmp(k, *a)) { ok = true; break; }
        }
        if (!ok) {
            char buf[96];
            snprintf(buf, sizeof(buf), "unknown field '%s'", k ? k : "?");
            return fail(err, errlen, owner, buf);
        }
    }
    return 0;
}

static int want_obj(const jt_doc_t *d, int node, const char *field, char *err, size_t errlen)
{
    if (jt_type(d, node) != JT_OBJ) return fail(err, errlen, field, "expected an object");
    return 0;
}

static int want_num(const jt_doc_t *d, int node, const char *field,
                    double lo, double hi, double *out, char *err, size_t errlen)
{
    if (jt_type(d, node) != JT_NUM) return fail(err, errlen, field, "expected a number");
    double v = jt_num(d, node);
    if (v < lo || v > hi) return fail(err, errlen, field, "out of range");
    *out = v;
    return 0;
}

static int want_str(const jt_doc_t *d, int node, const char *field, size_t maxlen,
                    const char **out, char *err, size_t errlen)
{
    const char *s = jt_str(d, node);
    if (!s) return fail(err, errlen, field, "expected a string");
    if (strlen(s) >= maxlen) return fail(err, errlen, field, "too long");
    *out = s;
    return 0;
}

/* ---- parser ------------------------------------------------------------- */

static const char *const k_top_fields[] = {
    "schema", "id", "name", "author", "description", "game", "mouse",
    "keys", "modifiers", "mouse_buttons", "vehicle", "movement", "tags", NULL
};
static const char *const k_mouse_fields[] = {
    "sensitivity", "ads_multiplier", "curve", "deadzone", "max_step",
    "y_ratio", "smoothing", "invert_y", NULL
};
static const char *const k_game_fields[] = { "title_id", "name", "versions", NULL };
static const char *const k_key_fields[] = { "key", "button", "note", NULL };
static const char *const k_mod_fields[] = { "shift", "ctrl", "alt", NULL };
static const char *const k_mb_fields[] = { "pad", "analog", NULL };
static const char *const k_vehicle_fields[] = {
    "throttle", "brake", "steer_left", "steer_right", NULL
};
static const char *const k_movement_fields[] = { "up", "down", "left", "right", NULL };
static const char *const k_mb_names[BINDING_MOUSE_BUTTONS] = {
    "left", "right", "middle", "side1", "side2"
};
static const char *const k_mb_field_names[] = {
    "left", "right", "middle", "side1", "side2", NULL
};

static int binding_parse_doc(const char *text, binding_t *out, char *err,
                             size_t errlen, jt_doc_t *doc)
{
    if (!text || !out) return -1;
    if (err && errlen) err[0] = '\0';

    if (jt_parse(doc, text) != 0)
        return fail(err, errlen, "json", doc->error ? doc->error : "parse error");

    int root = doc->root;
    if (want_obj(doc, root, "profile", err, errlen) != 0) return -1;
    if (check_keys(doc, root, k_top_fields, "profile", err, errlen) != 0) return -1;

    binding_defaults(out);

    /* schema */
    int n = jt_get(doc, root, "schema");
    if (n < 0) return fail(err, errlen, "schema", "missing");
    if (jt_type(doc, n) != JT_NUM || (int)jt_num(doc, n) != 1)
        return fail(err, errlen, "schema", "must be 1");

    /* id */
    n = jt_get(doc, root, "id");
    if (n < 0) return fail(err, errlen, "id", "missing");
    const char *s = NULL;
    if (want_str(doc, n, "id", sizeof(out->id), &s, err, errlen) != 0) return -1;
    if (!binding_id_valid(s)) return fail(err, errlen, "id", "invalid format");
    snprintf(out->id, sizeof(out->id), "%s", s);

    /* name */
    n = jt_get(doc, root, "name");
    if (n < 0) return fail(err, errlen, "name", "missing");
    if (want_str(doc, n, "name", sizeof(out->name), &s, err, errlen) != 0) return -1;
    snprintf(out->name, sizeof(out->name), "%s", s);

    n = jt_get(doc, root, "author");
    if (n >= 0) {
        if (want_str(doc, n, "author", sizeof(out->author), &s, err, errlen) != 0) return -1;
        snprintf(out->author, sizeof(out->author), "%s", s);
    }

    n = jt_get(doc, root, "description");
    if (n >= 0) {
        const char *d = NULL;
        if (want_str(doc, n, "description", 400, &d, err, errlen) != 0) return -1;
    }

    n = jt_get(doc, root, "tags");
    if (n >= 0) {
        if (jt_type(doc, n) != JT_ARR) return fail(err, errlen, "tags", "expected an array");
        if (jt_len(doc, n) > 8) return fail(err, errlen, "tags", "too many tags (max 8)");
        for (size_t i = 0; i < jt_len(doc, n); i++) {
            const char *t = NULL;
            if (want_str(doc, jt_at(doc, n, i), "tags[]", 25, &t, err, errlen) != 0) return -1;
        }
    }

    /* game.title_id */
    n = jt_get(doc, root, "game");
    if (n >= 0) {
        if (want_obj(doc, n, "game", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_game_fields, "game", err, errlen) != 0) return -1;
        int t = jt_get(doc, n, "title_id");
        if (t >= 0) {
            if (want_str(doc, t, "game.title_id", sizeof(out->title_id), &s, err, errlen) != 0)
                return -1;
            if (!(s[0] == '*' && s[1] == '\0')) {
                size_t len = strlen(s);
                if (len < 4 || len > 16) return fail(err, errlen, "game.title_id", "invalid format");
                for (size_t i = 0; i < len; i++)
                    if (!isalnum((unsigned char)s[i]))
                        return fail(err, errlen, "game.title_id", "invalid format");
            }
            snprintf(out->title_id, sizeof(out->title_id), "%s", s);
            out->has_title = true;
        }

        int gname = jt_get(doc, n, "name");
        if (gname >= 0) {
            const char *gn = NULL;
            if (want_str(doc, gname, "game.name", 121, &gn, err, errlen) != 0) return -1;
        }
        int versions = jt_get(doc, n, "versions");
        if (versions >= 0) {
            if (jt_type(doc, versions) != JT_ARR)
                return fail(err, errlen, "game.versions", "expected an array");
            if (jt_len(doc, versions) > 16)
                return fail(err, errlen, "game.versions", "too many entries");
            for (size_t vi = 0; vi < jt_len(doc, versions); vi++) {
                const char *v = NULL;
                if (want_str(doc, jt_at(doc, versions, vi), "game.versions[]", 33,
                             &v, err, errlen) != 0)
                    return -1;
            }
        }
    }

    /* mouse */
    n = jt_get(doc, root, "mouse");
    if (n >= 0) {
        if (want_obj(doc, n, "mouse", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_mouse_fields, "mouse", err, errlen) != 0) return -1;
        double v;
        int f;
        if ((f = jt_get(doc, n, "sensitivity")) >= 0) {
            if (want_num(doc, f, "mouse.sensitivity", 0.1, 10, &v, err, errlen)) return -1;
            out->mouse.sensitivity = (float)v;
        }
        if ((f = jt_get(doc, n, "ads_multiplier")) >= 0) {
            if (want_num(doc, f, "mouse.ads_multiplier", 0.1, 1, &v, err, errlen)) return -1;
            out->mouse.ads_multiplier = (float)v;
        }
        if ((f = jt_get(doc, n, "curve")) >= 0) {
            if (want_num(doc, f, "mouse.curve", 1, 3, &v, err, errlen)) return -1;
            out->mouse.curve = (float)v;
        }
        if ((f = jt_get(doc, n, "deadzone")) >= 0) {
            if (want_num(doc, f, "mouse.deadzone", 0, 8, &v, err, errlen)) return -1;
            out->mouse.deadzone_counts = (float)v;
        }
        if ((f = jt_get(doc, n, "max_step")) >= 0) {
            if (want_num(doc, f, "mouse.max_step", 1, 127, &v, err, errlen)) return -1;
            out->mouse.max_step = (float)v;
        }
        if ((f = jt_get(doc, n, "y_ratio")) >= 0) {
            if (want_num(doc, f, "mouse.y_ratio", 20, 300, &v, err, errlen)) return -1;
            out->mouse.y_ratio = (float)v;
        }
        if ((f = jt_get(doc, n, "smoothing")) >= 0) {
            if (want_num(doc, f, "mouse.smoothing", 0, 1, &v, err, errlen)) return -1;
            out->mouse.smoothing = (float)v;
        }
        if ((f = jt_get(doc, n, "invert_y")) >= 0) {
            if (jt_type(doc, f) != JT_BOOL)
                return fail(err, errlen, "mouse.invert_y", "expected a boolean");
            out->mouse.invert_y = jt_bool(doc, f);
        }
        out->has_mouse = true;
    }

    /* keys */
    n = jt_get(doc, root, "keys");
    if (n < 0) return fail(err, errlen, "keys", "missing");
    if (jt_type(doc, n) != JT_ARR) return fail(err, errlen, "keys", "expected an array");
    if (jt_len(doc, n) > BINDING_MAX_KEYS)
        return fail(err, errlen, "keys", "too many entries (max 32)");

    out->key_count = 0;
    for (size_t i = 0; i < jt_len(doc, n); i++) {
        int item = jt_at(doc, n, i);
        if (item < 0) return fail(err, errlen, "keys", "invalid entry");
        if (want_obj(doc, item, "keys[]", err, errlen) != 0) return -1;
        if (check_keys(doc, item, k_key_fields, "keys[]", err, errlen) != 0) return -1;

        int k = jt_get(doc, item, "key");
        int b = jt_get(doc, item, "button");
        if (k < 0 || b < 0) return fail(err, errlen, "keys[]", "key and button are required");

        const char *ks = NULL, *bs = NULL;
        if (want_str(doc, k, "keys[].key", 32, &ks, err, errlen) != 0) return -1;
        if (want_str(doc, b, "keys[].button", 32, &bs, err, errlen) != 0) return -1;

        int usage = binding_key_usage(ks);
        if (usage < 0) return fail(err, errlen, "keys[].key", "unknown HID usage");
        uint32_t mask = binding_button_mask(bs);
        if (!mask) return fail(err, errlen, "keys[].button", "unknown button");

        for (size_t kx = 0; kx < out->key_count; kx++) {
            if (out->keys[kx].usage == (uint8_t)usage)
                return fail(err, errlen, "keys[].key", "duplicate HID usage");
        }

        int note = jt_get(doc, item, "note");
        if (note >= 0) {
            const char *nt = NULL;
            if (want_str(doc, note, "keys[].note", 81, &nt, err, errlen) != 0) return -1;
        }

        out->keys[out->key_count].usage = (uint8_t)usage;
        out->keys[out->key_count].button = mask;
        out->key_count++;
    }

    /* modifiers */
    n = jt_get(doc, root, "modifiers");
    if (n >= 0) {
        if (want_obj(doc, n, "modifiers", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_mod_fields, "modifiers", err, errlen) != 0) return -1;
        int m;
        const char *ms = NULL;
        if ((m = jt_get(doc, n, "shift")) >= 0) {
            if (want_str(doc, m, "modifiers.shift", 32, &ms, err, errlen)) return -1;
            out->mod_shift = binding_button_mask(ms);
            if (!out->mod_shift) return fail(err, errlen, "modifiers.shift", "unknown button");
        }
        if ((m = jt_get(doc, n, "ctrl")) >= 0) {
            if (want_str(doc, m, "modifiers.ctrl", 32, &ms, err, errlen)) return -1;
            out->mod_ctrl = binding_button_mask(ms);
            if (!out->mod_ctrl) return fail(err, errlen, "modifiers.ctrl", "unknown button");
        }
        if ((m = jt_get(doc, n, "alt")) >= 0) {
            if (want_str(doc, m, "modifiers.alt", 32, &ms, err, errlen)) return -1;
            out->mod_alt = binding_button_mask(ms);
            if (!out->mod_alt) return fail(err, errlen, "modifiers.alt", "unknown button");
        }
    }

    /* mouse_buttons */
    n = jt_get(doc, root, "mouse_buttons");
    if (n >= 0) {
        if (want_obj(doc, n, "mouse_buttons", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_mb_field_names, "mouse_buttons", err, errlen) != 0) return -1;

        for (int i = 0; i < BINDING_MOUSE_BUTTONS; i++) {
            int m = jt_get(doc, n, k_mb_names[i]);
            if (m < 0) continue;

            char field[48];
            snprintf(field, sizeof(field), "mouse_buttons.%s", k_mb_names[i]);
            if (want_obj(doc, m, field, err, errlen) != 0) return -1;
            if (check_keys(doc, m, k_mb_fields, field, err, errlen) != 0) return -1;

            int p = jt_get(doc, m, "pad");
            if (p < 0) return fail(err, errlen, field, "pad is required");
            const char *ps = NULL;
            if (want_str(doc, p, "pad", 32, &ps, err, errlen) != 0) return -1;
            uint32_t mask = binding_button_mask(ps);
            if (!mask) return fail(err, errlen, field, "unknown pad button");

            uint8_t analog = 0;
            int a = jt_get(doc, m, "analog");
            if (a >= 0) {
                double v;
                char af[64];
                snprintf(af, sizeof(af), "%s.analog", field);
                if (want_num(doc, a, af, 0, 255, &v, err, errlen) != 0) return -1;
                analog = (uint8_t)v;
            }
            out->mb[i].pad = mask;
            out->mb[i].analog = analog;
        }
    }

    /* movement keys (on-foot left stick) */
    n = jt_get(doc, root, "movement");
    if (n >= 0) {
        if (want_obj(doc, n, "movement", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_movement_fields, "movement", err, errlen) != 0) return -1;
        static const char *const names[4] = { "up", "down", "left", "right" };
        uint8_t *dst[4] = { &out->movement.up, &out->movement.down,
                            &out->movement.left, &out->movement.right };
        for (int i = 0; i < 4; i++) {
            int f = jt_get(doc, n, names[i]);
            if (f < 0) continue;
            char field[40];
            snprintf(field, sizeof(field), "movement.%s", names[i]);
            const char *v = NULL;
            if (want_str(doc, f, field, 32, &v, err, errlen) != 0) return -1;
            int usage = binding_key_usage(v);
            if (usage < 0) return fail(err, errlen, field, "unknown HID usage");
            *dst[i] = (uint8_t)usage;
        }
    }

    /* vehicle */
    n = jt_get(doc, root, "vehicle");
    if (n >= 0) {
        if (want_obj(doc, n, "vehicle", err, errlen) != 0) return -1;
        if (check_keys(doc, n, k_vehicle_fields, "vehicle", err, errlen) != 0) return -1;
        static const char *const names[4] = { "throttle", "brake", "steer_left", "steer_right" };
        uint8_t *dst[4] = { &out->vehicle.throttle, &out->vehicle.brake,
                            &out->vehicle.steer_left, &out->vehicle.steer_right };
        for (int i = 0; i < 4; i++) {
            int f = jt_get(doc, n, names[i]);
            if (f < 0) continue;
            char field[48];
            snprintf(field, sizeof(field), "vehicle.%s", names[i]);
            const char *v = NULL;
            if (want_str(doc, f, field, 32, &v, err, errlen) != 0) return -1;
            int usage = binding_key_usage(v);
            if (usage < 0) return fail(err, errlen, field, "unknown HID usage");
            *dst[i] = (uint8_t)usage;
        }
    }

    return 0;
}

/* Parses on the heap: the jt_doc_t arena is ~32 KB and the payload threads have
 * small stacks (the HTTP handler overflowed one on hardware). */
int binding_parse(const char *text, binding_t *out, char *err, size_t errlen)
{
    if (!text || !out) return -1;
    jt_doc_t *doc = malloc(sizeof(*doc));
    if (!doc) return fail(err, errlen, "json", "out of memory");
    int rc = binding_parse_doc(text, out, err, errlen, doc);
    free(doc);
    return rc;
}

/* ---- file store --------------------------------------------------------- */

static char *read_text(const char *path, char *err, size_t errlen)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        int e = errno;
        snprintf(err, errlen, "open: %s", strerror(e));
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); snprintf(err, errlen, "seek failed"); return NULL; }
    long n = ftell(fp);
    rewind(fp);
    if (n < 0 || n > BINDING_FILE_MAX) {
        fclose(fp);
        snprintf(err, errlen, "file too large");
        return NULL;
    }
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(fp); snprintf(err, errlen, "out of memory"); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    fclose(fp);
    buf[got] = '\0';
    return buf;
}

int binding_load_file(const char *path, binding_t *out, char *err, size_t errlen)
{
    if (!path) return -1;
    char local[128];
    char *text = read_text(path, local, sizeof(local));
    if (!text) {
        if (err && errlen) snprintf(err, errlen, "%s", local);
        return -1;
    }
    int rc = binding_parse(text, out, err, errlen);
    free(text);
    return rc;
}

static int meta_cmp(const void *a, const void *b)
{
    const binding_meta_t *x = a, *y = b;
    return strcmp(x->id, y->id);
}

int binding_list(const char *dir, binding_meta_t *out, size_t max)
{
    if (!dir || !out || max == 0) return 0;

    DIR *d = opendir(dir);
    if (!d) return 0;

    size_t n = 0;
    struct dirent *e;
    while (n < max && (e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len < 6 || strcmp(e->d_name + len - 5, ".json") != 0) continue;

        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);

        binding_t b;
        char err[96];
        if (binding_load_file(path, &b, err, sizeof(err)) != 0) continue;

        /* The file name must match the id, otherwise the store is ambiguous. */
        char expected[128];
        snprintf(expected, sizeof(expected), "%s.json", b.id);
        if (strcmp(expected, e->d_name) != 0) continue;

        snprintf(out[n].id, sizeof(out[n].id), "%s", b.id);
        snprintf(out[n].name, sizeof(out[n].name), "%s", b.name);
        snprintf(out[n].title_id, sizeof(out[n].title_id), "%s", b.title_id);
        out[n].size = (unsigned)strlen(e->d_name);   /* replaced below */
        struct stat st;
        if (stat(path, &st) == 0) out[n].size = (unsigned)st.st_size;
        n++;
    }
    closedir(d);

    if (n > 1) qsort(out, n, sizeof(out[0]), meta_cmp);
    return (int)n;
}

int binding_find_for_title(const char *dir, const char *title_id, binding_t *out,
                           char *err, size_t errlen)
{
    if (!dir || !title_id || !*title_id || !out) return -1;

    binding_meta_t list[BINDING_META_MAX];
    int n = binding_list(dir, list, BINDING_META_MAX);
    for (int i = 0; i < n; i++) {
        if (strcmp(list[i].title_id, title_id) != 0) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s.json", dir, list[i].id);
        if (binding_load_file(path, out, err, errlen) == 0) return 0;
    }
    if (err && errlen) snprintf(err, errlen, "no profile for %s", title_id);
    return -1;
}

int binding_select_for_title(const char *dir, const char *title_id, binding_t *out,
                             char *path, size_t path_len, char *err, size_t errlen)
{
    if (!dir || !title_id || !*title_id || !out) return -1;

    char bp[512];
    snprintf(bp, sizeof(bp), "%s/%s.json", dir, title_id);
    if (binding_load_file(bp, out, err, errlen) == 0) {
        if (path && path_len) snprintf(path, path_len, "%s", bp);
        return 0;
    }
    if (binding_find_for_title(dir, title_id, out, err, errlen) == 0) {
        if (path && path_len) snprintf(path, path_len, "%s/%s.json", dir, out->id);
        return 0;
    }
    return -1;
}

int binding_save(const char *dir, const binding_t *b, const char *json,
                 char *err, size_t errlen)
{
    if (!dir || !b || !json) return -1;
    if (!binding_id_valid(b->id)) {
        if (err && errlen) snprintf(err, errlen, "invalid id");
        return -1;
    }

    if (mkdir(dir, 0777) != 0 && errno != EEXIST) {
        if (err && errlen) snprintf(err, errlen, "mkdir: %s", strerror(errno));
        return -1;
    }

    char path[512], tmp[520];
    snprintf(path, sizeof(path), "%s/%s.json", dir, b->id);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    FILE *fp = fopen(tmp, "wb");
    if (!fp) {
        if (err && errlen) snprintf(err, errlen, "write: %s", strerror(errno));
        return -1;
    }
    size_t len = strlen(json);
    if (fwrite(json, 1, len, fp) != len || fflush(fp) != 0) {
        fclose(fp);
        unlink(tmp);
        if (err && errlen) snprintf(err, errlen, "write failed");
        return -1;
    }
    fclose(fp);

    if (rename(tmp, path) != 0) {
        unlink(tmp);
        if (err && errlen) snprintf(err, errlen, "rename: %s", strerror(errno));
        return -1;
    }
    return 0;
}

int binding_remove(const char *dir, const char *id)
{
    if (!dir || !binding_id_valid(id)) return -1;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.json", dir, id);
    return unlink(path) == 0 ? 0 : -1;
}
