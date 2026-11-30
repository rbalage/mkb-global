/*
 * mkb-global payload — entry point
 *
 * Modes come either from the command line (local testing) or from a one-line
 * file on the console, because a payload loader cannot pass arguments:
 *
 *     /data/mkb/mode      e.g. "vpad-test" or "vpad-press cross" or "hid-probe 30"
 *
 *   vpad-test          register a pad, keep it alive 10 s, remove it   (S1)
 *   vpad-press <btn>   register, press one button once, remove        (S2)
 *   hid-probe [secs]   list ugen devices, dump reports from allowed  (S3)
 *   dry-run            print one mapping frame (no /dev access)
 *   cleanup            close handles (a reboot is the reliable reset)
 *
 * License: GPL-3.0-or-later
 */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>

#include "app/gta6.h"
#include "app/title.h"
#include "app/state.h"
#include "common/log.h"
#include "common/notify.h"
#include "common/pad.h"
#include "config/apply.h"
#include "config/bindings.h"
#include "config/config.h"
#include "input/hid.h"
#include "input/usb.h"
#include "mapping/guards.h"
#include "mapping/mapping.h"
#include "net/http.h"
#include "net/webui.h"
#include "vpad/vpad.h"

#define LOG_DIR  "/data/mkb"
#define MODE_PATH LOG_DIR "/mode"
#define LOCK_PATH LOG_DIR "/lock"
#define FRAME_MS 8 /* ~125 Hz injection */
#define VEHICLE_MANUAL_MS 8000 /* manual V override before auto resumes */

/* Best-effort LAN address: no packets are sent for a connected UDP socket. */
static int local_ipv4(char *out, size_t n)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;

    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(53);
    inet_pton(AF_INET, "8.8.8.8", &dst.sin_addr);

    if (connect(s, (struct sockaddr *)&dst, sizeof(dst)) != 0) {
        close(s);
        return -1;
    }
    struct sockaddr_in me;
    socklen_t len = sizeof(me);
    int ok = getsockname(s, (struct sockaddr *)&me, &len) == 0;
    close(s);
    if (!ok) return -1;
    return inet_ntop(AF_INET, &me.sin_addr, out, (socklen_t)n) ? 0 : -1;
}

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
        "  --hid-probe [seconds]    list ugen devices, read allow-listed reports\n"
        "  --dry-run                print a sample frame (no /dev/hid access)\n"
        "  --cleanup                close handles (a reboot is the reliable reset)\n"
        "  --run [seconds]          full loop: USB input -> virtual pad (125 Hz)\n"
        "  --config <path>          load config (default /data/mkb/config.ini)\n"
        "  --verbose                debug logging\n"
        "  --help                   this text\n"
        "\n"
        "On-console mode file: " MODE_PATH " — first line, e.g. \"vpad-test\".\n"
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

static void log_hex(const char *tag, const uint8_t *buf, int len)
{
    char line[3 * 64 + 1];
    int pos = 0;
    for (int i = 0; i < len && pos < (int)sizeof(line) - 4; i++)
        pos += snprintf(line + pos, sizeof(line) - (size_t)pos, "%02x ", buf[i]);
    log_info("%s %s", tag, line);
}

static mouse_cfg_t load_mouse_cfg(const char *path, const char *title_id)
{
    mouse_cfg_t cfg;
    cfg_t file;

    if (cfg_load(&file, path) == 0) {
        apply_mouse_profile(&cfg, &file, title_id);
        log_info("config loaded: sensitivity=%.2f ads=%.2f curve=%.2f deadzone=%.2f max_step=%.0f invert_y=%d",
                 cfg.sensitivity, cfg.ads_multiplier, cfg.curve,
                 cfg.deadzone_counts, cfg.max_step, cfg.invert_y);
    } else {
        apply_mouse_profile(&cfg, NULL, NULL);
        log_debug("no config at %s, using defaults", path);
    }
    return cfg;
}

/* ---- modes -------------------------------------------------------------- */

static int mode_dry_run(const char *config_path, const char *title_id)
{
    mouse_cfg_t cfg = load_mouse_cfg(config_path, title_id);
    mouse_acc_t acc = { .ax = 12.0f, .ay = -4.0f };
    uint8_t x, y;
    mouse_step(&acc, &cfg, false, &x, &y);
    log_info("dry-run frame: right=(%u,%u) buttons=0x%05x", x, y, PAD_BUTTON_CROSS);
    return 0;
}

static int mode_vpad_test(void)
{
    if (vpad_init() != 0) return 1;

    vpad_t *pad = vpad_create(VPAD_DEFAULT_USER);
    if (!pad) {
        log_err("registration failed — see docs/VDI.md (S1)");
        vpad_shutdown();
        return 1;
    }

    log_info("holding the pad for 10 s — check the controller list in the UI");
    pad_input_t neutral = pad_input_neutral();
    for (int f = 0; f < 625; f++) {
        vpad_submit(pad, &neutral);
        sleep_ms(FRAME_MS);
    }

    vpad_destroy(pad);
    vpad_shutdown();
    return 0;
}

static int mode_vpad_press(const char *arg)
{
    uint32_t btn = arg ? button_from_name(arg) : 0;
    if (!btn) {
        log_err("unknown or missing button: %s", arg ? arg : "(none)");
        return 2;
    }

    if (vpad_init() != 0) return 1;
    vpad_t *pad = vpad_create(VPAD_DEFAULT_USER);
    if (!pad) {
        log_err("registration failed — see docs/VDI.md (S1)");
        vpad_shutdown();
        return 1;
    }

    pad_input_t in = pad_input_neutral();
    in.buttons = btn;
    log_info("pressing 0x%05x for 200 ms", btn);
    for (int f = 0; f < 25; f++) { vpad_submit(pad, &in); sleep_ms(FRAME_MS); }
    in.buttons = 0;
    for (int f = 0; f < 25; f++) { vpad_submit(pad, &in); sleep_ms(FRAME_MS); }

    vpad_destroy(pad);
    vpad_shutdown();
    return 0;
}

