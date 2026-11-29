/*
 * webui.c — dashboard, live state and configuration API (v0.3 W1/W2)
 *
 * License: GPL-3.0-or-later
 */
#include "webui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/state.h"
#include "config/config.h"
#include "net/json.h"

#define PAYLOAD_VERSION "0.3.0"

static const char k_index_html[] =
    "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>mkb-global</title><style>"
    ":root{color-scheme:dark}"
    "body{margin:0;font:15px/1.45 system-ui,sans-serif;background:#0b0620;color:#e8eefc;"
    "display:flex;justify-content:center;padding:20px}"
    "main{width:min(560px,100%)}"
    "h1{font-size:20px;margin:0 0 4px}h1 span{color:#ff5ad0}"
    ".sub{color:#8f9fc4;margin:0 0 18px;font-size:13px}"
    ".card{background:#140d2c;border:1px solid #2a1f52;border-radius:14px;padding:14px;margin-bottom:12px}"
    ".row{display:flex;justify-content:space-between;align-items:center;padding:4px 0;"
    "font-variant-numeric:tabular-nums;gap:12px}"
    ".k{color:#8f9fc4}"
    ".stick{position:relative;width:112px;height:112px;border-radius:50%;border:2px solid #2af0ff55;"
    "background:radial-gradient(circle at 50% 50%,#1b1140,#0d0820)}"
    ".dot{position:absolute;width:14px;height:14px;margin:-7px 0 0 -7px;border-radius:50%;"
    "background:#2af0ff;box-shadow:0 0 12px #2af0ff;transition:transform .05s linear}"
    ".pad{display:flex;gap:22px;align-items:center;justify-content:center;padding:4px 0 0}"
    ".lbl{text-align:center;font-size:12px;color:#8f9fc4;margin-top:6px}"
    ".btns{display:flex;gap:6px;flex-wrap:wrap;margin-top:10px}"
    ".b{padding:3px 8px;border-radius:999px;border:1px solid #3a2a66;font-size:12px;color:#8f9fc4}"
    ".b.on{background:#ff5ad022;border-color:#ff5ad0;color:#ffd7f2}"
    ".badge{padding:2px 8px;border-radius:999px;font-size:12px;background:#2af0ff22;"
    "color:#9df6ff;border:1px solid #2af0ff55}"
    "input[type=range]{width:140px;accent-color:#2af0ff}"
    ".val{min-width:46px;text-align:right;color:#9df6ff}"
    "button{background:#ff5ad0;color:#1a0620;border:0;border-radius:10px;padding:9px 14px;"
    "font-weight:600;font-size:14px}"
    "button:disabled{opacity:.4}"
    "footer{color:#5f6f92;font-size:12px;margin-top:14px}"
    "h2{font-size:15px;margin:0 0 8px;color:#ffd7f2}"
    ".help p{margin:7px 0;color:#c9d4ee;font-size:13px}"
    ".help b{color:#9df6ff}"
    ".help code{background:#1d1440;border:1px solid #2a1f52;padding:1px 5px;border-radius:5px;"
    "font-size:12px;color:#ffd7f2}"
    "</style></head><body><main>"
    "<h1>mkb<span>·</span>global</h1>"
    "<p class=\"sub\">Mouse + keyboard for PS5</p>"
    "<div class=\"card\"><div class=\"row\"><span class=\"k\">Mode</span><span id=\"mode\" class=\"badge\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Frames</span><span id=\"frames\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Pad rate</span><span id=\"fps\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Reports</span><span id=\"reports\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Failed injections</span><span id=\"fails\">–</span></div></div>"
    "<div class=\"card\"><div class=\"pad\">"
    "<div><div class=\"stick\" id=\"lstick\"><div class=\"dot\" id=\"ldot\"></div></div><div class=\"lbl\">left</div></div>"
    "<div><div class=\"stick\" id=\"rstick\"><div class=\"dot\" id=\"rdot\"></div></div><div class=\"lbl\">right</div></div>"
    "</div><div class=\"btns\" id=\"btns\"></div></div>"
    "<div class=\"card\"><div class=\"row\"><span class=\"k\">Keyboard</span><span id=\"kbd\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Mouse</span><span id=\"ms\">–</span></div></div>"
    "<div class=\"card\"><div class=\"row\"><span class=\"k\">Sensitivity</span>"
    "<span><input id=\"sensitivity\" type=\"range\" min=\"0.1\" max=\"10\" step=\"0.1\">"
    "<span class=\"val\" id=\"v_sensitivity\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">ADS multiplier</span>"
    "<span><input id=\"ads_multiplier\" type=\"range\" min=\"0.1\" max=\"1\" step=\"0.05\">"
    "<span class=\"val\" id=\"v_ads_multiplier\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Curve</span>"
    "<span><input id=\"curve\" type=\"range\" min=\"1\" max=\"3\" step=\"0.1\">"
    "<span class=\"val\" id=\"v_curve\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Deadzone</span>"
    "<span><input id=\"deadzone\" type=\"range\" min=\"0\" max=\"8\" step=\"0.1\">"
    "<span class=\"val\" id=\"v_deadzone\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Max step</span>"
    "<span><input id=\"max_step\" type=\"range\" min=\"1\" max=\"127\" step=\"1\">"
    "<span class=\"val\" id=\"v_max_step\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Vertical ratio %</span>"
    "<span><input id=\"y_ratio\" type=\"range\" min=\"20\" max=\"300\" step=\"5\">"
    "<span class=\"val\" id=\"v_y_ratio\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Smoothing</span>"
    "<span><input id=\"smoothing\" type=\"range\" min=\"0\" max=\"1\" step=\"0.05\">"
    "<span class=\"val\" id=\"v_smoothing\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\">Analog gain</span>"
    "<span><input id=\"gain\" type=\"range\" min=\"0.05\" max=\"0.5\" step=\"0.01\">"
    "<span class=\"val\" id=\"v_gain\">–</span></span></div>"
    "<div class=\"row\"><span class=\"k\"><button id=\"save\" disabled>Save</button></span>"
    "<span id=\"savestate\" class=\"k\"></span></div></div>"
    "<div class=\"card help\"><h2>How to use</h2>"
    "<p><b>Start</b> — Payload Manager → <code>mkb-global</code> → Run. Turn off or unplug "
    "physical controllers: the console gives slot 1 to a real pad and games follow it.</p>"
    "<p><b>Stop</b> — write <code>stop</code> into <code>/data/mkb/mode</code>, or use Payload Manager.</p>"
    "<p><b>On foot</b> — WASD move · mouse look · LMB fire · RMB aim · Space jump · Shift sprint (L3) "
    "· Ctrl crouch (Circle) · E · F · C · G · arrows d-pad · M PS · Esc Options · Tab touchpad.</p>"
    "<p><b>Vehicle</b> — automatic in GTA VI. <code>V</code> toggles manually and turns auto off "
    "for the session. W throttle · S brake · A/D steer · mouse camera.</p>"
    "<p><b>Mini-games (GTA VI hotwiring)</b> — hold <code>Left Alt</code>: the mouse becomes an "
    "absolute right stick that stays where you leave it and locks after 160 ms; WASD pushes the left "
    "stick, arrows fine-tune it. Release Left Alt to recentre.</p>"
    "<p><b>No input in game?</b> A physical controller is probably controller 1 — turn it off. "
    "<b>No controller connected?</b> The payload is not running; check <code>/data/mkb/mkb.log</code>.</p>"
    "</div>"
    "<footer id=\"foot\">Read-only API unless webui.allow_write = 1. Changes apply within a second.<br>Tip: turn off physical controllers while using mouse + keyboard.</footer>"
    "</main><script>"
    "const names=[['cross',0x4000],['circle',0x2000],['square',0x8000],['triangle',0x1000],"
    "['up',0x10],['down',0x40],['left',0x80],['right',0x20],['l1',0x400],['r1',0x800],"
    "['l2',0x100],['r2',0x200],['l3',2],['r3',4],['options',8],['touchpad',0x100000]];"
    "const keys=['mouse.sensitivity','mouse.ads_multiplier','mouse.curve','mouse.deadzone','mouse.max_step','mouse.smoothing','mouse.y_ratio','analog.gain'];"
    "const sid=k=>k.split('.')[1];"
    "const T=new URLSearchParams(location.search).get('token')||'';"
    "const el=id=>document.getElementById(id);"
    "const q=p=>p+(p.includes('?')?'&':'?')+'token='+encodeURIComponent(T);"
    "let target={lx:128,ly:128,rx:128,ry:128},cur={lx:128,ly:128,rx:128,ry:128};"
    "function draw(){for(const s of ['l','r']){const box=el(s+'stick');const r=box.clientWidth/2-14;"
    "const x=cur[s+'x'],y=cur[s+'y'];"
    "const dot=el(s+'dot');dot.style.left=(box.clientWidth/2+((x-128)/127)*r)+'px';"
    "dot.style.top=(box.clientHeight/2+((y-128)/127)*r)+'px';}}"
    "function anim(){for(const k of ['lx','ly','rx','ry'])cur[k]+=(target[k]-cur[k])*0.35;draw();"
    "requestAnimationFrame(anim);}"
    "async function poll(){try{const s=await(await fetch(q('/api/state'))).json();"
    "target.lx=s.pad.lx;target.ly=s.pad.ly;target.rx=s.pad.rx;target.ry=s.pad.ry;"
    "el('mode').textContent=String(s.mode||'').replace('_',' ');"
    "el('frames').textContent=s.stats.frames;el('fps').textContent=s.stats.fps.toFixed(1)+' Hz';"
    "el('reports').textContent=s.stats.reports;el('fails').textContent=s.stats.submit_fail;"
    "el('kbd').textContent=s.input.keyboard?(s.devices.kb||'connected'):'not found';"
    "el('ms').textContent=s.input.mouse?(s.devices.ms||'connected'):'not found';"
    "el('btns').innerHTML=names.map(([n,b])=>`<span class=\"b ${s.pad.buttons&b?'on':''}\">${n}</span>`).join('');"
    "}catch(e){el('mode').textContent='disconnected';}}"
    "async function loadCfg(){try{const c=await(await fetch(q('/api/config'))).json();"
    "keys.forEach(k=>{const id=sid(k);if(c[k]!==undefined){el(id).value=c[k];el('v_'+id).textContent=(+c[k]).toFixed(id==='max_step'?0:2);}});"
    "el('save').disabled=!(c['webui.allow_write']===true||c['webui.allow_write']===1);"
    "el('foot').textContent=c['webui.allow_write']?'Write enabled. Changes apply within a second.':'Read-only: set webui.allow_write = 1 in config.ini.';"
    "}catch(e){}}"
    "keys.forEach(k=>{const id=sid(k);el(id).addEventListener('input',()=>el('v_'+id).textContent=(+el(id).value).toFixed(id==='max_step'?0:2));});"
    "el('save').addEventListener('click',async()=>{const body={};keys.forEach(k=>body[k]=+el(sid(k)).value);"
    "el('savestate').textContent='saving…';"
    "try{const r=await fetch(q('/api/config'),{method:'PUT',headers:{'Content-Type':'application/json','X-Mkb-Token':T},body:JSON.stringify(body)});"
    "el('savestate').textContent=r.ok?'saved':'error '+r.status;}catch(e){el('savestate').textContent='error';}});"
    "anim();poll();setInterval(poll,120);loadCfg();"
    "</script></body></html>";

