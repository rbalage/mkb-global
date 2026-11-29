/*
 * mkb-global payload — entry point
 *
 * Modes are deliberately explicit: nothing happens unless a flag asks for it.
 *   --vpad-test          register a pad, wait, remove it        (S1)
 *   --vpad-press <btn>   register, press one button, remove     (S2)
 *   --dry-run            print what a frame would look like     (no /dev/hid)
 *   --cleanup            best-effort cleanup notes, close fds
 *
 * License: GPL-3.0-or-later
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include "common/log.h"
#include "common/pad.h"
#include "config/config.h"
#include "input/usb.h"
#include "mapping/mapping.h"
#include "vpad/vpad.h"

#define LOG_DIR "/data/mkb"
#define FRAME_MS 16 /* ~60 Hz */

static void sleep_ms(unsigned ms)
{
    struct timespec ts = { .tv_sec = (time_t)(ms / 1000u),
                           .tv_nsec = (long)(ms % 1000u) * 1000000L };
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) { }
}

static void usage(void)
{
    printf(
        "mkb-global payload\n"
        "  --vpad-test              register a virtual pad, wait 10 s, remove it\n"
        "  --vpad-press <button>    register, press one button once, remove it\n"
        "  --dry-run                print a sample frame (no /dev/hid access)\n"
        "  --cleanup                close handles (a reboot is the reliable reset)\n"
        "  --hid-probe [seconds]    list ugen devices, read raw reports from allow-listed ones\n"
        "  --config <path>          load config (default /data/mkb/config.ini)\n"
        "  --verbose                debug logging\n"
        "  --help                   this text\n"
        "\n"
        "Buttons: cross circle square triangle up down left right l1 r1 l2 r2 l3 r3\n"
        "         options create ps touchpad\n");
}

static uint32_t button_from_name(const char *name)
{
    static const struct { const char *n; uint32_t v; } table[] = {
        { "cross", PAD_BUTTON_CROSS },       { "circle", PAD_BUTTON_CIRCLE },
        { "square", PAD_BUTTON_SQUARE },     { "triangle", PAD_BUTTON_TRIANGLE },
        { "up", PAD_BUTTON_UP },             { "down", PAD_BUTTON_DOWN },
        { "left", PAD_BUTTON_LEFT },         { "right", PAD_BUTTON_RIGHT },
        { "l1", PAD_BUTTON_L1 },             { "r1", PAD_BUTTON_R1 },
        { "l2", PAD_BUTTON_L2 },             { "r2", PAD_BUTTON_R2 },
        { "l3", PAD_BUTTON_L3 },             { "r3", PAD_BUTTON_R3 },
        { "options", PAD_BUTTON_OPTIONS },   { "create", PAD_BUTTON_CREATE },
        { "ps", PAD_BUTTON_PS },             { "touchpad", PAD_BUTTON_TOUCHPAD },
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++)
        if (strcmp(name, table[i].n) == 0) return table[i].v;
    return 0;
}

static mouse_cfg_t load_mouse_cfg(const char *path){
    mouse_cfg_t cfg;
    mouse_cfg_defaults(&cfg);

    cfg_t file;
    if (cfg_load(&file, path) != 0) {
        log_debug("no config at %s, using defaults", path);
        return cfg;
    }

    cfg.sensitivity    = cfg_float(&file, "mouse", "sensitivity", cfg.sensitivity);
    cfg.ads_multiplier = cfg_float(&file, "mouse", "ads_multiplier", cfg.ads_multiplier);
    cfg.curve          = cfg_float(&file, "mouse", "curve", cfg.curve);
    cfg.deadzone_counts= cfg_float(&file, "mouse", "deadzone", cfg.deadzone_counts);
    cfg.max_step       = cfg_float(&file, "mouse", "max_step", cfg.max_step);
    cfg.invert_y       = cfg_bool(&file, "mouse", "invert_y", cfg.invert_y);

    log_info("config loaded: sensitivity=%.2f ads=%.2f curve=%.2f deadzone=%.2f max_step=%.0f invert_y=%d",
             cfg.sensitivity, cfg.ads_multiplier, cfg.curve,
             cfg.deadzone_counts, cfg.max_step, cfg.invert_y);
    return cfg;
}

static void log_hex(const char *tag, const uint8_t *buf, int len)
{
    char line[3 * 64 + 1];
    int pos = 0;
    for (int i = 0; i < len && pos < (int)sizeof(line) - 4; i++)
        pos += snprintf(line + pos, sizeof(line) - (size_t)pos, "%02x ", buf[i]);
    log_info("%s %s", tag, line);
}

