/*
 * fuzz_parsers.c — randomized robustness check for the pure parsers
 *
 * Feeds random bytes to the JSON, HID descriptor/decoder, binding and HTTP
 * parsers. Built with ASan + UBSan; any crash or sanitizer report fails CI.
 *
 *   make -C tools/fuzz check              # 100k inputs
 *   FUZZ_ITERS=20000 make -C tools/fuzz check
 *
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/json_tree.h"
#include "config/bindings.h"
#include "input/hid.h"
#include "input/hid_desc.h"
#include "net/http.h"
#include "net/json.h"

static unsigned long s = 0x9E3779B97F4A7C15ull;

static unsigned rnd(void)
{
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return (unsigned)s;
}

int main(int argc, char **argv)
{
    long iters = 100000;
    if (argc > 1) {
        long v = atol(argv[1]);
        if (v > 0) iters = v;
    }

    char buf[4096];
    for (long it = 0; it < iters; it++) {
        size_t n = 1 + rnd() % (sizeof(buf) - 1);
        for (size_t i = 0; i < n; i++) {
            unsigned r = rnd() % 100;
            if (r < 55) {
                static const char alpha[] =
                    "{}[],:\"\\0123456789.eE+-truefalsn \t\r\nABCxyz_u/";
                buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];
            } else if (r < 80) {
                buf[i] = (char)(rnd() % 128);
            } else {
                buf[i] = (char)rnd();
            }
        }
        buf[n] = '\0';

        jt_doc_t jd;
        jt_parse(&jd, buf);

        json_field_t f[16];
        json_parse_flat(buf, f, 16);

        binding_t b;
        char err[160];
        binding_parse(buf, &b, err, sizeof(err));

        http_request_t req;
        http_parse_request(buf, n, &req);
        http_parse_request(buf, strlen(buf), &req);

        hid_desc_t d;
        if (hid_desc_parse((const uint8_t *)buf, n, &d) == 0) {
            hid_decoded_t dec;
            hid_desc_decode(&d, (const uint8_t *)buf, n, &dec);
            hid_desc_decode(&d, (const uint8_t *)buf, n > 0 ? n - 1 : 0, &dec);
        }

        hid_kbd_state_t k;
        hid_mouse_state_t m;
        int16_t dx = 0, dy = 0;
        hid_kbd_parse_auto((const uint8_t *)buf, n, &k);
        hid_mouse_parse_auto((const uint8_t *)buf, n, &m, &dx, &dy);
    }

    printf("fuzz: %ld inputs OK\n", iters);
    return 0;
}
