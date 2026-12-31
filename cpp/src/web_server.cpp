#include "web_server.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace mousebot {

using json = nlohmann::json;

namespace {

double now_sec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

// ---------------- Clean Tactical Precision HUD (Zero-Dependency, 100% Offline) ----------------
// Split across 7 raw string literals so every literal stays well below MSVC's 16 KB C2026 limit.

const char* kHudPart1HeadCss = R"HUD(<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>MOUSEBOT — Stealth Operator</title>
<style>
:root,[data-theme="dark"]{
--bg:#0b0e14;--bg2:#0f131b;--card:#121722;--card2:#161d2b;--border:#1f2937;--border2:#2e3c51;
--txt:#e6edf7;--sub:#94a3b8;--mut:#64748b;
--em:#10b981;--em-bg:rgba(16,185,129,.12);--em-bd:rgba(16,185,129,.36);
--am:#f59e0b;--am-bg:rgba(245,158,11,.12);--am-bd:rgba(245,158,11,.36);
--cr:#ef4444;--cr-bg:rgba(239,68,68,.12);--cr-bd:rgba(239,68,68,.35);
--cy:#38bdf8;--track:#1e293b;--cv-bg:#080b10;--cv-grid:rgba(148,163,184,.07);--cv-xhair:rgba(255,255,255,.42);
--hdr-bg:rgba(15,19,27,.94);--shadow:0 2px 10px rgba(0,0,0,.28);
--mono:'Cascadia Mono','JetBrains Mono',Consolas,ui-monospace,monospace}
[data-theme="light"]{
--bg:#f1f5f9;--bg2:#e8eef5;--card:#ffffff;--card2:#f8fafc;--border:#d5dfec;--border2:#b7c6da;
--txt:#0f172a;--sub:#475569;--mut:#64748b;
--em:#059669;--em-bg:rgba(5,150,105,.10);--em-bd:rgba(5,150,105,.35);
--am:#d97706;--am-bg:rgba(217,119,6,.10);--am-bd:rgba(217,119,6,.34);
--cr:#dc2626;--cr-bg:rgba(220,38,38,.10);--cr-bd:rgba(220,38,38,.32);
--cy:#0284c7;--track:#cbd5e1;--cv-bg:#f8fafc;--cv-grid:rgba(15,23,42,.06);--cv-xhair:rgba(15,23,42,.42);
--hdr-bg:rgba(248,250,252,.94);--shadow:0 2px 8px rgba(15,23,42,.05)}
*{box-sizing:border-box;margin:0;padding:0}
html{scroll-behavior:smooth}
body{background:var(--bg);color:var(--txt);font-family:'Segoe UI',Inter,system-ui,-apple-system,sans-serif;font-size:13px;line-height:1.45;min-height:100vh;transition:background .18s,color .18s}
.num{font-family:var(--mono);font-variant-numeric:tabular-nums}
.hdr{position:sticky;top:0;z-index:40;background:var(--hdr-bg);backdrop-filter:blur(12px);border-bottom:1px solid var(--border)}
.hdr-top{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;padding:10px 18px;max-width:1440px;margin:0 auto}
.brand-grp{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:8px}
.brand-dot{width:9px;height:9px;border-radius:50%;background:var(--em)}
.brand h1{font-size:14px;font-weight:800;letter-spacing:1.2px;text-transform:uppercase;color:var(--txt)}
.brand-ver{font-family:var(--mono);font-size:11px;font-weight:600;padding:2px 6px;border-radius:4px;background:var(--em-bg);color:var(--em);border:1px solid var(--em-bd)}
.pills{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
.pill{background:var(--card);border:1px solid var(--border);border-radius:6px;padding:4px 10px;font-size:11.5px;color:var(--sub);display:inline-flex;gap:6px;align-items:center}
.pill b{color:var(--txt);font-family:var(--mono);font-variant-numeric:tabular-nums;font-weight:600}
.pill .dot{width:6px;height:6px;border-radius:50%;background:var(--mut);flex:none}
.pill.ok .dot{background:var(--em)}.pill.ok b{color:var(--em)}
.pill.warn .dot{background:var(--am)}.pill.warn b{color:var(--am)}
.pill.bad .dot{background:var(--cr)}.pill.bad b{color:var(--cr)}
.hdr-right{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.prof-chips{display:flex;gap:5px;flex-wrap:wrap}
.pchip{background:var(--card2);border:1px solid var(--border);color:var(--sub);padding:4px 10px;border-radius:999px;font-size:11.5px;font-weight:600;cursor:pointer;transition:.15s}
.pchip:hover{border-color:var(--border2);color:var(--txt)}
.pchip.active{background:var(--em-bg);border-color:var(--em-bd);color:var(--em)}
.icon-btn{background:var(--card2);border:1px solid var(--border);color:var(--sub);padding:6px 10px;border-radius:7px;font-size:11.5px;font-weight:600;cursor:pointer;display:inline-flex;align-items:center;gap:5px;transition:.15s}
.icon-btn:hover{border-color:var(--border2);color:var(--txt)}
.aim-btn{display:inline-flex;align-items:center;gap:8px;border:1px solid var(--border);border-radius:7px;padding:6px 13px;font-weight:700;font-size:12px;letter-spacing:.4px;cursor:pointer;transition:.15s;user-select:none;text-transform:uppercase}
.aim-btn .led{width:8px;height:8px;border-radius:50%;flex:none}
.aim-btn.on{background:var(--em-bg);border-color:var(--em-bd);color:var(--em)}
.aim-btn.on .led{background:var(--em)}
.aim-btn.off{background:var(--cr-bg);border-color:var(--cr-bd);color:var(--cr)}
.aim-btn.off .led{background:var(--cr)}
.aim-btn.hold{background:var(--am-bg);border-color:var(--am-bd);color:var(--am)}
.aim-btn.hold .led{background:var(--am)}
.aim-btn.dis{background:var(--card2);border-color:var(--border);color:var(--mut)}
.aim-btn.dis .led{background:var(--mut)}
.aim-btn .ktag{font-size:10.5px;font-family:var(--mono);padding:1px 6px;border-radius:4px;background:rgba(127,127,127,.14);color:var(--txt)}
.tele-wrap{border-top:1px solid var(--border);background:var(--bg2)}
.tele{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;padding:5px 18px;max-width:1440px;margin:0 auto;font-size:11px;color:var(--sub)}
.tele-left{display:flex;gap:14px;flex-wrap:wrap;align-items:center}
.tele-item{display:inline-flex;gap:5px;align-items:center}
.tele-item span{letter-spacing:.5px;text-transform:uppercase;font-size:10px;color:var(--mut);font-weight:600}
.tele-item b{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--txt);font-weight:600}
.tele-item.ok b{color:var(--em)}.tele-item.am b{color:var(--am)}.tele-item.bad b{color:var(--cr)}
)HUD";

const char* kHudPart2CssComponents = R"HUD(
.layout{display:grid;grid-template-columns:minmax(0,1fr) 300px;gap:14px;padding:14px 18px 28px;max-width:1440px;margin:0 auto;align-items:start}
@media(max-width:980px){.layout{grid-template-columns:1fr}.sidebar{position:static!important}}
.toolbar{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap;margin-bottom:12px}
.tabs{display:flex;gap:5px;flex-wrap:wrap}
.tab-btn{background:var(--card);border:1px solid var(--border);color:var(--sub);padding:7px 13px;border-radius:7px;font-size:12px;font-weight:600;cursor:pointer;transition:.15s}
.tab-btn:hover{border-color:var(--border2);color:var(--txt)}
.tab-btn.active{background:var(--em-bg);border-color:var(--em-bd);color:var(--em)}
.acc-tools{display:flex;gap:5px}
.pane{display:none;flex-direction:column;gap:12px}.pane.active{display:flex}
.grid2{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:12px}
.card{background:var(--card);border:1px solid var(--border);border-radius:10px;padding:14px;box-shadow:var(--shadow);transition:border-color .15s}
.card:hover{border-color:var(--border2)}
.card h3{font-size:11.5px;font-weight:700;text-transform:uppercase;letter-spacing:.7px;color:var(--txt);margin-bottom:10px;display:flex;justify-content:space-between;align-items:center}
.tag{font-family:var(--mono);font-size:10px;font-weight:600;color:var(--em);background:var(--em-bg);border:1px solid var(--em-bd);padding:2px 7px;border-radius:4px;letter-spacing:.04em}
.tag.sub{color:var(--sub);background:var(--bg2);border-color:var(--border)}
details.acc{background:var(--card);border:1px solid var(--border);border-radius:10px;box-shadow:var(--shadow);transition:border-color .15s}
details.acc:hover{border-color:var(--border2)}
details.acc>summary{list-style:none;cursor:pointer;user-select:none;padding:11px 14px;display:flex;align-items:center;justify-content:space-between;gap:10px;font-size:12px;font-weight:700;color:var(--txt)}
details.acc>summary::-webkit-details-marker{display:none}
.acc-title{display:inline-flex;align-items:center;gap:8px}
.acc-chev{display:inline-block;color:var(--mut);transition:transform .15s;font-size:11px}
details.acc[open] .acc-chev{transform:rotate(90deg);color:var(--em)}
.acc-sum{font-family:var(--mono);font-size:11px;font-weight:500;color:var(--sub);background:var(--bg2);border:1px solid var(--border);padding:2px 8px;border-radius:5px}
.acc-body{padding:12px 14px 14px;border-top:1px solid var(--border)}
.row{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:8px 0}
.row label{color:var(--sub);font-size:12.5px;font-weight:500}
.srow{margin:9px 0}
.srow-top{display:flex;justify-content:space-between;align-items:center;margin-bottom:4px;font-size:12.5px}
.srow-top label{color:var(--sub);font-weight:500}
.srow-top .val{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--em);font-weight:600;min-width:54px;text-align:right;font-size:11.5px}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:5px;border-radius:99px;background:var(--track);outline:0;cursor:pointer}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:14px;height:14px;border-radius:50%;background:var(--em);border:2px solid var(--card);cursor:pointer;transition:transform .12s}
input[type=range]::-webkit-slider-thumb:hover{transform:scale(1.16)}
input[type=number],input[type=text],select{background:var(--bg2);border:1px solid var(--border);color:var(--txt);border-radius:6px;padding:5px 8px;font-size:12px;font-family:var(--mono);transition:border-color .15s}
input[type=number]:focus,input[type=text]:focus,select:focus{border-color:var(--em);outline:0}
input[type=number]{width:86px}input[type=text]{width:136px}select{width:148px;font-family:inherit}
.seg{display:inline-flex;background:var(--bg2);border:1px solid var(--border);border-radius:6px;padding:2px;gap:2px;flex-wrap:wrap}
.seg button{background:0;border:0;color:var(--sub);padding:4px 9px;border-radius:4px;font-size:11.5px;font-weight:600;cursor:pointer;transition:.12s}
.seg button:hover{color:var(--txt)}
.seg button.active{background:var(--em);color:#fff}
.sw{position:relative;display:inline-block;width:36px;height:19px;flex:none}
.sw input{opacity:0;width:0;height:0}
.sw span{position:absolute;inset:0;background:var(--track);border:1px solid var(--border);border-radius:99px;cursor:pointer;transition:.18s}
.sw span:before{content:"";position:absolute;width:13px;height:13px;left:2px;top:2px;background:var(--sub);border-radius:50%;transition:.18s}
.sw input:checked+span{background:var(--em-bg);border-color:var(--em-bd)}
.sw input:checked+span:before{transform:translateX(17px);background:var(--em)}
.chips{display:flex;gap:5px;flex-wrap:wrap}
.chip{background:var(--card2);border:1px solid var(--border);color:var(--sub);padding:4px 10px;border-radius:6px;font-size:11.5px;font-weight:600;cursor:pointer;transition:.12s}
.chip:hover{border-color:var(--border2);color:var(--txt)}
.chip.active{background:var(--em-bg);border-color:var(--em-bd);color:var(--em)}
.chip.warn.active{background:var(--cr-bg);border-color:var(--cr-bd);color:var(--cr)}
.hue-wrap{overflow:hidden;border-radius:6px;position:relative;margin:8px 0 10px;border:1px solid var(--border)}
.hue-bar{position:relative;height:16px;background:linear-gradient(90deg,#f00 0%,#ff0 16.7%,#0f0 33.3%,#0ff 50%,#00f 66.7%,#f0f 83.3%,#f00 100%)}
.hue-win{position:absolute;top:0;bottom:0;border:2px solid #fff;border-radius:2px;box-shadow:0 0 0 9999px rgba(8,11,16,.62);pointer-events:none}
.btn{background:var(--card2);border:1px solid var(--border);color:var(--txt);padding:6px 11px;border-radius:6px;font-size:11.5px;cursor:pointer;font-weight:600;transition:.15s}
.btn:hover{border-color:var(--border2)}
.btn.em{background:var(--em-bg);border-color:var(--em-bd);color:var(--em)}
.btn.danger{background:var(--cr-bg);border-color:var(--cr-bd);color:var(--cr)}
.sidebar{position:sticky;top:98px;display:flex;flex-direction:column;gap:12px}
canvas.scope{width:100%;height:236px;background:var(--cv-bg);border:1px solid var(--border);border-radius:8px;display:block}
canvas.spark{width:100%;height:126px;background:var(--cv-bg);border:1px solid var(--border);border-radius:8px;display:block}
.legend{display:flex;gap:10px;flex-wrap:wrap;font-size:11px;color:var(--sub);margin-top:7px}
.legend i{display:inline-block;width:7px;height:7px;border-radius:50%;margin-right:4px;vertical-align:middle}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:7px}
.stat{background:var(--card2);border:1px solid var(--border);border-radius:8px;padding:8px;text-align:center}
.stat .label{font-size:10px;text-transform:uppercase;letter-spacing:.6px;color:var(--mut);margin-bottom:2px;font-weight:600}
.stat .value{font-family:var(--mono);font-size:16px;font-weight:700;color:var(--em)}
.sync-row{display:flex;justify-content:space-between;font-size:12px;margin:5px 0;color:var(--sub)}
.sync-row b{color:var(--txt);font-family:var(--mono);font-weight:600}
.mode-section{display:none}.mode-section.visible{display:block}
#toast{position:fixed;right:18px;bottom:18px;background:var(--card);border:1px solid var(--em-bd);color:var(--em);padding:8px 14px;border-radius:8px;font-size:12px;font-weight:600;opacity:0;pointer-events:none;transition:.18s;z-index:80;box-shadow:var(--shadow)}
#toast.show{opacity:1}#toast.err{border-color:var(--cr-bd);color:var(--cr)}
::-webkit-scrollbar{width:6px;height:6px}::-webkit-scrollbar-track{background:transparent}::-webkit-scrollbar-thumb{background:var(--border2);border-radius:3px}
</style>
</head>
)HUD";

const char* kHudPart3HeaderAndTab1 = R"HUD(<body>
<div class="hdr">
  <div class="hdr-top">
    <div class="brand-grp">
      <div class="brand"><div class="brand-dot"></div><h1>MOUSEBOT</h1><span class="brand-ver">TACTICAL HUD</span></div>
      <div class="pills">
        <div id="pUdp" class="pill"><span class="dot"></span>xUDP <b id="vFps">0.0 FPS</b></div>
        <div id="pSer" class="pill"><span class="dot"></span>MAKCU <b id="vSer">OFFLINE</b></div>
        <div id="pAge" class="pill"><span class="dot"></span>Age <b id="vAge">0.0 ms</b></div>
      </div>
    </div>
    <div class="hdr-right">
      <div id="profChips" class="prof-chips"></div>
      <button id="themeToggle" class="icon-btn" onclick="toggleTheme()" title="Switch Dark / Light theme"><span id="themeIcon">☀</span><span id="themeTxt">Light</span></button>
      <button id="aimBadge" class="aim-btn off" onclick="toggleAim()">
        <span class="led"></span>
        <span id="aimBadgeTxt">AIM OFF</span>
        <span id="aimBadgeBtn" class="ktag">M5</span>
      </button>
    </div>
  </div>
  <div class="tele-wrap">
    <div class="tele">
      <div class="tele-left">
        <div id="tPipe" class="tele-item ok"><span>Pipeline</span><b id="vPipe">OK 0%</b></div>
        <div class="tele-item"><span>Decode</span><b id="vDec">0.00 ms</b></div>
        <div class="tele-item"><span>Detect</span><b id="vDet">0.00 ms</b></div>
        <div class="tele-item"><span>Aim</span><b id="vAim">0.00 ms</b></div>
        <div class="tele-item"><span>Eff Lag</span><b id="vLag">0.0 ms</b></div>
        <div class="tele-item ok"><span>1kHz</span><b id="vTick">1.00 ms</b></div>
      </div>
      <div class="tele-item"><span>State</span><b id="hdrSync">READY</b></div>
    </div>
  </div>
</div>
<div class="layout">
<div>
<div class="toolbar">
  <div class="tabs">
    <button class="tab-btn active" onclick="openTab('t1',this)">Aim &amp; Curves</button>
    <button class="tab-btn" onclick="openTab('t2',this)">Detection &amp; HSV</button>
    <button class="tab-btn" onclick="openTab('t3',this)">Triggerbot</button>
    <button class="tab-btn" onclick="openTab('t4',this)">Assist &amp; Safety</button>
    <button class="tab-btn" onclick="openTab('t5',this)">System &amp; Profiles</button>
  </div>
  <div class="acc-tools">
    <button class="btn" onclick="toggleAllAcc(true)">Expand All</button>
    <button class="btn" onclick="toggleAllAcc(false)">Collapse Advanced</button>
  </div>
</div>

<div id="t1" class="pane active">
  <div class="grid2">
    <div class="card">
      <h3>Targeting Core <span class="tag">PRIMARY</span></h3>
      <div class="row"><label>Master Aim Enable</label><label class="sw"><input id="enableaim" type="checkbox" onchange="onField('enableaim',this.checked)"/><span></span></label></div>
      <div class="row"><label>Activation Mode</label>
        <div class="seg" id="segAct">
          <button data-v="toggle" onclick="setSeg('aimbot_activation_type','toggle')">Toggle</button>
          <button data-v="hold_enable" onclick="setSeg('aimbot_activation_type','hold_enable')">Hold On</button>
          <button data-v="hold_disable" onclick="setSeg('aimbot_activation_type','hold_disable')">Hold Off</button>
        </div>
      </div>
      <div class="row"><label>Activation Button</label>
        <select id="selected_mouse_button" onchange="onField('selected_mouse_button',parseInt(this.value,10))">
          <option value="0">Mouse 1 (LMB)</option><option value="1">Mouse 2 (RMB)</option>
          <option value="2">Mouse 3 (MMB)</option><option value="3">Mouse 4 (Side)</option><option value="4">Mouse 5 (Side)</option>
        </select>
      </div>
      <div class="row"><label>Target Bone</label>
        <div class="seg" id="segAimType">
          <button data-v="head" onclick="setSeg('aim_type','head')">Head</button>
          <button data-v="body" onclick="setSeg('aim_type','body')">Body</button>
          <button data-v="nearest" onclick="setSeg('aim_type','nearest')">Nearest</button>
        </div>
      </div>
      <div class="row"><label>FOV Shape</label>
        <div class="seg" id="segFovShape"><button data-v="circle" onclick="setSeg('fov_shape','circle')">Circle</button><button data-v="square" onclick="setSeg('fov_shape','square')">Square</button></div>
      </div>
      <div class="srow"><div class="srow-top"><label>FOV Radius</label><span class="val" id="o_fovsize">16.0 px</span></div><input id="fovsize" type="range" min="2" max="320" step="0.5" oninput="onSlider('fovsize',+this.value,' px')"/></div>
      <div class="row"><label>Inner Deadzone</label><label class="sw"><input id="deadzone_fov_enabled" type="checkbox" onchange="onField('deadzone_fov_enabled',this.checked)"/><span></span></label></div>
      <div class="srow"><div class="srow-top"><label>Deadzone Radius</label><span class="val" id="o_deadzone_fovsize">2.5 px</span></div><input id="deadzone_fovsize" type="range" min="0" max="25" step="0.25" oninput="onSlider('deadzone_fovsize',+this.value,' px')"/></div>
    </div>

    <div class="card">
      <h3>Trajectory Engine <span class="tag">1KHZ</span></h3>
      <div class="row"><label>Controller</label>
        <div class="seg" id="segMode">
          <button data-v="ABCurves" onclick="setSeg('mode','ABCurves')">ABCurves</button>
          <button data-v="Normal" onclick="setSeg('mode','Normal')">Normal</button>
          <button data-v="WindMouse" onclick="setSeg('mode','WindMouse')">Wind</button>
          <button data-v="PID" onclick="setSeg('mode','PID')">PID</button>
          <button data-v="Flick" onclick="setSeg('mode','Flick')">Flick</button>
        </div>
      </div>
      <div id="mABCurves" class="mode-section">
        <div class="row"><label>Horizon</label>
          <div class="seg" id="segComm"><button data-v="8" onclick="setSeg('abcurves_commitment_ms',8)">8 ms</button><button data-v="16" onclick="setSeg('abcurves_commitment_ms',16)">16 ms</button><button data-v="32" onclick="setSeg('abcurves_commitment_ms',32)">32 ms</button></div>
        </div>
        <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_abcurves_x_speed">1.32</span></div><input id="abcurves_x_speed" type="range" min="0.1" max="6" step="0.02" oninput="onSlider('abcurves_x_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_abcurves_y_speed">0.94</span></div><input id="abcurves_y_speed" type="range" min="0.1" max="6" step="0.02" oninput="onSlider('abcurves_y_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_abcurves_max_step">35 px</span></div><input id="abcurves_max_step" type="range" min="1" max="100" step="1" oninput="onSlider('abcurves_max_step',+this.value,' px')"/></div>
        <div class="row"><label>Planner Seed</label><input id="abcurves_seed" type="number" step="1" onchange="onField('abcurves_seed',parseInt(this.value,10))"/></div>
      </div>
      <div id="mNormal" class="mode-section">
        <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_normal_x_speed">0.65</span></div><input id="normal_x_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('normal_x_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_normal_y_speed">0.45</span></div><input id="normal_y_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('normal_y_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Smoothing</label><span class="val" id="o_normalsmooth">12.0</span></div><input id="normalsmooth" type="range" min="1" max="60" step="0.5" oninput="onSlider('normalsmooth',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Smooth FOV</label><span class="val" id="o_normalsmoothfov">30.0</span></div><input id="normalsmoothfov" type="range" min="1" max="200" step="0.5" oninput="onSlider('normalsmoothfov',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_max_step">35 px</span></div><input id="max_step" type="range" min="1" max="100" step="1" oninput="onSlider('max_step',+this.value,' px')"/></div>
      </div>
      <div id="mWindMouse" class="mode-section">
        <div class="srow"><div class="srow-top"><label>Gravity</label><span class="val" id="o_wm_gravity">9.0</span></div><input id="wm_gravity" type="range" min="0" max="50" step="0.5" oninput="onSlider('wm_gravity',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Wind</label><span class="val" id="o_wm_wind">3.0</span></div><input id="wm_wind" type="range" min="0" max="50" step="0.5" oninput="onSlider('wm_wind',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Min Step</label><span class="val" id="o_wm_min_step">2.0</span></div><input id="wm_min_step" type="range" min="0.5" max="30" step="0.5" oninput="onSlider('wm_min_step',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_wm_max_step">15.0</span></div><input id="wm_max_step" type="range" min="1" max="60" step="0.5" oninput="onSlider('wm_max_step',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Distance Thresh</label><span class="val" id="o_wm_distance_threshold">50</span></div><input id="wm_distance_threshold" type="range" min="1" max="200" step="1" oninput="onSlider('wm_distance_threshold',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Min Delay</label><span class="val" id="o_wm_min_delay">0.001</span></div><input id="wm_min_delay" type="range" min="0" max="0.1" step="0.001" oninput="onSlider('wm_min_delay',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Max Delay</label><span class="val" id="o_wm_max_delay">0.003</span></div><input id="wm_max_delay" type="range" min="0" max="0.1" step="0.001" oninput="onSlider('wm_max_delay',+this.value,'')"/></div>
      </div>
      <div id="mPID" class="mode-section">
        <div class="srow"><div class="srow-top"><label>Kp</label><span class="val" id="o_pid_kp">3.70</span></div><input id="pid_kp" type="range" min="0" max="20" step="0.1" oninput="onSlider('pid_kp',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Ki</label><span class="val" id="o_pid_ki">13.0</span></div><input id="pid_ki" type="range" min="0" max="50" step="0.5" oninput="onSlider('pid_ki',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Kd</label><span class="val" id="o_pid_kd">0.05</span></div><input id="pid_kd" type="range" min="0" max="2" step="0.01" oninput="onSlider('pid_kd',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_pid_x_speed">2.40</span></div><input id="pid_x_speed" type="range" min="0.1" max="10" step="0.01" oninput="onSlider('pid_x_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_pid_y_speed">0.25</span></div><input id="pid_y_speed" type="range" min="0.01" max="10" step="0.01" oninput="onSlider('pid_y_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Max Output</label><span class="val" id="o_pid_max_output">32.8</span></div><input id="pid_max_output" type="range" min="1" max="100" step="0.1" oninput="onSlider('pid_max_output',+this.value,'')"/></div>
      </div>
      <div id="mFlick" class="mode-section">
        <div class="row"><label>Flick Controller</label><span class="tag sub">Uses Normal / Max Step</span></div>
      </div>
    </div>
  </div>
)HUD";

const char* kHudPart4Tab1AdvAndTab2 = R"HUD(
  <details class="acc" id="accOffsets">
    <summary><span class="acc-title"><span class="acc-chev">▸</span>Aim Offsets, Firing Boost &amp; Sensitivity</span><span class="acc-sum" id="sumOffsets">Offset (0.0, 1.5) · eDPI 253</span></summary>
    <div class="acc-body grid2">
      <div>
        <div class="srow"><div class="srow-top"><label>Firing Deadzone Boost</label><span class="val" id="o_firing_deadzone_boost">1.50 px</span></div><input id="firing_deadzone_boost" type="range" min="0" max="12" step="0.25" oninput="onSlider('firing_deadzone_boost',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Aim Offset X</label><span class="val" id="o_aim_offset_x">0.0 px</span></div><input id="aim_offset_x" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_x',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Aim Offset Y</label><span class="val" id="o_aim_offset_y">1.5 px</span></div><input id="aim_offset_y" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_y',+this.value,' px')"/></div>
        <div class="row"><label>Distance-Scaled Offset</label><label class="sw"><input id="aim_offset_distance_scaling" type="checkbox" onchange="onField('aim_offset_distance_scaling',this.checked)"/><span></span></label></div>
        <div class="srow"><div class="srow-top"><label>Offset Reference Height</label><span class="val" id="o_aim_offset_ref_height">64</span></div><input id="aim_offset_ref_height" type="range" min="10" max="200" step="1" oninput="onSlider('aim_offset_ref_height',+this.value,'')"/></div>
      </div>
      <div>
        <div class="srow"><div class="srow-top"><label>Crown Head Ratio</label><span class="val" id="o_head_estimate_ratio">0.10</span></div><input id="head_estimate_ratio" type="range" min="0.05" max="0.4" step="0.005" oninput="onSlider('head_estimate_ratio',+this.value,'')"/></div>
        <div class="row"><label>In-Game Sensitivity</label><input id="in_game_sens" type="number" step="0.01" onchange="onField('in_game_sens',+this.value)"/></div>
        <div class="row"><label>Mouse DPI</label><input id="mouse_dpi" type="number" step="50" onchange="onField('mouse_dpi',+this.value)"/></div>
      </div>
    </div>
  </details>

  <details class="acc" id="accLeadZone">
    <summary><span class="acc-title"><span class="acc-chev">▸</span>Velocity Lead &amp; Zone-X Speed Curve</span><span class="acc-sum" id="sumLeadZone">Lead ON · Zone-X ON</span></summary>
    <div class="acc-body grid2">
      <div>
        <div class="row"><label>Velocity Lead Prediction</label><label class="sw"><input id="velocity_lead_enabled" type="checkbox" onchange="onField('velocity_lead_enabled',this.checked)"/><span></span></label></div>
        <div class="srow"><div class="srow-top"><label>Lead Gain</label><span class="val" id="o_velocity_lead_gain">0.18</span></div><input id="velocity_lead_gain" type="range" min="0" max="1" step="0.02" oninput="onSlider('velocity_lead_gain',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Lead Max Clamp</label><span class="val" id="o_velocity_lead_max_px">3.5 px</span></div><input id="velocity_lead_max_px" type="range" min="0" max="12" step="0.5" oninput="onSlider('velocity_lead_max_px',+this.value,' px')"/></div>
        <div class="row"><label>Dynamic Capture Lag Est.</label><label class="sw"><input id="dynamic_capture_lag_enabled" type="checkbox" onchange="onField('dynamic_capture_lag_enabled',this.checked)"/><span></span></label></div>
      </div>
      <div>
        <div class="row"><label>Zone-X Smoothstep Gain</label><label class="sw"><input id="zone_x_speed_enabled" type="checkbox" onchange="onField('zone_x_speed_enabled',this.checked)"/><span></span></label></div>
        <div class="srow"><div class="srow-top"><label>Near / Far Threshold</label><span class="val" id="o_zone_px_pair">5.0..12.5 px</span></div>
          <div style="display:flex;gap:6px"><input id="zone_x_near_px" type="range" min="0.5" max="30" step="0.5" oninput="onZoneSlider('zone_x_near_px',+this.value)"/><input id="zone_x_far_px" type="range" min="1" max="80" step="0.5" oninput="onZoneSlider('zone_x_far_px',+this.value)"/></div>
        </div>
        <div class="srow"><div class="srow-top"><label>Near Multiplier</label><span class="val" id="o_zone_x_near_mult">0.80</span></div><input id="zone_x_near_mult" type="range" min="0.2" max="2.5" step="0.02" oninput="onSlider('zone_x_near_mult',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Mid Multiplier</label><span class="val" id="o_zone_x_mid_mult">1.00</span></div><input id="zone_x_mid_mult" type="range" min="0.2" max="2.5" step="0.02" oninput="onSlider('zone_x_mid_mult',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Far Multiplier</label><span class="val" id="o_zone_x_far_mult">1.18</span></div><input id="zone_x_far_mult" type="range" min="0.2" max="2.5" step="0.02" oninput="onSlider('zone_x_far_mult',+this.value,'')"/></div>
      </div>
    </div>
  </details>
</div>

<div id="t2" class="pane">
  <div class="card">
    <h3>Outline Color &amp; HSV Window <span class="tag">VISION</span></h3>
    <div class="row"><label>Color Preset</label>
      <div class="chips" id="presetChips">
        <button class="chip" data-v="purple" onclick="applyPreset('purple')">Purple</button>
        <button class="chip" data-v="yellow" onclick="applyPreset('yellow')">Yellow</button>
        <button class="chip" data-v="red" onclick="applyPreset('red')">Red</button>
        <button class="chip" data-v="custom" onclick="applyPreset('custom')">Custom</button>
      </div>
    </div>
    <div class="hue-wrap"><div class="hue-bar"><div id="hueWin" class="hue-win"></div></div></div>
    <div class="grid2">
      <div>
        <div class="srow"><div class="srow-top"><label>Hue Min</label><span class="val" id="o_custom_hsv_min_h">120</span></div><input id="custom_hsv_min_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_min_h',+this.value)"/></div>
        <div class="srow"><div class="srow-top"><label>Hue Max</label><span class="val" id="o_custom_hsv_max_h">160</span></div><input id="custom_hsv_max_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_max_h',+this.value)"/></div>
      </div>
      <div>
        <div class="srow"><div class="srow-top"><label>Saturation (Min..Max)</label><span class="val" id="o_sat_pair">95..255</span></div>
          <div style="display:flex;gap:6px"><input id="custom_hsv_min_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_s',+this.value)"/><input id="custom_hsv_max_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_s',+this.value)"/></div>
        </div>
        <div class="srow"><div class="srow-top"><label>Value (Min..Max)</label><span class="val" id="o_val_pair">70..255</span></div>
          <div style="display:flex;gap:6px"><input id="custom_hsv_min_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_v',+this.value)"/><input id="custom_hsv_max_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_v',+this.value)"/></div>
        </div>
      </div>
    </div>
  </div>

  <details class="acc" id="accDetectAdv" open>
    <summary><span class="acc-title"><span class="acc-chev">▸</span>Morphology, Temporal Smoother &amp; Anti-Clutter Filters</span><span class="acc-sum" id="sumDetectAdv">Legacy · EMA 0.35</span></summary>
    <div class="acc-body grid2">
      <div>
        <div class="row"><label>Morphology Kernel</label>
          <div class="seg" id="segMorph"><button data-v="legacy" onclick="setSeg('detection_morph_mode','legacy')">Legacy</button><button data-v="stable" onclick="setSeg('detection_morph_mode','stable')">Stable</button></div>
        </div>
        <div class="row"><label>DirectCompute GPU HSV</label><label class="sw"><input id="use_gpu_detect" type="checkbox" onchange="onField('use_gpu_detect',this.checked)"/><span></span></label></div>
        <div class="row"><label>Anti-Smoke Reject</label><label class="sw"><input id="anti_smoke_enabled" type="checkbox" onchange="onField('anti_smoke_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Anti-VFX Bloom Reject</label><label class="sw"><input id="detection_anti_vfx_enabled" type="checkbox" onchange="onField('detection_anti_vfx_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Hollow Outline Filter</label><label class="sw"><input id="detection_hollow_filter_enabled" type="checkbox" onchange="onField('detection_hollow_filter_enabled',this.checked)"/><span></span></label></div>
      </div>
      <div>
        <div class="row"><label>Temporal Target EMA</label><label class="sw"><input id="enable_target_temporal_smoothing" type="checkbox" onchange="onField('enable_target_temporal_smoothing',this.checked)"/><span></span></label></div>
        <div class="srow"><div class="srow-top"><label>EMA Alpha</label><span class="val" id="o_target_ema_alpha">0.35</span></div><input id="target_ema_alpha" type="range" min="0.05" max="0.95" step="0.05" oninput="onSlider('target_ema_alpha',+this.value,'')"/></div>
        <div class="row"><label>Target Switch Frames</label><input id="target_switch_frames" type="number" min="1" max="10" step="1" onchange="onField('target_switch_frames',parseInt(this.value,10))"/></div>
        <div class="srow"><div class="srow-top"><label>Switch Radius</label><span class="val" id="o_target_switch_radius">18 px</span></div><input id="target_switch_radius" type="range" min="2" max="100" step="1" oninput="onSlider('target_switch_radius',+this.value,' px')"/></div>
      </div>
    </div>
  </details>
</div>
)HUD";

const char* kHudPart5Tabs345Sidebar = R"HUD(
<div id="t3" class="pane">
  <div class="card">
    <h3>Triggerbot Core <span class="tag">TRIGGER</span></h3>
    <div class="grid2">
      <div>
        <div class="row"><label>Enable Triggerbot</label><label class="sw"><input id="trigger_enabled" type="checkbox" onchange="onField('trigger_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Activation</label><div class="seg" id="segTrigAct"><button data-v="hold_enable" onclick="setSeg('trigger_activation_type','hold_enable')">Hold On</button><button data-v="hold_disable" onclick="setSeg('trigger_activation_type','hold_disable')">Hold Off</button><button data-v="toggle" onclick="setSeg('trigger_activation_type','toggle')">Toggle</button></div></div>
        <div class="row"><label>Trigger Button</label><select id="trigger_button" onchange="onField('trigger_button',parseInt(this.value,10))"><option value="0">Mouse 1</option><option value="1">Mouse 2</option><option value="2">Mouse 3</option><option value="3">Mouse 4</option><option value="4">Mouse 5</option></select></div>
        <div class="srow"><div class="srow-top"><label>Trigger FOV</label><span class="val" id="o_tbfovsize">5.0</span></div><input id="tbfovsize" type="range" min="1" max="50" step="0.5" oninput="onSlider('tbfovsize',+this.value,'')"/></div>
      </div>
      <div>
        <div class="srow"><div class="srow-top"><label>Center ROI Size</label><span class="val" id="o_trigger_roi_size">8 px</span></div><input id="trigger_roi_size" type="range" min="2" max="64" step="1" oninput="onSlider('trigger_roi_size',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Confirm Frames</label><span class="val" id="o_trigger_confirm_frames">2</span></div><input id="trigger_confirm_frames" type="range" min="1" max="10" step="1" oninput="onSlider('trigger_confirm_frames',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Min Matched Pixels</label><span class="val" id="o_trigger_min_pixels">4</span></div><input id="trigger_min_pixels" type="range" min="1" max="500" step="1" oninput="onSlider('trigger_min_pixels',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Min Fill Ratio</label><span class="val" id="o_trigger_min_ratio">0.03</span></div><input id="trigger_min_ratio" type="range" min="0" max="1" step="0.01" oninput="onSlider('trigger_min_ratio',+this.value,'')"/></div>
      </div>
    </div>
  </div>
  <details class="acc" id="accTrigTiming">
    <summary><span class="acc-title"><span class="acc-chev">▸</span>Humanized Reaction, Hold &amp; Cooldown Timing</span><span class="acc-sum" id="sumTrigTiming">Delay 80..150 ms · Hold 40..60 ms</span></summary>
    <div class="acc-body grid2">
      <div>
        <div class="srow"><div class="srow-top"><label>Reaction Delay Min</label><span class="val" id="o_trigger_delay_min_ms">80 ms</span></div><input id="trigger_delay_min_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_delay_min_ms',+this.value,' ms')"/></div>
        <div class="srow"><div class="srow-top"><label>Reaction Delay Max</label><span class="val" id="o_trigger_delay_max_ms">150 ms</span></div><input id="trigger_delay_max_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_delay_max_ms',+this.value,' ms')"/></div>
        <div class="srow"><div class="srow-top"><label>Click Hold Min</label><span class="val" id="o_trigger_hold_min_ms">40 ms</span></div><input id="trigger_hold_min_ms" type="range" min="0" max="300" step="5" oninput="onSlider('trigger_hold_min_ms',+this.value,' ms')"/></div>
      </div>
      <div>
        <div class="srow"><div class="srow-top"><label>Click Hold Max</label><span class="val" id="o_trigger_hold_max_ms">60 ms</span></div><input id="trigger_hold_max_ms" type="range" min="0" max="300" step="5" oninput="onSlider('trigger_hold_max_ms',+this.value,' ms')"/></div>
        <div class="srow"><div class="srow-top"><label>Cooldown Min</label><span class="val" id="o_trigger_cooldown_min_ms">0 ms</span></div><input id="trigger_cooldown_min_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_cooldown_min_ms',+this.value,' ms')"/></div>
        <div class="srow"><div class="srow-top"><label>Cooldown Max</label><span class="val" id="o_trigger_cooldown_max_ms">0 ms</span></div><input id="trigger_cooldown_max_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_cooldown_max_ms',+this.value,' ms')"/></div>
      </div>
    </div>
  </details>
</div>

<div id="t4" class="pane">
  <div class="card">
    <h3>MAKCU Button Masking &amp; Axis Locks <span class="tag">SAFETY</span></h3>
    <div class="row"><label>Enable Hardware Button Mask</label><label class="sw"><input id="button_mask_enabled" type="checkbox" onchange="onField('button_mask_enabled',this.checked)"/><span></span></label></div>
    <div class="row"><label>Masked Buttons</label>
      <div class="chips">
        <button id="m_l" class="chip warn" onclick="toggleBool('mask_left_button')">M1</button>
        <button id="m_r" class="chip warn" onclick="toggleBool('mask_right_button')">M2</button>
        <button id="m_m" class="chip warn" onclick="toggleBool('mask_middle_button')">M3</button>
        <button id="m_4" class="chip warn" onclick="toggleBool('mask_side4_button')">M4</button>
        <button id="m_5" class="chip warn" onclick="toggleBool('mask_side5_button')">M5</button>
      </div>
    </div>
    <div class="row"><label>Lock Horizontal X Axis</label><label class="sw"><input id="mouse_lock_main_x" type="checkbox" onchange="onField('mouse_lock_main_x',this.checked)"/><span></span></label></div>
    <div class="row"><label>Lock Vertical Y Axis</label><label class="sw"><input id="mouse_lock_main_y" type="checkbox" onchange="onField('mouse_lock_main_y',this.checked)"/><span></span></label></div>
    <div class="row"><label>Distance-Adaptive Speed</label><label class="sw"><input id="distance_adaptive_speed" type="checkbox" onchange="onField('distance_adaptive_speed',this.checked)"/><span></span></label></div>
    <div class="row" style="padding-top:6px"><span style="color:var(--mut);font-size:11.5px">Emergency release all button &amp; axis locks</span><button class="btn danger" onclick="postAct('/api/unlock','All locks cleared')">Emergency Unlock</button></div>
  </div>
</div>

<div id="t5" class="pane">
  <div class="card">
    <h3>Frame Budget Sparkline <span class="tag">TELEMETRY</span></h3>
    <canvas id="sparkCanvas" class="spark" width="640" height="126"></canvas>
  </div>
  <div class="grid2">
    <div class="card">
      <h3>xUDP Stream Receiver</h3>
      <div class="row"><label>Bind IP</label><input id="udp_ip" type="text" onchange="onField('udp_ip',this.value)"/></div>
      <div class="row"><label>UDP Port</label><input id="udp_port" type="number" onchange="onField('udp_port',parseInt(this.value,10))"/></div>
      <div class="row"><label>Target FPS</label><input id="target_fps" type="number" min="30" max="1000" onchange="onField('target_fps',parseInt(this.value,10))"/></div>
      <div class="row"><label>Desktop Live Preview</label><label class="sw"><input id="show_preview" type="checkbox" onchange="onField('show_preview',this.checked)"/><span></span></label></div>
      <div class="row"><label>Bound Endpoint</label><span class="num" id="vUdpEp">-</span></div>
      <div class="row"><button class="btn em" onclick="postAct('/api/reconnect/udp','Reconnected xUDP')">Reconnect xUDP</button></div>
    </div>
    <div class="card">
      <h3>MAKCU / Mouse Output</h3>
      <div class="row"><label>Output Backend</label>
        <select id="mouse_api" onchange="onField('mouse_api',this.value)"><option value="Serial">Serial (MAKCU)</option><option value="SendInput">Win32 SendInput</option></select>
      </div>
      <div class="row"><label>Port ("Auto" or COMx)</label><input id="serial_port_mode" type="text" onchange="onField('serial_port_mode',this.value)"/></div>
      <div class="row"><label>Active Link</label><span class="num" id="vComPort">-</span></div>
      <div class="row" style="gap:6px;justify-content:flex-start">
        <button class="btn em" onclick="postAct('/api/reconnect/mouse','Reconnected Serial')">Reconnect</button>
        <button class="btn" onclick="postAct('/api/mouse/4m','Switched MAKCU to 4M')">Switch 4M Baud</button>
      </div>
    </div>
  </div>
  <div class="card">
    <h3>Profile Overlay Manager <span class="tag">PROFILES</span></h3>
    <div class="row" style="flex-wrap:wrap">
      <div style="display:flex;gap:6px;align-items:center">
        <input id="profNewName" type="text" placeholder="New profile name..." style="width:170px"/>
        <button class="btn em" onclick="saveProfile()">Save Profile</button>
        <button class="btn" onclick="overwriteActiveProfile()">Update Active</button>
      </div>
      <button class="btn danger" onclick="deleteProfile()">Delete Active</button>
    </div>
  </div>
</div>
</div>

<div class="sidebar">
  <div class="card">
    <h3>Live FOV &amp; Curve Scope <span class="tag">SCOPE</span></h3>
    <canvas id="scopeCanvas" class="scope" width="280" height="236"></canvas>
    <div class="legend">
      <span><i style="background:#38bdf8"></i>FOV</span>
      <span><i style="background:#10b981"></i>Deadzone</span>
      <span><i style="background:#f59e0b"></i>Trajectory</span>
      <span><i style="background:#ef4444"></i>Target</span>
    </div>
  </div>
  <div class="card">
    <div class="stats">
      <div class="stat"><div class="label">FOV (PX)</div><div class="value" id="sFov">16</div></div>
      <div class="stat"><div class="label">DEADZONE</div><div class="value" id="sDz">2.5</div></div>
      <div class="stat"><div class="label">MAX STEP</div><div class="value" id="sStep">35</div></div>
      <div class="stat"><div class="label">HEAD %</div><div class="value" id="sHead">10</div></div>
    </div>
  </div>
  <div class="card">
    <h3>Runtime Summary <span class="tag" id="syncState">READY</span></h3>
    <div class="sync-row"><span>Active Profile</span><b id="vProf">Default</b></div>
    <div class="sync-row"><span>Last Sync</span><b id="vSyncAge">0s</b></div>
    <div class="sync-row"><span>Visible Targets</span><b id="vTgt">0</b></div>
    <div class="sync-row"><span>ABCurves DLL</span><b id="vAbc">-</b></div>
    <div class="row" style="margin-top:10px"><button class="btn em" style="width:100%" onclick="saveActive()">Save To Active Profile</button></div>
</div>
</div>
<div id="toast"></div>
)HUD";

const char* kHudPart6ScriptA = R"HUD(<script>
const BTN_SHORT=['M1','M2','M3','M4','M5'];
const MODES=['ABCurves','Normal','WindMouse','PID','Flick'];
let S={config:{},profiles:['Default'],active_profile:'Default',aimbot_activation_type:'toggle'};
let dirtyPatch={},inflightPatch={},dirtyUntil={},saveTimer=null,activeDrag=null,pollTimer=null,pollSeq=0;
const latHist=[];

function applyTheme(t){
  const th=(t==='light')?'light':'dark';
  document.documentElement.setAttribute('data-theme',th);
  try{localStorage.setItem('mb_theme',th);}catch(e){}
  const ic=document.getElementById('themeIcon'),tx=document.getElementById('themeTxt');
  if(ic)ic.textContent=(th==='dark')?'☀':'🌙';
  if(tx)tx.textContent=(th==='dark')?'Light':'Dark';
  drawScope();drawSpark();
}
function toggleTheme(){
  const cur=document.documentElement.getAttribute('data-theme')||'dark';
  applyTheme(cur==='dark'?'light':'dark');
}
(function initThemeAndAcc(){
  try{
    const saved=localStorage.getItem('mb_theme');
    if(saved)applyTheme(saved);
    const accMap=JSON.parse(localStorage.getItem('mb_acc_v2')||'{}');
    document.querySelectorAll('details.acc').forEach(d=>{
      if(d.id&&typeof accMap[d.id]==='boolean')d.open=accMap[d.id];
      d.addEventListener('toggle',()=>{
        try{
          const m=JSON.parse(localStorage.getItem('mb_acc_v2')||'{}');
          if(d.id)m[d.id]=d.open;
          localStorage.setItem('mb_acc_v2',JSON.stringify(m));
        }catch(e){}
      });
    });
  }catch(e){}
})();

function toggleAllAcc(open){
  const m={};
  document.querySelectorAll('details.acc').forEach(d=>{d.open=!!open;if(d.id)m[d.id]=d.open;});
  try{localStorage.setItem('mb_acc_v2',JSON.stringify(m));}catch(e){}
}
function toast(msg,isErr){const el=document.getElementById('toast');el.textContent=msg;el.className='show'+(isErr?' err':'');clearTimeout(el._t);el._t=setTimeout(()=>el.className='',2200);}
function openTab(id,btn){document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));document.querySelectorAll('.tab-btn').forEach(b=>b.classList.remove('active'));document.getElementById(id).classList.add('active');btn.classList.add('active');if(id==='t5')drawSpark();}
function setSyncText(txt){const a=document.getElementById('syncState'),b=document.getElementById('hdrSync');if(a)a.textContent=txt;if(b)b.textContent=txt;}
function queuePatch(patch){
  const exp=Date.now()+900;
  for(const k of Object.keys(patch))dirtyUntil[k]=exp;
  Object.assign(S.config,patch);Object.assign(dirtyPatch,patch);
  setSyncText('SAVING...');
  drawScope();updateHueBar();renderMaskChips();updateStatCards();updateModeVis();updateAccSummaries();
  clearTimeout(saveTimer);saveTimer=setTimeout(flushPatch,75);
}
async function flushPatch(){
  const payload=dirtyPatch;dirtyPatch={};
  if(!Object.keys(payload).length)return;
  Object.assign(inflightPatch,payload);
  try{
    const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});
    for(const k of Object.keys(payload)){if(inflightPatch[k]===payload[k])delete inflightPatch[k];}
    setSyncText(r.ok?'SYNCED':'ERR');
    if(!r.ok)toast('Config save failed',true);
  }catch(e){
    for(const k of Object.keys(payload)){if(!(k in dirtyPatch))dirtyPatch[k]=payload[k];delete inflightPatch[k];}
    setSyncText('OFFLINE');
  }
}
function onField(k,v){queuePatch({[k]:v});}
function fmtVal(k,v,unit){
  const isInt=Number.isInteger(v)&&(unit===' px'||unit===' ms'||unit==='');
  if(isInt)return v+unit;
  const dec=(k.includes('speed')||k.includes('gain')||k.includes('ratio')||k.includes('alpha')||k.includes('boost')||k.includes('mult')||k.includes('kp')||k.includes('kd'))?2:((k.includes('delay')&&v<1)?3:1);
  return v.toFixed(dec)+unit;
}
function onSlider(k,v,unit){const o=document.getElementById('o_'+k);if(o)o.textContent=fmtVal(k,v,unit);queuePatch({[k]:v});}
function onZoneSlider(k,v){
  S.config[k]=v;
  const n=+(S.config.zone_x_near_px??5),f=+(S.config.zone_x_far_px??12.5);
  const o=document.getElementById('o_zone_px_pair');if(o)o.textContent=n.toFixed(1)+'..'+f.toFixed(1)+' px';
  queuePatch({[k]:v});
}
function onHsvSlider(k,v){
  S.config[k]=v;
  if(k==='custom_hsv_min_h'||k==='custom_hsv_max_h')document.getElementById('o_'+k).textContent=v;
  document.getElementById('o_sat_pair').textContent=(S.config.custom_hsv_min_s??0)+'..'+(S.config.custom_hsv_max_s??255);
  document.getElementById('o_val_pair').textContent=(S.config.custom_hsv_min_v??0)+'..'+(S.config.custom_hsv_max_v??255);
  queuePatch({color:'custom',[k]:v});renderPresetChips();
}
function setSeg(k,v){queuePatch({[k]:v});renderSegs();}
function toggleBool(k){queuePatch({[k]:!S.config[k]});}
function applyPreset(p){
  const map={purple:[120,160,95,255,70,255],yellow:[20,30,100,255,100,255],red:[0,10,100,255,20,255]};
  const patch={color:p};
  if(map[p]){const[h0,h1,s0,s1,v0,v1]=map[p];Object.assign(patch,{custom_hsv_min_h:h0,custom_hsv_max_h:h1,custom_hsv_min_s:s0,custom_hsv_max_s:s1,custom_hsv_min_v:v0,custom_hsv_max_v:v1});}
  queuePatch(patch);syncInputsFromConfig(true);
}
async function toggleAim(){
  const act=S.aimbot_activation_type||S.config.aimbot_activation_type||'toggle';
  if(act!=='toggle'&&S.enableaim!==false)return;
  await fetch('/api/toggle',{method:'POST'});pollState(true);
}
async function loadProfile(name){const r=await fetch('/api/profile/load',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Loaded: '+name);pollState(true);}else toast('Profile load error',true);}
async function saveActive(){const name=(document.getElementById('vProf').textContent||'').trim();if(!name)return toast('No active profile',true);const r=await fetch('/api/profile/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Saved to '+name);pollState(true);}else toast('Save failed',true);}
async function saveProfile(){const inp=document.getElementById('profNewName');const name=(inp.value||'').trim();if(!name)return toast('Enter profile name',true);const r=await fetch('/api/profile/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){inp.value='';toast('Saved: '+name);pollState(true);}else toast('Invalid profile name',true);}
async function overwriteActiveProfile(){const name=(S.active_profile||'Default').trim();const r=await fetch('/api/profile/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Updated: '+name);pollState(true);}else toast('Save failed',true);}
async function deleteProfile(){const name=(S.active_profile||'').trim();if(!name||name==='Default')return toast('Cannot delete Default',true);if(!confirm('Delete profile "'+name+'"?'))return;const r=await fetch('/api/profile/delete',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Deleted: '+name);pollState(true);}else toast('Delete failed',true);}
async function postAct(url,msg){
  try{
    const r=await fetch(url,{method:'POST'});
    let ok=r.ok;
    try{const j=await r.json();if(j&&j.ok===false)ok=false;}catch(e){}
    toast(ok?msg:(msg+' failed'),!ok);
  }catch(e){toast('Action failed (offline)',true);}
  pollState(true);
}
)HUD";

const char* kHudPart7ScriptB = R"HUD(
function renderSegs(){
  const c=S.config||{};
  const mark=(id,val)=>{const el=document.getElementById(id);if(el)el.querySelectorAll('button').forEach(b=>b.classList.toggle('active',String(b.dataset.v)===String(val)));};
  mark('segAct',c.aimbot_activation_type||'toggle');
  mark('segMode',c.mode||'ABCurves');
  mark('segComm',c.abcurves_commitment_ms||16);
  mark('segMorph',c.detection_morph_mode||'legacy');
  mark('segFovShape',c.fov_shape||'circle');
  mark('segAimType',c.aim_type||'head');
  mark('segTrigAct',c.trigger_activation_type||'hold_enable');
}
function renderPresetChips(){document.querySelectorAll('#presetChips .chip').forEach(b=>b.classList.toggle('active',b.dataset.v===(S.config.color||'custom')));}
function renderMaskChips(){const c=S.config||{};[['m_l','mask_left_button'],['m_r','mask_right_button'],['m_m','mask_middle_button'],['m_4','mask_side4_button'],['m_5','mask_side5_button']].forEach(([id,k])=>{const el=document.getElementById(id);if(el)el.classList.toggle('active',!!c[k]);});}
function updateHueBar(){const c=S.config||{};const h0=Math.max(0,Math.min(179,c.custom_hsv_min_h??120));const h1=Math.max(h0,Math.min(179,c.custom_hsv_max_h??160));const w=document.getElementById('hueWin');if(!w)return;w.style.left=(h0/179*100)+'%';w.style.width=Math.max(2,(h1-h0)/179*100)+'%';}
function updateStatCards(){
  const c=S.config||{};
  const se=(id,v)=>{const e=document.getElementById(id);if(e)e.textContent=v;};
  const m=c.mode||'ABCurves';
  const step=(m==='WindMouse')?(c.wm_max_step??15):(m==='PID')?(c.pid_max_output??32.8):(m==='Normal'||m==='Flick')?(c.max_step??35):(c.abcurves_max_step??35);
  se('sFov',(+(c.fovsize??16)).toFixed(1));
  se('sDz',(+(c.deadzone_fovsize??2.5)).toFixed(1));
  se('sStep',Math.round(+step));
  se('sHead',Math.round((+(c.head_estimate_ratio??0.095))*100));
}
function updateModeVis(){const m=(S.config&&S.config.mode)||'ABCurves';MODES.forEach(n=>{const el=document.getElementById('m'+n);if(el)el.classList.toggle('visible',n===m);});}
function updateAccSummaries(){
  const c=S.config||{};
  const se=(id,t)=>{const e=document.getElementById(id);if(e)e.textContent=t;};
  const ox=+(c.aim_offset_x??0),oy=+(c.aim_offset_y??1.5),edpi=Math.round((+(c.in_game_sens??0.23))*(+(c.mouse_dpi??1100)));
  se('sumOffsets',`Offset (${ox.toFixed(1)}, ${oy.toFixed(1)}) · eDPI ${edpi}`);
  se('sumLeadZone',`Lead ${c.velocity_lead_enabled!==false?'ON':'OFF'} · Zone-X ${c.zone_x_speed_enabled!==false?'ON':'OFF'}`);
  se('sumDetectAdv',`${(c.detection_morph_mode||'legacy').toUpperCase()} · EMA ${(+(c.target_ema_alpha??0.35)).toFixed(2)}${c.use_gpu_detect?' · GPU':''}`);
  se('sumTrigTiming',`Delay ${Math.round(+(c.trigger_delay_min_ms??80))}..${Math.round(+(c.trigger_delay_max_ms??150))} ms · Hold ${Math.round(+(c.trigger_hold_min_ms??40))}..${Math.round(+(c.trigger_hold_max_ms??60))} ms`);
}
function syncInputsFromConfig(force){
  const c=S.config||{},now=Date.now();
  for(const[k,v] of Object.entries(c)){
    const el=document.getElementById(k);if(!el)continue;
    if(!force&&(el===document.activeElement||activeDrag===k||(dirtyUntil[k]&&dirtyUntil[k]>now)))continue;
    if(el.type==='checkbox')el.checked=!!v;else el.value=v;
  }
  const se=(id,txt)=>{const e=document.getElementById(id);if(e)e.textContent=txt;};
  const sf=(k,d,u)=>{if(!force&&(activeDrag===k||(dirtyUntil[k]&&dirtyUntil[k]>now)))return;const v=+(c[k]??0);se('o_'+k,(d<0?Math.round(v):v.toFixed(d))+u);};
  sf('fovsize',1,' px');sf('deadzone_fovsize',2,' px');sf('firing_deadzone_boost',2,' px');
  sf('aim_offset_x',1,' px');sf('aim_offset_y',1,' px');sf('aim_offset_ref_height',-1,'');
  sf('abcurves_x_speed',2,'');sf('abcurves_y_speed',2,'');sf('abcurves_max_step',-1,' px');
  sf('normal_x_speed',2,'');sf('normal_y_speed',2,'');sf('normalsmooth',1,'');sf('normalsmoothfov',1,'');sf('max_step',-1,' px');
  sf('wm_gravity',1,'');sf('wm_wind',1,'');sf('wm_min_delay',3,'');sf('wm_max_delay',3,'');sf('wm_min_step',1,'');sf('wm_max_step',1,'');sf('wm_distance_threshold',-1,'');
  sf('pid_kp',2,'');sf('pid_ki',1,'');sf('pid_kd',2,'');sf('pid_x_speed',2,'');sf('pid_y_speed',2,'');sf('pid_max_output',1,'');
  sf('head_estimate_ratio',2,'');sf('velocity_lead_gain',2,'');sf('velocity_lead_max_px',1,' px');
  sf('zone_x_near_mult',2,'');sf('zone_x_mid_mult',2,'');sf('zone_x_far_mult',2,'');
  sf('tbfovsize',1,'');sf('trigger_roi_size',-1,' px');sf('trigger_confirm_frames',-1,'');sf('trigger_min_pixels',-1,'');sf('trigger_min_ratio',2,'');
  sf('trigger_delay_min_ms',-1,' ms');sf('trigger_delay_max_ms',-1,' ms');sf('trigger_hold_min_ms',-1,' ms');sf('trigger_hold_max_ms',-1,' ms');sf('trigger_cooldown_min_ms',-1,' ms');sf('trigger_cooldown_max_ms',-1,' ms');
  sf('target_ema_alpha',2,'');sf('target_switch_radius',-1,' px');
  se('o_custom_hsv_min_h',c.custom_hsv_min_h??120);se('o_custom_hsv_max_h',c.custom_hsv_max_h??160);
  se('o_sat_pair',(c.custom_hsv_min_s??95)+'..'+(c.custom_hsv_max_s??255));
  se('o_val_pair',(c.custom_hsv_min_v??70)+'..'+(c.custom_hsv_max_v??255));
  se('o_zone_px_pair',(+(c.zone_x_near_px??5)).toFixed(1)+'..'+(+(c.zone_x_far_px??12.5)).toFixed(1)+' px');
  renderSegs();renderPresetChips();renderMaskChips();updateHueBar();updateStatCards();updateModeVis();updateAccSummaries();drawScope();
}
function drawScope(){
  const cv=document.getElementById('scopeCanvas');if(!cv)return;
  const ctx=cv.getContext('2d'),W=cv.width,H=cv.height,cx=W/2,cy=H/2;
  const cs=getComputedStyle(document.documentElement);
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle=cs.getPropertyValue('--cv-grid').trim()||'rgba(148,163,184,.07)';ctx.lineWidth=1;
  for(let g=20;g<W;g+=20){ctx.beginPath();ctx.moveTo(g,0);ctx.lineTo(g,H);ctx.stroke();}
  for(let g=20;g<H;g+=20){ctx.beginPath();ctx.moveTo(0,g);ctx.lineTo(W,g);ctx.stroke();}
  const c=S.config||{};
  const fov=Math.max(2,+(c.fovsize??16));
  const dz=c.deadzone_fov_enabled?Math.max(0,+(c.deadzone_fovsize??2.5)):0;
  const fb=c.deadzone_fov_enabled?Math.max(0,+(c.firing_deadzone_boost??0)):0;
  const scale=Math.min(96/Math.max(fov,18),2.6);
  ctx.beginPath();ctx.arc(cx,cy,fov*scale,0,Math.PI*2);ctx.strokeStyle='#38bdf8';ctx.lineWidth=1.5;ctx.stroke();ctx.fillStyle='rgba(56,189,248,.06)';ctx.fill();
  if(fb>0){ctx.save();ctx.setLineDash([4,4]);ctx.beginPath();ctx.arc(cx,cy,(dz+fb)*scale,0,Math.PI*2);ctx.strokeStyle='#f59e0b';ctx.lineWidth=1.2;ctx.stroke();ctx.restore();}
  if(dz>0){ctx.beginPath();ctx.arc(cx,cy,dz*scale,0,Math.PI*2);ctx.strokeStyle='#10b981';ctx.lineWidth=1.4;ctx.stroke();ctx.fillStyle='rgba(16,185,129,.11)';ctx.fill();}
  const comm=+(c.abcurves_commitment_ms??16),xs=+(c.abcurves_x_speed??1.32),ys=+(c.abcurves_y_speed??0.94);
  const tx=cx+fov*scale*.70,ty=cy-fov*scale*.42;
  const bow=(comm===8?.1:comm===16?.22:.35)*(ys/Math.max(.4,xs));
  ctx.beginPath();ctx.moveTo(cx,cy);ctx.quadraticCurveTo(cx+(tx-cx)*.54-(ty-cy)*bow,cy+(ty-cy)*.54+(tx-cx)*bow,tx,ty);ctx.strokeStyle='#f59e0b';ctx.lineWidth=1.8;ctx.stroke();
  ctx.beginPath();ctx.arc(tx,ty,3.2,0,Math.PI*2);ctx.fillStyle='#f59e0b';ctx.fill();
  ctx.strokeStyle=cs.getPropertyValue('--cv-xhair').trim()||'rgba(255,255,255,.4)';ctx.lineWidth=1;
  ctx.beginPath();ctx.moveTo(cx-7,cy);ctx.lineTo(cx+7,cy);ctx.moveTo(cx,cy-7);ctx.lineTo(cx,cy+7);ctx.stroke();
  const ox=cx+(+(c.aim_offset_x??0))*scale,oy=cy+(+(c.aim_offset_y??0))*scale;
  ctx.beginPath();ctx.arc(ox,oy,2.5,0,Math.PI*2);ctx.fillStyle='#ef4444';ctx.fill();
  if(S.has_target){
    const tdx=S.target_dx*scale,tdy=S.target_dy*scale;
    ctx.beginPath();ctx.arc(cx+tdx,cy+tdy,6.5,0,Math.PI*2);ctx.fillStyle='rgba(239,68,68,.2)';ctx.fill();
    ctx.beginPath();ctx.arc(cx+tdx,cy+tdy,3.2,0,Math.PI*2);ctx.fillStyle='#ef4444';ctx.fill();
    ctx.save();ctx.setLineDash([3,3]);ctx.beginPath();ctx.moveTo(cx,cy);ctx.lineTo(cx+tdx,cy+tdy);ctx.strokeStyle='rgba(239,68,68,.55)';ctx.lineWidth=1;ctx.stroke();ctx.restore();
  }
}
function drawSpark(){
  const cv=document.getElementById('sparkCanvas');if(!cv)return;
  const ctx=cv.getContext('2d'),W=cv.width,H=cv.height;
  const cs=getComputedStyle(document.documentElement);
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle=cs.getPropertyValue('--cv-grid').trim()||'rgba(148,163,184,.07)';ctx.lineWidth=1;
  for(let y=24;y<H;y+=24){ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(W,y);ctx.stroke();}
  const maxY=10,fps=Math.max(30,+((S.config&&S.config.target_fps)||240)),budgetMs=1000/fps;
  const budgetY=H-(Math.min(maxY,budgetMs)/maxY)*(H-20)-10;
  ctx.save();ctx.setLineDash([5,4]);ctx.strokeStyle='rgba(239,68,68,.7)';ctx.beginPath();ctx.moveTo(0,budgetY);ctx.lineTo(W,budgetY);ctx.stroke();ctx.restore();
  ctx.fillStyle='#ef4444';ctx.font='11px monospace';ctx.fillText(budgetMs.toFixed(2)+' ms budget ('+fps+' Hz)',8,Math.max(12,budgetY-5));
  if(latHist.length<2)return;
  ctx.beginPath();
  latHist.forEach((v,i)=>{const x=(i/(latHist.length-1))*W,y=H-(Math.min(maxY,v)/maxY)*(H-20)-10;if(i===0)ctx.moveTo(x,y);else ctx.lineTo(x,y);});
  ctx.strokeStyle='#10b981';ctx.lineWidth=1.8;ctx.stroke();
}
function renderState(d,forceSync){
  if(!forceSync&&d&&d.config){
    const now=Date.now(),prev=S.config||{};
    for(const k of Object.keys(prev)){
      if(activeDrag===k||(dirtyUntil[k]&&dirtyUntil[k]>now))d.config[k]=prev[k];
    }
    Object.assign(d.config,inflightPatch,dirtyPatch);
  }
  S=d;
  const act=d.aimbot_activation_type||'toggle';
  const btnShort=BTN_SHORT[d.selected_mouse_button??4]||'M5';
  const badge=document.getElementById('aimBadge');
  document.getElementById('aimBadgeBtn').textContent=btnShort;
  const enabled=(d.enableaim!==false);
  if(!enabled){
    badge.className='aim-btn dis';
    document.getElementById('aimBadgeTxt').textContent='AIM DISABLED';
    badge.style.cursor=(act==='toggle')?'pointer':'default';
  }else if(act==='toggle'){
    const on=!!d.aim_toggle_active;
    badge.className='aim-btn '+(on?'on':'off');
    document.getElementById('aimBadgeTxt').textContent='AIM '+(on?'ON':'OFF');
    badge.style.cursor='pointer';
  }else{
    const armed=!!d.aim_armed;
    badge.className='aim-btn '+(armed?'on':'hold');
    document.getElementById('aimBadgeTxt').textContent='HOLD '+(armed?'ACTIVE':'STANDBY');
    badge.style.cursor='default';
  }
  const fps=+(d.fps||0);
  document.getElementById('vFps').textContent=fps.toFixed(1)+' FPS';
  document.getElementById('pUdp').className='pill '+(d.udp_connected?(fps>0.5?'ok':'warn'):'bad');
  document.getElementById('vSer').textContent=d.serial_connected?(d.mouse_port+(d.mouse_baud>=4000000?' · 4M':' · 1kHz')):'OFFLINE';
  document.getElementById('pSer').className='pill '+(d.serial_connected?'ok':'bad');
  document.getElementById('vAge').textContent=(d.age_ms||0).toFixed(1)+' ms';
  document.getElementById('pAge').className='pill '+((d.age_ms||0)<8?'ok':'warn');
  const tot=(d.decode_ms||0)+(d.detect_ms||0)+(d.aim_ms||0);
  const bgt=1000/Math.max(30,+((d.config&&d.config.target_fps)||240));
  const pct=Math.min(199,Math.round((tot/bgt)*100));
  document.getElementById('vPipe').textContent=(tot<=bgt?'OK ':'HIGH ')+pct+'%';
  document.getElementById('tPipe').className='tele-item '+(tot<=bgt?'ok':'am');
  document.getElementById('vDec').textContent=(d.decode_ms||0).toFixed(2)+' ms';
  document.getElementById('vDet').textContent=(d.detect_ms||0).toFixed(2)+' ms';
  document.getElementById('vAim').textContent=(d.aim_ms||0).toFixed(2)+' ms';
  document.getElementById('vLag').textContent=(d.eff_lag_ms||0).toFixed(1)+' ms';
  document.getElementById('vTick').textContent=(d.tick_1khz_ms||1).toFixed(2)+' ms';
  document.getElementById('vProf').textContent=d.active_profile||'Default';
  document.getElementById('vSyncAge').textContent=Math.max(0,Math.round(d.last_sync_age_s||0))+'s ago';
  document.getElementById('vTgt').textContent=d.target_count||0;
  document.getElementById('vAbc').textContent=d.abcurves_ready?'READY':'FALLBACK';
  document.getElementById('vUdpEp').textContent=d.udp_endpoint||'-';
  document.getElementById('vComPort').textContent=d.serial_connected?(d.mouse_port+' @ '+d.mouse_baud):'-';
  const pc=document.getElementById('profChips');
  if(pc&&d.profiles){
    pc.replaceChildren();
    d.profiles.forEach(p=>{const b=document.createElement('button');b.className='pchip'+(p===d.active_profile?' active':'');b.textContent=p;b.addEventListener('click',()=>loadProfile(p));pc.appendChild(b);});
  }
  latHist.push(tot);if(latHist.length>80)latHist.shift();
  drawScope();
  if(document.getElementById('t5').classList.contains('active'))drawSpark();
  if(!Object.keys(dirtyPatch).length)syncInputsFromConfig(forceSync);
}
async function pollState(forceSync){
  if(document.hidden&&!forceSync)return;
  const seq=++pollSeq;
  try{
    const r=await fetch('/api/state');
    if(r.ok){const d=await r.json();if(seq===pollSeq)renderState(d,forceSync);}
  }catch(e){}
}
document.querySelectorAll('input[type=range]').forEach(el=>{
  el.addEventListener('pointerdown',()=>{activeDrag=el.id;});
});
const clearActiveDrag=()=>{if(activeDrag){dirtyUntil[activeDrag]=Date.now()+900;activeDrag=null;}};
window.addEventListener('pointerup',clearActiveDrag);
window.addEventListener('pointercancel',clearActiveDrag);
document.addEventListener('visibilitychange',()=>{if(!document.hidden)pollState();});
pollState(true);
pollTimer=setInterval(()=>pollState(false),250);
</script>
</body>
</html>)HUD";


std::string detect_lan_ipv4() {
    char host[256] = {};
    if (gethostname(host, sizeof(host)) != 0) return "";
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host, nullptr, &hints, &res) != 0 || !res) return "";
    std::string best;
    for (addrinfo* p = res; p; p = p->ai_next) {
        auto* sa = reinterpret_cast<sockaddr_in*>(p->ai_addr);
        char ip_buf[INET_ADDRSTRLEN] = {};
        if (inet_ntop(AF_INET, &sa->sin_addr, ip_buf, sizeof(ip_buf))) {
            std::string ip(ip_buf);
            if (ip.rfind("127.", 0) != 0 && ip.rfind("169.254.", 0) != 0) {
                best = ip;
                break;
            }
        }
    }
    freeaddrinfo(res);
    return best;
}

std::string ascii_lower(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return s;
}

std::string find_header_ci(const std::string& headers, const std::string& key_lower) {
    std::istringstream iss(headers);
    std::string line;
    std::getline(iss, line); // skip request line
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string k = ascii_lower(line.substr(0, colon));
        if (k == key_lower) {
            size_t vs = colon + 1;
            while (vs < line.size() && (line[vs] == ' ' || line[vs] == '\t')) ++vs;
            return line.substr(vs);
        }
    }
    return "";
}

void send_http_response(SOCKET s, const std::string& status, const std::string& content_type, const std::string& body) {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << "\r\n"
        << "Content-Type: " << content_type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "X-Content-Type-Options: nosniff\r\n"
        << "X-Frame-Options: DENY\r\n"
        << "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src 'self' data:\r\n"
        << "Connection: close\r\n\r\n"
        << body;
    std::string resp = oss.str();
    size_t sent = 0;
    while (sent < resp.size()) {
        int n = send(s, resp.data() + sent, static_cast<int>(resp.size() - sent), 0);
        if (n <= 0) break;
        sent += static_cast<size_t>(n);
    }
}

} // namespace

LocalWebServer::LocalWebServer(ConfigStore& config_store, TrackerEngine& engine)
    : config_store_(config_store), engine_(engine) {
    last_config_update_sec_.store(now_sec());
}

LocalWebServer::~LocalWebServer() {
    stop();
}

bool LocalWebServer::start(const std::string& host, int port) {
    stop();

    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;

    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    if (host.empty() || host == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = INADDR_ANY;
    }

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(s);
        return false;
    }
    if (listen(s, 16) == SOCKET_ERROR) {
        closesocket(s);
        return false;
    }

    listen_sock_ = static_cast<uintptr_t>(s);
    // Keep clickable desktop URL as localhost when listening on 0.0.0.0, plus LAN IPv4 for PC1
    const std::string display_host = (host.empty() || host == "0.0.0.0") ? "127.0.0.1" : host;
    url_ = "http://" + display_host + ":" + std::to_string(port);
    const std::string lan_ip = detect_lan_ipv4();
    lan_url_ = (!lan_ip.empty() && (host.empty() || host == "0.0.0.0"))
                   ? ("http://" + lan_ip + ":" + std::to_string(port))
                   : url_;
    running_.store(true);
    server_thread_ = std::thread(&LocalWebServer::accept_loop, this);
    return true;
}

void LocalWebServer::notify_config_updated() {
    last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
}

void LocalWebServer::stop() {
    running_.store(false);
    if (listen_sock_ != ~static_cast<uintptr_t>(0)) {
        closesocket(static_cast<SOCKET>(listen_sock_));
        listen_sock_ = ~static_cast<uintptr_t>(0);
    }
    if (server_thread_.joinable()) {
        server_thread_.join();
    }
    // Wait for all client handlers to finish (each has a 1-second deadline)
    for (int i = 0; i < 400 && active_clients_.load(std::memory_order_relaxed) > 0; ++i) {
        Sleep(5);
    }
    // Brief pause for detached threads to fully exit after decrementing the counter
    if (active_clients_.load(std::memory_order_relaxed) == 0) {
        Sleep(15);
    }
}

void LocalWebServer::accept_loop() {
    while (running_.load(std::memory_order_relaxed)) {
        SOCKET client = accept(static_cast<SOCKET>(listen_sock_), nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!running_.load(std::memory_order_relaxed)) break;
            Sleep(5);
            continue;
        }
        if (active_clients_.load(std::memory_order_relaxed) >= 12) {
            send_http_response(client, "503 Service Unavailable", "text/plain", "Busy");
            closesocket(client);
            continue;
        }
        active_clients_.fetch_add(1, std::memory_order_relaxed);
        std::thread([this, client]() {
            handle_client(static_cast<uintptr_t>(client));
            closesocket(client);
            active_clients_.fetch_sub(1, std::memory_order_relaxed);
        }).detach();
    }
}

