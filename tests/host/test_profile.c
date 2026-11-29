/*
 * test_profile.c — config → mapping, per-title override, reload detection
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <utime.h>
#include <sys/stat.h>

#include "config/apply.h"
#include "config/config.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static const char *PATH = "/tmp/mkb-profile-test.ini";

static int write_file(const char *extra)
{
    FILE *fp = fopen(PATH, "w");
    if (!fp) return -1;
    fputs("[mouse]\n"
          "sensitivity = 0.5\n"
          "curve = 2.0\n"
          "\n"
          "[profile:PPSA00001]\n"
          "sensitivity = 0.25\n", fp);
    if (extra) fputs(extra, fp);
    fclose(fp);
    return 0;
}

static int test_defaults_and_global(void)
{
    CHECK(write_file(NULL) == 0);

    cfg_t file;
    CHECK(cfg_load(&file, PATH) == 0);

    mouse_cfg_t cfg;
    apply_mouse_profile(&cfg, &file, NULL);
    CHECK(cfg.sensitivity == 0.5f);
    CHECK(cfg.curve == 2.0f);
    return 0;
}

static int test_profile_override(void)
{
    cfg_t file;
    CHECK(cfg_load(&file, PATH) == 0);

    mouse_cfg_t cfg;
    apply_mouse_profile(&cfg, &file, "PPSA00001");
    CHECK(cfg.sensitivity == 0.25f);
    CHECK(cfg.curve == 2.0f); /* inherited from [mouse] */

    apply_mouse_profile(&cfg, &file, "PPSA99999"); /* no such profile */
    CHECK(cfg.sensitivity == 0.5f);
    return 0;
}

static int test_reload_detection(void)
{
    CHECK(write_file(NULL) == 0);

    cfg_t file;
    CHECK(cfg_load(&file, PATH) == 0);
    CHECK(cfg_reload_if_changed(&file, PATH) == false); /* unchanged */

    /* bump mtime by 5 s */
    struct stat st;
    CHECK(stat(PATH, &st) == 0);
    struct utimbuf ut = { .actime = st.st_atime, .modtime = st.st_mtime + 5 };
    CHECK(utime(PATH, &ut) == 0);

    CHECK(cfg_reload_if_changed(&file, PATH) == true);
    CHECK(cfg_reload_if_changed(&file, PATH) == false); /* stable again */
    return 0;
}

static int test_profile_lookup_api(void)
{
    cfg_t file;
    CHECK(cfg_load(&file, PATH) == 0);
    CHECK(cfg_profile(&file, "PPSA00001") != NULL);
    CHECK(cfg_profile(&file, "nope") == NULL);
    CHECK(cfg_profile(&file, NULL) == NULL);
    return 0;
}

int main(void)
{
    if (test_defaults_and_global()) return 1;
    if (test_profile_override()) return 1;
    if (test_reload_detection()) return 1;
    if (test_profile_lookup_api()) return 1;
    unlink(PATH);
    printf("test_profile: OK\n");
    return 0;
}
