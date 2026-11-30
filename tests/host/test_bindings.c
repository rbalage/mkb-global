/*
 * test_bindings.c — JSON binding profile parsing and name tables
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config/bindings.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static char *read_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long n = ftell(fp);
    rewind(fp);
    if (n < 0 || n > 65536) { fclose(fp); return NULL; }
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    fclose(fp);
    buf[got] = '\0';
    return buf;
}

static int test_names(void)
{
    CHECK(binding_key_usage("space") == 0x2C);
    CHECK(binding_key_usage("A") == 0x04);
    CHECK(binding_key_usage("0x2C") == 0x2C);
    CHECK(binding_key_usage("0x2c") == 0x2C);
    CHECK(binding_key_usage("up") == 0x52);
    CHECK(binding_key_usage("nope") == -1);
    CHECK(binding_key_usage("0x100") == -1);

    CHECK(!strcmp(binding_key_name(0x2C), "space"));
    CHECK(binding_key_name(0x99) == NULL);

    CHECK(binding_button_mask("cross") == 0x4000u);
    CHECK(binding_button_mask("l3") == 0x2u);
    CHECK(binding_button_mask("bogus") == 0);
    CHECK(!strcmp(binding_button_name(0x4000u), "cross"));

    CHECK(binding_id_valid("ps5-default"));
    CHECK(binding_id_valid("gta6.onfoot_1"));
    CHECK(!binding_id_valid("Upper"));
    CHECK(!binding_id_valid("a"));
    CHECK(!binding_id_valid("bad id"));
    return 0;
}

static int test_defaults(void)
{
    binding_t b;
    binding_defaults(&b);
    CHECK(!strcmp(b.id, "ps5-default"));
    CHECK(b.key_count == 13);
    CHECK(b.keys[0].usage == 0x2C && b.keys[0].button == 0x4000u);
    CHECK(b.mod_shift == 0x2u);          /* L3 */
    CHECK(b.mod_ctrl == 0x2000u);        /* Circle */
    CHECK(b.mb[0].pad == 0x200u);        /* R2 */
    CHECK(b.vehicle.throttle == 0x1A);   /* w */
    CHECK(b.movement.up == 0x1A && b.movement.down == 0x16);
    CHECK(b.movement.left == 0x04 && b.movement.right == 0x07);
    return 0;
}

static int test_default_profile_file(void)
{
    char *text = read_file("../../bindings/ps5-default.json");
    CHECK(text != NULL);

    binding_t b;
    char err[128];
    int rc = binding_parse(text, &b, err, sizeof(err));
    if (rc != 0) fprintf(stderr, "parse error: %s\n", err);
    CHECK(rc == 0);

    CHECK(!strcmp(b.id, "ps5-default"));
    CHECK(strstr(b.name, "PS5 default") != NULL);
    CHECK(!strcmp(b.author, "mkb-global"));
    CHECK(b.has_title && !strcmp(b.title_id, "*"));

    CHECK(b.mouse.sensitivity > 5.9f && b.mouse.sensitivity < 6.1f);
    CHECK(b.mouse.ads_multiplier > 0.4f && b.mouse.ads_multiplier < 0.5f);
    CHECK(b.mouse.invert_y == false);

    CHECK(b.key_count == 13);
    CHECK(b.keys[0].usage == 0x2C && b.keys[0].button == 0x4000u);
    CHECK(b.keys[4].usage == 0x2B && b.keys[4].button == 0x100000u);  /* tab -> touchpad */

    CHECK(b.mod_shift == 0x2u);
    CHECK(b.mod_ctrl == 0x2000u);
    CHECK(b.mb[0].pad == 0x200u && b.mb[0].analog == 255);  /* LMB -> R2 */
    CHECK(b.mb[1].pad == 0x100u && b.mb[1].analog == 255);  /* RMB -> L2 */
    CHECK(b.mb[2].pad == 0x400u && b.mb[2].analog == 0);    /* MMB -> L1 */

    CHECK(b.vehicle.throttle == 0x1A);
    CHECK(b.vehicle.brake == 0x16);
    CHECK(b.vehicle.steer_left == 0x04);
    CHECK(b.vehicle.steer_right == 0x07);

    free(text);
    return 0;
}

