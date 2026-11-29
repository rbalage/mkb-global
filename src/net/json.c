/*
 * json.c — flat JSON object parser (see json.h)
 * License: GPL-3.0-or-later
 */
#include "json.h"

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

static const char *skip_ws(const char *p)
{
    while (*p && isspace((unsigned char)*p)) p++;
    return p;
}

static int parse_string(const char **pp, char *out, size_t cap)
{
    const char *p = *pp;
    if (*p != '"') return -EINVAL;
    p++;

    size_t o = 0;
    while (*p && *p != '"') {
        char c = *p++;
        if (c == '\\') {
            char e = *p++;
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case '"': c = '"'; break;
            case '\\': c = '\\'; break;
            case '/': c = '/'; break;
            default: return -EINVAL;
            }
        }
        if (o + 1 >= cap) return -ENOSPC;
        out[o++] = c;
    }
    if (*p != '"') return -EINVAL;
    out[o] = '\0';
    *pp = p + 1;
    return 0;
}

int json_parse_flat(const char *text, json_field_t *out, size_t max_fields)
{
    if (!text || !out) return -EINVAL;

    const char *p = skip_ws(text);
    if (*p != '{') return -EINVAL;
    p++;

    size_t count = 0;
    p = skip_ws(p);
    if (*p == '}') {
        p = skip_ws(p + 1);
        return *p == '\0' ? 0 : -EINVAL;
    }

    for (;;) {
        if (count >= max_fields) return -ENOSPC;

        json_field_t *f = &out[count];
        memset(f, 0, sizeof(*f));

        int rc = parse_string(&p, f->key, sizeof(f->key));
        if (rc != 0) return rc;

        p = skip_ws(p);
        if (*p != ':') return -EINVAL;
        p = skip_ws(p + 1);

        if (*p == '"') {
            f->type = JSON_STR;
            rc = parse_string(&p, f->str, sizeof(f->str));
            if (rc != 0) return rc;
        } else if (!strncmp(p, "true", 4)) {
            f->type = JSON_BOOL;
            f->boolean = true;
            p += 4;
        } else if (!strncmp(p, "false", 5)) {
            f->type = JSON_BOOL;
            f->boolean = false;
            p += 5;
        } else {
            char *end = NULL;
            double v = strtod(p, &end);
            if (end == p || v != v || v > DBL_MAX || v < -DBL_MAX) return -EINVAL;
            f->type = JSON_NUM;
            f->num = v;
            p = end;
        }

        count++;
        p = skip_ws(p);
        if (*p == ',') { p = skip_ws(p + 1); continue; }
        if (*p == '}') break;
        return -EINVAL;
    }

    p = skip_ws(p + 1);
    if (*p != '\0') return -EINVAL;   /* trailing garbage */
    return (int)count;
}