/* ---- configuration specs ------------------------------------------------ */

typedef enum { SPEC_FLOAT, SPEC_INT, SPEC_BOOL } spec_type_t;

typedef struct {
    const char *key;
    spec_type_t type;
    double      min;
    double      max;
    double      dflt;
} cfg_spec_t;

static const cfg_spec_t k_specs[] = {
    { "mouse.sensitivity",    SPEC_FLOAT, 0.1, 10,    3.0 },
    { "mouse.ads_multiplier", SPEC_FLOAT, 0.1, 1.0,  0.45 },
    { "mouse.curve",          SPEC_FLOAT, 1.0, 3.0,   1.0 },
    { "mouse.deadzone",       SPEC_FLOAT, 0.0, 8.0,   0.5 },
    { "mouse.max_step",       SPEC_FLOAT, 1.0, 127.0, 127 },
    { "mouse.smoothing",      SPEC_FLOAT, 0.0, 1.0,   0.6 },
    { "mouse.y_ratio",        SPEC_FLOAT, 20.0, 300.0, 100 },
    { "mouse.invert_y",       SPEC_BOOL,  0.0, 1.0,   0 },
    { "safety.max_hold_ms",   SPEC_INT,   0,   60000, 20000 },
    { "safety.fail_limit",    SPEC_INT,   0,   10,    3 },
    { "webui.allow_write",    SPEC_BOOL,  0.0, 1.0,   0 },
    { "webui.port",           SPEC_INT,   1,   65535, 8099 },
    { "vehicle.auto",         SPEC_BOOL,  0.0, 1.0,   1 },
    { "analog.enabled",       SPEC_BOOL,  0.0, 1.0,   1 },
    { "analog.gain",          SPEC_FLOAT, 0.05, 2.0,  0.45 },
    { "analog.max",           SPEC_FLOAT, 20.0, 127.0, 110 },
    { "analog.gate",          SPEC_FLOAT, 0.0, 50.0,  3 },
    { "analog.settle_ms",     SPEC_INT,   0,   2000,  160 },
    { "analog.unlock",        SPEC_FLOAT, 1.0, 100.0, 12 },
    { "analog.step",          SPEC_FLOAT, 1.0, 40.0,  5 },
};

