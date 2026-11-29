/*
 * test_json_tree.c — nested JSON parser
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>

#include "common/json_tree.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int test_object(void)
{
    jt_doc_t d;
    CHECK(jt_parse(&d, "{\"a\":1,\"b\":\"two\",\"c\":true,\"d\":null}") == 0);

    int a = jt_get(&d, d.root, "a");
    CHECK(jt_type(&d, a) == JT_NUM);
    CHECK(jt_num(&d, a) == 1.0);

    int b = jt_get(&d, d.root, "b");
    CHECK(jt_type(&d, b) == JT_STR);
    CHECK(!strcmp(jt_str(&d, b), "two"));

    CHECK(jt_bool(&d, jt_get(&d, d.root, "c")) == true);
    CHECK(jt_type(&d, jt_get(&d, d.root, "d")) == JT_NULL);
    CHECK(jt_get(&d, d.root, "missing") == -1);
    return 0;
}

static int test_nested(void)
{
    jt_doc_t d;
    CHECK(jt_parse(&d,
        "{\"mouse\":{\"sensitivity\":3.5,\"invert_y\":false},"
        "\"keys\":[{\"key\":\"space\",\"button\":\"cross\"},"
        "{\"key\":\"e\",\"button\":\"square\"}],"
        "\"tags\":[\"a\",\"b\",\"c\"]}") == 0);

    int m = jt_get(&d, d.root, "mouse");
    CHECK(jt_type(&d, m) == JT_OBJ);
    CHECK(jt_num(&d, jt_get(&d, m, "sensitivity")) == 3.5);
    CHECK(jt_bool(&d, jt_get(&d, m, "invert_y")) == false);

    int keys = jt_get(&d, d.root, "keys");
    CHECK(jt_type(&d, keys) == JT_ARR);
    CHECK(jt_len(&d, keys) == 2);

    int k0 = jt_at(&d, keys, 0);
    CHECK(!strcmp(jt_str(&d, jt_get(&d, k0, "key")), "space"));
    CHECK(!strcmp(jt_str(&d, jt_get(&d, k0, "button")), "cross"));

    int k1 = jt_at(&d, keys, 1);
    CHECK(!strcmp(jt_str(&d, jt_get(&d, k1, "key")), "e"));
    CHECK(jt_at(&d, keys, 2) == -1);

    int tags = jt_get(&d, d.root, "tags");
    CHECK(jt_len(&d, tags) == 3);
    CHECK(!strcmp(jt_str(&d, jt_at(&d, tags, 2)), "c"));
    return 0;
}

static int test_escapes(void)
{
    jt_doc_t d;
    CHECK(jt_parse(&d, "{\"s\":\"a\\nb\\\"c\\\\d\\u00e9\"}") == 0);
    const char *s = jt_str(&d, jt_get(&d, d.root, "s"));
    CHECK(s != NULL);
    CHECK(!strcmp(s, "a\nb\"c\\d\xc3\xa9"));
    return 0;
}

static int test_empty_containers(void)
{
    jt_doc_t d;
    CHECK(jt_parse(&d, "{\"a\":{},\"b\":[]}") == 0);
    CHECK(jt_len(&d, jt_get(&d, d.root, "a")) == 0);
    CHECK(jt_len(&d, jt_get(&d, d.root, "b")) == 0);
    return 0;
}

static int test_duplicate_key(void)
{
    jt_doc_t d;
    CHECK(jt_parse(&d, "{\"a\":1,\"a\":2}") == 0);
    CHECK(jt_num(&d, jt_get(&d, d.root, "a")) == 2.0);
    return 0;
}

static int test_errors(void)
{
    static const char *const bad[] = {
        "", "{", "{\"a\":}", "{\"a\":1,}", "[1,]", "{\"a\" 1}",
        "{\"a\":\"x}", "{\"a\":1} trailing", "{\"a\":01x}",
        "{\"a\":\"\\q\"}", "{\"a\":\"line\nbreak\"}",
        "{\"a\":[[[[[[[[[[1]]]]]]]]]]}"
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        jt_doc_t d;
        if (jt_parse(&d, bad[i]) == 0) {
            fprintf(stderr, "FAIL: input %zu accepted: %s\n", i, bad[i]);
            return 1;
        }
        CHECK(d.error != NULL);
    }
    return 0;
}

int main(void)
{
    if (test_object()) return 1;
    if (test_nested()) return 1;
    if (test_escapes()) return 1;
    if (test_empty_containers()) return 1;
    if (test_duplicate_key()) return 1;
    if (test_errors()) return 1;
    printf("test_json_tree: OK\n");
    return 0;
}
