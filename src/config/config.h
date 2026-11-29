/*
 * config.h — minimal INI reader with profiles
 * License: GPL-3.0-or-later
 */
#ifndef MKB_CONFIG_H
#define MKB_CONFIG_H

#include <stdbool.h>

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
} cfg_t;

/* Loads <path>; returns 0 on success. Missing file is an error. */
int cfg_load(cfg_t *cfg, const char *path);
void cfg_free(void);

const char *cfg_str(const cfg_t *cfg, const char *section, const char *key, const char *fallback);
float       cfg_float(const cfg_t *cfg, const char *section, const char *key, float fallback);
int         cfg_int(const cfg_t *cfg, const char *section, const char *key, int fallback);
bool        cfg_bool(const cfg_t *cfg, const char *section, const char *key, bool fallback);

#endif /* MKB_CONFIG_H */
