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

// ---------------- Stealth Operator HUD (Zero-Dependency, 100% Offline) ----------------
// Split across 4 raw string literals so every literal stays well below MSVC's 16 KB C2026 limit.


const char* kHudPart1HeadCss = R"HUD(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>MOUSEBOT — Stealth Operator</title>
<style>
:root{--bg:#0a0a0c;--bg2:#0e0e12;--card:rgba(255,255,255,0.03);--border:rgba(255,255,255,0.06);--border2:rgba(255,255,255,0.1);--em:#10b981;--em2:#34d399;--cr:#ef4444;--info:#3b82f6;--txt:#e6edf7;--mut:#7d8ba3;--am:#f59e0b;--cy:#38bdf8;--mono:ui-monospace,'Cascadia Code',Consolas,monospace}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--txt);font-family:Inter,system-ui,sans-serif;font-size:13px;line-height:1.4;min-height:100vh}
.num{font-family:var(--mono);font-variant-numeric:tabular-nums}
.hdr{position:sticky;top:0;z-index:40;background:rgba(10,10,12,.92);backdrop-filter:blur(16px);border-bottom:1px solid var(--border)}
.hdr-top{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap;padding:8px 16px}
.brand{display:flex;align-items:center;gap:7px}
.brand-dot{width:9px;height:9px;border-radius:50%;background:var(--em);box-shadow:0 0 10px var(--em),0 0 20px rgba(16,185,129,.3);animation:pulse 2s infinite}
.brand h1{font-size:14px;font-weight:800;letter-spacing:1.5px;text-transform:uppercase;color:#e2e8f0;text-shadow:0 0 20px rgba(16,185,129,.15)}
.pills{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
.pill{background:rgba(255,255,255,.03);border:1px solid var(--border);border-radius:6px;padding:4px 9px;font-size:11px;color:var(--mut);display:inline-flex;gap:5px;align-items:center;transition:.3s}
.pill b{color:var(--txt);font-family:var(--mono);font-variant-numeric:tabular-nums}
.pill .dot{width:6px;height:6px;border-radius:50%;flex:none}
.pill.ok .dot{background:var(--em);box-shadow:0 0 6px var(--em);animation:pulse 2s infinite}.pill.ok b{color:var(--em)}
.pill.bad .dot{background:var(--cr);box-shadow:0 0 6px var(--cr)}.pill.bad b{color:var(--cr)}
.hdr-right{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.prof-chips{display:flex;gap:4px;flex-wrap:wrap}
.pchip{background:rgba(255,255,255,.04);border:1px solid var(--border);color:#cbd5e1;padding:3px 9px;border-radius:999px;font-size:11px;cursor:pointer;transition:.2s}
.pchip:hover{border-color:rgba(16,185,129,.4);box-shadow:0 0 8px rgba(16,185,129,.15)}.pchip.active{background:rgba(16,185,129,.12);border-color:var(--em);color:var(--em);font-weight:700;box-shadow:0 0 12px rgba(16,185,129,.2)}
.aim-btn{display:inline-flex;align-items:center;gap:7px;border:1px solid transparent;border-radius:7px;padding:7px 14px;font-weight:800;font-size:12px;letter-spacing:.5px;cursor:pointer;transition:.2s;user-select:none;text-transform:uppercase}
.aim-btn .led{width:10px;height:10px;border-radius:50%;flex:none}
.aim-btn.on{background:rgba(16,185,129,.14);border-color:var(--em);color:#34d399;box-shadow:0 0 25px rgba(16,185,129,.25);animation:aimPulse 2s infinite}
.aim-btn.on .led{background:var(--em);box-shadow:0 0 12px var(--em);animation:pulse 1.5s infinite}
.aim-btn.off{background:rgba(239,68,68,.12);border-color:var(--cr);color:#f87171}
.aim-btn.off .led{background:var(--cr);box-shadow:0 0 8px var(--cr)}
.aim-btn.hold{background:rgba(245,158,11,.12);border-color:var(--am);color:#fbbf24}
.aim-btn.hold .led{background:var(--am);box-shadow:0 0 8px var(--am)}
.aim-btn .ktag{font-size:10px;font-family:var(--mono);opacity:.8;padding:1px 5px;border-radius:3px;background:rgba(0,0,0,.3)}
@keyframes pulse{0%,100%{opacity:1}50%{opacity:.4}}
@keyframes aimPulse{0%,100%{box-shadow:0 0 25px rgba(16,185,129,.25)}50%{box-shadow:0 0 40px rgba(16,185,129,.45)}}
@keyframes fadeIn{from{opacity:0;transform:translateY(4px)}to{opacity:1;transform:translateY(0)}}
.tele{display:flex;gap:12px;flex-wrap:wrap;padding:5px 16px;border-top:1px solid var(--border);font-size:10px;color:var(--mut)}
.tele-item{display:inline-flex;gap:4px;align-items:center}
.tele-item span{letter-spacing:.5px;text-transform:uppercase;font-size:9px}
.tele-item b{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--txt)}
.tele-item.ok b{color:var(--em)}.tele-item.am b{color:var(--am)}
.layout{display:grid;grid-template-columns:minmax(0,1fr) 280px;gap:12px;padding:12px 16px 24px;max-width:1400px;margin:0 auto;align-items:start}
@media(max-width:960px){.layout{grid-template-columns:1fr}.sidebar{position:static!important}}
.tabs{display:flex;gap:3px;flex-wrap:wrap;margin-bottom:10px}
.tab-btn{background:transparent;border:1px solid var(--border);color:var(--mut);padding:6px 12px;border-radius:5px;font-size:11px;font-weight:600;cursor:pointer;transition:.2s;letter-spacing:.02em}
.tab-btn:hover{border-color:rgba(255,255,255,.12);transform:translateY(-1px)}.tab-btn.active{background:rgba(16,185,129,.1);border-color:rgba(16,185,129,.4);color:var(--em);box-shadow:0 0 10px rgba(16,185,129,.1)}
.pane{display:none;gap:10px;grid-template-columns:repeat(auto-fit,minmax(280px,1fr))}.pane.active{display:grid;animation:fadeIn .25s ease}
.card{background:linear-gradient(135deg,rgba(255,255,255,.035),rgba(255,255,255,.015));border:1px solid var(--border);border-radius:12px;padding:12px;backdrop-filter:blur(4px);box-shadow:inset 0 1px 0 rgba(255,255,255,.04),0 2px 8px rgba(0,0,0,.3);transition:border-color .2s,box-shadow .3s}
.card:hover{border-color:var(--border2);box-shadow:inset 0 1px 0 rgba(255,255,255,.06),0 4px 16px rgba(0,0,0,.4)}
.card h3{font-size:11px;text-transform:uppercase;letter-spacing:.8px;color:var(--mut);margin-bottom:9px;display:flex;justify-content:space-between;align-items:center;border-left:2px solid var(--em);padding-left:8px}
.card h3 .tag{font-family:var(--mono);font-size:9px;color:var(--em);background:rgba(16,185,129,.08);padding:2px 6px;border-radius:3px;letter-spacing:.05em}
.row{display:flex;align-items:center;justify-content:space-between;gap:8px;margin:7px 0}
.row label{color:#cbd5e1;font-size:12px}
.srow{margin:7px 0}
.srow-top{display:flex;justify-content:space-between;align-items:center;margin-bottom:3px;font-size:12px}
.srow-top label{color:#cbd5e1}
.srow-top .val{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--em);font-weight:600;min-width:48px;text-align:right;font-size:11px}
input[type=range]{-webkit-appearance:none;width:100%;height:5px;border-radius:99px;background:linear-gradient(90deg,rgba(16,185,129,.15),rgba(255,255,255,.06));outline:0;cursor:pointer;transition:.2s}
input[type=range]:hover{background:linear-gradient(90deg,rgba(16,185,129,.25),rgba(255,255,255,.08))}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:15px;height:15px;border-radius:50%;background:var(--em);border:2px solid var(--bg);box-shadow:0 0 8px rgba(16,185,129,.5),0 0 2px rgba(16,185,129,.8);cursor:pointer;transition:.15s}
input[type=range]::-webkit-slider-thumb:hover{box-shadow:0 0 14px rgba(16,185,129,.7),0 0 4px rgba(16,185,129,.9);transform:scale(1.15)}
input[type=number],input[type=text],select{background:rgba(255,255,255,.04);border:1px solid var(--border);color:var(--txt);border-radius:5px;padding:5px 7px;font-size:12px;font-family:var(--mono);transition:.2s}
input[type=number]:focus,input[type=text]:focus,select:focus{border-color:rgba(16,185,129,.4);box-shadow:0 0 8px rgba(16,185,129,.15);outline:0}
input[type=number]{width:80px}input[type=text]{width:120px}select{width:140px;font-family:inherit}
.seg{display:inline-flex;background:rgba(255,255,255,.03);border:1px solid var(--border);border-radius:5px;padding:2px;gap:1px;flex-wrap:wrap}
.seg button{background:0;border:0;color:var(--mut);padding:4px 8px;border-radius:3px;font-size:11px;font-weight:600;cursor:pointer;transition:.15s}
.seg button:hover{color:var(--txt)}.seg button.active{background:var(--em);color:#021a0d;box-shadow:0 0 8px rgba(16,185,129,.3)}
.sw{position:relative;display:inline-block;width:36px;height:18px;flex:none}
.sw input{opacity:0;width:0;height:0}
.sw span{position:absolute;inset:0;background:rgba(255,255,255,.06);border:1px solid var(--border);border-radius:99px;cursor:pointer;transition:.2s}
.sw span:before{content:"";position:absolute;width:12px;height:12px;left:2px;top:2px;background:#64748b;border-radius:50%;transition:.2s}
.sw input:checked+span{background:rgba(16,185,129,.2);border-color:var(--em);box-shadow:0 0 8px rgba(16,185,129,.2)}
.sw input:checked+span:before{transform:translateX(18px);background:var(--em);box-shadow:0 0 8px var(--em)}
.chips{display:flex;gap:4px;flex-wrap:wrap}
.chip{background:rgba(255,255,255,.03);border:1px solid var(--border);color:var(--mut);padding:4px 8px;border-radius:5px;font-size:11px;font-weight:600;cursor:pointer;transition:.15s}
.chip:hover{border-color:var(--border2)}.chip.active{background:rgba(16,185,129,.12);border-color:var(--em);color:var(--em)}
.chip.warn.active{background:rgba(239,68,68,.15);border-color:var(--cr);color:#f87171}
.hue-bar{position:relative;height:18px;border-radius:5px;margin:6px 0 8px;border:1px solid var(--border);background:linear-gradient(90deg,#f00 0%,#ff0 16.7%,#0f0 33.3%,#0ff 50%,#00f 66.7%,#f0f 83.3%,#f00 100%)}
.hue-win{position:absolute;top:-2px;bottom:-2px;border:2px solid #fff;border-radius:3px;box-shadow:0 0 0 9999px rgba(10,10,12,.6);pointer-events:none}
.hue-wrap{overflow:hidden;border-radius:5px;position:relative}
.btn{background:rgba(255,255,255,.04);border:1px solid var(--border);color:var(--txt);padding:5px 10px;border-radius:5px;font-size:11px;cursor:pointer;font-weight:600;transition:.2s}
.btn:hover{border-color:rgba(255,255,255,.15);transform:translateY(-1px)}.btn.em{background:rgba(16,185,129,.1);border-color:rgba(16,185,129,.3);color:var(--em)}
.btn.em:hover{box-shadow:0 0 12px rgba(16,185,129,.2)}.btn.danger{background:rgba(239,68,68,.1);border-color:rgba(239,68,68,.3);color:#f87171}
.sidebar{position:sticky;top:100px;display:flex;flex-direction:column;gap:10px}
canvas.scope{width:100%;height:240px;background:linear-gradient(180deg,#050507,#08080c);border:1px solid var(--border);border-radius:7px;display:block;box-shadow:inset 0 0 20px rgba(0,0,0,.5)}
canvas.spark{width:100%;height:130px;background:linear-gradient(180deg,#050507,#08080c);border:1px solid var(--border);border-radius:7px;display:block;box-shadow:inset 0 0 20px rgba(0,0,0,.5)}
.legend{display:flex;gap:8px;flex-wrap:wrap;font-size:10px;color:var(--mut);margin-top:5px}
.legend i{display:inline-block;width:7px;height:7px;border-radius:50%;margin-right:3px;vertical-align:middle}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:5px}
.stat{background:linear-gradient(135deg,rgba(255,255,255,.025),rgba(255,255,255,.01));border:1px solid var(--border);border-radius:6px;padding:7px;text-align:center;transition:.2s}
.stat:hover{border-color:var(--border2)}
.stat .label{font-size:9px;text-transform:uppercase;letter-spacing:.6px;color:var(--mut);margin-bottom:2px}
.stat .value{font-family:var(--mono);font-size:15px;font-weight:700;color:var(--em);text-shadow:0 0 10px rgba(16,185,129,.2)}
.sync-row{display:flex;justify-content:space-between;font-size:11px;margin:4px 0;color:var(--mut)}
.sync-row b{color:var(--txt);font-family:var(--mono)}
.mode-section{display:none}.mode-section.visible{display:block}
.rgb-preview{width:32px;height:32px;border-radius:6px;border:1px solid var(--border)}
#toast{position:fixed;right:16px;bottom:16px;background:rgba(10,10,12,.95);border:1px solid var(--em);color:#34d399;padding:7px 12px;border-radius:6px;font-size:11px;font-weight:600;opacity:0;pointer-events:none;transition:.18s;z-index:80;backdrop-filter:blur(8px);box-shadow:0 0 20px rgba(16,185,129,.15)}
#toast.show{opacity:1}#toast.err{border-color:var(--cr);color:#f87171;box-shadow:0 0 20px rgba(239,68,68,.15)}
html{scroll-behavior:smooth}
::-webkit-scrollbar{width:6px;height:6px}::-webkit-scrollbar-track{background:transparent}::-webkit-scrollbar-thumb{background:rgba(255,255,255,.08);border-radius:3px}::-webkit-scrollbar-thumb:hover{background:rgba(16,185,129,.25)}
.stat .value{transition:color .3s ease,text-shadow .3s ease}
.tele-item b{transition:color .3s ease}
.pill{transition:all .3s ease}
.aim-btn{transition:all .25s ease}
</style>
</head>
)HUD";

const char* kHudPart2HeaderAndTabs12 = R"HUD(<body>
<div class="hdr">
  <div class="hdr-top">
    <div class="brand"><div class="brand-dot"></div><h1>MOUSEBOT</h1></div>
    <div class="pills">
      <div id="pUdp" class="pill"><span class="dot"></span>UDP <b id="vFps">0 FPS</b></div>
      <div id="pSer" class="pill"><span class="dot"></span>Serial <b id="vSer">OFF</b></div>
      <div id="pAge" class="pill"><span class="dot"></span>Lag <b id="vAge">0 ms</b></div>
    </div>
    <div class="hdr-right">
      <div id="profChips" class="prof-chips"></div>
      <button id="aimBadge" class="aim-btn off" onclick="toggleAim()">
        <span class="led"></span>
        <span id="aimBadgeTxt">AIM OFF</span>
        <span id="aimBadgeBtn" class="ktag">M5</span>
      </button>
    </div>
  </div>
  <div class="tele">
    <div id="tPipe" class="tele-item ok"><span>Pipeline</span><b id="vPipe">OK 0%</b></div>
    <div class="tele-item"><span>Decode</span><b id="vDec">0.00</b></div>
    <div class="tele-item"><span>Detect</span><b id="vDet">0.00</b></div>
    <div class="tele-item am"><span>Aim</span><b id="vAim">0.00</b></div>
    <div class="tele-item"><span>Eff Lag</span><b id="vLag">0.0</b></div>
    <div class="tele-item ok"><span>1kHz</span><b id="vTick">1.00</b></div>
  </div>
</div>
<div class="layout">
<div>
<div class="tabs">
  <button class="tab-btn active" onclick="openTab('t1',this)">Aim &amp; Curves</button>
  <button class="tab-btn" onclick="openTab('t2',this)">Detection &amp; HSV</button>
  <button class="tab-btn" onclick="openTab('t3',this)">Triggerbot</button>
  <button class="tab-btn" onclick="openTab('t4',this)">Assist &amp; Safety</button>
  <button class="tab-btn" onclick="openTab('t5',this)">System</button>
</div>
<div id="t1" class="pane active">
  <div class="card">
    <h3>Activation <span class="tag">CORE</span></h3>
    <div class="row"><label>Enable Aim</label><label class="sw"><input id="enableaim" type="checkbox" onchange="onField('enableaim',this.checked)"/><span></span></label></div>
    <div class="row"><label>Activation</label>
      <div class="seg" id="segAct">
        <button data-v="toggle" onclick="setSeg('aimbot_activation_type','toggle')">Toggle</button>
        <button data-v="hold_enable" onclick="setSeg('aimbot_activation_type','hold_enable')">Hold On</button>
        <button data-v="hold_disable" onclick="setSeg('aimbot_activation_type','hold_disable')">Hold Off</button>
      </div>
    </div>
    <div class="row"><label>Aim Button</label>
      <select id="selected_mouse_button" onchange="onField('selected_mouse_button',parseInt(this.value,10))">
        <option value="0">Mouse 1</option><option value="1">Mouse 2</option>
        <option value="2">Mouse 3</option><option value="3">Mouse 4</option><option value="4">Mouse 5</option>
      </select>
    </div>
    <div class="row"><label>Aim Target</label>
      <div class="seg" id="segAimType">
        <button data-v="head" onclick="setSeg('aim_type','head')">Head</button>
        <button data-v="body" onclick="setSeg('aim_type','body')">Body</button>
        <button data-v="nearest" onclick="setSeg('aim_type','nearest')">Nearest</button>
      </div>
    </div>
    <div class="srow"><div class="srow-top"><label>FOV</label><span class="val" id="o_fovsize">25.0 px</span></div><input id="fovsize" type="range" min="2" max="320" step="0.5" oninput="onSlider('fovsize',+this.value,' px')"/></div>
    <div class="row"><label>Deadzone</label><label class="sw"><input id="deadzone_fov_enabled" type="checkbox" onchange="onField('deadzone_fov_enabled',this.checked)"/><span></span></label></div>
    <div class="srow"><div class="srow-top"><label>Deadzone FOV</label><span class="val" id="o_deadzone_fovsize">2.5 px</span></div><input id="deadzone_fovsize" type="range" min="0" max="25" step="0.25" oninput="onSlider('deadzone_fovsize',+this.value,' px')"/></div>
    <div class="srow"><div class="srow-top"><label>Firing DZ Boost</label><span class="val" id="o_firing_deadzone_boost">0.0 px</span></div><input id="firing_deadzone_boost" type="range" min="0" max="12" step="0.25" oninput="onSlider('firing_deadzone_boost',+this.value,' px')"/></div>
    <div class="srow"><div class="srow-top"><label>Offset X</label><span class="val" id="o_aim_offset_x">0.0 px</span></div><input id="aim_offset_x" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_x',+this.value,' px')"/></div>
    <div class="srow"><div class="srow-top"><label>Offset Y</label><span class="val" id="o_aim_offset_y">0.0 px</span></div><input id="aim_offset_y" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_y',+this.value,' px')"/></div>
    <div class="row"><label>Offset Dist Scale</label><label class="sw"><input id="aim_offset_distance_scaling" type="checkbox" onchange="onField('aim_offset_distance_scaling',this.checked)"/><span></span></label></div>
    <div class="srow"><div class="srow-top"><label>Offset Ref Height</label><span class="val" id="o_aim_offset_ref_height">64</span></div><input id="aim_offset_ref_height" type="range" min="10" max="200" step="1" oninput="onSlider('aim_offset_ref_height',+this.value,'')"/></div>
  </div>
  <div class="card">
    <h3>Curves &amp; Motion <span class="tag">1KHZ</span></h3>
    <div class="row"><label>Mode</label>
      <div class="seg" id="segMode">
        <button data-v="ABCurves" onclick="setSeg('mode','ABCurves')">AB</button>
        <button data-v="Normal" onclick="setSeg('mode','Normal')">Norm</button>
        <button data-v="WindMouse" onclick="setSeg('mode','WindMouse')">Wind</button>
        <button data-v="Flick" onclick="setSeg('mode','Flick')">Flick</button>
      </div>
    </div>
    <div id="mABCurves" class="mode-section">
      <div class="row"><label>Commitment</label>
        <div class="seg" id="segComm"><button data-v="8" onclick="setSeg('abcurves_commitment_ms',8)">8ms</button><button data-v="16" onclick="setSeg('abcurves_commitment_ms',16)">16ms</button><button data-v="32" onclick="setSeg('abcurves_commitment_ms',32)">32ms</button></div>
      </div>
      <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_abcurves_x_speed">1.50</span></div><input id="abcurves_x_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('abcurves_x_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_abcurves_y_speed">1.05</span></div><input id="abcurves_y_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('abcurves_y_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_abcurves_max_step">35 px</span></div><input id="abcurves_max_step" type="range" min="1" max="100" step="1" oninput="onSlider('abcurves_max_step',+this.value,' px')"/></div>
      <div class="row"><label>Seed</label><input id="abcurves_seed" type="number" step="1" onchange="onField('abcurves_seed',parseInt(this.value,10))"/></div>
    </div>
    <div id="mNormal" class="mode-section">
      <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_normal_x_speed">1.00</span></div><input id="normal_x_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('normal_x_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_normal_y_speed">1.00</span></div><input id="normal_y_speed" type="range" min="0.1" max="10" step="0.05" oninput="onSlider('normal_y_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Smooth</label><span class="val" id="o_normalsmooth">12.0</span></div><input id="normalsmooth" type="range" min="1" max="100" step="0.5" oninput="onSlider('normalsmooth',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Smooth FOV</label><span class="val" id="o_normalsmoothfov">30.0</span></div><input id="normalsmoothfov" type="range" min="1" max="200" step="0.5" oninput="onSlider('normalsmoothfov',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_max_step">35 px</span></div><input id="max_step" type="range" min="1" max="100" step="1" oninput="onSlider('max_step',+this.value,' px')"/></div>
    </div>
    <div id="mWindMouse" class="mode-section">
      <div class="srow"><div class="srow-top"><label>Gravity</label><span class="val" id="o_wm_gravity">9.0</span></div><input id="wm_gravity" type="range" min="0" max="50" step="0.5" oninput="onSlider('wm_gravity',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Wind</label><span class="val" id="o_wm_wind">3.0</span></div><input id="wm_wind" type="range" min="0" max="50" step="0.5" oninput="onSlider('wm_wind',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Min Delay</label><span class="val" id="o_wm_min_delay">0.001</span></div><input id="wm_min_delay" type="range" min="0" max="0.1" step="0.001" oninput="onSlider('wm_min_delay',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Max Delay</label><span class="val" id="o_wm_max_delay">0.003</span></div><input id="wm_max_delay" type="range" min="0" max="0.1" step="0.001" oninput="onSlider('wm_max_delay',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Min Step</label><span class="val" id="o_wm_min_step">2.0</span></div><input id="wm_min_step" type="range" min="0.5" max="30" step="0.5" oninput="onSlider('wm_min_step',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Max Step</label><span class="val" id="o_wm_max_step">15.0</span></div><input id="wm_max_step" type="range" min="1" max="60" step="0.5" oninput="onSlider('wm_max_step',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Dist Thresh</label><span class="val" id="o_wm_distance_threshold">50</span></div><input id="wm_distance_threshold" type="range" min="1" max="200" step="1" oninput="onSlider('wm_distance_threshold',+this.value,'')"/></div>
    </div>
    <div id="mPID" class="mode-section">
      <div class="srow"><div class="srow-top"><label>Kp</label><span class="val" id="o_pid_kp">3.70</span></div><input id="pid_kp" type="range" min="0" max="20" step="0.1" oninput="onSlider('pid_kp',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Ki</label><span class="val" id="o_pid_ki">13.0</span></div><input id="pid_ki" type="range" min="0" max="50" step="0.5" oninput="onSlider('pid_ki',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Kd</label><span class="val" id="o_pid_kd">0.05</span></div><input id="pid_kd" type="range" min="0" max="2" step="0.01" oninput="onSlider('pid_kd',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Speed X</label><span class="val" id="o_pid_x_speed">2.40</span></div><input id="pid_x_speed" type="range" min="0.1" max="10" step="0.01" oninput="onSlider('pid_x_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Speed Y</label><span class="val" id="o_pid_y_speed">0.25</span></div><input id="pid_y_speed" type="range" min="0.01" max="10" step="0.01" oninput="onSlider('pid_y_speed',+this.value,'')"/></div>
      <div class="srow"><div class="srow-top"><label>Max Output</label><span class="val" id="o_pid_max_output">32.8</span></div><input id="pid_max_output" type="range" min="1" max="100" step="0.1" oninput="onSlider('pid_max_output',+this.value,'')"/></div>
    </div>
)HUD";

const char* kHudPart3MoreModesAndTab2 = R"HUD(
    <div class="srow"><div class="srow-top"><label>Head Ratio</label><span class="val" id="o_head_estimate_ratio">0.14</span></div><input id="head_estimate_ratio" type="range" min="0" max="1" step="0.01" oninput="onSlider('head_estimate_ratio',+this.value,'')"/></div>
    <div class="row"><label>In-Game Sens</label><input id="in_game_sens" type="number" step="0.01" onchange="onField('in_game_sens',+this.value)"/></div>
    <div class="row"><label>Mouse DPI</label><input id="mouse_dpi" type="number" step="50" onchange="onField('mouse_dpi',+this.value)"/></div>
  </div>
  <div class="card">
    <h3>Velocity Lead <span class="tag">LEAD</span></h3>
    <div class="row"><label>Enable Lead</label><label class="sw"><input id="velocity_lead_enabled" type="checkbox" onchange="onField('velocity_lead_enabled',this.checked)"/><span></span></label></div>
    <div class="srow"><div class="srow-top"><label>Lead Gain</label><span class="val" id="o_velocity_lead_gain">0.25</span></div><input id="velocity_lead_gain" type="range" min="0" max="2" step="0.05" oninput="onSlider('velocity_lead_gain',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Lead Max Px</label><span class="val" id="o_velocity_lead_max_px">5.0 px</span></div><input id="velocity_lead_max_px" type="range" min="0" max="50" step="0.5" oninput="onSlider('velocity_lead_max_px',+this.value,' px')"/></div>
    <div class="row"><label>Dynamic Lag Est.</label><label class="sw"><input id="dynamic_capture_lag_enabled" type="checkbox" onchange="onField('dynamic_capture_lag_enabled',this.checked)"/><span></span></label></div>
  </div>
</div>
<div id="t2" class="pane">
  <div class="card">
    <h3>Color Preset &amp; Hue <span class="tag">HSV</span></h3>
    <div class="row"><label>Preset</label>
      <div class="chips" id="presetChips">
        <button class="chip" data-v="purple" onclick="applyPreset('purple')">Purple</button>
        <button class="chip" data-v="yellow" onclick="applyPreset('yellow')">Yellow</button>
        <button class="chip" data-v="red" onclick="applyPreset('red')">Red</button>
        <button class="chip" data-v="custom" onclick="applyPreset('custom')">Custom</button>
      </div>
    </div>
    <div class="hue-wrap"><div class="hue-bar"><div id="hueWin" class="hue-win"></div></div></div>
    <div class="srow"><div class="srow-top"><label>Hue Min</label><span class="val" id="o_custom_hsv_min_h">120</span></div><input id="custom_hsv_min_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_min_h',+this.value)"/></div>
    <div class="srow"><div class="srow-top"><label>Hue Max</label><span class="val" id="o_custom_hsv_max_h">160</span></div><input id="custom_hsv_max_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_max_h',+this.value)"/></div>
    <div class="srow"><div class="srow-top"><label>Sat Min/Max</label><span class="val" id="o_sat_pair">95..255</span></div>
      <div style="display:flex;gap:6px"><input id="custom_hsv_min_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_s',+this.value)"/><input id="custom_hsv_max_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_s',+this.value)"/></div>
    </div>
    <div class="srow"><div class="srow-top"><label>Val Min/Max</label><span class="val" id="o_val_pair">70..255</span></div>
      <div style="display:flex;gap:6px"><input id="custom_hsv_min_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_v',+this.value)"/><input id="custom_hsv_max_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_v',+this.value)"/></div>
    </div>
  </div>
  <div class="card">
    <h3>Morphology &amp; Filters <span class="tag">DETECT</span></h3>
    <div class="row"><label>Morph Mode</label>
      <div class="seg" id="segMorph"><button data-v="legacy" onclick="setSeg('detection_morph_mode','legacy')">Legacy</button><button data-v="stable" onclick="setSeg('detection_morph_mode','stable')">Stable</button></div>
    </div>
    <div class="row"><label>Anti-Smoke</label><label class="sw"><input id="anti_smoke_enabled" type="checkbox" onchange="onField('anti_smoke_enabled',this.checked)"/><span></span></label></div>
    <div class="row"><label>Temporal Smoother</label><label class="sw"><input id="enable_target_temporal_smoothing" type="checkbox" onchange="onField('enable_target_temporal_smoothing',this.checked)"/><span></span></label></div>
    <div class="srow"><div class="srow-top"><label>EMA Alpha</label><span class="val" id="o_target_ema_alpha">0.35</span></div><input id="target_ema_alpha" type="range" min="0.05" max="0.95" step="0.05" oninput="onSlider('target_ema_alpha',+this.value,'')"/></div>
    <div class="row"><label>Switch Frames</label><input id="target_switch_frames" type="number" min="1" max="10" step="1" onchange="onField('target_switch_frames',parseInt(this.value,10))"/></div>
    <div class="srow"><div class="srow-top"><label>Switch Radius</label><span class="val" id="o_target_switch_radius">18 px</span></div><input id="target_switch_radius" type="range" min="2" max="100" step="1" oninput="onSlider('target_switch_radius',+this.value,' px')"/></div>
    <div class="row"><label>Anti-VFX</label><label class="sw"><input id="detection_anti_vfx_enabled" type="checkbox" onchange="onField('detection_anti_vfx_enabled',this.checked)"/><span></span></label></div>
    <div class="row"><label>Hollow Filter</label><label class="sw"><input id="detection_hollow_filter_enabled" type="checkbox" onchange="onField('detection_hollow_filter_enabled',this.checked)"/><span></span></label></div>
  </div>
</div>
)HUD";

const char* kHudPart4Tabs34 = R"HUD(
<div id="t3" class="pane">
  <div class="card">
    <h3>Triggerbot <span class="tag">TRIGGER</span></h3>
    <div class="row"><label>Enable</label><label class="sw"><input id="trigger_enabled" type="checkbox" onchange="onField('trigger_enabled',this.checked)"/><span></span></label></div>
    <div class="row"><label>Activation</label><div class="seg" id="segTrigAct"><button data-v="hold_enable" onclick="setSeg('trigger_activation_type','hold_enable')">Hold On</button><button data-v="hold_disable" onclick="setSeg('trigger_activation_type','hold_disable')">Hold Off</button><button data-v="toggle" onclick="setSeg('trigger_activation_type','toggle')">Toggle</button></div></div>
    <div class="row"><label>Button</label><select id="trigger_button" onchange="onField('trigger_button',parseInt(this.value,10))"><option value="0">M1</option><option value="1">M2</option><option value="2">M3</option><option value="3">M4</option><option value="4">M5</option></select></div>
    <div class="srow"><div class="srow-top"><label>Trigger FOV</label><span class="val" id="o_tbfovsize">5.0</span></div><input id="tbfovsize" type="range" min="1" max="50" step="0.5" oninput="onSlider('tbfovsize',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>ROI Size</label><span class="val" id="o_trigger_roi_size">8 px</span></div><input id="trigger_roi_size" type="range" min="1" max="200" step="1" oninput="onSlider('trigger_roi_size',+this.value,' px')"/></div>
    <div class="srow"><div class="srow-top"><label>Confirm Frames</label><span class="val" id="o_trigger_confirm_frames">2</span></div><input id="trigger_confirm_frames" type="range" min="1" max="10" step="1" oninput="onSlider('trigger_confirm_frames',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Min Pixels</label><span class="val" id="o_trigger_min_pixels">4</span></div><input id="trigger_min_pixels" type="range" min="1" max="500" step="1" oninput="onSlider('trigger_min_pixels',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Min Ratio</label><span class="val" id="o_trigger_min_ratio">0.03</span></div><input id="trigger_min_ratio" type="range" min="0" max="1" step="0.01" oninput="onSlider('trigger_min_ratio',+this.value,'')"/></div>
  </div>
  <div class="card">
    <h3>Timing <span class="tag">MS</span></h3>
    <div class="srow"><div class="srow-top"><label>Delay Min</label><span class="val" id="o_trigger_delay_min_ms">80</span></div><input id="trigger_delay_min_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_delay_min_ms',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Delay Max</label><span class="val" id="o_trigger_delay_max_ms">150</span></div><input id="trigger_delay_max_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_delay_max_ms',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Hold Min</label><span class="val" id="o_trigger_hold_min_ms">40</span></div><input id="trigger_hold_min_ms" type="range" min="0" max="300" step="5" oninput="onSlider('trigger_hold_min_ms',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Hold Max</label><span class="val" id="o_trigger_hold_max_ms">60</span></div><input id="trigger_hold_max_ms" type="range" min="0" max="300" step="5" oninput="onSlider('trigger_hold_max_ms',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Cooldown Min</label><span class="val" id="o_trigger_cooldown_min_ms">0</span></div><input id="trigger_cooldown_min_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_cooldown_min_ms',+this.value,'')"/></div>
    <div class="srow"><div class="srow-top"><label>Cooldown Max</label><span class="val" id="o_trigger_cooldown_max_ms">0</span></div><input id="trigger_cooldown_max_ms" type="range" min="0" max="500" step="5" oninput="onSlider('trigger_cooldown_max_ms',+this.value,'')"/></div>
  </div>
</div>
<div id="t4" class="pane">
  <div class="card">
    <h3>Button Mask &amp; Axis Lock <span class="tag">SAFETY</span></h3>
    <div class="row"><label>Enable Mask</label><label class="sw"><input id="button_mask_enabled" type="checkbox" onchange="onField('button_mask_enabled',this.checked)"/><span></span></label></div>
    <div class="row"><label>Masked</label>
      <div class="chips">
        <button id="m_l" class="chip warn" onclick="toggleBool('mask_left_button')">M1</button>
        <button id="m_r" class="chip warn" onclick="toggleBool('mask_right_button')">M2</button>
        <button id="m_m" class="chip warn" onclick="toggleBool('mask_middle_button')">M3</button>
        <button id="m_4" class="chip warn" onclick="toggleBool('mask_side4_button')">M4</button>
        <button id="m_5" class="chip warn" onclick="toggleBool('mask_side5_button')">M5</button>
      </div>
    </div>
    <div class="row"><label>Lock X Axis</label><label class="sw"><input id="mouse_lock_main_x" type="checkbox" onchange="onField('mouse_lock_main_x',this.checked)"/><span></span></label></div>
    <div class="row"><label>Lock Y Axis</label><label class="sw"><input id="mouse_lock_main_y" type="checkbox" onchange="onField('mouse_lock_main_y',this.checked)"/><span></span></label></div>
    <div class="row"><label>Dist Adaptive Speed</label><label class="sw"><input id="distance_adaptive_speed" type="checkbox" onchange="onField('distance_adaptive_speed',this.checked)"/><span></span></label></div>
  </div>
</div>
)HUD";

const char* kHudPart5SystemSidebar = R"HUD(
<div id="t5" class="pane">
  <div class="card" style="grid-column:1/-1">
    <h3>Pipeline Latency <span class="tag">SPARKLINE</span></h3>
    <canvas id="sparkCanvas" class="spark" width="640" height="130"></canvas>
  </div>
  <div class="card">
    <h3>UDP Receiver</h3>
    <div class="row"><label>Bind IP</label><input id="udp_ip" type="text" onchange="onField('udp_ip',this.value)"/></div>
    <div class="row"><label>Port</label><input id="udp_port" type="number" onchange="onField('udp_port',parseInt(this.value,10))"/></div>
    <div class="row"><label>Target FPS</label><input id="target_fps" type="number" onchange="onField('target_fps',parseInt(this.value,10))"/></div>
    <div class="row"><label>Show Preview</label><label class="sw"><input id="show_preview" type="checkbox" onchange="onField('show_preview',this.checked)"/><span></span></label></div>
    <div class="row"><label>Endpoint</label><span class="num" id="vUdpEp">-</span></div>
    <div class="row"><button class="btn em" onclick="postAct('/api/reconnect/udp','Reconnected UDP')">Reconnect UDP</button></div>
  </div>
  <div class="card">
    <h3>Serial Hardware</h3>
    <div class="row"><label>Mouse API</label>
      <select id="mouse_api" onchange="onField('mouse_api',this.value)"><option value="Serial">Serial</option><option value="SendInput">SendInput</option></select>
    </div>
    <div class="row"><label>COM Port</label><input id="serial_port_mode" type="text" onchange="onField('serial_port_mode',this.value)"/></div>
    <div class="row"><label>Active</label><span class="num" id="vComPort">-</span></div>
    <div class="row" style="gap:6px;justify-content:flex-start">
      <button class="btn em" onclick="postAct('/api/reconnect/mouse','Reconnected Serial')">Reconnect</button>
      <button class="btn" onclick="postAct('/api/mouse/4m','Switched 4M')">4M Baud</button>
    </div>
  </div>
  <div class="card">
    <h3>Profiles <span class="tag">MANAGE</span></h3>
    <div class="row"><input id="profNewName" type="text" placeholder="Profile name..." style="width:140px"/><button class="btn em" onclick="saveProfile()">Save As</button></div>
    <div class="row"><button class="btn danger" onclick="deleteProfile()">Delete Active</button><button class="btn danger" onclick="postAct('/api/unlock','Unlocked all locks')">Unlock All</button></div>
  </div>
</div>
</div>
<div class="sidebar">
  <div class="card">
    <h3>FOV Scope <span class="tag">LIVE</span></h3>
    <canvas id="scopeCanvas" class="scope" width="280" height="240"></canvas>
    <div class="legend">
      <span><i style="background:#38bdf8"></i>FOV</span>
      <span><i style="background:#10b981"></i>Deadzone</span>
      <span><i style="background:#f59e0b"></i>Curve</span>
      <span><i style="background:#ef4444"></i>Offset</span>
    </div>
  </div>
  <div class="card">
    <div class="stats">
      <div class="stat"><div class="label">FOV</div><div class="value" id="sFov">25</div></div>
      <div class="stat"><div class="label">Deadzone</div><div class="value" id="sDz">2.5</div></div>
      <div class="stat"><div class="label">Max Step</div><div class="value" id="sStep">35</div></div>
      <div class="stat"><div class="label">Head %</div><div class="value" id="sHead">14</div></div>
    </div>
  </div>
  <div class="card">
    <h3>Status <span class="tag" id="syncState">READY</span></h3>
    <div class="sync-row"><span>Profile</span><b id="vProf">Default</b></div>
    <div class="sync-row"><span>Sync</span><b id="vSyncAge">0s ago</b></div>
    <div class="sync-row"><span>Targets</span><b id="vTgt">0</b></div>
    <div class="sync-row"><span>ABCurves</span><b id="vAbc">-</b></div>
  </div>
</div>
</div>
<div id="toast"></div>
)HUD";

const char* kHudPart6Script = R"HUD(<script>
const BTN_NAMES=['Mouse 1','Mouse 2','Mouse 3','Mouse 4','Mouse 5'];
const MODES=['ABCurves','Normal','WindMouse','Flick'];
let S={config:{},profiles:['Default'],active_profile:'Default',aimbot_activation_type:'toggle'};
let dirtyPatch={},saveTimer=null,activeDrag=null,pollTimer=null;
const latHist=[];
function toast(msg,isErr){const el=document.getElementById('toast');el.textContent=msg;el.className='show'+(isErr?' err':'');clearTimeout(el._t);el._t=setTimeout(()=>el.className='',2200);}
function openTab(id,btn){document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));document.querySelectorAll('.tab-btn').forEach(b=>b.classList.remove('active'));document.getElementById(id).classList.add('active');btn.classList.add('active');if(id==='t5')drawSpark();}
function queuePatch(patch){Object.assign(S.config,patch);Object.assign(dirtyPatch,patch);document.getElementById('syncState').textContent='SAVING...';drawScope();updateHueBar();renderMaskChips();updateStatCards();updateModeVis();clearTimeout(saveTimer);saveTimer=setTimeout(flushPatch,80);}
async function flushPatch(){const payload=dirtyPatch;dirtyPatch={};if(!Object.keys(payload).length)return;try{const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});document.getElementById('syncState').textContent=r.ok?'SYNCED':'ERR';if(!r.ok)toast('Config failed',true);}catch(e){document.getElementById('syncState').textContent='OFFLINE';}}
function onField(k,v){queuePatch({[k]:v});}
function onSlider(k,v,unit){const o=document.getElementById('o_'+k);if(o){const isInt=Number.isInteger(v)&&(unit===' px'||unit==='');o.textContent=(isInt?v:v.toFixed(k.includes('speed')||k.includes('gain')||k.includes('ratio')||k.includes('alpha')||k.includes('boost')||k.includes('pull')||k.includes('kp')||k.includes('ki')||k.includes('kd')?2:k.includes('delay')&&v<1?3:1))+unit;}queuePatch({[k]:v});}
function onHsvSlider(k,v){S.config[k]=v;if(k==='custom_hsv_min_h'||k==='custom_hsv_max_h')document.getElementById('o_'+k).textContent=v;document.getElementById('o_sat_pair').textContent=(S.config.custom_hsv_min_s??0)+'..'+(S.config.custom_hsv_max_s??255);document.getElementById('o_val_pair').textContent=(S.config.custom_hsv_min_v??0)+'..'+(S.config.custom_hsv_max_v??255);queuePatch({color:'custom',[k]:v});renderPresetChips();}
function setSeg(k,v){queuePatch({[k]:v});renderSegs();}
function toggleBool(k){queuePatch({[k]:!S.config[k]});}
function applyPreset(p){const map={purple:[120,160,95,255,70,255],yellow:[20,30,100,255,100,255],red:[0,10,100,255,20,255]};const patch={color:p};if(map[p]){const[h0,h1,s0,s1,v0,v1]=map[p];Object.assign(patch,{custom_hsv_min_h:h0,custom_hsv_max_h:h1,custom_hsv_min_s:s0,custom_hsv_max_s:s1,custom_hsv_min_v:v0,custom_hsv_max_v:v1});}queuePatch(patch);syncInputsFromConfig();}
async function toggleAim(){if((S.aimbot_activation_type||S.config.aimbot_activation_type)!=='toggle')return;await fetch('/api/toggle',{method:'POST'});pollState();}
async function loadProfile(name){const r=await fetch('/api/profile/load',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Loaded: '+name);pollState(true);}else toast('Profile error',true);}
async function saveProfile(){const inp=document.getElementById('profNewName');const name=(inp.value||'').trim();if(!name)return toast('Enter name',true);const r=await fetch('/api/profile/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){inp.value='';toast('Saved: '+name);pollState(true);}else toast('Invalid name',true);}
async function deleteProfile(){const name=(S.active_profile||'').trim();if(!name||name==='Default')return toast('Cannot delete Default',true);if(!confirm('Delete profile "'+name+'"?'))return;const r=await fetch('/api/profile/delete',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});if(r.ok){toast('Deleted: '+name);pollState(true);}else toast('Delete failed',true);}
async function postAct(url,msg){await fetch(url,{method:'POST'});toast(msg);pollState();}
function renderSegs(){const c=S.config;const mark=(id,val)=>{const el=document.getElementById(id);if(el)el.querySelectorAll('button').forEach(b=>b.classList.toggle('active',String(b.dataset.v)===String(val)));};mark('segAct',c.aimbot_activation_type||'toggle');mark('segMode',c.mode||'ABCurves');mark('segComm',c.abcurves_commitment_ms||16);mark('segMorph',c.detection_morph_mode||'legacy');mark('segAimType',c.aim_type||'head');mark('segTrigAct',c.trigger_activation_type||'hold_enable');}
function renderPresetChips(){document.querySelectorAll('#presetChips .chip').forEach(b=>b.classList.toggle('active',b.dataset.v===(S.config.color||'custom')));}
function renderMaskChips(){const c=S.config;[['m_l','mask_left_button'],['m_r','mask_right_button'],['m_m','mask_middle_button'],['m_4','mask_side4_button'],['m_5','mask_side5_button']].forEach(([id,k])=>{const el=document.getElementById(id);if(el)el.classList.toggle('active',!!c[k]);});}
function updateHueBar(){const c=S.config;const h0=Math.max(0,Math.min(179,c.custom_hsv_min_h??120));const h1=Math.max(h0,Math.min(179,c.custom_hsv_max_h??160));const w=document.getElementById('hueWin');if(!w)return;w.style.left=(h0/179*100)+'%';w.style.width=Math.max(2,(h1-h0)/179*100)+'%';}
function updateStatCards(){const c=S.config||{};const se=(id,v)=>{const e=document.getElementById(id);if(e)e.textContent=v;};se('sFov',Math.round(+(c.fovsize??25)));se('sDz',(+(c.deadzone_fovsize??2.5)).toFixed(1));se('sStep',Math.round(+(c.abcurves_max_step??35)));se('sHead',Math.round((+(c.head_estimate_ratio??0.14))*100));}
function updateModeVis(){const m=S.config.mode||'ABCurves';MODES.forEach(n=>{const el=document.getElementById('m'+n);if(el)el.classList.toggle('visible',n===m);});}
function syncInputsFromConfig(force){
const c=S.config||{};
for(const[k,v] of Object.entries(c)){const el=document.getElementById(k);if(!el)continue;if(!force&&(el===document.activeElement||activeDrag===k))continue;if(el.type==='checkbox')el.checked=!!v;else el.value=v;}
const se=(id,txt)=>{const e=document.getElementById(id);if(e)e.textContent=txt;};
const sf=(k,d,u)=>{const v=+(c[k]??0);se('o_'+k,(d<0?Math.round(v):v.toFixed(d))+u);};
sf('fovsize',1,' px');sf('deadzone_fovsize',1,' px');sf('firing_deadzone_boost',1,' px');
sf('aim_offset_x',1,' px');sf('aim_offset_y',1,' px');sf('aim_offset_ref_height',-1,'');
sf('abcurves_x_speed',2,'');sf('abcurves_y_speed',2,'');sf('abcurves_max_step',-1,' px');
sf('normal_x_speed',2,'');sf('normal_y_speed',2,'');sf('normalsmooth',1,'');sf('normalsmoothfov',1,'');sf('max_step',-1,' px');
sf('wm_gravity',1,'');sf('wm_wind',1,'');sf('wm_min_delay',3,'');sf('wm_max_delay',3,'');sf('wm_min_step',1,'');sf('wm_max_step',1,'');sf('wm_distance_threshold',-1,'');
sf('pid_kp',2,'');sf('pid_ki',1,'');sf('pid_kd',2,'');sf('pid_x_speed',2,'');sf('pid_y_speed',2,'');sf('pid_max_output',1,'');
sf('head_estimate_ratio',2,'');sf('velocity_lead_gain',2,'');sf('velocity_lead_max_px',1,' px');
sf('tbfovsize',1,'');sf('trigger_roi_size',-1,' px');sf('trigger_confirm_frames',-1,'');sf('trigger_min_pixels',-1,'');sf('trigger_min_ratio',2,'');
sf('trigger_delay_min_ms',-1,'');sf('trigger_delay_max_ms',-1,'');sf('trigger_hold_min_ms',-1,'');sf('trigger_hold_max_ms',-1,'');sf('trigger_cooldown_min_ms',-1,'');sf('trigger_cooldown_max_ms',-1,'');
sf('target_ema_alpha',2,'');sf('target_switch_radius',-1,' px');
se('o_custom_hsv_min_h',c.custom_hsv_min_h??120);se('o_custom_hsv_max_h',c.custom_hsv_max_h??160);
se('o_sat_pair',(c.custom_hsv_min_s??95)+'..'+(c.custom_hsv_max_s??255));se('o_val_pair',(c.custom_hsv_min_v??70)+'..'+(c.custom_hsv_max_v??255));
renderSegs();renderPresetChips();renderMaskChips();updateHueBar();updateStatCards();updateModeVis();drawScope();
}
function drawScope(){const cv=document.getElementById('scopeCanvas');if(!cv)return;const ctx=cv.getContext('2d'),W=cv.width,H=cv.height,cx=W/2,cy=H/2;ctx.clearRect(0,0,W,H);ctx.strokeStyle='rgba(255,255,255,.04)';ctx.lineWidth=1;for(let g=20;g<W;g+=20){ctx.beginPath();ctx.moveTo(g,0);ctx.lineTo(g,H);ctx.stroke();}for(let g=20;g<H;g+=20){ctx.beginPath();ctx.moveTo(0,g);ctx.lineTo(W,g);ctx.stroke();}const c=S.config||{};const fov=Math.max(2,+(c.fovsize??25));const dz=c.deadzone_fov_enabled?Math.max(0,+(c.deadzone_fovsize??2.5)):0;const fb=c.deadzone_fov_enabled?Math.max(0,+(c.firing_deadzone_boost??0)):0;const scale=Math.min(100/Math.max(fov,20),2.5);ctx.beginPath();ctx.arc(cx,cy,fov*scale,0,Math.PI*2);ctx.strokeStyle='#38bdf8';ctx.lineWidth=1.5;ctx.stroke();ctx.fillStyle='rgba(56,189,248,.05)';ctx.fill();if(fb>0){ctx.save();ctx.setLineDash([4,4]);ctx.beginPath();ctx.arc(cx,cy,(dz+fb)*scale,0,Math.PI*2);ctx.strokeStyle='#f59e0b';ctx.lineWidth=1.2;ctx.stroke();ctx.restore();}if(dz>0){ctx.beginPath();ctx.arc(cx,cy,dz*scale,0,Math.PI*2);ctx.strokeStyle='#10b981';ctx.lineWidth=1.4;ctx.stroke();ctx.fillStyle='rgba(16,185,129,.1)';ctx.fill();}const comm=+(c.abcurves_commitment_ms??16);const xs=+(c.abcurves_x_speed??1.5),ys=+(c.abcurves_y_speed??1.05);const tx=cx+fov*scale*.72,ty=cy-fov*scale*.42;const bow=(comm===8?.1:comm===16?.22:.36)*(ys/Math.max(.4,xs));ctx.beginPath();ctx.moveTo(cx,cy);ctx.quadraticCurveTo(cx+(tx-cx)*.55-(ty-cy)*bow,cy+(ty-cy)*.55+(tx-cx)*bow,tx,ty);ctx.strokeStyle='#f59e0b';ctx.lineWidth=1.8;ctx.stroke();ctx.beginPath();ctx.arc(tx,ty,3.5,0,Math.PI*2);ctx.fillStyle='#f59e0b';ctx.fill();ctx.strokeStyle='rgba(255,255,255,.35)';ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(cx-7,cy);ctx.lineTo(cx+7,cy);ctx.moveTo(cx,cy-7);ctx.lineTo(cx,cy+7);ctx.stroke();const ox=cx+(+(c.aim_offset_x??0))*scale,oy=cy+(+(c.aim_offset_y??0))*scale;ctx.beginPath();ctx.arc(ox,oy,2.5,0,Math.PI*2);ctx.fillStyle='#ef4444';ctx.fill();if(S.has_target){const tdx=S.target_dx*scale,tdy=S.target_dy*scale;ctx.beginPath();ctx.arc(cx+tdx,cy+tdy,7,0,Math.PI*2);ctx.fillStyle='rgba(248,113,113,.2)';ctx.fill();ctx.beginPath();ctx.arc(cx+tdx,cy+tdy,3.5,0,Math.PI*2);ctx.fillStyle='#f87171';ctx.fill();ctx.beginPath();ctx.setLineDash([3,3]);ctx.moveTo(cx,cy);ctx.lineTo(cx+tdx,cy+tdy);ctx.strokeStyle='rgba(248,113,113,.5)';ctx.lineWidth=1;ctx.stroke();ctx.setLineDash([]);}}
function drawSpark(){const cv=document.getElementById('sparkCanvas');if(!cv)return;const ctx=cv.getContext('2d'),W=cv.width,H=cv.height;ctx.clearRect(0,0,W,H);const maxY=10;const fps=(S.config&&S.config.target_fps)||240;const budgetMs=1000/fps;const budgetY=H-(budgetMs/maxY)*(H-20)-10;ctx.save();ctx.setLineDash([5,4]);ctx.strokeStyle='rgba(239,68,68,.7)';ctx.beginPath();ctx.moveTo(0,budgetY);ctx.lineTo(W,budgetY);ctx.stroke();ctx.restore();ctx.fillStyle='#f87171';ctx.font='10px monospace';ctx.fillText(budgetMs.toFixed(1)+'ms budget',6,budgetY-4);if(latHist.length<2)return;ctx.beginPath();latHist.forEach((v,i)=>{const x=(i/(latHist.length-1))*W;const y=H-(Math.min(maxY,v)/maxY)*(H-20)-10;if(i===0)ctx.moveTo(x,y);else ctx.lineTo(x,y);});ctx.strokeStyle='#38bdf8';ctx.lineWidth=1.5;ctx.stroke();}
function renderState(d,forceSync){S=d;const act=d.aimbot_activation_type||'toggle';const btnName=BTN_NAMES[d.selected_mouse_button??0]||'M1';const badge=document.getElementById('aimBadge');document.getElementById('aimBadgeBtn').textContent=btnName;if(act==='toggle'){const enabled=(d.enableaim!==false);const on=!!d.aim_toggle_active&&enabled;badge.className='aim-btn '+(on?'on':'off');document.getElementById('aimBadgeTxt').textContent=enabled?('AIM '+(on?'ON':'OFF')):'DISABLED';badge.style.cursor='pointer';}else{const armed=!!d.aim_armed;badge.className='aim-btn '+(armed?'on':'hold');document.getElementById('aimBadgeTxt').textContent='HOLD '+(armed?'ACTIVE':'STANDBY');badge.style.cursor='default';}document.getElementById('vFps').textContent=(d.fps||0).toFixed(1)+' FPS';document.getElementById('pUdp').className='pill '+(d.udp_connected?'ok':'bad');document.getElementById('vSer').textContent=d.serial_connected?(d.mouse_port+' 1kHz'):'OFF';document.getElementById('pSer').className='pill '+(d.serial_connected?'ok':'bad');document.getElementById('vAge').textContent=(d.age_ms||0).toFixed(1)+' ms';document.getElementById('pAge').className='pill '+((d.age_ms||0)<8?'ok':'bad');const tot=(d.decode_ms||0)+(d.detect_ms||0)+(d.aim_ms||0);const bgt=1000/((d.config&&d.config.target_fps)||240);const pct=Math.min(199,Math.round((tot/bgt)*100));document.getElementById('vPipe').textContent=(tot<=bgt?'OK ':'HIGH ')+pct+'%';document.getElementById('tPipe').className='tele-item '+(tot<=bgt?'ok':'am');document.getElementById('vDec').textContent=(d.decode_ms||0).toFixed(2);document.getElementById('vDet').textContent=(d.detect_ms||0).toFixed(2);document.getElementById('vAim').textContent=(d.aim_ms||0).toFixed(2);document.getElementById('vLag').textContent=(d.eff_lag_ms||0).toFixed(1);document.getElementById('vTick').textContent=(d.tick_1khz_ms||1).toFixed(2);document.getElementById('vProf').textContent=d.active_profile||'Default';document.getElementById('vSyncAge').textContent=Math.max(0,Math.round(d.last_sync_age_s||0))+'s';document.getElementById('vTgt').textContent=d.target_count||0;document.getElementById('vAbc').textContent=d.abcurves_ready?'READY':'OFF';document.getElementById('vUdpEp').textContent=d.udp_endpoint||'-';document.getElementById('vComPort').textContent=d.serial_connected?(d.mouse_port+' @ '+d.mouse_baud):'-';const pc=document.getElementById('profChips');if(pc&&d.profiles){pc.replaceChildren();d.profiles.forEach(p=>{const b=document.createElement('button');b.className='pchip'+(p===d.active_profile?' active':'');b.textContent=p;b.addEventListener('click',()=>loadProfile(p));pc.appendChild(b);});}latHist.push(tot);if(latHist.length>80)latHist.shift();drawScope();if(document.getElementById('t5').classList.contains('active'))drawSpark();if(!Object.keys(dirtyPatch).length)syncInputsFromConfig(forceSync);}
async function pollState(forceSync){if(document.hidden&&!forceSync)return;try{const r=await fetch('/api/state');if(r.ok)renderState(await r.json(),forceSync);}catch(e){}}
document.querySelectorAll('input[type=range]').forEach(el=>{el.addEventListener('pointerdown',()=>{activeDrag=el.id;});window.addEventListener('pointerup',()=>{if(activeDrag===el.id)activeDrag=null;});});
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
        html.append(kHudPart2HeaderAndTabs12);
        html.append(kHudPart3MoreModesAndTab2);
        html.append(kHudPart4Tabs34);
        html.append(kHudPart5SystemSidebar);
        html.append(kHudPart6Script);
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
        if (c.aimbot_activation_type == "toggle") {
            if (!c.enableaim) {
                config_store_.mutate([](AppConfig& cfg) { cfg.enableaim = true; });
                config_store_.save(config_store_.loaded_path());
                engine_.set_aim_toggle_state(true);
                cur = true;
            } else {
                cur = engine_.toggle_aim_state();
            }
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