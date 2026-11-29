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
#include <time.h>

#include "common/log.h"
#include "common/pad.h"
#include "config/config.h"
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

static mouse_cfg_t load_mouse_cfg(const char *path)
{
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

int main(int argc, char **argv)
{
    const char *config_path = LOG_DIR "/config.ini";
    vpad_t *pad = NULL;

    log_init(LOG_DIR, false);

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

        if (!strcmp(argv[i], "--vpad-test")) {
            if (vpad_init() != 0) { log_close(); return 1; }
            pad = vpad_create(VPAD_DEFAULT_USER);
            if (!pad) { log_err("registration failed — see docs/VDI.md (S1)"); vpad_shutdown(); log_close(); return 1; }
            log_info("holding the pad for 10 s — check the controller list in the UI");
            sleep_ms(10000);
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
