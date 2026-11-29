/*
 * webui.c — dashboard page and read-only JSON endpoints (v0.3 / W1)
 *
 * License: GPL-3.0-or-later
 */
#include "webui.h"

#include <stdio.h>
#include <string.h>

#include "app/state.h"

#define PAYLOAD_VERSION "0.2.0"

static const char k_index_html[] =
    "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>mkb-global</title><style>"
    ":root{color-scheme:dark}"
    "body{margin:0;font:15px/1.45 system-ui,sans-serif;background:#0b0620;color:#e8eefc;"
    "display:flex;justify-content:center;padding:24px}"
    "main{width:min(560px,100%)}"
    "h1{font-size:20px;margin:0 0 4px}h1 span{color:#ff5ad0}"
    ".sub{color:#8f9fc4;margin:0 0 20px;font-size:13px}"
    ".card{background:#140d2c;border:1px solid #2a1f52;border-radius:14px;padding:16px;margin-bottom:14px}"
    ".row{display:flex;justify-content:space-between;padding:3px 0;font-variant-numeric:tabular-nums}"
    ".k{color:#8f9fc4}"
    ".stick{position:relative;width:120px;height:120px;border-radius:50%;border:2px solid #2af0ff55;"
    "background:radial-gradient(circle at 50% 50%,#1b1140,#0d0820)}"
    ".dot{position:absolute;width:14px;height:14px;margin:-7px 0 0 -7px;border-radius:50%;"
    "background:#2af0ff;box-shadow:0 0 12px #2af0ff}"
    ".pad{display:flex;gap:24px;align-items:center;justify-content:center;padding:6px 0 2px}"
    ".lbl{text-align:center;font-size:12px;color:#8f9fc4;margin-top:6px}"
    ".btns{display:flex;gap:6px;flex-wrap:wrap;margin-top:10px}"
    ".b{padding:3px 8px;border-radius:999px;border:1px solid #3a2a66;font-size:12px;color:#8f9fc4}"
    ".b.on{background:#ff5ad022;border-color:#ff5ad0;color:#ffd7f2}"
    ".badge{display:inline-block;padding:2px 8px;border-radius:999px;font-size:12px;"
    "background:#2af0ff22;color:#9df6ff;border:1px solid #2af0ff55}"
    "footer{color:#5f6f92;font-size:12px;margin-top:18px}"
    "</style></head><body><main>"
    "<h1>mkb<span>·</span>global</h1>"
    "<p class=\"sub\">Mouse + keyboard for PS5 · live status</p>"
    "<div class=\"card\"><div class=\"row\"><span class=\"k\">Mode</span><span id=\"mode\" class=\"badge\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Frames</span><span id=\"frames\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Rate</span><span id=\"fps\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Reports</span><span id=\"reports\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Failed injections</span><span id=\"fails\">–</span></div></div>"
    "<div class=\"card\"><div class=\"pad\">"
    "<div><div class=\"stick\" id=\"lstick\"><div class=\"dot\" id=\"ldot\"></div></div><div class=\"lbl\">left</div></div>"
    "<div><div class=\"stick\" id=\"rstick\"><div class=\"dot\" id=\"rdot\"></div></div><div class=\"lbl\">right</div></div>"
    "</div><div class=\"btns\" id=\"btns\"></div></div>"
    "<div class=\"card\"><div class=\"row\"><span class=\"k\">Keyboard</span><span id=\"kbd\">–</span></div>"
    "<div class=\"row\"><span class=\"k\">Mouse</span><span id=\"ms\">–</span></div></div>"
    "<footer>Read-only dashboard. Configuration editing arrives in the next milestone.</footer>"
    "</main><script>"
    "const names=[['cross',0x4000],['circle',0x2000],['square',0x8000],['triangle',0x1000],"
    "['up',0x10],['down',0x40],['left',0x80],['right',0x20],['l1',0x400],['r1',0x800],"
    "['l2',0x100],['r2',0x200],['l3',2],['r3',4],['options',8],['touchpad',0x100000]];"
    "const el=id=>document.getElementById(id);"
    "function stick(box,dot,x,y){const r=box.clientWidth/2-14;"
    "dot.style.left=(box.clientWidth/2+((x-128)/127)*r)+'px';"
    "dot.style.top=(box.clientHeight/2+((y-128)/127)*r)+'px';}"
    "const T=new URLSearchParams(location.search).get('token')||'';"
    "async function tick(){try{const s=await (await fetch('/api/state?token='+encodeURIComponent(T))).json();"
    "el('mode').textContent=s.mode==='vehicle'?'vehicle':'on foot';"
    "el('frames').textContent=s.stats.frames;"
    "el('fps').textContent=s.stats.fps.toFixed(1)+' Hz';"
    "el('reports').textContent=s.stats.reports;"
    "el('fails').textContent=s.stats.submit_fail;"
    "el('kbd').textContent=s.input.keyboard?s.devices.kb||'connected':'not found';"
    "el('ms').textContent=s.input.mouse?s.devices.ms||'connected':'not found';"
    "stick(el('lstick'),el('ldot'),s.pad.lx,s.pad.ly);stick(el('rstick'),el('rdot'),s.pad.rx,s.pad.ry);"
    "el('btns').innerHTML=names.map(([n,b])=>`<span class=\"b ${s.pad.buttons&b?'on':''}\">${n}</span>`).join('');"
    "}catch(e){el('mode').textContent='disconnected';}}"
    "tick();setInterval(tick,200);"
    "</script></body></html>";

static void json_ok(http_response_t *res, const char *body, size_t len)
{
    res->status = 200;
    res->content_type = "application/json";
    res->body = body;
    res->body_len = len;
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
        st.vehicle_mode ? "vehicle" : "on_foot",
        pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry, pad.l2, pad.r2,
        st.have_keyboard ? "true" : "false",
        st.have_mouse ? "true" : "false",
        st.frames, st.reports, st.submit_fail, st.fps,
        st.kb_name, st.ms_name);

    if (n < 0) { res->status = 500; return; }
    if ((size_t)n >= sizeof(buf)) n = (int)sizeof(buf) - 1;
    json_ok(res, buf, (size_t)n);
}

static void handle_version(http_response_t *res)
{
    static const char body[] =
        "{\"name\":\"mkb-global\",\"version\":\"" PAYLOAD_VERSION "\",\"api\":1}";
    json_ok(res, body, sizeof(body) - 1);
}

void webui_handler(const http_request_t *req, http_response_t *res, void *ctx)
{
    (void)ctx;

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

    static const char nf[] = "{\"error\":\"not found\"}";
    res->status = 404;
    res->content_type = "application/json";
    res->body = nf;
    res->body_len = sizeof(nf) - 1;
}