#define SPEC_COUNT (sizeof(k_specs) / sizeof(k_specs[0]))

static void split_key(const char *key, char *section, size_t scen, char *name, size_t nlen)
{
    const char *dot = strchr(key, '.');
    if (!dot) {
        snprintf(section, scen, "general");
        snprintf(name, nlen, "%s", key);
        return;
    }
    size_t slen = (size_t)(dot - key);
    if (slen >= scen) slen = scen - 1;
    memcpy(section, key, slen);
    section[slen] = '\0';
    snprintf(name, nlen, "%s", dot + 1);
}

static void json_ok(http_response_t *res, const char *body, size_t len)
{
    res->status = 200;
    res->content_type = "application/json";
    res->body = body;
    res->body_len = len;
}

static void json_error(http_response_t *res, int status, const char *msg)
{
    static char buf[256];
    int n = snprintf(buf, sizeof(buf), "{\"error\":\"%s\"}", msg);
    res->status = status;
    res->content_type = "application/json";
    res->body = buf;
    res->body_len = n > 0 ? (size_t)n : 0;
}

static void handle_state(http_response_t *res)
{
    static char buf[1024];
    state_pad_t pad;
    state_stats_t st;
    state_snapshot(&pad, &st);

    int n = snprintf(buf, sizeof(buf),
        "{\"mode\":\"%s\","
        "\"pad\":{\"buttons\":%u,\"lx\":%u,\"ly\":%u,\"rx\":%u,\"ry\":%u,\"l2\":%u,\"r2\":%u},"
        "\"input\":{\"keyboard\":%s,\"mouse\":%s},"
        "\"stats\":{\"frames\":%u,\"reports\":%u,\"submit_fail\":%u,\"fps\":%.1f},"
        "\"devices\":{\"kb\":\"%s\",\"ms\":\"%s\"}}",
        st.analog_mode ? "analog" : (st.vehicle_mode ? "vehicle" : "on_foot"),
        pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry, pad.l2, pad.r2,
        st.have_keyboard ? "true" : "false",
        st.have_mouse ? "true" : "false",
        st.frames, st.reports, st.submit_fail, st.fps,
        st.kb_name, st.ms_name);

    if (n < 0) { json_error(res, 500, "state"); return; }
    if ((size_t)n >= sizeof(buf)) n = (int)sizeof(buf) - 1;
    json_ok(res, buf, (size_t)n);
}