nlohmann::json LocalWebServer::build_config_json_obj() const {
    AppConfig c = config_store_.snapshot();
    json j = {
        {"enableaim", c.enableaim},
        {"mode", c.mode},
        {"aimbot_activation_type", c.aimbot_activation_type},
        {"selected_mouse_button", c.selected_mouse_button},
        {"fovsize", c.fovsize},
        {"fov_shape", c.fov_shape},
        {"deadzone_fov_enabled", c.deadzone_fov_enabled},
        {"deadzone_fovsize", c.deadzone_fovsize},
        {"firing_deadzone_boost", c.firing_deadzone_boost},
        {"head_estimate_ratio", c.head_estimate_ratio},
        {"in_game_sens", c.in_game_sens},
        {"mouse_dpi", c.mouse_dpi},
        {"abcurves_commitment_ms", c.abcurves_commitment_ms},
        {"abcurves_x_speed", c.abcurves_x_speed},
        {"abcurves_y_speed", c.abcurves_y_speed},
        {"abcurves_max_step", c.abcurves_max_step},
        {"abcurves_seed", c.abcurves_seed},
        {"dynamic_capture_lag_enabled", c.dynamic_capture_lag_enabled},
        {"velocity_lead_enabled", c.velocity_lead_enabled},
        {"velocity_lead_gain", c.velocity_lead_gain},
        {"velocity_lead_max_px", c.velocity_lead_max_px},
        {"wm_gravity", c.wm_gravity},
        {"wm_wind", c.wm_wind},
        {"wm_min_step", c.wm_min_step},
        {"wm_max_step", c.wm_max_step},
        {"wm_distance_threshold", c.wm_distance_threshold},
        {"anti_smoke_enabled", c.anti_smoke_enabled},
        {"enable_target_temporal_smoothing", c.enable_target_temporal_smoothing},
        {"target_ema_alpha", c.target_ema_alpha},
        {"target_switch_frames", c.target_switch_frames},
        {"target_switch_radius", c.target_switch_radius},
        {"distance_adaptive_speed", c.distance_adaptive_speed},
        {"detection_anti_vfx_enabled", c.detection_anti_vfx_enabled},
        {"detection_hollow_filter_enabled", c.detection_hollow_filter_enabled},
        {"button_mask_enabled", c.button_mask_enabled},
        {"mask_left_button", c.mask_left_button},
        {"mask_right_button", c.mask_right_button},
        {"mask_middle_button", c.mask_middle_button},
        {"mask_side4_button", c.mask_side4_button},
        {"mask_side5_button", c.mask_side5_button},
        {"mouse_lock_main_x", c.mouse_lock_main_x},
        {"mouse_lock_main_y", c.mouse_lock_main_y},
        {"mouse_api", c.mouse_api},
        {"pid_kp", c.pid_kp},
        {"pid_ki", c.pid_ki},
        {"pid_kd", c.pid_kd},
        {"pid_x_speed", c.pid_x_speed},
        {"pid_y_speed", c.pid_y_speed},
        {"max_step", c.max_step},
        {"aim_offset_x", c.aim_offset_x},
        {"aim_offset_y", c.aim_offset_y},
        {"trigger_enabled", c.trigger_enabled},
        {"trigger_button", c.trigger_button},
        {"trigger_roi_size", c.trigger_roi_size},
        {"trigger_min_pixels", c.trigger_min_pixels},
        {"trigger_confirm_frames", c.trigger_confirm_frames},
        {"color", c.color},
        {"detection_morph_mode", c.detection_morph_mode},
        {"custom_hsv_min_h", c.custom_hsv_min_h},
        {"custom_hsv_max_h", c.custom_hsv_max_h},
        {"custom_hsv_min_s", c.custom_hsv_min_s},
        {"custom_hsv_max_s", c.custom_hsv_max_s},
        {"custom_hsv_min_v", c.custom_hsv_min_v},
        {"custom_hsv_max_v", c.custom_hsv_max_v},
        {"udp_ip", c.udp_ip},
        {"udp_port", c.udp_port},
        {"target_fps", c.target_fps},
        {"serial_port_mode", c.serial_port_mode},
        {"aim_type", c.aim_type},
        {"aim_offset_distance_scaling", c.aim_offset_distance_scaling},
        {"aim_offset_ref_height", c.aim_offset_ref_height},
        {"normal_x_speed", c.normal_x_speed},
        {"normal_y_speed", c.normal_y_speed},
        {"normalsmooth", c.normalsmooth},
        {"normalsmoothfov", c.normalsmoothfov},
        {"pid_max_output", c.pid_max_output},
        {"wm_min_delay", c.wm_min_delay},
        {"wm_max_delay", c.wm_max_delay},
        {"trigger_activation_type", c.trigger_activation_type},
        {"tbfovsize", c.tbfovsize},
        {"trigger_min_ratio", c.trigger_min_ratio},
        {"trigger_delay_min_ms", c.trigger_delay_min_ms},
        {"trigger_delay_max_ms", c.trigger_delay_max_ms},
        {"trigger_hold_min_ms", c.trigger_hold_min_ms},
        {"trigger_hold_max_ms", c.trigger_hold_max_ms},
        {"trigger_cooldown_min_ms", c.trigger_cooldown_min_ms},
        {"trigger_cooldown_max_ms", c.trigger_cooldown_max_ms},
        {"zone_x_speed_enabled", c.zone_x_speed_enabled},
        {"zone_x_near_px", c.zone_x_near_px},
        {"zone_x_far_px", c.zone_x_far_px},
        {"zone_x_near_mult", c.zone_x_near_mult},
        {"zone_x_mid_mult", c.zone_x_mid_mult},
        {"zone_x_far_mult", c.zone_x_far_mult},
        {"use_gpu_detect", c.use_gpu_detect},
        {"show_preview", c.show_preview},
    };
    return j;
}

