/*
 * webui.c — dashboard, live state and configuration API (v0.3 W1/W2)
 *
 * License: GPL-3.0-or-later
 */
#include "webui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/state.h"
#include "common/log.h"
#include "common/notify.h"
#include "config/bindings.h"
#include "config/config.h"
#include "net/json.h"

#define PAYLOAD_VERSION "0.3.1"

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
    ".prow{display:flex;justify-content:space-between;align-items:center;gap:8px;padding:6px 0;"
    "border-top:1px solid #2a1f52;font-size:13px}"
    ".prow:first-child{border-top:0}"
    ".pbtns{display:flex;gap:6px}"
    ".pbtns button{padding:5px 9px;font-size:12px;background:#1d1440;color:#c9d4ee;"
    "border:1px solid #3a2a66}"
    ".pbtns button.on{background:#ff5ad022;border-color:#ff5ad0;color:#ffd7f2}"
    ".mbrow{display:flex;align-items:center;gap:6px;padding:3px 0;font-size:12px}"
    ".mbrow .k{width:56px}"
    ".mbrow select{flex:1;min-width:0}"
    ".mbrow input[type=number]{width:62px}"
    ".krow{display:flex;justify-content:space-between;align-items:center;gap:8px;"
    "padding:3px 0;font-size:12px;border-top:1px solid #241a48}"
    ".krow:first-child{border-top:0}"
    ".krow button{padding:2px 8px;font-size:11px;background:#1d1440;color:#c9d4ee;"
    "border:1px solid #3a2a66}"
    "textarea{width:100%;box-sizing:border-box;background:#0d0820;color:#c9d4ee;"
    "border:1px solid #2a1f52;border-radius:8px;font:12px/1.4 ui-monospace,monospace;padding:8px}"
    "input.cap,select{background:#0d0820;color:#c9d4ee;border:1px solid #2a1f52;"
    "border-radius:8px;padding:6px;font-size:12px}"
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
    "<div class=\"row\"><span class=\"k\">Write token</span>"
    "<span><input id=\"tok\" class=\"cap\" type=\"password\" size=\"24\" "
    "placeholder=\"optional, for saving\"><button id=\"toksave\">Use</button></span></div>"
    "<div class=\"row\"><span class=\"k\"><button id=\"save\" disabled>Save</button></span>"
    "<span id=\"savestate\" class=\"k\"></span></div></div>"
    "<div class=\"card\"><h2>Profiles</h2>"
    "<div id=\"profiles\" class=\"k\">–</div>"
    "<div class=\"row\"><span><button id=\"pauto\">Auto by title</button></span>"
    "<span id=\"autostate\" class=\"k\"></span></div>"
    "<div class=\"row\"><span class=\"k\">Import or edit JSON</span></div>"
    "<textarea id=\"profjson\" rows=\"8\" spellcheck=\"false\" "
    "placeholder=\"{ &quot;schema&quot;: 1, &quot;id&quot;: ... }\"></textarea>"    "<div class=\"row\"><span class=\"k\">New profile</span>"
    "<span><input id=\"pid\" class=\"cap\" placeholder=\"id\" size=\"10\">"
    "<input id=\"pname\" class=\"cap\" placeholder=\"name\" size=\"12\">"
    "<input id=\"ptitle\" class=\"cap\" placeholder=\"PPSA…\" size=\"8\">"
    "<button id=\"pnew\">Create</button></span></div>"
    "<div class=\"row\"><span class=\"k\">Movement</span>"
    "<span><input id=\"mv_up\" class=\"cap\" data-mv=\"up\" readonly size=\"4\" placeholder=\"up\">"
    "<input id=\"mv_down\" class=\"cap\" data-mv=\"down\" readonly size=\"4\" placeholder=\"down\">"
    "<input id=\"mv_left\" class=\"cap\" data-mv=\"left\" readonly size=\"4\" placeholder=\"left\">"
    "<input id=\"mv_right\" class=\"cap\" data-mv=\"right\" readonly size=\"4\" placeholder=\"right\">"
    "</span></div>"
    "<div id=\"mbbox\"></div>"
    "<div id=\"keybox\" style=\"margin:4px 0 8px\"></div>"

    "<div class=\"row\"><span class=\"k\">Add key</span>"
    "<span><input id=\"capkey\" class=\"cap\" readonly placeholder=\"press a key\" size=\"10\">"
    "<select id=\"capbtn\"></select> <button id=\"capadd\">Add</button></span></div>"
    "<div class=\"row\"><span id=\"capstate\" class=\"k\"></span></div>"
    "<div class=\"row\"><span><button id=\"psave\">Save profile</button></span>"
    "<span id=\"pstate\" class=\"k\"></span></div></div>"
    "<div class=\"card\"><h2>Community</h2>"
    "<div id=\"hub\" class=\"k\">–</div>"
    "<div class=\"row\"><span><button id=\"hubrefresh\">Refresh</button></span>"
    "<span id=\"hubstate\" class=\"k\"></span></div></div>"
    "<div class=\"card help\"><h2>How to use</h2>"
    "<p><b>Start</b> — Payload Manager → <code>mkb-global</code> → Run. Turn off or unplug "
    "physical controllers: the console gives slot 1 to a real pad and games follow it.</p>"
    "<p><b>Stop</b> — write <code>stop</code> into <code>/data/mkb/mode</code>, or use Payload Manager.</p>"
    "<p><b>On foot</b> — WASD move · mouse look · LMB fire · RMB aim · Space jump · Shift sprint (L3) "
    "· Ctrl crouch (Circle) · E · F · C · G · arrows d-pad · M PS · Esc Options · Tab touchpad.</p>"
    "<p><b>Vehicle</b> — automatic in GTA VI. <code>V</code> overrides manually for 8 seconds, then "
    "auto resumes. W throttle · S brake · A/D steer · mouse camera.</p>"
    "<p><b>Profiles</b> — GTA VI loads <code>gta6</code> automatically. For other games create or "
    "import a profile and press <b>use</b>; <b>Auto by title</b> lets the payload pick by title id.</p>"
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
    "let T=new URLSearchParams(location.search).get('token')||'';"
    "try{if(!T)T=localStorage.getItem('mkbToken')||'';if(T)localStorage.setItem('mkbToken',T);}catch(e){}"
    "const el=id=>document.getElementById(id);"
    "el('tok').value=T;"
    "function tokenUi(c){const on=!(c&&c['webui.protect_writes']===false);"
    "el('tok').parentElement.parentElement.style.display=on?'':'none';"
    "el('savestate').textContent=on?(T?'':'token needed for saving'):'writes open (trusted LAN)';}"
    "el('toksave').addEventListener('click',()=>{T=el('tok').value.trim();"
    "try{localStorage.setItem('mkbToken',T);}catch(e){}"
    "el('savestate').textContent=T?'token saved':'token cleared';});"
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
    "tokenUi(c);el('foot').textContent=c['webui.allow_write']?'Write enabled. Changes apply within a second.':'Read-only: set webui.allow_write = 1 in config.ini.';"
    "}catch(e){}}"
    "keys.forEach(k=>{const id=sid(k);el(id).addEventListener('input',()=>el('v_'+id).textContent=(+el(id).value).toFixed(id==='max_step'?0:2));});"
    "el('save').addEventListener('click',async()=>{const body={};keys.forEach(k=>body[k]=+el(sid(k)).value);"
    "el('savestate').textContent='saving…';"
    "try{const r=await fetch(q('/api/config'),{method:'PUT',headers:{'Content-Type':'application/json','X-Mkb-Token':T},body:JSON.stringify(body)});"
    "el('savestate').textContent=r.ok?'saved':(r.status===401?'token required — enter it above':'error '+r.status);}catch(e){el('savestate').textContent='error';}});"
    "const esc=s=>String(s==null?'':s).replace(/[&<>\"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','\"':'&quot;',\"'\":'&#39;'}[c]));"
    "async function loadProfiles(){try{const j=await(await fetch(q('/api/bindings'))).json();const box=el('profiles');"
    "if(!j.profiles||!j.profiles.length){box.innerHTML='<span class=\"k\">no profiles in '+esc(j.dir)+'</span>';return;}"
    "box.innerHTML=j.profiles.map(p=>`<div class=\"prow\"><span>${esc(p.name||p.id)} <span class=\"k\">(${esc(p.id)}${p.title_id&&p.title_id!=='*'?' \\u00b7 '+esc(p.title_id):''})</span></span><span class=\"pbtns\"><button data-a=\"on\" data-id=\"${esc(p.id)}\"${p.id===j.active?' class=\"on\"':''}>${p.id===j.active?'active':'use'}</button><button data-a=\"edit\" data-id=\"${esc(p.id)}\">edit</button><button data-a=\"del\" data-id=\"${esc(p.id)}\">del</button></span></div>`).join('');"
    "}catch(e){el('profiles').textContent='disconnected';}}"
    "el('profiles').addEventListener('click',async ev=>{const b=ev.target.closest('button');if(!b)return;const id=b.dataset.id,act=b.dataset.a;"
    "if(act==='on'){await fetch(q('/api/bindings/'+encodeURIComponent(id)+'/activate'),{method:'POST',headers:{'X-Mkb-Token':T}});}"
    "if(act==='edit'){const r=await fetch(q('/api/bindings/'+encodeURIComponent(id)));const txt=await r.text();el('profjson').value=txt;try{renderEditor(JSON.parse(txt));}catch(e){}el('pstate').textContent='editing '+id;}"
    "if(act==='del'){if(!confirm('Delete '+id+'?'))return;await fetch(q('/api/bindings/'+encodeURIComponent(id)),{method:'DELETE',headers:{'X-Mkb-Token':T}});}"
    "loadProfiles();});"
    "el('pauto').addEventListener('click',async()=>{"
    "const r=await fetch(q('/api/bindings/auto'),{method:'POST',headers:{'X-Mkb-Token':T}});"
    "el('autostate').textContent=r.ok?'automatic selection on':'error '+r.status;loadProfiles();});"
    "el('psave').addEventListener('click',async()=>{let prof;try{prof=JSON.parse(el('profjson').value);}catch(e){el('pstate').textContent='invalid JSON';return;}if(!prof.id){el('pstate').textContent='missing id';return;}"
    "const r=await fetch(q('/api/bindings/'+encodeURIComponent(prof.id)),{method:'PUT',headers:{'Content-Type':'application/json','X-Mkb-Token':T},body:JSON.stringify(prof,null,2)});"
    "el('pstate').textContent=r.ok?'saved':(r.status===401?'token required — enter it above':'error '+r.status+': '+(await r.text()).slice(0,80));loadProfiles();});"
    "const BTNNAMES=['cross','circle','square','triangle','up','down','left','right','l1','r1','l2','r2','l3','r3','options','create','ps','touchpad'];"
    "el('capbtn').innerHTML=BTNNAMES.map(n=>`<option>${n}</option>`).join('');"
    "const HID={Space:'space',Enter:'enter',Escape:'escape',Tab:'tab',Backspace:'backspace',CapsLock:'caps',Minus:'minus',Equal:'equal',BracketLeft:'lbracket',BracketRight:'rbracket',Backslash:'backslash',Semicolon:'semicolon',Quote:'quote',Backquote:'grave',Comma:'comma',Period:'period',Slash:'slash',ArrowUp:'up',ArrowDown:'down',ArrowLeft:'left',ArrowRight:'right',Insert:'insert',Home:'home',PageUp:'pageup',Delete:'delete',End:'end',PageDown:'pagedown',ShiftLeft:'lshift',ShiftRight:'rshift',ControlLeft:'lctrl',ControlRight:'rctrl',AltLeft:'lalt',AltRight:'ralt'};"
    "for(let i=0;i<26;i++)HID['Key'+String.fromCharCode(65+i)]=String.fromCharCode(97+i);"
    "for(let i=0;i<10;i++)HID['Digit'+i]=String(i);"
    "for(let i=1;i<=12;i++)HID['F'+i]='f'+i;"
    "const MVFIELDS=['up','down','left','right'];"
    "const MBFIELDS=['left','right','middle','side1','side2'];"
    "const DEFMOVE={up:'w',down:'s',left:'a',right:'d'};"
    "const DEFMB={left:{pad:'r2',analog:255},right:{pad:'l2',analog:255},middle:{pad:'l1',analog:0}};"
    "const DEFKEYS=[{key:'space',button:'cross'},{key:'e',button:'square'},{key:'f',button:'triangle'},{key:'c',button:'r1'},{key:'tab',button:'touchpad'},{key:'escape',button:'options'},{key:'enter',button:'create'},{key:'m',button:'ps'},{key:'up',button:'up'},{key:'down',button:'down'},{key:'left',button:'left'},{key:'right',button:'right'},{key:'g',button:'r3'}];"
    "function getProf(){try{return JSON.parse(el('profjson').value);}catch(e){return null;}}"
    "function renderEditor(p){"
    "  const mv=(p&&p.movement)||DEFMOVE;"
    "  MVFIELDS.forEach(f=>{el('mv_'+f).value=(mv&&mv[f])||DEFMOVE[f];});"
    "  const mb=(p&&p.mouse_buttons)||{};"
    "  el('mbbox').innerHTML=MBFIELDS.map(n=>{const cur=(mb&&mb[n])||DEFMB[n]||{pad:'',analog:0};"
    "    const opts='<option value=\"\">—</option>'+BTNNAMES.map(b=>'<option '+(b===cur.pad?'selected':'')+'>'+b+'</option>').join('');"
    "    return '<div class=\"mbrow\"><span class=\"k\">'+n+'</span><select data-mb=\"'+n+'\">'+opts+'</select><input data-ana=\"'+n+'\" type=\"number\" min=\"0\" max=\"255\" value=\"'+(cur.analog||0)+'\"></div>';}).join('');"
    "  const keys=(p&&p.keys)||[];"
    "  el('keybox').innerHTML=keys.length?keys.map((k,i)=>'<div class=\"krow\"><span>'+esc(k.key||'')+' → '+esc(k.button||'')+(k.note?' <span class=\"k\">'+esc(k.note)+'</span>':'')+'</span><button data-ki=\"'+i+'\">×</button></div>').join(''):'<div class=\"k\">no key bindings yet</div>';"
    "  if(p){el('pid').value=p.id||'';el('pname').value=p.name||'';el('ptitle').value=(p.game&&p.game.title_id)||'';}"
    "}"
    "function setProf(p){el('profjson').value=JSON.stringify(p,null,2);renderEditor(p);}"
    "function mutate(fn){const p=getProf();if(!p){el('capstate').textContent='load or create a profile first';return;}fn(p);setProf(p);}"
    "let captureEl=null;"
    "function startCapture(e){captureEl=e;el('capstate').textContent='press a key… (Esc cancels)';}"
    "el('capkey').addEventListener('focus',()=>startCapture(el('capkey')));"
    "MVFIELDS.forEach(f=>el('mv_'+f).addEventListener('focus',()=>startCapture(el('mv_'+f))));"
    "document.addEventListener('keydown',e=>{if(!captureEl)return;e.preventDefault();e.stopPropagation();"
    "  if(e.code==='Escape'){const t=captureEl;captureEl=null;t.blur();el('capstate').textContent='cancelled';return;}"
    "  const n=HID[e.code]||'';const target=captureEl;captureEl=null;target.value=n;"
    "  if(n&&target.dataset.mv){const f=target.dataset.mv;if(!getProf()){target.value='';el('capstate').textContent='create or load a profile first';return;}mutate(p=>{p.movement=p.movement||{};p.movement[f]=n;});el('capstate').textContent='movement '+f+' = '+n;}"
    "  else{el('capstate').textContent=n?'captured '+n:'unsupported key: '+e.code;}"
    "  target.blur();},true);"
    "el('capadd').addEventListener('click',()=>{const k=el('capkey').value,b=el('capbtn').value;"
    "  if(!k){el('capstate').textContent='capture a key first';return;}"
    "  let p=getProf();if(!p)p={schema:1,id:'new-profile',name:'New profile',keys:[]};"
    "  if(!p.keys)p.keys=[];p.keys=p.keys.filter(x=>x&&x.key!==k);p.keys.push({key:k,button:b});"
    "  setProf(p);el('capstate').textContent='added '+k+' → '+b+'; press Save profile';});"
    "el('pnew').addEventListener('click',()=>{"
    "  const id=(el('pid').value||'').trim().toLowerCase();"
    "  const nm=(el('pname').value||'').trim();"
    "  const title=(el('ptitle').value||'').trim();"
    "  if(!/^[a-z0-9][a-z0-9._-]{1,62}$/.test(id)){el('pstate').textContent='invalid id (lowercase, 2..63 chars)';return;}"
    "  let base=getProf();"
    "  if(!base)base={schema:1,keys:JSON.parse(JSON.stringify(DEFKEYS)),modifiers:{shift:'l3',ctrl:'circle'},mouse_buttons:JSON.parse(JSON.stringify(DEFMB)),movement:Object.assign({},DEFMOVE)};"
    "  const p=JSON.parse(JSON.stringify(base));"
    "  p.schema=1;p.id=id;p.name=nm||id;"
    "  p.game=Object.assign({},p.game||{});p.game.title_id=title||'*';if(title){delete p.game.name;delete p.game.versions;}"
    "  p.movement=Object.assign({},DEFMOVE,p.movement||{});"
    "  p.mouse_buttons=Object.assign({},JSON.parse(JSON.stringify(DEFMB)),p.mouse_buttons||{});"
    "  if(!p.keys)p.keys=[];"
    "  setProf(p);el('pstate').textContent='created — press Save profile';});"
    "el('mbbox').addEventListener('change',ev=>{const t=ev.target;"
    "  if(t.dataset.mb!==undefined){const n=t.dataset.mb,pad=t.value;"
    "    mutate(p=>{p.mouse_buttons=p.mouse_buttons||{};if(!pad)delete p.mouse_buttons[n];"
    "      else{const cur=p.mouse_buttons[n]||{pad:'',analog:0};cur.pad=pad;p.mouse_buttons[n]=cur;}});}"
    "  else if(t.dataset.ana!==undefined){const n=t.dataset.ana;"
    "    const v=Math.max(0,Math.min(255,parseInt(t.value||'0',10)||0));"
    "    mutate(p=>{p.mouse_buttons=p.mouse_buttons||{};const cur=p.mouse_buttons[n];if(cur)cur.analog=v;});}});"
    "el('keybox').addEventListener('click',ev=>{const b=ev.target.closest('button');if(!b)return;"
    "  mutate(p=>{if(p.keys)p.keys.splice(+b.dataset.ki,1);});});"
    "renderEditor(null);"
    "const HUB='https://raw.githubusercontent.com/rbalage/mkb-global/main/bindings/';"
    "async function refreshHub(){el('hubstate').textContent='loading…';"
    "try{const j=await(await fetch(HUB+'index.json?ts='+Date.now(),{cache:'no-store'})).json();"
    "const box=el('hub');"
    "if(!j.profiles||!j.profiles.length){box.innerHTML='<span class=\"k\">no profiles</span>';el('hubstate').textContent='';return;}"
    "box.innerHTML=j.profiles.map(e=>`<div class=\"prow\"><span>${esc(e.name||e.id)} <span class=\"k\">(${esc(e.id)}${e.title_id&&e.title_id!=='*'?' \\u00b7 '+esc(e.title_id):''})</span></span><span class=\"pbtns\"><button data-a=\"i\" data-id=\"${esc(e.id)}\" data-file=\"${esc(e.file)}\" data-sha=\"${esc(e.sha256)}\">install</button><button data-a=\"u\" data-id=\"${esc(e.id)}\" data-file=\"${esc(e.file)}\" data-sha=\"${esc(e.sha256)}\">use</button></span></div>`).join('');"
    "el('hubstate').textContent='';}catch(e){el('hubstate').textContent='offline or CORS error';}}"
    "el('hubrefresh').addEventListener('click',refreshHub);"
    "el('hub').addEventListener('click',async ev=>{const b=ev.target.closest('button');if(!b)return;"
    "const id=b.dataset.id,file=b.dataset.file,sha=b.dataset.sha,use=b.dataset.a==='u';"
    "el('hubstate').textContent='downloading '+id+'…';"
    "try{const r=await fetch(HUB+file,{cache:'no-store'});if(!r.ok)throw new Error('http '+r.status);"
    "const text=await r.text();const got=sha256hex(text);"
    "if(sha&&got!==sha){el('hubstate').textContent='checksum mismatch — not installed';return;}"
    "const put=await fetch(q('/api/bindings/'+encodeURIComponent(id)),{method:'PUT',headers:{'Content-Type':'application/json','X-Mkb-Token':T},body:text});"
    "if(!put.ok){el('hubstate').textContent='install failed: '+(await put.text()).slice(0,80);return;}"
    "if(use)await fetch(q('/api/bindings/'+encodeURIComponent(id)+'/activate'),{method:'POST',headers:{'X-Mkb-Token':T}});"
    "el('hubstate').textContent='installed '+id+(use?' and activated':'');loadProfiles();}"
    "catch(e){el('hubstate').textContent='failed: '+e.message;}});"
    "const rotr=(x,n)=>(x>>>n)|(x<<(32-n));"
    "function sha256hex(str){"
    "const K=new Uint32Array([0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2]);"
    "const enc=new TextEncoder().encode(str),bitLen=enc.length*8;"
    "const buf=new Uint8Array((((enc.length+9)+63)>>6)<<6);buf.set(enc);buf[enc.length]=0x80;"
    "const dv=new DataView(buf.buffer);dv.setUint32(buf.length-4,bitLen>>>0);dv.setUint32(buf.length-8,Math.floor(bitLen/4294967296));"
    "let H=[0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19];"
    "const w=new Uint32Array(64);"
    "for(let i=0;i<buf.length;i+=64){"
    "for(let t=0;t<16;t++)w[t]=dv.getUint32(i+t*4);"
    "for(let t=16;t<64;t++){const s0=(rotr(w[t-15],7)^rotr(w[t-15],18)^(w[t-15]>>>3));const s1=(rotr(w[t-2],17)^rotr(w[t-2],19)^(w[t-2]>>>10));w[t]=(w[t-16]+s0+w[t-7]+s1)>>>0;}"
    "let a=H[0],b=H[1],c=H[2],d=H[3],e=H[4],f=H[5],g=H[6],h=H[7];"
    "for(let t=0;t<64;t++){const S1=rotr(e,6)^rotr(e,11)^rotr(e,25);const ch=(e&f)^(~e&g);const t1=(h+S1+ch+K[t]+w[t])>>>0;"
    "const S0=rotr(a,2)^rotr(a,13)^rotr(a,22);const maj=(a&b)^(a&c)^(b&c);const t2=(S0+maj)>>>0;"
    "h=g;g=f;f=e;e=(d+t1)>>>0;d=c;c=b;b=a;a=(t1+t2)>>>0;}"
    "H=[(H[0]+a)>>>0,(H[1]+b)>>>0,(H[2]+c)>>>0,(H[3]+d)>>>0,(H[4]+e)>>>0,(H[5]+f)>>>0,(H[6]+g)>>>0,(H[7]+h)>>>0];}"
    "return H.map(x=>x.toString(16).padStart(8,'0')).join('');}"
    "anim();poll();setInterval(poll,120);loadCfg();loadProfiles();refreshHub();"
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
    { "mouse.sensitivity",    SPEC_FLOAT, 0.1, 10,    6.0 },
    { "mouse.ads_multiplier", SPEC_FLOAT, 0.1, 1.0,  0.45 },
    { "mouse.curve",          SPEC_FLOAT, 1.0, 3.0,   1.0 },
    { "mouse.deadzone",       SPEC_FLOAT, 0.0, 8.0,   0.5 },
    { "mouse.max_step",       SPEC_FLOAT, 1.0, 127.0, 127 },
    { "mouse.smoothing",      SPEC_FLOAT, 0.0, 1.0,   0.6 },
    { "mouse.y_ratio",        SPEC_FLOAT, 20.0, 300.0, 100 },
    { "mouse.invert_y",       SPEC_BOOL,  0.0, 1.0,   0 },
    { "safety.max_hold_ms",   SPEC_INT,   0,   60000, 8000 },
    { "safety.fail_limit",    SPEC_INT,   0,   10,    3 },
    { "webui.allow_write",    SPEC_BOOL,  0.0, 1.0,   0 },
    { "webui.protect_writes", SPEC_BOOL,  0.0, 1.0,   1 },
    { "webui.port",           SPEC_INT,   1,   65535, 8099 },
    { "vehicle.auto",         SPEC_BOOL,  0.0, 1.0,   1 },
    { "analog.enabled",       SPEC_BOOL,  0.0, 1.0,   1 },
    { "analog.gain",          SPEC_FLOAT, 0.05, 2.0,  0.10 },
    { "analog.max",           SPEC_FLOAT, 20.0, 127.0, 127 },
    { "analog.gate",          SPEC_FLOAT, 0.0, 50.0,  3 },
    { "analog.settle_ms",     SPEC_INT,   0,   2000,  160 },
    { "analog.unlock",        SPEC_FLOAT, 1.0, 100.0, 20 },
    { "analog.step",          SPEC_FLOAT, 1.0, 40.0,  2 },
};