static void handle_version(http_response_t *res)
{
    static const char body[] =
        "{\"name\":\"mkb-global\",\"version\":\"" PAYLOAD_VERSION "\",\"api\":1}";
    json_ok(res, body, sizeof(body) - 1);
}

static void handle_config_get(const webui_ctx_t *ctx, http_response_t *res)
{
    static char buf[1024];
    cfg_t file;
    bool loaded = ctx && ctx->config_path && cfg_load(&file, ctx->config_path) == 0;
    size_t o = 0;

    o += (size_t)snprintf(buf + o, sizeof(buf) - o, "{");
    for (size_t i = 0; i < SPEC_COUNT && o < sizeof(buf) - 32; i++) {
        char section[32], name[48];
        split_key(k_specs[i].key, section, sizeof(section), name, sizeof(name));

        const char *v = loaded ? cfg_str(&file, section, name, NULL) : NULL;
        double value = k_specs[i].dflt;
        if (v) {
            if (k_specs[i].type == SPEC_BOOL) value = cfg_bool(&file, section, name, value != 0) ? 1 : 0;
            else value = atof(v);
        }

        if (k_specs[i].type == SPEC_BOOL)
            o += (size_t)snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%s",
                                  i ? "," : "", k_specs[i].key, value != 0 ? "true" : "false");
        else if (k_specs[i].type == SPEC_INT)
            o += (size_t)snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%d",
                                  i ? "," : "", k_specs[i].key, (int)value);
        else
            o += (size_t)snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%.3f",
                                  i ? "," : "", k_specs[i].key, value);
    }
    snprintf(buf + (o < sizeof(buf) ? o : sizeof(buf) - 2), 2, "}");
    json_ok(res, buf, strlen(buf));
}

