/*
 * test_json.c — flat JSON parser
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>

#include "net/json.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int test_strict(void)
{
    json_field_t f[JSON_MAX_FIELDS];
    CHECK(json_parse_flat("{\"a\":1} trailing", f, 8) != 0);
    CHECK(json_parse_flat("{} trailing", f, 8) != 0);
    CHECK(json_parse_flat("{\"a\":nan}", f, 8) != 0);
    CHECK(json_parse_flat("{\"a\":inf}", f, 8) != 0);
    CHECK(json_parse_flat("{\"a\":-inf}", f, 8) != 0);
    CHECK(json_parse_flat("{\"a\":1,\"b\":2}", f, 8) == 2);
    return 0;
}

int main(void)
{
    json_field_t f[JSON_MAX_FIELDS];

    int n = json_parse_flat("{\"a\":1.5,\"b\":true,\"c\":\"x\\\\y\",\"d\":-2}", f, JSON_MAX_FIELDS);
    CHECK(n == 4);
    CHECK(!strcmp(f[0].key, "a") && f[0].type == JSON_NUM && f[0].num == 1.5);
    CHECK(!strcmp(f[1].key, "b") && f[1].type == JSON_BOOL && f[1].boolean);
    CHECK(!strcmp(f[2].key, "c") && f[2].type == JSON_STR && !strcmp(f[2].str, "x\\y"));
    CHECK(f[3].type == JSON_NUM && f[3].num == -2);

    CHECK(json_parse_flat("{}", f, JSON_MAX_FIELDS) == 0);
    CHECK(json_parse_flat("{\"a\":}", f, JSON_MAX_FIELDS) < 0);
    CHECK(json_parse_flat("[1,2]", f, JSON_MAX_FIELDS) < 0);
    CHECK(json_parse_flat("{\"a\":1,}", f, JSON_MAX_FIELDS) < 0);

    if (test_strict()) return 1;
    printf("test_json: OK\n");
    return 0;
}