#define SPEC_COUNT (sizeof(k_specs) / sizeof(k_specs[0]))

/* The HTTP server is single-threaded; a shared config scratch keeps ~25 KB off
 * the handler stack (the payload's thread stack is small). */
static cfg_t g_cfg;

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
    cfg_t *filep = &g_cfg;
    bool loaded = ctx && ctx->config_path && cfg_load(filep, ctx->config_path) == 0;
    size_t o = 0;

    o += (size_t)snprintf(buf + o, sizeof(buf) - o, "{");
    for (size_t i = 0; i < SPEC_COUNT && o + 96 < sizeof(buf); i++) {
        char section[32], name[48];
        split_key(k_specs[i].key, section, sizeof(section), name, sizeof(name));

        const char *v = loaded ? cfg_str(filep, section, name, NULL) : NULL;
        double value = k_specs[i].dflt;
        if (v) {
            if (k_specs[i].type == SPEC_BOOL) value = cfg_bool(filep, section, name, value != 0) ? 1 : 0;
            else {
                value = atof(v);
                if (value != value || value > 1e30 || value < -1e30) value = k_specs[i].dflt;
            }
        }

        int n;
        if (k_specs[i].type == SPEC_BOOL)
            n = snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%s",
                         i ? "," : "", k_specs[i].key, value != 0 ? "true" : "false");
        else if (k_specs[i].type == SPEC_INT)
            n = snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%d",
                         i ? "," : "", k_specs[i].key, (int)value);
        else
            n = snprintf(buf + o, sizeof(buf) - o, "%s\"%s\":%.3f",
                         i ? "," : "", k_specs[i].key, value);
        if (n < 0 || (size_t)n >= sizeof(buf) - o) { o = sizeof(buf) - 1; break; }
        o += (size_t)n;
    }
    if (o + 2 <= sizeof(buf)) { buf[o++] = '}'; buf[o] = '\0'; }
    else { buf[sizeof(buf) - 2] = '}'; buf[sizeof(buf) - 1] = '\0'; }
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

    cfg_t *filep = &g_cfg;
    if (cfg_load(filep, ctx->config_path) != 0) { json_error(res, 500, "config unreadable"); return; }

    char applied[512];
    size_t a = 0;
    char note[220];
    size_t nl = 0;
    int changed = 0;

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

        /* Notify only real changes: a dashboard Save sends every slider. */
        const char *oldstr = cfg_str(filep, section, name, NULL);
        double oldnum = oldstr ? atof(oldstr) : spec->dflt;
        bool differs;
        if (spec->type == SPEC_BOOL)
            differs = (fields[i].boolean ? 1 : 0) != (oldstr ? (atoi(oldstr) != 0) : (spec->dflt != 0));
        else if (spec->type == SPEC_INT)
            differs = (int)fields[i].num != (int)oldnum;
        else {
            double d = (double)fields[i].num - oldnum;
            if (d < 0) d = -d;
            differs = d > 0.0005;
        }

        if (cfg_set(filep, section, name, value) != 0) {
            json_error(res, 500, "config full");
            return;
        }
        if (a + 72 > sizeof(applied)) {
            json_error(res, 500, "too many keys");
            return;
        }
        a += (size_t)snprintf(applied + a, sizeof(applied) - a, "%s\"%s\"",
                              a ? "," : "", spec->key);

        if (differs && changed < 3) {
            char disp[32];
            if (spec->type == SPEC_BOOL)
                snprintf(disp, sizeof(disp), "%s", fields[i].boolean ? "on" : "off");
            else if (spec->type == SPEC_INT)
                snprintf(disp, sizeof(disp), "%d", (int)fields[i].num);
            else
                snprintf(disp, sizeof(disp), "%g", fields[i].num);

            if (nl == 0) nl += (size_t)snprintf(note + nl, sizeof(note) - nl, "mkb-global settings");
            if (nl + 48 < sizeof(note))
                nl += (size_t)snprintf(note + nl, sizeof(note) - nl, "\n%s %s", name, disp);
        }
        if (differs) changed++;
    }

    if (cfg_save(filep, ctx->config_path) != 0) { json_error(res, 500, "save failed"); return; }

    if (changed > 0) {
        if (changed > 3 && nl + 8 < sizeof(note))
            snprintf(note + nl, sizeof(note) - nl, "\n+%d more", changed - 3);
        ps5_notify(note);
        log_info("config notification: %s", note);
    }

    static char out[640];
    int len = snprintf(out, sizeof(out), "{\"ok\":true,\"applied\":[%s]}", applied);
    json_ok(res, out, len > 0 ? (size_t)len : 0);
}