static int mode_hid_probe(const char *config_path, const char *secs_arg)
{
    unsigned seconds = 15;
    if (secs_arg) {
        int v = atoi(secs_arg);
        if (v > 0 && v <= 600) seconds = (unsigned)v;
    }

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
        unsigned ticks = seconds * 125u;
        for (unsigned t = 0; t < ticks; t++) {
            for (int poll = 0; poll < 8; poll++) {
                uint8_t buf[64];
                int ep = 0;
                int r = usb_read_any(&devs[i], &ep, buf, sizeof(buf));
                if (r > 0) {
                    reports++;
                    if (reports <= 40) {
                        char tag[24];
                        snprintf(tag, sizeof(tag), "report ep%d", ep);
                        log_hex(tag, buf, r);
                    }
                }
            }
            sleep_ms(8);
        }
        log_info("usb %s: %u reports in %u s", devs[i].name, reports, seconds);
        usb_close(&devs[i]);
    }

    if (!opened) log_warn("no device matched the allow-list");
    return 0;
}


/* ---- run loop (S4) ------------------------------------------------------ */

static volatile sig_atomic_t g_stop;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

static void binding_mouse_apply(mouse_cfg_t *cfg, const binding_t *b)
{
    if (!b->has_mouse) return;
    cfg->sensitivity     = b->mouse.sensitivity;
    cfg->ads_multiplier  = b->mouse.ads_multiplier;
    cfg->curve           = b->mouse.curve;
    cfg->deadzone_counts = b->mouse.deadzone_counts;
    cfg->max_step        = b->mouse.max_step;
    cfg->y_ratio         = b->mouse.y_ratio;
    cfg->smoothing       = b->mouse.smoothing;
    cfg->invert_y        = b->mouse.invert_y;
}

/* left/right/middle mouse buttons → pad buttons + analog triggers */
static uint32_t binding_mouse_buttons(const binding_t *b, uint8_t pressed,
                                      uint8_t *l2, uint8_t *r2)
{
    uint32_t bits = 0;
    *l2 = *r2 = 0;
    for (int i = 0; i < BINDING_MOUSE_BUTTONS; i++) {
        if (!(pressed & (1u << i))) continue;
        bits |= b->mb[i].pad;
        if (b->mb[i].pad & PAD_BUTTON_R2) *r2 = b->mb[i].analog;
        if (b->mb[i].pad & PAD_BUTTON_L2) *l2 = b->mb[i].analog;
    }
    return bits;
}

static bool key_down(const uint8_t keys[6], uint8_t usage)
{
    for (int i = 0; i < 6; i++)
        if (keys[i] == usage) return true;
    return false;
}

/* Press once, then auto-repeat after a delay — for keyboard stick nudges. */
typedef struct { bool prev; long long next_ms; } keyrep_t;

static bool key_repeat(keyrep_t *k, bool down, long long now_ms,
                       long long delay_ms, long long rate_ms)
{
    if (!down) { k->prev = false; return false; }
    if (!k->prev) { k->prev = true; k->next_ms = now_ms + delay_ms; return true; }
    if (now_ms >= k->next_ms) { k->next_ms = now_ms + rate_ms; return true; }
    return false;
}

static long long boot_id(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)time(NULL) - (long long)ts.tv_sec;
}

static void mode_reset_to_run(void)
{
    FILE *fp = fopen(MODE_PATH, "w");
    if (fp) { fputs("run\n", fp); fclose(fp); }
}

static int acquire_instance_lock(void)
{
    int fd = open(LOCK_PATH, O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0) {
        long pid = 0;
        long long bid = 0;
        FILE *fp = fopen(LOCK_PATH, "r");
        if (fp) { if (fscanf(fp, "%ld %lld", &pid, &bid) != 2) pid = 0; fclose(fp); }

        bool same_boot = (bid == boot_id());
        if (pid > 0 && same_boot && kill((pid_t)pid, 0) == 0) {
            log_err("another instance is running (pid=%ld) — stop it first", pid);
            return -1;
        }
        unlink(LOCK_PATH);
        fd = open(LOCK_PATH, O_CREAT | O_EXCL | O_WRONLY, 0666);
    }
    if (fd < 0) return -1;

    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%ld %lld\n", (long)getpid(), boot_id());
    if (n > 0 && write(fd, buf, (size_t)n) < 0) { /* best effort */ }
    close(fd);
    return 0;
}

static void release_instance_lock(void)
{
    unlink(LOCK_PATH);
}

