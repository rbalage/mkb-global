/*
 * config.c — minimal INI reader with change detection
 * License: GPL-3.0-or-later
 */
#include "config.h"

#include <ctype.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = '\0';
    return s;
}

typedef struct { long long mtime; long long size; uint32_t hash; bool ok; } file_sig_t;

/* mtime has one-second resolution on some filesystems; a content hash makes
 * same-size edits within the same second detectable. */
static uint32_t hash_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    uint32_t h = 2166136261u;
    unsigned char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
        for (size_t i = 0; i < n; i++) { h ^= buf[i]; h *= 16777619u; }
    fclose(fp);
    return h;
}

static file_sig_t file_sig(const char *path)
{
    file_sig_t sig = { -1, -1, 0, false };
    struct stat st;
    if (stat(path, &st) == 0) {
        sig.mtime = (long long)st.st_mtime;
        sig.size = (long long)st.st_size;
        sig.hash = hash_file(path);
        sig.ok = true;
    }
    return sig;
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
    file_sig_t sig = file_sig(path);
    cfg->mtime = sig.mtime;
    cfg->size = sig.size;
    cfg->hash = sig.hash;
    return 0;
}

bool cfg_reload_if_changed(cfg_t *cfg, const char *path)
{
    file_sig_t now = file_sig(path);
    if (!now.ok) return false;
    if (cfg->loaded && now.mtime == cfg->mtime && now.size == cfg->size &&
        now.hash == cfg->hash)
        return false;
    return cfg_load(cfg, path) == 0;
}

int cfg_set(cfg_t *cfg, const char *section, const char *key, const char *value)
{
    if (!cfg || !section || !key || !value) return -1;

    cfg_section_t *s = find_section(cfg, section, true);
    if (!s) return -1;

    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->items[i].key, key) == 0) {
            snprintf(s->items[i].value, sizeof(s->items[i].value), "%s", value);
            return 0;
        }
    }
    if (s->count >= CFG_MAX_KEYS) return -1;

    cfg_kv_t *kv = &s->items[s->count++];
    snprintf(kv->key, sizeof(kv->key), "%s", key);
    snprintf(kv->value, sizeof(kv->value), "%s", value);
    return 0;
}

int cfg_save(const cfg_t *cfg, const char *path)
{
    if (!cfg || !path) return -1;

    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    FILE *fp = fopen(tmp, "w");
    if (!fp) return -1;

    for (int i = 0; i < cfg->count; i++) {
        const cfg_section_t *s = &cfg->sections[i];
        fprintf(fp, "[%s]\n", s->name);
        for (int k = 0; k < s->count; k++)
            fprintf(fp, "%s = %s\n", s->items[k].key, s->items[k].value);
        fputc('\n', fp);
    }
    fflush(fp);
    fsync(fileno(fp));
    fclose(fp);

    if (rename(tmp, path) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}

const cfg_section_t *cfg_profile(const cfg_t *cfg, const char *title_id)
{
    if (!cfg || !title_id || !*title_id) return NULL;

    char name[CFG_NAME_LEN];
    snprintf(name, sizeof(name), "profile:%s", title_id);

    for (int i = 0; i < cfg->count; i++)
        if (strcmp(cfg->sections[i].name, name) == 0)
            return &cfg->sections[i];
    return NULL;
}

const char *cfg_section_str(const cfg_section_t *s, const char *key, const char *fallback)
{
    if (!s) return fallback;
    for (int k = 0; k < s->count; k++)
        if (strcmp(s->items[k].key, key) == 0)
            return s->items[k].value;
    return fallback;
}

const char *cfg_str(const cfg_t *cfg, const char *section, const char *key, const char *fallback)
{
    for (int i = 0; i < cfg->count; i++) {
        if (strcmp(cfg->sections[i].name, section) != 0) continue;
        return cfg_section_str(&cfg->sections[i], key, fallback);
    }
    return fallback;
}

static float parse_float(const char *v, float fallback)
{
    if (!v) return fallback;
    char *end = NULL;
    float f = strtof(v, &end);
    return (end && *end == '\0' && f == f && f <= FLT_MAX && f >= -FLT_MAX) ? f : fallback;
}

float cfg_float(const cfg_t *cfg, const char *section, const char *key, float fallback)
{
    return parse_float(cfg_str(cfg, section, key, NULL), fallback);
}

float cfg_section_float(const cfg_section_t *s, const char *key, float fallback)
{
    return parse_float(cfg_section_str(s, key, NULL), fallback);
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
