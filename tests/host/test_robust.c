/*
 * test_robust.c — deterministic robustness sweep over the parsers
 *
 * Feeds pseudo-random buffers to the HID decoders and parsers. The point is not
 * to fuzz for coverage but to catch out-of-bounds reads and crashes on malformed
 * reports. Run the suite with SAN=1 to enable ASan/UBSan.
 *
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input/hid.h"
#include "config/config.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static uint32_t rng_state = 0x12345678u;

static uint32_t rnd(void)
{
    /* xorshift32 — deterministic across platforms */
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static int hid_sweep(void)
{
    uint8_t buf[96];

    for (int iter = 0; iter < 20000; iter++) {
        size_t len = rnd() % sizeof(buf);
        for (size_t i = 0; i < len; i++) buf[i] = (uint8_t)rnd();

        hid_kbd_state_t kb;
        memset(&kb, 0xAA, sizeof(kb));
        int rc = hid_kbd_parse(buf, len, &kb);
        CHECK(rc == 0 ? len >= 8 : 1);
        (void)hid_kbd_has_key(&kb, (uint8_t)rnd());

        hid_mouse_state_t ms;
        memset(&ms, 0xAA, sizeof(ms));
        rc = hid_mouse_parse(buf, len, &ms);
        CHECK(rc == 0 ? len >= 3 : 1);
    }

    /* NULL / zero-length edge cases */
    CHECK(hid_kbd_parse(NULL, 0, NULL) != 0);
    CHECK(hid_mouse_parse(NULL, 0, NULL) != 0);
    return 0;
}

static int config_sweep(void)
{
    const char *path = "/tmp/mkb-robust.ini";

    for (int iter = 0; iter < 500; iter++) {
        FILE *fp = fopen(path, "w");
        CHECK(fp != NULL);

        int lines = (int)(rnd() % 30);
        for (int l = 0; l < lines; l++) {
            char line[96];
            size_t n = rnd() % 60;
            for (size_t i = 0; i < n; i++) {
                /* printable soup incl. brackets, equals, comment chars */
                static const char alphabet[] = "[]=;#abcXYZ019_ .-\t";
                line[i] = alphabet[rnd() % (sizeof(alphabet) - 1)];
            }
            line[n] = '\0';
            fputs(line, fp);
            fputc('\n', fp);
        }
        fclose(fp);

        cfg_t cfg;
        (void)cfg_load(&cfg, path);
        (void)cfg_str(&cfg, "mouse", "sensitivity", "x");
        (void)cfg_float(&cfg, "mouse", "sensitivity", 0.0f);
        (void)cfg_int(&cfg, "mouse", "max_step", -1);
        (void)cfg_bool(&cfg, "mouse", "invert_y", false);
    }

    unlink(path);
    return 0;
}

int main(void)
{
    if (hid_sweep()) return 1;
    if (config_sweep()) return 1;
    printf("test_robust: OK\n");
    return 0;
}