static void handle_config_put(const webui_ctx_t *ctx, const http_request_t *req,
                              http_response_t *res)
{
    if (!ctx || !ctx->allow_write) { json_error(res, 403, "write disabled"); return; }
    if (!ctx->config_path || !req->body || req->body_len == 0) {
        json_error(res, 400, "empty body");
        return;
    }

    char body[HTTP_MAX_REQUEST];
    size_t blen = req->body_len < sizeof(body) - 1 ? req->body_len : sizeof(body) - 1;
    memcpy(body, req->body, blen);
    body[blen] = '\0';

    json_field_t fields[JSON_MAX_FIELDS];
    int n = json_parse_flat(body, fields, JSON_MAX_FIELDS);
    if (n < 0) { json_error(res, 400, "invalid json"); return; }
    if (n == 0) { json_error(res, 400, "no fields"); return; }

    cfg_t file;
    if (cfg_load(&file, ctx->config_path) != 0) { json_error(res, 500, "config unreadable"); return; }

    char applied[512];
    size_t a = 0;

    for (int i = 0; i < n; i++) {
        const cfg_spec_t *spec = NULL;
        for (size_t s = 0; s < SPEC_COUNT; s++)
            if (!strcmp(fields[i].key, k_specs[s].key)) { spec = &k_specs[s]; break; }

        if (!spec) { json_error(res, 400, "unknown key"); return; }
        if (spec->type == SPEC_BOOL && fields[i].type != JSON_BOOL) {
            json_error(res, 400, "expected boolean");
            return;
        }
        if (spec->type != SPEC_BOOL && fields[i].type != JSON_NUM) {
            json_error(res, 400, "expected number");
            return;
        }
        if (spec->type != SPEC_BOOL &&
            (fields[i].num < spec->min || fields[i].num > spec->max)) {
            json_error(res, 400, "value out of range");
            return;
        }

        char value[32];
        if (spec->type == SPEC_BOOL)
            snprintf(value, sizeof(value), "%d", fields[i].boolean ? 1 : 0);
        else if (spec->type == SPEC_INT)
            snprintf(value, sizeof(value), "%d", (int)fields[i].num);
        else
            snprintf(value, sizeof(value), "%.3f", fields[i].num);

        char section[32], name[48];
        split_key(spec->key, section, sizeof(section), name, sizeof(name));
        if (cfg_set(&file, section, name, value) != 0) {
            json_error(res, 500, "config full");
            return;
        }
        a += (size_t)snprintf(applied + a, sizeof(applied) - a, "%s\"%s\"",
                              a ? "," : "", spec->key);
    }

    if (cfg_save(&file, ctx->config_path) != 0) { json_error(res, 500, "save failed"); return; }

    static char out[640];
    int len = snprintf(out, sizeof(out), "{\"ok\":true,\"applied\":[%s]}", applied);
    json_ok(res, out, len > 0 ? (size_t)len : 0);
}

void webui_handler(const http_request_t *req, http_response_t *res, void *ctx)
{
    const webui_ctx_t *wctx = ctx;

    if (!strcmp(req->method, "GET") && !strcmp(req->path, "/")) {
        res->status = 200;
        res->content_type = "text/html; charset=utf-8";
        res->body = k_index_html;
        res->body_len = sizeof(k_index_html) - 1;
        return;
    }
    if (!strcmp(req->method, "GET") && !strcmp(req->path, "/api/version")) {
        handle_version(res);
        return;
    }
    if (!strcmp(req->method, "GET") && !strcmp(req->path, "/api/state")) {
        handle_state(res);
        return;
    }
    if (!strcmp(req->method, "GET") && !strcmp(req->path, "/api/config")) {
        handle_config_get(wctx, res);
        return;
    }
    if (!strcmp(req->method, "PUT") && !strcmp(req->path, "/api/config")) {
        handle_config_put(wctx, req, res);
        return;
    }

    json_error(res, 404, "not found");
}