std::string LocalWebServer::build_config_json() const {
    return build_config_json_obj().dump();
}

std::string LocalWebServer::build_state_json() const {
    EngineTelemetry t = engine_.telemetry();
    AppConfig c = config_store_.snapshot();
    json cfg_obj = build_config_json_obj();
    const uint64_t total_drops = t.drained_drops + t.reassembly_drops;
    const double sync_age_s = std::max(0.0, now_sec() - last_config_update_sec_.load(std::memory_order_relaxed));

    json j = {
        {"config", cfg_obj},
        {"profiles", config_store_.list_profiles()},
        {"active_profile", config_store_.active_profile()},
        {"enableaim", c.enableaim},
        {"aimbot_activation_type", c.aimbot_activation_type},
        {"selected_mouse_button", c.selected_mouse_button},
        {"aim_toggle_active", engine_.is_aim_toggle_active()},
        {"aim_armed", engine_.is_aim_armed()},
        {"fps", t.rx_fps},
        {"rx_fps", t.rx_fps},
        {"track_fps", t.track_fps},
        {"decode_ms", t.decode_ms},
        {"detect_ms", t.detect_ms},
        {"aim_ms", t.aim_ms},
        {"age_ms", t.frame_age_ms},
        {"frame_age_ms", t.frame_age_ms},
        {"udp_drop", total_drops},
        {"drained_drops", t.drained_drops},
        {"reassembly_drops", t.reassembly_drops},
        {"udp_loss_rate", t.udp_loss_rate},
        {"udp_connection_state", t.udp_connection_state},
        {"eff_lag_ms", t.effective_lag_ms},
        {"tick_1khz_ms", t.tick_1khz_ms},
        {"udp_connected", t.udp_connected},
        {"serial_connected", t.mouse_connected},
        {"mouse_connected", t.mouse_connected},
        {"abcurves_ready", t.abcurves_ready},
        {"abcurves_status", t.abcurves_status},
        {"target_count", t.target_count},
        {"has_target", t.has_target},
        {"target_dx", t.target_dx},
        {"target_dy", t.target_dy},
        {"udp_endpoint", t.udp_endpoint},
        {"mouse_port", t.mouse_port},
        {"mouse_baud", t.mouse_baud},
        {"last_sync_age_s", sync_age_s},
    };
    return j.dump();
}