/* ---- bindings API ------------------------------------------------------- */

static size_t appf(char *buf, size_t cap, size_t o, const char *fmt, ...)
{
    if (o >= cap) return cap;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + o, cap - o, fmt, ap);
    va_end(ap);
    if (n < 0) return o;
    size_t next = o + (size_t)n;
    return next < cap ? next : cap;
}

static size_t app_esc(char *buf, size_t cap, size_t o, const char *s)
{
    if (!s) s = "";
    for (; *s && o + 7 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            buf[o++] = '\\';
            buf[o++] = (char)c;
        } else if (c < 0x20) {
            o = appf(buf, cap, o, "\\u%04x", c);
        } else {
            buf[o++] = (char)c;
        }
    }
    return o;
}

static const char *bindings_dir_of(const webui_ctx_t *ctx)
{
    if (ctx && ctx->bindings_dir && ctx->bindings_dir[0]) return ctx->bindings_dir;
    return "/data/mkb/bindings";
}

/* "/api/bindings/<id>" or ".../<id>/activate" → id (+ flag). */
static int bindings_id_from_path(const char *path, char *id, size_t n, bool *activate)
{
    static const char prefix[] = "/api/bindings/";
    size_t plen = sizeof(prefix) - 1;
    if (strncmp(path, prefix, plen) != 0) return 0;

    const char *rest = path + plen;
    size_t len = strlen(rest);
    *activate = false;
    static const char act[] = "/activate";
    size_t alen = sizeof(act) - 1;
    if (len > alen && !strcmp(rest + len - alen, act)) {
        *activate = true;
        len -= alen;
    }
    if (len == 0 || len >= n) return 0;
    for (size_t i = 0; i < len; i++)
        if (rest[i] == '/') return 0;
    memcpy(id, rest, len);
    id[len] = '\0';
    return 1;
}