static int expect_fail(const char *text, const char *what)
{
    binding_t b;
    char err[128];
    int rc = binding_parse(text, &b, err, sizeof(err));
    if (rc == 0) {
        fprintf(stderr, "FAIL: %s was accepted\n", what);
        return 1;
    }
    if (!err[0]) {
        fprintf(stderr, "FAIL: %s has no error message\n", what);
        return 1;
    }
    return 0;
}

static int test_invalid(void)
{
    static const char *const profiles[] = {
        /* missing schema */
        "{\"id\":\"x1\",\"name\":\"x\",\"keys\":[]}",
        /* wrong schema */
        "{\"schema\":2,\"id\":\"x1\",\"name\":\"x\",\"keys\":[]}",
        /* bad id */
        "{\"schema\":1,\"id\":\"Bad\",\"name\":\"x\",\"keys\":[]}",
        /* missing name */
        "{\"schema\":1,\"id\":\"x1\",\"keys\":[]}",
        /* missing keys */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\"}",
        /* unknown button */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":[{\"key\":\"a\",\"button\":\"nope\"}]}",
        /* unknown key */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":[{\"key\":\"wat\",\"button\":\"cross\"}]}",
        /* out of range */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":[],\"mouse\":{\"sensitivity\":50}}",
        /* unknown field */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":[],\"mouse\":{\"sens\":1}}",
        /* wrong type */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":{}}",
        /* invalid movement key */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":[],"
        "\"movement\":{\"up\":\"wat\"}}",
        /* duplicate key in keys[] */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":["
        "{\"key\":\"a\",\"button\":\"cross\"},{\"key\":\"a\",\"button\":\"circle\"}]}",
        /* malformed json */
        "{\"schema\":1,",
        /* too many keys */
        "{\"schema\":1,\"id\":\"x1\",\"name\":\"x\",\"keys\":["
        "{\"key\":\"a\",\"button\":\"cross\"},{\"key\":\"b\",\"button\":\"cross\"},"
        "{\"key\":\"c\",\"button\":\"cross\"},{\"key\":\"d\",\"button\":\"cross\"},"
        "{\"key\":\"e\",\"button\":\"cross\"},{\"key\":\"f\",\"button\":\"cross\"},"
        "{\"key\":\"g\",\"button\":\"cross\"},{\"key\":\"h\",\"button\":\"cross\"},"
        "{\"key\":\"i\",\"button\":\"cross\"},{\"key\":\"j\",\"button\":\"cross\"},"
        "{\"key\":\"k\",\"button\":\"cross\"},{\"key\":\"l\",\"button\":\"cross\"},"
        "{\"key\":\"m\",\"button\":\"cross\"},{\"key\":\"n\",\"button\":\"cross\"},"
        "{\"key\":\"o\",\"button\":\"cross\"},{\"key\":\"p\",\"button\":\"cross\"},"
        "{\"key\":\"q\",\"button\":\"cross\"},{\"key\":\"r\",\"button\":\"cross\"},"
        "{\"key\":\"s\",\"button\":\"cross\"},{\"key\":\"t\",\"button\":\"cross\"},"
        "{\"key\":\"u\",\"button\":\"cross\"},{\"key\":\"v\",\"button\":\"cross\"},"
        "{\"key\":\"w\",\"button\":\"cross\"},{\"key\":\"x\",\"button\":\"cross\"},"
        "{\"key\":\"y\",\"button\":\"cross\"},{\"key\":\"z\",\"button\":\"cross\"},"
        "{\"key\":\"1\",\"button\":\"cross\"},{\"key\":\"2\",\"button\":\"cross\"},"
        "{\"key\":\"3\",\"button\":\"cross\"},{\"key\":\"4\",\"button\":\"cross\"},"
        "{\"key\":\"5\",\"button\":\"cross\"},{\"key\":\"6\",\"button\":\"cross\"},"
        "{\"key\":\"7\",\"button\":\"cross\"}]}"
    };

    for (size_t i = 0; i < sizeof(profiles) / sizeof(profiles[0]); i++) {
        if (expect_fail(profiles[i], "profile")) return 1;
    }
    return 0;
}