bool LocalWebServer::apply_config_json(const std::string& body) {
    try {
        json j = json::parse(body);
        if (!j.is_object()) return false;

        std::string prev_udp_ip;
        int prev_udp_port = 0;
        std::string prev_serial;
        bool udp_changed = false;
        bool serial_changed = false;

        AppConfig updated = config_store_.mutate([&](AppConfig& c) {
            prev_udp_ip = c.udp_ip;
            prev_udp_port = c.udp_port;
            prev_serial = c.serial_port_mode;

            auto get_bool = [&](const char* k, bool& v) { if (j.contains(k) && j[k].is_boolean()) v = j[k].get<bool>(); };
            auto get_int = [&](const char* k, int& v) { if (j.contains(k) && j[k].is_number()) v = j[k].get<int>(); };
            auto get_flt = [&](const char* k, float& v) {
                if (j.contains(k) && j[k].is_number()) {
                    float f = j[k].get<float>();
                    if (std::isfinite(f)) v = f;
                }
            };
            auto get_str = [&](const char* k, std::string& v) { if (j.contains(k) && j[k].is_string()) v = j[k].get<std::string>(); };

            get_bool("enableaim", c.enableaim);
            get_str("mode", c.mode);
            get_str("aimbot_activation_type", c.aimbot_activation_type);
            get_int("selected_mouse_button", c.selected_mouse_button);
            get_flt("fovsize", c.fovsize);
            get_str("fov_shape", c.fov_shape);
            get_bool("deadzone_fov_enabled", c.deadzone_fov_enabled);
            get_flt("deadzone_fovsize", c.deadzone_fovsize);
            get_flt("firing_deadzone_boost", c.firing_deadzone_boost);
            get_flt("head_estimate_ratio", c.head_estimate_ratio);
            get_flt("in_game_sens", c.in_game_sens);
            get_flt("mouse_dpi", c.mouse_dpi);
            get_int("abcurves_commitment_ms", c.abcurves_commitment_ms);
            get_flt("abcurves_x_speed", c.abcurves_x_speed);
            get_flt("abcurves_y_speed", c.abcurves_y_speed);
            get_flt("abcurves_max_step", c.abcurves_max_step);
            get_int("abcurves_seed", c.abcurves_seed);
            get_bool("dynamic_capture_lag_enabled", c.dynamic_capture_lag_enabled);
            get_bool("velocity_lead_enabled", c.velocity_lead_enabled);
            get_flt("velocity_lead_gain", c.velocity_lead_gain);
            get_flt("velocity_lead_max_px", c.velocity_lead_max_px);
            get_flt("wm_gravity", c.wm_gravity);
            get_flt("wm_wind", c.wm_wind);
            get_flt("wm_min_step", c.wm_min_step);
            get_flt("wm_max_step", c.wm_max_step);
            get_flt("wm_distance_threshold", c.wm_distance_threshold);
            get_bool("anti_smoke_enabled", c.anti_smoke_enabled);
            get_bool("enable_target_temporal_smoothing", c.enable_target_temporal_smoothing);
            get_flt("target_ema_alpha", c.target_ema_alpha);
            get_int("target_switch_frames", c.target_switch_frames);
            get_flt("target_switch_radius", c.target_switch_radius);
            get_bool("distance_adaptive_speed", c.distance_adaptive_speed);
            get_bool("detection_anti_vfx_enabled", c.detection_anti_vfx_enabled);
            get_bool("detection_hollow_filter_enabled", c.detection_hollow_filter_enabled);
            get_bool("button_mask_enabled", c.button_mask_enabled);
            get_bool("mask_left_button", c.mask_left_button);
            get_bool("mask_right_button", c.mask_right_button);
            get_bool("mask_middle_button", c.mask_middle_button);
            get_bool("mask_side4_button", c.mask_side4_button);
            get_bool("mask_side5_button", c.mask_side5_button);
            get_bool("mouse_lock_main_x", c.mouse_lock_main_x);
            get_bool("mouse_lock_main_y", c.mouse_lock_main_y);
            get_str("mouse_api", c.mouse_api);
            get_flt("pid_kp", c.pid_kp);
            get_flt("pid_ki", c.pid_ki);
            get_flt("pid_kd", c.pid_kd);
            get_flt("pid_x_speed", c.pid_x_speed);
            get_flt("pid_y_speed", c.pid_y_speed);
            get_flt("max_step", c.max_step);
            get_flt("aim_offsetX", c.aim_offset_x);
            get_flt("aim_offsetY", c.aim_offset_y);
            get_flt("aim_offset_x", c.aim_offset_x);
            get_flt("aim_offset_y", c.aim_offset_y);
            get_bool("trigger_enabled", c.trigger_enabled);
            get_int("trigger_button", c.trigger_button);
            get_int("trigger_roi_size", c.trigger_roi_size);
            get_int("trigger_min_pixels", c.trigger_min_pixels);
            get_int("trigger_confirm_frames", c.trigger_confirm_frames);
            get_str("color", c.color);
            get_str("detection_morph_mode", c.detection_morph_mode);
            get_int("custom_hsv_min_h", c.custom_hsv_min_h);
            get_int("custom_hsv_max_h", c.custom_hsv_max_h);
            get_int("custom_hsv_min_s", c.custom_hsv_min_s);
            get_int("custom_hsv_max_s", c.custom_hsv_max_s);
            get_int("custom_hsv_min_v", c.custom_hsv_min_v);
            get_int("custom_hsv_max_v", c.custom_hsv_max_v);
            get_str("udp_ip", c.udp_ip);
            get_int("udp_port", c.udp_port);
            get_int("target_fps", c.target_fps);
            get_str("serial_port_mode", c.serial_port_mode);

            get_str("aim_type", c.aim_type);
            get_bool("aim_offset_distance_scaling", c.aim_offset_distance_scaling);
            get_flt("aim_offset_ref_height", c.aim_offset_ref_height);
            get_flt("normal_x_speed", c.normal_x_speed);
            get_flt("normal_y_speed", c.normal_y_speed);
            get_flt("normalsmooth", c.normalsmooth);
            get_flt("normalsmoothfov", c.normalsmoothfov);
            get_flt("pid_max_output", c.pid_max_output);
            get_flt("wm_min_delay", c.wm_min_delay);
            get_flt("wm_max_delay", c.wm_max_delay);
            get_str("trigger_activation_type", c.trigger_activation_type);
            get_flt("tbfovsize", c.tbfovsize);
            get_flt("trigger_min_ratio", c.trigger_min_ratio);
            get_flt("trigger_delay_min_ms", c.trigger_delay_min_ms);
            get_flt("trigger_delay_max_ms", c.trigger_delay_max_ms);
            get_flt("trigger_hold_min_ms", c.trigger_hold_min_ms);
            get_flt("trigger_hold_max_ms", c.trigger_hold_max_ms);
            get_flt("trigger_cooldown_min_ms", c.trigger_cooldown_min_ms);
            get_flt("trigger_cooldown_max_ms", c.trigger_cooldown_max_ms);
            get_bool("zone_x_speed_enabled", c.zone_x_speed_enabled);
            get_flt("zone_x_near_px", c.zone_x_near_px);
            get_flt("zone_x_far_px", c.zone_x_far_px);
            get_flt("zone_x_near_mult", c.zone_x_near_mult);
            get_flt("zone_x_mid_mult", c.zone_x_mid_mult);
            get_flt("zone_x_far_mult", c.zone_x_far_mult);
            get_bool("use_gpu_detect", c.use_gpu_detect);
            get_bool("show_preview", c.show_preview);
        });

        udp_changed = (updated.udp_ip != prev_udp_ip || updated.udp_port != prev_udp_port);
        serial_changed = (updated.serial_port_mode != prev_serial);

        engine_.set_show_preview(updated.show_preview);
        config_store_.save(config_store_.loaded_path());
        last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
        if (udp_changed) engine_.reconnect_udp();
        if (serial_changed) engine_.reconnect_mouse();
        return true;
    } catch (...) {
        return false;
    }
}

