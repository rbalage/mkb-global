/*
 * config.h — minimal INI reader with profiles and change detection
 * License: GPL-3.0-or-later
 */
#ifndef MKB_CONFIG_H
#define MKB_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#define CFG_MAX_SECTIONS 8
#define CFG_MAX_KEYS     32
#define CFG_NAME_LEN     48

typedef struct {
    char key[CFG_NAME_LEN];
    char value[CFG_NAME_LEN];
} cfg_kv_t;

typedef struct {
    char     name[CFG_NAME_LEN];
    cfg_kv_t items[CFG_MAX_KEYS];
    int      count;
} cfg_section_t;

typedef struct {
    cfg_section_t sections[CFG_MAX_SECTIONS];
    int           count;
    bool          loaded;
    long long     mtime;   /* last loaded modification time */
    long long     size;    /* last loaded size (same-second edits) */
    uint32_t      hash;    /* FNV-1a of the file contents */
} cfg_t;

/* Loads <path>; returns 0 on success. Missing file is an error. */
int cfg_load(cfg_t *cfg, const char *path);

/* Reloads only if the file changed since the last load.
 * Returns true when a reload happened. */
bool cfg_reload_if_changed(cfg_t *cfg, const char *path);

/* Sets or adds a key; returns 0 on success, -1 if there is no room. */
int cfg_set(cfg_t *cfg, const char *section, const char *key, const char *value);

/* Writes all sections/keys back to <path>. Comments are not preserved. */
int cfg_save(const cfg_t *cfg, const char *path);

/* Section "profile:<title_id>" or NULL. */
const cfg_section_t *cfg_profile(const cfg_t *cfg, const char *title_id);

const char *cfg_str(const cfg_t *cfg, const char *section, const char *key, const char *fallback);
const char *cfg_section_str(const cfg_section_t *s, const char *key, const char *fallback);
float       cfg_float(const cfg_t *cfg, const char *section, const char *key, float fallback);
float       cfg_section_float(const cfg_section_t *s, const char *key, float fallback);
int         cfg_int(const cfg_t *cfg, const char *section, const char *key, int fallback);
bool        cfg_bool(const cfg_t *cfg, const char *section, const char *key, bool fallback);

#endif /* MKB_CONFIG_H */