static int mode_hid_probe(const char *config_path, unsigned seconds)
{
    usb_dev_t devs[USB_MAX_DEVICES];
    int n = usb_scan(devs, USB_MAX_DEVICES);
    if (n < 0) {
        log_err("usb_scan failed: %d", n);
        return 1;
    }

    log_info("ugen devices: %d", n);
    for (int i = 0; i < n; i++)
        log_info("  %-8s %04x:%04x", devs[i].name, devs[i].vid, devs[i].pid);

    cfg_t file;
    bool have_cfg = cfg_load(&file, config_path) == 0;
    const char *kb = have_cfg ? cfg_str(&file, "usb", "keyboard_vid_pid", NULL) : NULL;
    const char *ms = have_cfg ? cfg_str(&file, "usb", "mouse_vid_pid", NULL) : NULL;

    if (!kb && !ms) {
        log_warn("no allow-list in %s — refusing to detach any device", config_path);
        log_warn("set usb.keyboard_vid_pid / usb.mouse_vid_pid (see config.example.ini)");
        return 2;
    }

    int opened = 0;
    for (int i = 0; i < n && opened < 2; i++) {
        bool match = (kb && usb_vidpid_matches(kb, devs[i].vid, devs[i].pid)) ||
                     (ms && usb_vidpid_matches(ms, devs[i].vid, devs[i].pid));
        if (!match) continue;

        if (usb_open(&devs[i]) != 0) {
            log_warn("usb %s: open failed, skipping", devs[i].name);
            continue;
        }
        opened++;

        unsigned reports = 0;
        unsigned ticks = seconds * 125u; /* 8 ms ticks */
        for (unsigned t = 0; t < ticks; t++) {
            uint8_t buf[64];
            int r = usb_read(&devs[i], buf, sizeof(buf));
            if (r > 0) {
                reports++;
                if (reports <= 20) log_hex("report", buf, r);
            } else if (r < 0) {
                log_warn("usb %s: read error %d", devs[i].name, r);
                break;
            }
            sleep_ms(8);
        }
        log_info("usb %s: %u reports in %u s", devs[i].name, reports, seconds);
        usb_close(&devs[i]);
    }

    if (!opened) log_warn("no device matched the allow-list");
    return 0;
}

int main(int argc, char **argv)
{
    const char *config_path = LOG_DIR "/config.ini";
    bool verbose = false;
    vpad_t *pad = NULL;

    /* Pass 1: global options may appear before or after a mode. */
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--verbose")) verbose = true;
        else if (!strcmp(argv[i], "--config") && i + 1 < argc) config_path = argv[++i];
    }
    log_init(LOG_DIR, verbose);

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
        if (!strcmp(argv[i], "--verbose")) { log_init(LOG_DIR, true); continue; }
        if (!strcmp(argv[i], "--config") && i + 1 < argc) { config_path = argv[++i]; continue; }

        if (!strcmp(argv[i], "--dry-run")) {
            mouse_cfg_t cfg = load_mouse_cfg(config_path);
            mouse_acc_t acc = { .ax = 12.0f, .ay = -4.0f };
            uint8_t x, y;
            mouse_step(&acc, &cfg, false, &x, &y);
            log_info("dry-run frame: right=(%u,%u) buttons=0x%05x",
                     x, y, PAD_BUTTON_CROSS);
            log_close();
            return 0;
        }

        if (!strcmp(argv[i], "--cleanup")) {
            log_warn("cleanup: after a crash the handle is unknown; rebooting is the reliable reset."
                     " Closing handles now.");
            vpad_shutdown();
            log_close();
            return 0;
        }

        if (!strcmp(argv[i], "--hid-probe")) {
            unsigned secs = 15;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') {
                int v = atoi(argv[++i]);
                secs = (v > 0 && v <= 600) ? (unsigned)v : 15;
            }
            int rc = mode_hid_probe(config_path, secs);
            log_close();
            return rc;
        }

        if (!strcmp(argv[i], "--vpad-test")) {
            if (vpad_init() != 0) { log_close(); return 1; }
            pad = vpad_create(VPAD_DEFAULT_USER);
            if (!pad) { log_err("registration failed — see docs/VDI.md (S1)"); vpad_shutdown(); log_close(); return 1; }
            log_info("holding the pad for 10 s — check the controller list in the UI");
            pad_input_t neutral = pad_input_neutral();
            for (int f = 0; f < 625; f++) {   /* ~10 s at 60 Hz, keeps the pad alive */
                vpad_submit(pad, &neutral);
                sleep_ms(FRAME_MS);
            }
            vpad_destroy(pad);
            vpad_shutdown();
            log_close();
            return 0;
        }

        if (!strcmp(argv[i], "--vpad-press") && i + 1 < argc) {
            uint32_t btn = button_from_name(argv[++i]);
            if (!btn) { log_err("unknown button: %s", argv[i]); usage(); log_close(); return 2; }

            if (vpad_init() != 0) { log_close(); return 1; }
            pad = vpad_create(VPAD_DEFAULT_USER);
            if (!pad) { log_err("registration failed — see docs/VDI.md (S1)"); vpad_shutdown(); log_close(); return 1; }

            pad_input_t in = pad_input_neutral();
            in.buttons = btn;
            log_info("pressing 0x%05x for 200 ms", btn);
            for (int f = 0; f < 12; f++) { vpad_submit(pad, &in); sleep_ms(FRAME_MS); }
            in.buttons = 0;
            for (int f = 0; f < 12; f++) { vpad_submit(pad, &in); sleep_ms(FRAME_MS); }

            vpad_destroy(pad);
            vpad_shutdown();
            log_close();
            return 0;
        }

        log_err("unknown argument: %s", argv[i]);
        usage();
        log_close();
        return 2;
    }

    usage();
    log_close();
    return 0;
}