ApiResponse LocalWebServer::dispatch_api(const std::string& method,
                                         const std::string& path,
                                         const std::string& body) {
    if (method == "OPTIONS") {
        return {204, "204 No Content", "text/plain", ""};
    }
    if (method == "GET" && (path == "/" || path == "/index.html")) {
        std::string html;
        html.reserve(96000);
        html.append(kHudPart1HeadCss);
        html.append(kHudPart2CssComponents);
        html.append(kHudPart3HeaderAndTab1);
        html.append(kHudPart4Tab1AdvAndTab2);
        html.append(kHudPart5Tabs345Sidebar);
        html.append(kHudPart6ScriptA);
        html.append(kHudPart7ScriptB);
        return {200, "200 OK", "text/html; charset=utf-8", std::move(html)};
    }
    if (method == "GET" && (path == "/api/state" || path == "/api/status")) {
        return {200, "200 OK", "application/json", build_state_json()};
    }
    if (method == "GET" && path == "/api/config") {
        return {200, "200 OK", "application/json", build_config_json()};
    }
    if (method == "POST" && path == "/api/config") {
        bool ok = apply_config_json(body);
        return {ok ? 200 : 400, ok ? "200 OK" : "400 Bad Request", "application/json",
                ok ? "{\"ok\":true}" : "{\"ok\":false}"};
    }
    if (method == "POST" && (path == "/api/toggle" || path == "/api/aim/toggle")) {
        AppConfig c = config_store_.snapshot();
        bool changed = false;
        bool cur = engine_.is_aim_toggle_active();
        if (!c.enableaim) {
            config_store_.mutate([](AppConfig& cfg) { cfg.enableaim = true; });
            config_store_.save(config_store_.loaded_path());
            if (c.aimbot_activation_type == "toggle") {
                engine_.set_aim_toggle_state(true);
                cur = true;
            }
            changed = true;
        } else if (c.aimbot_activation_type == "toggle") {
            cur = engine_.toggle_aim_state();
            changed = true;
        }
        json resp = {
            {"ok", true},
            {"changed", changed},
            {"aim_toggle_active", cur},
            {"aim_armed", engine_.is_aim_armed()},
        };
        return {200, "200 OK", "application/json", resp.dump()};
    }
    if (method == "POST" && path == "/api/unlock") {
        engine_.emergency_unlock_locks();
        last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
        return {200, "200 OK", "application/json", "{\"ok\":true}"};
    }
    if (method == "POST" && path == "/api/reconnect/udp") {
        bool ok = engine_.reconnect_udp();
        return {200, "200 OK", "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"};
    }
    if (method == "POST" && path == "/api/reconnect/mouse") {
        bool ok = engine_.reconnect_mouse();
        return {200, "200 OK", "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"};
    }
    if (method == "POST" && path == "/api/mouse/4m") {
        bool ok = engine_.switch_mouse_4m();
        return {200, "200 OK", "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"};
    }
    if (method == "GET" && path == "/api/profiles") {
        json pj = {{"active", config_store_.active_profile()}, {"profiles", config_store_.list_profiles()}};
        return {200, "200 OK", "application/json", pj.dump()};
    }
    if (method == "POST" && (path == "/api/profile/load" || path == "/api/profiles/load")) {
        try {
            json b = json::parse(body);
            if (!b.contains("name") || !b["name"].is_string()) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"missing_name\"}"};
            }
            std::string name = b["name"].get<std::string>();
            if (!ConfigStore::is_valid_profile_name(name)) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"invalid_profile_name\"}"};
            }
            bool ok = config_store_.load_profile_overlay(name);
            if (ok) last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
            return {ok ? 200 : 404, ok ? "200 OK" : "404 Not Found", "application/json",
                    ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"profile_not_found\"}"};
        } catch (...) {
            return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"bad_json\"}"};
        }
    }
    if (method == "POST" && (path == "/api/profile/save" || path == "/api/profiles/save")) {
        try {
            json b = json::parse(body);
            if (!b.contains("name") || !b["name"].is_string()) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"missing_name\"}"};
            }
            std::string name = b["name"].get<std::string>();
            if (!ConfigStore::is_valid_profile_name(name)) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"invalid_profile_name\"}"};
            }
            bool ok = config_store_.save_profile(name);
            if (ok) last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
            return {ok ? 200 : 500, ok ? "200 OK" : "500 Internal Server Error", "application/json",
                    ok ? "{\"ok\":true}" : "{\"ok\":false}"};
        } catch (...) {
            return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"bad_json\"}"};
        }
    }
    if ((method == "POST" || method == "DELETE") &&
        (path == "/api/profile/delete" || path == "/api/profiles/delete")) {
        try {
            json b = json::parse(body);
            if (!b.contains("name") || !b["name"].is_string()) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"missing_name\"}"};
            }
            std::string name = b["name"].get<std::string>();
            if (!ConfigStore::is_valid_profile_name(name)) {
                return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"invalid_profile_name\"}"};
            }
            bool ok = config_store_.delete_profile(name);
            if (ok) last_config_update_sec_.store(now_sec(), std::memory_order_relaxed);
            return {ok ? 200 : 404, ok ? "200 OK" : "404 Not Found", "application/json",
                    ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"profile_not_found\"}"};
        } catch (...) {
            return {400, "400 Bad Request", "application/json", "{\"ok\":false,\"error\":\"bad_json\"}"};
        }
    }
    return {404, "404 Not Found", "text/plain", "Not Found"};
}