static void handle_bindings_list(const webui_ctx_t *ctx, http_response_t *res)
{
    static char buf[16384];
    static binding_meta_t list[BINDING_META_MAX];
    int n = binding_list(bindings_dir_of(ctx), list, BINDING_META_MAX);

    const char *active = "";
    if (ctx && ctx->config_path && cfg_load(&g_cfg, ctx->config_path) == 0)
        active = cfg_str(&g_cfg, "bindings", "active", "");

    size_t o = 0;
    o = appf(buf, sizeof(buf), o, "{\"active\":\"");
    o = app_esc(buf, sizeof(buf), o, active);
    o = appf(buf, sizeof(buf), o, "\",\"dir\":\"");
    o = app_esc(buf, sizeof(buf), o, bindings_dir_of(ctx));
    o = appf(buf, sizeof(buf), o, "\",\"profiles\":[");
    for (int i = 0; i < n && o + 420 < sizeof(buf); i++) {
        o = appf(buf, sizeof(buf), o, "%s{\"id\":\"", i ? "," : "");
        o = app_esc(buf, sizeof(buf), o, list[i].id);
        o = appf(buf, sizeof(buf), o, "\",\"name\":\"");
        o = app_esc(buf, sizeof(buf), o, list[i].name);
        o = appf(buf, sizeof(buf), o, "\",\"title_id\":\"");
        o = app_esc(buf, sizeof(buf), o, list[i].title_id);
        o = appf(buf, sizeof(buf), o, "\",\"size\":%u}", list[i].size);
    }
    o = appf(buf, sizeof(buf), o, "]}");
    if (o >= sizeof(buf)) o = sizeof(buf) - 1;
    buf[o] = '\0';
    json_ok(res, buf, strlen(buf));
}

