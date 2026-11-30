/*
 * bindings.h — JSON binding profiles (schema 1)
 *
 * A binding is data, never code: it maps HID usages to pad buttons and sets
 * the mouse/analog parameters. Parsing is bounded and validated here so the
 * network layer and the editor share one source of truth.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_BINDINGS_H
#define MKB_BINDINGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mapping/mapping.h"

#define BINDING_ID_MAX   64
#define BINDING_NAME_MAX 80
#define BINDING_MAX_KEYS 32
#define BINDING_MOUSE_BUTTONS 5   /* left, right, middle, side1, side2 */

typedef struct {
    char id[BINDING_ID_MAX];
    char name[BINDING_NAME_MAX];
    char author[BINDING_NAME_MAX];
    char title_id[24];
    bool has_title;

    mouse_cfg_t mouse;
    bool        has_mouse;

    key_bind_t keys[BINDING_MAX_KEYS];
    size_t     key_count;

    uint32_t mod_shift;
    uint32_t mod_ctrl;
    uint32_t mod_alt;

    struct { uint32_t pad; uint8_t analog; } mb[BINDING_MOUSE_BUTTONS];

    struct { uint8_t throttle, brake, steer_left, steer_right; } vehicle;

    /* On-foot left stick (physical HID usages). Defaults: W/S/A/D. */
    struct { uint8_t up, down, left, right; } movement;
} binding_t;

/* Built-in layout (identical to bindings/ps5-default.json). */
void binding_defaults(binding_t *b);

/* Parses and validates a profile JSON. Returns 0, or -1 with `err` filled. */
int binding_parse(const char *text, binding_t *out, char *err, size_t errlen);

#define BINDING_META_MAX 64

typedef struct {
    char     id[BINDING_ID_MAX];
    char     name[BINDING_NAME_MAX];
    char     title_id[24];
    unsigned size;
} binding_meta_t;

/* File store (directory of <id>.json files). */
int binding_load_file(const char *path, binding_t *out, char *err, size_t errlen);
int binding_list(const char *dir, binding_meta_t *out, size_t max);
/* Finds the first profile whose game.title_id matches. */
int binding_find_for_title(const char *dir, const char *title_id, binding_t *out,
                           char *err, size_t errlen);

/* Auto-selection: <dir>/<title_id>.json first, then any profile whose
 * game.title_id matches. On success `path` receives the file actually loaded. */
int binding_select_for_title(const char *dir, const char *title_id, binding_t *out,
                             char *path, size_t path_len, char *err, size_t errlen);
int binding_save(const char *dir, const binding_t *b, const char *json,
                 char *err, size_t errlen);
int binding_remove(const char *dir, const char *id);

/* True when `id` is a valid profile id (lowercase, 2..63 chars). */
bool binding_id_valid(const char *id);

const key_bind_t *binding_builtin_keys(size_t *count);

/* Name <-> HID usage; -1 / NULL when unknown. Accepts "space", "a", "0x2C". */
int         binding_key_usage(const char *name);
const char *binding_key_name(uint8_t usage);

/* Name <-> PAD_BUTTON_* bit; 0 / NULL when unknown. */
uint32_t    binding_button_mask(const char *name);
const char *binding_button_name(uint32_t mask);

#endif /* MKB_BINDINGS_H */