static int mode_run(const char *config_path, const char *secs_arg)
{
    if (acquire_instance_lock() != 0) return 3;

    unsigned max_seconds = 0;
    if (secs_arg) {
        int v = atoi(secs_arg);
        if (v > 0 && v <= 3600) max_seconds = (unsigned)v;
    }

    cfg_t file;
    bool have_cfg = cfg_load(&file, config_path) == 0;
    const char *kbspec = have_cfg ? cfg_str(&file, "usb", "keyboard_vid_pid", NULL) : NULL;
    const char *mspec  = have_cfg ? cfg_str(&file, "usb", "mouse_vid_pid", NULL) : NULL;

    /* cfg_reload_if_changed() rewrites `file`; keep the values we match against
     * in our own storage so a reload can never blank them. */
    static char kb_spec_buf[32], ms_spec_buf[32];
    if (kbspec) { snprintf(kb_spec_buf, sizeof(kb_spec_buf), "%s", kbspec); kbspec = kb_spec_buf; }
    if (mspec)  { snprintf(ms_spec_buf, sizeof(ms_spec_buf), "%s", mspec);  mspec  = ms_spec_buf; }

    if (!kbspec && !mspec) {
        log_err("run: no allow-list in %s", config_path);
        release_instance_lock();
        return 2;
    }

    mouse_cfg_t cfg;
    if (have_cfg) apply_mouse_profile(&cfg, &file, NULL);
    else apply_mouse_profile(&cfg, NULL, NULL);

    /* ---- active binding profile (data, never code) ---------------------- */
    static char bindings_dir[160];
    snprintf(bindings_dir, sizeof(bindings_dir), "%s",
             have_cfg ? cfg_str(&file, "bindings", "dir", "/data/mkb/bindings")
                      : "/data/mkb/bindings");

    binding_t bind;
    binding_defaults(&bind);
    char active_id[64] = "";
    char auto_title[16] = "";
    char bind_path[512] = "";
    int title_tick = 0;
    bool bind_auto = have_cfg ? cfg_bool(&file, "bindings", "auto", true) : true;
    bool bind_apply_mouse = have_cfg ? cfg_bool(&file, "bindings", "apply_mouse", true) : true;
    time_t bind_mtime = 0;
    if (have_cfg) {
        snprintf(active_id, sizeof(active_id), "%s",
                 cfg_str(&file, "bindings", "active", ""));
    }
    if (active_id[0]) {
        char bp[512];
        snprintf(bp, sizeof(bp), "%s/%s.json", bindings_dir, active_id);
        char berr[160];
        if (binding_load_file(bp, &bind, berr, sizeof(berr)) == 0) {
            if (bind_apply_mouse) binding_mouse_apply(&cfg, &bind);
            snprintf(bind_path, sizeof(bind_path), "%s", bp);
            struct stat st;
            if (stat(bp, &st) == 0) bind_mtime = st.st_mtime;
            log_info("bindings: active '%s' (%zu keys, %s)", bind.id, bind.key_count, bind.name);
        } else {
            log_warn("bindings: '%s' unusable (%s), using the built-in layout", active_id, berr);
            snprintf(active_id, sizeof(active_id), "%s", "");
        }
    } else {
        log_info("bindings: built-in layout");
    }

    usb_dev_t devs[USB_MAX_DEVICES];
    static usb_dev_t kbd_dev, ms_dev;   /* owned copies of the opened devices */
    usb_dev_t *kbd = NULL, *ms = NULL;

    /* After a previous run the dongles may re-enumerate; retry each one. */
    for (int attempt = 0; attempt < 3 && (!kbd || !ms); attempt++) {
        int n = usb_scan(devs, USB_MAX_DEVICES);
        if (n < 0) {
            log_err("usb_scan failed: %d", n);
            release_instance_lock();
            return 1;
        }

        for (int i = 0; i < n && (!kbd || !ms); i++) {
            if (!kbd && kbspec && usb_vidpid_matches(kbspec, devs[i].vid, devs[i].pid)) {
                if (usb_open(&devs[i]) == 0) { kbd_dev = devs[i]; kbd = &kbd_dev; }
                continue;
            }
            if (!ms && mspec && usb_vidpid_matches(mspec, devs[i].vid, devs[i].pid)) {
                if (usb_open(&devs[i]) == 0) { ms_dev = devs[i]; ms = &ms_dev; }
            }
        }

        if ((!kbd || !ms) && attempt < 2) {
            log_warn("run: still missing a device (keyboard=%s mouse=%s), retrying in 500 ms",
                     kbd ? "yes" : "no", ms ? "yes" : "no");
            sleep_ms(500);
        }
    }

    if (!kbd && !ms) {
        log_warn("run: no allow-listed device yet — waiting for a hot-plug");
    }
    if (!kbd) log_warn("run: keyboard not found, continuing with the mouse only");
    if (!ms)  log_warn("run: mouse not found, continuing with the keyboard only");

    state_init();
    state_set_devices(kbd != NULL, ms != NULL, kbd ? kbd->name : "", ms ? ms->name : "");

    static webui_ctx_t wctx;
    wctx.config_path = config_path;
    wctx.bindings_dir = bindings_dir;
    wctx.allow_write = have_cfg ? cfg_bool(&file, "webui", "allow_write", false) : false;

    bool web_on = have_cfg ? cfg_bool(&file, "webui", "enabled", true) : true;
    static char dash_msg[512];
    bool dash_ready = false;
    if (web_on) {
        const char *bind_addr = have_cfg ? cfg_str(&file, "webui", "bind", "127.0.0.1") : "127.0.0.1";
        const char *token = have_cfg ? cfg_str(&file, "webui", "token", "") : "";
        int want = have_cfg ? cfg_int(&file, "webui", "port", 8099) : 8099;

        bool protect = have_cfg ? cfg_bool(&file, "webui", "protect_writes", true) : true;
        http_set_write_protection(protect);
        /* A LAN-reachable UI with write protection but no token is an open door. */
        if (protect && strcmp(bind_addr, "127.0.0.1") != 0 && (!token || !*token)) {
            log_warn("web ui: no token set, binding to 127.0.0.1 instead of %s", bind_addr);
            bind_addr = "127.0.0.1";
        }
        int bound = -1;
        for (int attempt = 0; attempt < 5 && bound <= 0; attempt++) {
            bound = http_server_start(bind_addr, (uint16_t)(want > 0 ? want : 8099),
                                      token, webui_handler, &wctx);
            if (bound <= 0 && attempt < 4) {
                log_warn("web ui: port busy (%d), retrying in 1 s", bound);
                sleep_ms(1000);
            }
        }
        if (bound > 0) log_info("web ui: http://%s:%d/", bind_addr, bound);
        else log_warn("web ui: could not start on %s:%d (%d)", bind_addr, want, bound);

        if (bound > 0 && web_on) {
            char host[64];
            const char *shown = bind_addr;
            if (!strcmp(bind_addr, "0.0.0.0") || !strcmp(bind_addr, "::")) {
                if (local_ipv4(host, sizeof(host)) == 0) shown = host;
            }
            snprintf(dash_msg, sizeof(dash_msg),
                     "mkb-global ready\nhttp://%s:%d/\ntoken: %s",
                     shown, bound, (token && *token) ? token : "(none)");
            ps5_notify(dash_msg);   /* shown again after 4 s */
            dash_ready = true;
            log_info("dashboard notification: %s", dash_msg);
        }
    }

    if (vpad_init() != 0) {
        http_server_stop();
        if (kbd) usb_close(kbd);
        if (ms) usb_close(ms);
        release_instance_lock();
        return 1;
    }

    vpad_t *pad = vpad_create(VPAD_DEFAULT_USER);
    if (!pad) {
        log_err("run: virtual pad registration failed (see docs/VDI.md)");
        http_server_stop();
        vpad_shutdown();
        if (kbd) usb_close(kbd);
        if (ms) usb_close(ms);
        release_instance_lock();
        return 1;
    }

    guard_cfg_t gcfg = {
        .max_hold_ms = (uint32_t)cfg_int(&file, "safety", "max_hold_ms", 8000),
        .link_timeout_ms = (uint32_t)cfg_int(&file, "safety", "link_timeout_ms", 500),
        .fail_limit = (uint8_t)cfg_int(&file, "safety", "fail_limit", 3),
    };
    guard_t guard;
    guards_init(&guard, &gcfg);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    if (max_seconds)
        log_info("run: keyboard=%s mouse=%s, %u s limit", kbd ? "yes" : "no", ms ? "yes" : "no", max_seconds);
    else
        log_info("run: keyboard=%s mouse=%s, until stopped", kbd ? "yes" : "no", ms ? "yes" : "no");

    hid_kbd_state_t kst;
    memset(&kst, 0, sizeof(kst));
    mouse_acc_t acc = { 0 };
    mouse_smooth_t msmooth = { 0 };
    uint8_t mouse_buttons = 0;

    bool vehicle_mode = false;   /* V toggles: WASD = drive, mouse = look */
    bool prev_v = false;
    bool auto_vehicle = have_cfg ? cfg_bool(&file, "vehicle", "auto", true) : true;
    int auto_tick = 0;
    long long manual_until_ms = 0;   /* temporary V override while auto is on */

    /* Absolute stick mode: hold a key and the mouse becomes an absolute
     * stick instead of a rate control. Mini-games (hotwiring, lockpicking,
     * drills) need the stick to stay at a position; a velocity model always
     * springs back when the mouse stops moving. */
    mouse_hold_t hold = { 0 };     /* right stick (mouse) */
    mouse_hold_t hold_l = { 0 };   /* left stick (arrow keys) */
    mouse_hold_cfg_t hcfg;
    mouse_hold_defaults(&hcfg);
    bool prev_analog = false;
    bool analog_enabled = have_cfg ? cfg_bool(&file, "analog", "enabled", true) : true;
    if (have_cfg) {
        hcfg.gain      = cfg_float(&file, "analog", "gain", hcfg.gain);
        hcfg.max_units = cfg_float(&file, "analog", "max", hcfg.max_units);
        hcfg.gate      = cfg_float(&file, "analog", "gate", hcfg.gate);
        hcfg.settle_ms = cfg_float(&file, "analog", "settle_ms", hcfg.settle_ms);
        hcfg.unlock    = cfg_float(&file, "analog", "unlock", hcfg.unlock);
    }
    float analog_step = have_cfg ? cfg_float(&file, "analog", "step", 2.0f) : 2.0f;
    float analog_rate = have_cfg ? cfg_float(&file, "analog", "rate", 120.0f) : 120.0f;
    int   analog_mirror = have_cfg ? cfg_int(&file, "analog", "mirror", 0) : 0;
    const char *analog_key_cfg = have_cfg ? cfg_str(&file, "analog", "key", "lalt") : "lalt";
    static char analog_key_buf[16];
    snprintf(analog_key_buf, sizeof(analog_key_buf), "%s", analog_key_cfg ? analog_key_cfg : "lalt");
    const char *analog_key = analog_key_buf;
    uint8_t analog_mod = 0, analog_usage = 0;
    if (analog_enabled && analog_key) {
        if (!strcmp(analog_key, "ralt"))      analog_mod = 0x40;
        else if (!strcmp(analog_key, "lalt")) analog_mod = 0x04;
        else if (!strcmp(analog_key, "alt"))  analog_mod = 0x44;
        else if (!strcmp(analog_key, "f7"))   analog_usage = 0x40;
        else if (!strcmp(analog_key, "f8"))   analog_usage = 0x41;
        else if (!strcmp(analog_key, "caps")) analog_usage = 0x39;
        else if (!strcmp(analog_key, "none")) { /* disabled */ }
        else {
            analog_mod = 0x40;
            log_warn("run: unknown analog.key '%s', using left alt", analog_key);
        }
    }

    if (have_cfg) {
        int pmin = cfg_int(&file, "vehicle", "pid_min", 50);
        int pmax = cfg_int(&file, "vehicle", "pid_max", 2000);
        gta6_set_pid_range(pmin, pmax);
    }

    if (auto_vehicle) {
        if (gta6_watch_start() == 0) log_info("run: automatic vehicle detection enabled");
        else { auto_vehicle = false; log_warn("run: watcher failed, use V"); }
    } else {
        log_info("run: automatic vehicle detection disabled, use V");
    }

    pad_input_t in = pad_input_neutral();
    unsigned frames = 0, reports = 0, submit_fail = 0;
    time_t start = time(NULL), last_stats = start;

    struct timespec ts0;
    clock_gettime(CLOCK_MONOTONIC, &ts0);
    long long last_ms = (long long)ts0.tv_sec * 1000 + ts0.tv_nsec / 1000000;

    while (!g_stop) {
        struct timespec ts_now;
        clock_gettime(CLOCK_MONOTONIC, &ts_now);
        long long now_ms = (long long)ts_now.tv_sec * 1000 + ts_now.tv_nsec / 1000000;
        long dt_ms = (long)(now_ms - last_ms);
        if (dt_ms < 1 || dt_ms > 50) dt_ms = FRAME_MS;  /* hitch: use the nominal step */
        last_ms = now_ms;
        if (dash_ready && time(NULL) - start >= 4 && dash_msg[0]) {
            static bool repeated;
            if (!repeated) { repeated = true; ps5_notify(dash_msg); }
        }
        if (max_seconds && (unsigned)(time(NULL) - start) >= max_seconds) break;

        /* ---- drain devices ------------------------------------------------ */
        for (int pass = 0; pass < 16; pass++) {
            bool got = false;

            if (kbd) {
                uint8_t buf[64]; int ep = 0;
                int r = usb_read_any(kbd, &ep, buf, sizeof(buf));
                if (r > 0) {
                    got = true; reports++;
                    hid_kbd_state_t tmp;
                    if (hid_kbd_parse_auto(buf, (size_t)r, &tmp) == 0) kst = tmp;
                    guards_report(&guard);
                }
            }
            if (ms) {
                uint8_t buf[64]; int ep = 0;
                int r = usb_read_any(ms, &ep, buf, sizeof(buf));
                if (r > 0) {
                    got = true; reports++;
                    hid_mouse_state_t mst; int16_t dx = 0, dy = 0;
                    if (hid_mouse_parse_auto(buf, (size_t)r, &mst, &dx, &dy) == 0) {
                        acc.ax += (float)dx;
                        acc.ay += (float)dy;
                        mouse_buttons = mst.buttons;
                    }
                    guards_report(&guard);
                }
            }
            if (!got) break;
        }

        /* ---- automatic vehicle detection: read the published flag --------- */
        if (auto_vehicle && ++auto_tick >= 31) {   /* ~250 ms */
            auto_tick = 0;
            if (manual_until_ms && now_ms >= manual_until_ms) {
                manual_until_ms = 0;
                log_info("run: manual vehicle override ended, auto resumes");
            }
            uint8_t flag = 0;
            if (!manual_until_ms && gta6_watch_get(&flag) && flag != (uint8_t)vehicle_mode) {
                vehicle_mode = flag != 0;
                msmooth.x = msmooth.y = 0.0f;
                state_set_mode(vehicle_mode);
                log_info("run: auto vehicle mode %s", vehicle_mode ? "ON" : "OFF");
            }
        }

        /* A device that vanished must be released, otherwise hot-plug never
         * retries it (the pointer would still look valid). */
        if (kbd && kbd->in_count == 0) {
            log_warn("run: keyboard lost — waiting for a replug");
            usb_close(kbd);
            kbd = NULL;
            memset(&kst, 0, sizeof(kst));   /* no stuck keys from a stale report */
            state_set_devices(false, ms != NULL, "", ms ? ms->name : "");
        }
        if (ms && ms->in_count == 0) {
            log_warn("run: mouse lost — waiting for a replug");
            usb_close(ms);
            ms = NULL;
            mouse_buttons = 0;
            acc.ax = acc.ay = 0.0f;
            state_set_devices(kbd != NULL, false, kbd ? kbd->name : "", "");
        }

        /* ---- submit every tick (~125 Hz) ---------------------------------- */
        {
            /* V toggles vehicle mode (edge triggered) */
            bool v_now = key_down(kst.keys, 0x19);
            static long long last_v_ms;
            if (v_now && !prev_v && now_ms - last_v_ms > 400) {
                last_v_ms = now_ms;
                vehicle_mode = !vehicle_mode;
                msmooth.x = msmooth.y = 0.0f;
                state_set_mode(vehicle_mode);
                if (auto_vehicle) {
                    manual_until_ms = now_ms + VEHICLE_MANUAL_MS;
                    log_info("run: manual vehicle mode %s for %d s (auto resumes)",
                             vehicle_mode ? "ON" : "OFF", VEHICLE_MANUAL_MS / 1000);
                } else {
                    log_info("run: vehicle mode %s", vehicle_mode ? "ON" : "OFF");
                }
            }
            prev_v = v_now;

            uint32_t buttons;
            bool ads;

            bool analog_active = false;
            if (analog_mod)        analog_active = (kst.modifiers & analog_mod) != 0;
            else if (analog_usage) analog_active = key_down(kst.keys, analog_usage);
            if (!analog_enabled)   analog_active = false;

            if (analog_active != prev_analog) {
                if (analog_active) {
                    hold.x = hold.y = 0.0f;
                    hold_l.x = hold_l.y = 0.0f;
                    log_info("run: analog stick mode ON (%s)", analog_key);
                } else {
                    hold.x = hold.y = 0.0f;
                    hold_l.x = hold_l.y = 0.0f;
                    acc.ax = acc.ay = 0.0f;   /* no velocity flick on release */
                    log_info("run: analog stick mode OFF");
                }
                prev_analog = analog_active;
            }
            state_set_analog(analog_active);

            if (analog_active) {
                /* Mini-game: the mouse holds an absolute stick position.
                 * Buttons keep their on-foot meaning so trigger/aim still work. */
                buttons = mapping_buttons_ex(kst.keys, kst.modifiers, bind.keys, bind.key_count,
                                          bind.mod_shift, bind.mod_ctrl, bind.mod_alt);

                ads = (mouse_buttons & 0x02) != 0;
                buttons |= binding_mouse_buttons(&bind, mouse_buttons, &in.l2, &in.r2);

                mouse_step_hold(&acc, &cfg, &hcfg, (float)dt_ms, true,
                                &hold, &in.right_x, &in.right_y);

                /* Arrow keys are free in mini-games: exact stick nudges with
                 * no mouse tremor. */
                static keyrep_t rep_up, rep_dn, rep_lf, rep_rt;
                int sx = 0, sy = 0;
                if (key_repeat(&rep_lf, key_down(kst.keys, 0x50), now_ms, 300, 60)) sx -= 1;
                if (key_repeat(&rep_rt, key_down(kst.keys, 0x4F), now_ms, 300, 60)) sx += 1;
                if (key_repeat(&rep_up, key_down(kst.keys, 0x52), now_ms, 300, 60)) sy -= 1;
                if (key_repeat(&rep_dn, key_down(kst.keys, 0x51), now_ms, 300, 60)) sy += 1;
                buttons &= ~(PAD_BUTTON_UP | PAD_BUTTON_DOWN |
                             PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);

                if (analog_mirror) {
                    /* Optional mirror mode: both sticks move together. */
                    if (sx || sy)
                        mouse_hold_nudge(&hold, &hcfg, (float)sx * analog_step,
                                         (float)sy * analog_step,
                                         &in.right_x, &in.right_y);
                    int rx = (int)in.right_x - 128;
                    int ry = (int)in.right_y - 128;
                    if (analog_mirror >= 2) ry = -ry;
                    in.left_x = (uint8_t)(128 - rx);
                    in.left_y = (uint8_t)(128 + ry);
                } else {
                    /* GTA VI picks an independent spot for each stick, so the
                     * left stick needs its own control: WASD pushes it (coarse)
                     * and the arrows nudge it (fine). It stays where it is left. */
                    int wx = key_down(kst.keys, bind.movement.right) -
                             key_down(kst.keys, bind.movement.left);
                    int wy = key_down(kst.keys, bind.movement.down) -
                             key_down(kst.keys, bind.movement.up);
                    float mvx = 0.0f, mvy = 0.0f;
                    if (wx || wy) {
                        float n = (wx && wy) ? 0.7071f : 1.0f;
                        float rate = analog_rate * (float)FRAME_MS / 1000.0f;
                        mvx = (float)wx * n * rate;
                        mvy = (float)wy * n * rate;
                    }
                    mouse_hold_nudge(&hold_l, &hcfg,
                                     mvx + (float)sx * analog_step,
                                     mvy + (float)sy * analog_step,
                                     &in.left_x, &in.left_y);
                }

                static long long last_alog;
                if (now_ms - last_alog >= 1000) {
                    last_alog = now_ms;
                    log_info("analog: L(%d,%d)%s R(%d,%d)%s",
                             (int)in.left_x - 128, (int)in.left_y - 128,
                             (analog_mirror ? " mirror" : ""),
                             (int)in.right_x - 128, (int)in.right_y - 128,
                             hold.locked ? " locked" : "");
                }
            } else if (vehicle_mode) {
                /* Drive: W = throttle (R2), S = brake (L2), A/D = steering.
                 * Aim/fire moves to L1/R1 like GTA's drive-by controls. */
                buttons = mapping_buttons_ex(kst.keys, kst.modifiers, bind.keys, bind.key_count,
                                          bind.mod_shift, bind.mod_ctrl, bind.mod_alt);

                bool throttle = key_down(kst.keys, bind.vehicle.throttle);
                bool brake    = key_down(kst.keys, bind.vehicle.brake);
                in.r2 = throttle ? 255 : 0;
                in.l2 = brake ? 255 : 0;
                if (throttle) buttons |= PAD_BUTTON_R2;
                if (brake)    buttons |= PAD_BUTTON_L2;

                int left = key_down(kst.keys, bind.vehicle.steer_left);
                int right = key_down(kst.keys, bind.vehicle.steer_right);
                in.left_x = (uint8_t)(128 + (right - left) * 100);
                in.left_y = 128;

                /* Driver layout (GTA VI): L2/R2 are brake/throttle, so the
                 * mouse uses the bumpers: LMB fires (R1), RMB aims/draws and
                 * holds the weapon wheel (L1), middle opens the wheel (L1).
                 * The old middle = L3 horn made the wheel unreachable. */
                ads = false;
                if (mouse_buttons & 0x01) buttons |= PAD_BUTTON_R1;
                if (mouse_buttons & 0x02) buttons |= PAD_BUTTON_L1;
                if (mouse_buttons & 0x04) buttons |= PAD_BUTTON_L1;

                mouse_step_velocity(&acc, &cfg, false, (float)dt_ms, &msmooth, &in.right_x, &in.right_y);
            } else {
                buttons = mapping_buttons_ex(kst.keys, kst.modifiers, bind.keys, bind.key_count,
                                          bind.mod_shift, bind.mod_ctrl, bind.mod_alt);

                ads = (mouse_buttons & 0x02) != 0;
                buttons |= binding_mouse_buttons(&bind, mouse_buttons, &in.l2, &in.r2);

                mapping_left_stick_ex(kst.keys, bind.movement.up, bind.movement.down,
                                          bind.movement.left, bind.movement.right,
                                          &in.left_x, &in.left_y);
                mouse_step_velocity(&acc, &cfg, ads, (float)dt_ms, &msmooth, &in.right_x, &in.right_y);
            }

            in.buttons = guards_filter(&guard, buttons, (uint32_t)dt_ms);

            /* Link loss means "the device is gone", not "no state change":
             * a held key or an idle mouse produces no reports by design. */
            if ((kbd && kbd->errors > 3) || (ms && ms->errors > 3)) {
                log_warn("run: input device error, sending neutral");
                in = pad_input_neutral();
                acc.ax = acc.ay = 0.0f;
                mouse_buttons = 0;
                memset(&kst, 0, sizeof(kst));
                if (kbd) kbd->errors = 0;
                if (ms) ms->errors = 0;
            }

            int rc = vpad_submit(pad, &in);
            if (rc != 0) submit_fail++;
            frames++;
            state_set_pad(&in);

            if (guards_submit(&guard, rc == 0)) {
                log_warn("run: too many submit failures, re-registering the pad");
                vpad_destroy(pad);
                pad = vpad_create(VPAD_DEFAULT_USER);
                if (!pad) { log_err("run: pad lost, stopping"); break; }
                guards_init(&guard, &gcfg);
            }
        }

        /* once a second: remote stop + config hot reload */
        static int slow_tick;
        if (++slow_tick >= 125) {
            slow_tick = 0;

            FILE *mf = fopen(MODE_PATH, "r");
            if (mf) {
                char line[32] = {0};
                if (fgets(line, sizeof(line), mf) && strncmp(line, "stop", 4) == 0) {
                    log_info("run: stop requested via mode file");
                    fclose(mf);
                    mode_reset_to_run();   /* next launch starts normally */
                    break;
                }
                fclose(mf);
            }

            if (!kbd || !ms) {
                usb_dev_t scan[USB_MAX_DEVICES];
                int n = usb_scan(scan, USB_MAX_DEVICES);
                for (int i = 0; i < n && (!kbd || !ms); i++) {
                    if (!kbd && kbspec && usb_vidpid_matches(kbspec, scan[i].vid, scan[i].pid)) {
                        if (usb_open(&scan[i]) == 0) {
                            kbd_dev = scan[i];
                            kbd = &kbd_dev;
                            log_info("run: keyboard connected (%s)", kbd->name);
                            state_set_devices(true, ms != NULL, kbd->name, ms ? ms->name : "");
                        }
                        continue;
                    }
                    if (!ms && mspec && usb_vidpid_matches(mspec, scan[i].vid, scan[i].pid)) {
                        if (usb_open(&scan[i]) == 0) {
                            ms_dev = scan[i];
                            ms = &ms_dev;
                            log_info("run: mouse connected (%s)", ms->name);
                            state_set_devices(kbd != NULL, true, kbd ? kbd->name : "", ms->name);
                        }
                    }
                }
            }

            /* the loaded profile file may be edited directly (API or FTP) */
            if (bind_path[0]) {
                struct stat st;
                if (stat(bind_path, &st) == 0 && st.st_mtime != bind_mtime) {
                    binding_t nb;
                    char berr[160];
                    if (binding_load_file(bind_path, &nb, berr, sizeof(berr)) == 0) {
                        bind = nb;
                        bind_mtime = st.st_mtime;
                        log_info("bindings: reloaded '%s' (%zu keys)", bind.id, bind.key_count);
                    } else {
                        log_warn("bindings: reload failed (%s)", berr);
                    }
                }
            }

            /* title-based auto-selection for every game (read-only system API) */
            if (bind_auto && !active_id[0] && ++title_tick >= 2) {
                title_tick = 0;
                char title[16];
                bool running = title_running(title);
                if (!running) running = gta6_watch_title(title);   /* FW fallback */
                const char *want = running ? title : "";
                if (strcmp(want, auto_title) != 0) {
                    if (running) {
                        char bp[512];
                        snprintf(bp, sizeof(bp), "%s/%s.json", bindings_dir, title);
                        binding_t nb;
                        char berr[160];
                        int loaded = binding_load_file(bp, &nb, berr, sizeof(berr)) == 0;
                        if (!loaded) {
                            loaded = binding_find_for_title(bindings_dir, title, &nb,
                                                            berr, sizeof(berr)) == 0;
                            if (loaded) snprintf(bp, sizeof(bp), "%s/%s.json",
                                                 bindings_dir, nb.id);
                        }
                        if (loaded) {
                            bind = nb;
                            if (bind_apply_mouse) binding_mouse_apply(&cfg, &bind);
                            snprintf(bind_path, sizeof(bind_path), "%s", bp);
                            struct stat st;
                            bind_mtime = (stat(bind_path, &st) == 0) ? st.st_mtime : 0;
                            log_info("bindings: auto-selected '%s' for %s", bind.id, title);
                        } else {
                            binding_defaults(&bind);
                            bind_path[0] = '\0';
                            log_info("bindings: no profile for %s, built-in layout", title);
                        }
                    } else {
                        binding_defaults(&bind);
                        bind_path[0] = '\0';
                        log_info("bindings: game closed, built-in layout");
                    }
                    snprintf(auto_title, sizeof(auto_title), "%s", want);
                }
            }

            if (have_cfg && cfg_reload_if_changed(&file, config_path)) {
                apply_mouse_profile(&cfg, &file, NULL);
                wctx.allow_write = cfg_bool(&file, "webui", "allow_write", wctx.allow_write);
                http_set_write_protection(cfg_bool(&file, "webui", "protect_writes", true));

                bind_auto = cfg_bool(&file, "bindings", "auto", bind_auto);
                bind_apply_mouse = cfg_bool(&file, "bindings", "apply_mouse", bind_apply_mouse);
                char want_id[64];
                snprintf(want_id, sizeof(want_id), "%s",
                         cfg_str(&file, "bindings", "active", ""));
                if (strcmp(want_id, active_id) != 0) {
                    snprintf(active_id, sizeof(active_id), "%s", want_id);
                    auto_title[0] = '\0';   /* re-evaluate auto when it is cleared */
                    if (active_id[0]) {
                        char bp[512];
                        snprintf(bp, sizeof(bp), "%s/%s.json", bindings_dir, active_id);
                        binding_t nb;
                        char berr[160];
                        if (binding_load_file(bp, &nb, berr, sizeof(berr)) == 0) {
                            bind = nb;
                            if (bind_apply_mouse) binding_mouse_apply(&cfg, &bind);
                            snprintf(bind_path, sizeof(bind_path), "%s", bp);
                            struct stat st;
                            bind_mtime = (stat(bp, &st) == 0) ? st.st_mtime : 0;
                            log_info("bindings: switched to '%s' (%zu keys)", bind.id, bind.key_count);
                        } else {
                            log_warn("bindings: '%s' unusable (%s), keeping '%s'",
                                     active_id, berr, bind.id);
                            snprintf(active_id, sizeof(active_id), "%s", "");
                        }
                    } else {
                        binding_defaults(&bind);
                        bind_path[0] = '\0';
                        bind_mtime = 0;
                        log_info("bindings: back to the built-in layout");
                    }
                }

                hcfg.gain      = cfg_float(&file, "analog", "gain", hcfg.gain);
                hcfg.max_units = cfg_float(&file, "analog", "max", hcfg.max_units);
                hcfg.gate      = cfg_float(&file, "analog", "gate", hcfg.gate);
                hcfg.settle_ms = cfg_float(&file, "analog", "settle_ms", hcfg.settle_ms);
                hcfg.unlock    = cfg_float(&file, "analog", "unlock", hcfg.unlock);
                analog_step    = cfg_float(&file, "analog", "step", analog_step);
                analog_rate    = cfg_float(&file, "analog", "rate", analog_rate);
                analog_mirror = cfg_int(&file, "analog", "mirror", analog_mirror);
                analog_enabled = cfg_bool(&file, "analog", "enabled", analog_enabled);

                bool want_auto = cfg_bool(&file, "vehicle", "auto", true);
                if (want_auto && !auto_vehicle) {
                    auto_vehicle = true;
                    gta6_watch_start();
                    log_info("run: automatic vehicle detection re-enabled");
                } else if (!want_auto && auto_vehicle) {
                    auto_vehicle = false;
                    gta6_watch_stop();
                    log_info("run: automatic vehicle detection disabled by config");
                }
                log_info("run: config reloaded: sensitivity=%.2f curve=%.2f max_step=%.0f",
                         cfg.sensitivity, cfg.curve, cfg.max_step);
            }
        }

        if (time(NULL) - last_stats >= 1) {
            time_t now = time(NULL);
            unsigned elapsed = (unsigned)(now - last_stats);
            if (elapsed == 0) elapsed = 1;
            float fps = (float)frames / (float)(now - start + 1);
            state_set_counters(frames, reports, submit_fail, fps);
            last_stats = now;
            if ((unsigned)(now - start) % 5 == 0) {
                log_info("run: frames=%u reports=%u submit_fail=%u", frames, reports, submit_fail);
            }
            (void)elapsed;
        }

        sleep_ms(8);
    }

    log_info("run: stopping (frames=%u reports=%u submit_fail=%u)", frames, reports, submit_fail);
    http_server_stop();
    gta6_watch_stop();
    vpad_destroy(pad);
    vpad_shutdown();
    if (kbd) usb_close(kbd);
    if (ms) usb_close(ms);
    release_instance_lock();
    return 0;
}