void LocalWebServer::handle_client(uintptr_t client_sock) {
    SOCKET s = static_cast<SOCKET>(client_sock);
    DWORD timeout_ms = 500;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    std::string req;
    char buf[4096];
    const double deadline = now_sec() + 1.0;
    size_t header_end = std::string::npos;
    while (req.size() < 16384 && now_sec() < deadline) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.append(buf, n);
        header_end = req.find("\r\n\r\n");
        if (header_end != std::string::npos) break;
    }
    if (header_end == std::string::npos) return;

    const std::string headers = req.substr(0, header_end);
    size_t content_len = 0;
    const std::string cl_val = find_header_ci(headers, "content-length");
    if (!cl_val.empty()) {
        char* endptr = nullptr;
        unsigned long long parsed = std::strtoull(cl_val.c_str(), &endptr, 10);
        if (endptr == cl_val.c_str() || parsed > 65536ull) {
            send_http_response(s, "413 Payload Too Large", "application/json", "{\"ok\":false}");
            return;
        }
        content_len = static_cast<size_t>(parsed);
    }

    const size_t body_start = header_end + 4;
    while (req.size() - body_start < content_len && now_sec() < deadline) {
        int m = recv(s, buf, sizeof(buf), 0);
        if (m <= 0) break;
        req.append(buf, m);
    }
    if (req.size() - body_start < content_len) return;

    std::istringstream iss(headers);
    std::string method, raw_path;
    iss >> method >> raw_path;

    // Sec-Fetch-Site cannot stop DNS rebinding: a page served from a hostname that resolves
    // here is same-origin to itself, so it passes the check below. That attack needs a
    // hostname, so require an address literal or localhost, which is what a real local
    // client sends. Applied to every method, so it also covers the DELETE that the
    // POST-only check below misses.
    {
        const std::string host_hdr = ascii_lower(find_header_ci(headers, "host"));
        const std::string host_name = host_hdr.substr(0, host_hdr.find(':'));
        in_addr probe{};
        if (host_name != "localhost" && inet_pton(AF_INET, host_name.c_str(), &probe) != 1) {
            send_http_response(s, "403 Forbidden", "application/json",
                               "{\"ok\":false,\"error\":\"bad_host\"}");
            return;
        }
    }

    // Block browser CSRF: allow same-origin browsers and non-browser tools (no Sec-Fetch-Site)
    if (method == "POST") {
        std::string fetch_site = ascii_lower(find_header_ci(headers, "sec-fetch-site"));
        if (!fetch_site.empty() && fetch_site != "same-origin") {
            send_http_response(s, "403 Forbidden", "application/json", "{\"ok\":false,\"error\":\"cross_site_blocked\"}");
            return;
        }
    }

    // Strip query string if present
    size_t qpos = raw_path.find('?');
    std::string path = (qpos == std::string::npos) ? raw_path : raw_path.substr(0, qpos);
    std::string body = req.substr(body_start, content_len);

    ApiResponse resp = dispatch_api(method, path, body);
    send_http_response(s, resp.status_text, resp.content_type, resp.body);
}

} // namespace mousebot