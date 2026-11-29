/*
 * config.c — minimal INI reader
 * License: GPL-3.0-or-later
 */
#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = '\0';
    return s;
}

static cfg_section_t *find_section(cfg_t *cfg, const char *name, bool create)
{
    for (int i = 0; i < cfg->count; i++)
        if (strcmp(cfg->sections[i].name, name) == 0)
            return &cfg->sections[i];

    if (!create || cfg->count >= CFG_MAX_SECTIONS) return NULL;

    cfg_section_t *s = &cfg->sections[cfg->count++];
    memset(s, 0, sizeof(*s));
    snprintf(s->name, sizeof(s->name), "%s", name);
    return s;
}

int cfg_load(cfg_t *cfg, const char *path)
{
    memset(cfg, 0, sizeof(*cfg));

    FILE *fp = fopen(path, "r");
    if (!fp) return -1;

    char line[256];
    cfg_section_t *cur = NULL;

    while (fgets(line, sizeof(line), fp)) {
        char *s = trim(line);
        if (*s == '\0' || *s == '#' || *s == ';') continue;

        if (*s == '[') {
            char *close = strchr(s, ']');
            if (!close) continue;
            *close = '\0';
            cur = find_section(cfg, trim(s + 1), true);
            continue;
        }

        char *eq = strchr(s, '=');
        if (!eq || !cur) continue;
        *eq = '\0';

        char *key = trim(s);
        char *val = trim(eq + 1);
        if (*key == '\0' || cur->count >= CFG_MAX_KEYS) continue;

        cfg_kv_t *kv = &cur->items[cur->count++];
        snprintf(kv->key, sizeof(kv->key), "%s", key);
        snprintf(kv->value, sizeof(kv->value), "%s", val);
    }

    fclose(fp);
    cfg->loaded = true;
    return 0;
}

void cfg_free(void) { /* storage is inline; kept for symmetry */ }

const char *cfg_str(const cfg_t *cfg, const char *section, const char *key, const char *fallback)
{
    for (int i = 0; i < cfg->count; i++) {
        if (strcmp(cfg->sections[i].name, section) != 0) continue;
        for (int k = 0; k < cfg->sections[i].count; k++) {
            if (strcmp(cfg->sections[i].items[k].key, key) == 0)
                return cfg->sections[i].items[k].value;
        }
    }
    return fallback;
}

float cfg_float(const cfg_t *cfg, const char *section, const char *key, float fallback)
{
    const char *v = cfg_str(cfg, section, key, NULL);
    if (!v) return fallback;
    char *end = NULL;
    float f = strtof(v, &end);
    return (end && *end == '\0') ? f : fallback;
}

int cfg_int(const cfg_t *cfg, const char *section, const char *key, int fallback)
{
    const char *v = cfg_str(cfg, section, key, NULL);
    if (!v) return fallback;
    char *end = NULL;
    long n = strtol(v, &end, 0);
    return (end && *end == '\0') ? (int)n : fallback;
}

bool cfg_bool(const cfg_t *cfg, const char *section, const char *key, bool fallback)
{
    const char *v = cfg_str(cfg, section, key, NULL);
    if (!v) return fallback;
    if (!strcmp(v, "1") || !strcasecmp(v, "true") || !strcasecmp(v, "yes") || !strcasecmp(v, "on"))
        return true;
    if (!strcmp(v, "0") || !strcasecmp(v, "false") || !strcasecmp(v, "no") || !strcasecmp(v, "off"))
        return false;
    return fallback;
}