static int mode_cleanup(void)
{
    log_warn("cleanup: after a crash the handle is unknown; rebooting is the reliable reset.");
    vpad_shutdown();
    return 0;
}

/* ---- dispatcher --------------------------------------------------------- */

static int dispatch(const char *mode, const char *arg, const char *config_path,
                    const char *title_id)
{
    if (!mode || !*mode) { usage(); return 0; }
    if (!strcmp(mode, "help")) { usage(); return 0; }
    if (!strcmp(mode, "dry-run")) return mode_dry_run(config_path, title_id);
    if (!strcmp(mode, "vpad-test")) return mode_vpad_test();
    if (!strcmp(mode, "vpad-press")) return mode_vpad_press(arg);
    if (!strcmp(mode, "hid-probe")) return mode_hid_probe(config_path, arg);
    if (!strcmp(mode, "run")) return mode_run(config_path, arg);
    if (!strcmp(mode, "stop")) {
        log_info("stop requested; resetting the mode file to run");
        mode_reset_to_run();
        return mode_cleanup();
    }
    if (!strcmp(mode, "cleanup")) return mode_cleanup();

    log_err("unknown mode: %s", mode);
    usage();
    return 2;
}

int main(int argc, char **argv)
{
    const char *config_path = LOG_DIR "/config.ini";
    const char *title_id = NULL;
    const char *mode = NULL;
    const char *arg = NULL;
    bool verbose = false;

    /* Pass 1: global options, anywhere on the command line. */
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--verbose")) verbose = true;
        else if (!strcmp(argv[i], "--config") && i + 1 < argc) config_path = argv[++i];
        else if (!strcmp(argv[i], "--title") && i + 1 < argc) title_id = argv[++i];
    }
    log_init(LOG_DIR, verbose);

    /* Pass 2: mode + its optional argument. */
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--verbose") || !strcmp(a, "--help") || !strcmp(a, "-h")) continue;
        if ((!strcmp(a, "--config") || !strcmp(a, "--title")) && i + 1 < argc) { i++; continue; }
        if (a[0] == '-') continue; /* unknown option: ignore in mode selection */

        if (!mode) { mode = a; continue; }
        if (!arg) { arg = a; continue; }
    }

    /* No arguments: fall back to the on-console mode file. The strings must
     * outlive the stack buffer they are parsed from. */
    static char mode_buf[128];
    static char arg_buf[128];
    if (!mode) {
        FILE *fp = fopen(MODE_PATH, "r");
        if (fp) {
            char line[128] = {0};
            if (fgets(line, sizeof(line), fp)) {
                char *nl = strpbrk(line, "\r\n");
                if (nl) *nl = '\0';
                char *sp = line;
                while (*sp == ' ' || *sp == '\t') sp++;
                char *sep = sp;
                while (*sep && *sep != ' ' && *sep != '\t') sep++;
                if (*sep) { *sep++ = '\0'; while (*sep == ' ' || *sep == '\t') sep++; }
                if (*sp) {
                    snprintf(mode_buf, sizeof(mode_buf), "%s", sp);
                    mode = mode_buf;
                    if (*sep) {
                        snprintf(arg_buf, sizeof(arg_buf), "%s", sep);
                        arg = arg_buf;
                    }
                }
                log_info("mode file: %s %s", mode, arg ? arg : "");
            }
            fclose(fp);
        }
    }

    int rc = dispatch(mode, arg, config_path, title_id);
    log_close();
    return rc;
}
