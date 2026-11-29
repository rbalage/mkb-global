/*
 * json.h — flat JSON object parser (strings, numbers, booleans)
 *
 * Deliberately small: the config API only accepts a single-level object of
 * primitive values. Nested objects/arrays are rejected.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_JSON_H
#define MKB_JSON_H

#include <stdbool.h>
#include <stddef.h>

#define JSON_MAX_FIELDS 32
#define JSON_KEY_LEN    64
#define JSON_STR_LEN    128

typedef enum { JSON_NUM, JSON_STR, JSON_BOOL } json_type_t;

typedef struct {
    char        key[JSON_KEY_LEN];
    json_type_t type;
    double      num;
    bool        boolean;
    char        str[JSON_STR_LEN];
} json_field_t;

/* Returns the number of fields, or -errno on malformed input. */
int json_parse_flat(const char *text, json_field_t *out, size_t max_fields);

#endif /* MKB_JSON_H */