static int test_movement(void)
{
    const char *prof =
        "{\"schema\":1,\"id\":\"azerty\",\"name\":\"AZERTY\",\"keys\":[],"
        "\"movement\":{\"up\":\"z\",\"down\":\"s\",\"left\":\"q\",\"right\":\"d\"}}";
    binding_t b;
    char err[128];
    CHECK(binding_parse(prof, &b, err, sizeof(err)) == 0);
    CHECK(b.movement.up == 0x1D);     /* z */
    CHECK(b.movement.down == 0x16);   /* s */
    CHECK(b.movement.left == 0x14);   /* q */
    CHECK(b.movement.right == 0x07);  /* d */
    return 0;
}

static int test_store(void)
{
    const char *dir = "/tmp/mkb-bindings-store";
    mkdir(dir, 0777);

    const char *text =
        "{\"schema\":1,\"id\":\"store-test\",\"name\":\"Store test\","
        "\"game\":{\"title_id\":\"PPSA00001\"},"
        "\"keys\":[{\"key\":\"space\",\"button\":\"cross\"},"
        "{\"key\":\"e\",\"button\":\"square\"}]}";

    binding_t b;
    char err[160];
    CHECK(binding_parse(text, &b, err, sizeof(err)) == 0);
    CHECK(binding_save(dir, &b, text, err, sizeof(err)) == 0);

    binding_meta_t meta[4];
    int n = binding_list(dir, meta, 4);
    CHECK(n == 1);
    CHECK(!strcmp(meta[0].id, "store-test"));
    CHECK(!strcmp(meta[0].name, "Store test"));
    CHECK(!strcmp(meta[0].title_id, "PPSA00001"));
    CHECK(meta[0].size > 100);

    binding_t loaded;
    char path[256];
    snprintf(path, sizeof(path), "%s/store-test.json", dir);
    CHECK(binding_load_file(path, &loaded, err, sizeof(err)) == 0);
    CHECK(!strcmp(loaded.id, "store-test"));
    CHECK(loaded.key_count == 2);

    binding_t found;
    CHECK(binding_find_for_title(dir, "PPSA00001", &found, err, sizeof(err)) == 0);
    CHECK(!strcmp(found.id, "store-test"));
    CHECK(binding_find_for_title(dir, "PPSA99999", &found, err, sizeof(err)) != 0);

    char selpath[256];
    CHECK(binding_select_for_title(dir, "PPSA00001", &found, selpath, sizeof(selpath),
                                   err, sizeof(err)) == 0);
    CHECK(!strcmp(found.id, "store-test"));
    CHECK(strstr(selpath, "store-test.json") != NULL);

    /* a file named after the title id wins */
    const char *direct =
        "{\"schema\":1,\"id\":\"direct-test\",\"name\":\"Direct\",\"keys\":[]}";
    char dpath[256];
    snprintf(dpath, sizeof(dpath), "%s/PPSA12345.json", dir);
    FILE *dfp = fopen(dpath, "w");
    CHECK(dfp != NULL);
    fputs(direct, dfp);
    fclose(dfp);
    CHECK(binding_select_for_title(dir, "PPSA12345", &found, selpath, sizeof(selpath),
                                   err, sizeof(err)) == 0);
    CHECK(!strcmp(found.id, "direct-test"));
    CHECK(strstr(selpath, "PPSA12345.json") != NULL);
    unlink(dpath);

    CHECK(binding_remove(dir, "store-test") == 0);
    CHECK(binding_list(dir, meta, 4) == 0);
    CHECK(binding_remove(dir, "store-test") != 0);

    rmdir(dir);
    return 0;
}

int main(void)
{
    if (test_names()) return 1;
    if (test_defaults()) return 1;
    if (test_default_profile_file()) return 1;
    if (test_invalid()) return 1;
    if (test_movement()) return 1;
    if (test_store()) return 1;
    printf("test_bindings: OK\n");
    return 0;
}