static void handle_binding_get(const webui_ctx_t *ctx, const char *id, http_response_t *res)
{
    static char buf[8192];
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.json", bindings_dir_of(ctx), id);

    FILE *fp = fopen(path, "rb");
    if (!fp) { json_error(res, 404, "profile not found"); return; }
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); json_error(res, 500, "read failed"); return; }
    long sz = ftell(fp);
    rewind(fp);
    if (sz < 0 || sz >= (long)sizeof(buf)) {
        fclose(fp);
        json_error(res, 500, "profile too large");
        return;
    }
    size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    buf[n] = '\0';

    res->status = 200;
    res->content_type = "application/json";
    res->body = buf;
    res->body_len = n;
}

static void handle_binding_put(const webui_ctx_t *ctx, const http_request_t *req,
                               const char *id, http_response_t *res)
{
    if (!ctx || !ctx->allow_write) { json_error(res, 403, "write disabled"); return; }
    if (!req->body || req->body_len == 0) { json_error(res, 400, "empty body"); return; }

    static char body[HTTP_MAX_REQUEST];
    size_t blen = req->body_len < sizeof(body) - 1 ? req->body_len : sizeof(body) - 1;
    memcpy(body, req->body, blen);
    body[blen] = '\0';

    binding_t b;
    char err[160];
    if (binding_parse(body, &b, err, sizeof(err)) != 0) {
        char msg[192];
        snprintf(msg, sizeof(msg), "invalid profile: %s", err);
        json_error(res, 400, msg);
        return;
    }
    if (strcmp(b.id, id) != 0) { json_error(res, 400, "id does not match the path"); return; }

    if (binding_save(bindings_dir_of(ctx), &b, body, err, sizeof(err)) != 0) {
        json_error(res, 500, err);
        return;
    }

    static char out[256];
    int len = snprintf(out, sizeof(out), "{\"ok\":true,\"id\":\"%s\"}", b.id);
    json_ok(res, out, len > 0 ? (size_t)len : 0);
}

