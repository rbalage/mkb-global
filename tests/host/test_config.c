/*
 * test_config.c — host tests for the INI reader
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include "config/config.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static const char *PATH = "/tmp/mkb-host-test.ini";

static int test_load_and_get(void)
{
    FILE *fp = fopen(PATH, "w");
    CHECK(fp != NULL);
    fputs("# comment\n"
          "[mouse]\n"
          "sensitivity = 0.5\n"
          "curve=2.0\n"
          "invert_y = true\n"
          "name = test\n"
          "\n"
          "[general]\n"
          "enabled = 1\n", fp);
    fclose(fp);

    cfg_t cfg;
    CHECK(cfg_load(&cfg, PATH) == 0);
    CHECK(cfg_float(&cfg, "mouse", "sensitivity", -1) == 0.5f);
    CHECK(cfg_float(&cfg, "mouse", "curve", -1) == 2.0f);
    CHECK(cfg_bool(&cfg, "mouse", "invert_y", false) == true);
    CHECK(cfg_str(&cfg, "mouse", "name", NULL) != NULL);
    CHECK(cfg_bool(&cfg, "general", "enabled", false) == true);
    return 0;
}

static int test_fallbacks(void)
{
    cfg_t cfg;
    CHECK(cfg_load(&cfg, PATH) == 0);
    CHECK(cfg_float(&cfg, "mouse", "missing", 1.25f) == 1.25f);
    CHECK(cfg_int(&cfg, "nope", "key", 7) == 7);
    CHECK(cfg_bool(&cfg, "nope", "key", true) == true);
    CHECK(cfg_str(&cfg, "nope", "key", "dflt") != NULL);
    CHECK(cfg_load(&cfg, "/tmp/mkb-does-not-exist.ini") != 0);
    return 0;
}

static int test_same_second_edit(void)
{
    const char *path = "/tmp/mkb-config-hash.ini";
    FILE *fp = fopen(path, "w");
    CHECK(fp != NULL);
    fputs("[mouse]\nsensitivity = 0.5\n", fp);
    fclose(fp);

    cfg_t cfg;
    CHECK(cfg_load(&cfg, path) == 0);
    CHECK(!cfg_reload_if_changed(&cfg, path));

    struct stat st;
    CHECK(stat(path, &st) == 0);

    /* same size, same mtime: only a content hash can notice this */
    fp = fopen(path, "w");
    CHECK(fp != NULL);
    fputs("[mouse]\nsensitivity = 0.6\n", fp);
    fclose(fp);
    struct utimbuf ub = { .actime = st.st_atime, .modtime = st.st_mtime };
    CHECK(utime(path, &ub) == 0);

    CHECK(cfg_reload_if_changed(&cfg, path));
    CHECK(cfg_float(&cfg, "mouse", "sensitivity", 0.0f) > 0.59f);

    unlink(path);
    return 0;
}

int main(void)
{
    if (test_load_and_get()) return 1;
    if (test_fallbacks()) return 1;
    unlink(PATH);
    if (test_same_second_edit()) return 1;
    printf("test_config: OK\n");
    return 0;
}