static void handle_binding_delete(const webui_ctx_t *ctx, const char *id, http_response_t *res)
{
    if (!ctx || !ctx->allow_write) { json_error(res, 403, "write disabled"); return; }
    if (binding_remove(bindings_dir_of(ctx), id) != 0) {
        json_error(res, 404, "profile not found");
        return;
    }
    static const char out[] = "{\"ok\":true}";
    json_ok(res, out, sizeof(out) - 1);
}

static void handle_binding_auto(const webui_ctx_t *ctx, http_response_t *res)
{
    if (!ctx || !ctx->allow_write) { json_error(res, 403, "write disabled"); return; }
    if (!ctx->config_path) { json_error(res, 500, "no config"); return; }
    if (cfg_load(&g_cfg, ctx->config_path) != 0) { json_error(res, 500, "config unreadable"); return; }
    if (cfg_set(&g_cfg, "bindings", "active", "") != 0) { json_error(res, 500, "config full"); return; }
    if (cfg_save(&g_cfg, ctx->config_path) != 0) { json_error(res, 500, "save failed"); return; }
    log_info("bindings: automatic selection enabled from the dashboard");
    static const char out[] = "{\"ok\":true,\"active\":\"\"}";
    json_ok(res, out, sizeof(out) - 1);
}

static void handle_binding_activate(const webui_ctx_t *ctx, const char *id,
                                    http_response_t *res)
{
    if (!ctx || !ctx->allow_write) { json_error(res, 403, "write disabled"); return; }
    if (!ctx->config_path) { json_error(res, 500, "no config"); return; }

    char path[512];
    snprintf(path, sizeof(path), "%s/%s.json", bindings_dir_of(ctx), id);
    binding_t b;
    char err[160];
    if (binding_load_file(path, &b, err, sizeof(err)) != 0) {
        json_error(res, 404, "profile not found or invalid");
        return;
    }
    if (strcmp(b.id, id) != 0) { json_error(res, 400, "profile id mismatch"); return; }

    cfg_t *filep = &g_cfg;
    if (cfg_load(filep, ctx->config_path) != 0) { json_error(res, 500, "config unreadable"); return; }
    if (cfg_set(filep, "bindings", "active", id) != 0) { json_error(res, 500, "config full"); return; }
    if (cfg_save(filep, ctx->config_path) != 0) { json_error(res, 500, "save failed"); return; }

    static char out[256];
    int len = snprintf(out, sizeof(out), "{\"ok\":true,\"active\":\"%s\"}", id);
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
    if (!strcmp(req->path, "/api/bindings") && !strcmp(req->method, "GET")) {
        handle_bindings_list(wctx, res);
        return;
    }
    if (!strcmp(req->path, "/api/bindings/auto") && !strcmp(req->method, "POST")) {
        handle_binding_auto(wctx, res);
        return;
    }
    if (strncmp(req->path, "/api/bindings/", 14) == 0) {
        char id[BINDING_ID_MAX];
        bool activate = false;
        if (!bindings_id_from_path(req->path, id, sizeof(id), &activate) ||
            !binding_id_valid(id)) {
            json_error(res, 400, "bad profile id");
            return;
        }
        if (activate && !strcmp(req->method, "POST")) handle_binding_activate(wctx, id, res);
        else if (!activate && !strcmp(req->method, "GET")) handle_binding_get(wctx, id, res);
        else if (!activate && !strcmp(req->method, "PUT")) handle_binding_put(wctx, req, id, res);
        else if (!activate && !strcmp(req->method, "DELETE")) handle_binding_delete(wctx, id, res);
        else json_error(res, 405, "method not allowed");
        return;
    }

    json_error(res, 404, "not found");
}
