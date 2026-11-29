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

// ---------------- Obsidian Tactical HUD (Zero-Dependency, 100% Offline) ----------------
// Split across 4 raw string literals so every literal stays well below MSVC's 16 KB C2026 limit.

const char* kHudPart1HeadCss = R"HUD(<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>MousebotCpp — Obsidian Tactical HUD</title>
<style>
:root{
  --bg:#080b11;--card:#0f141f;--in:#151c2b;--bd:rgba(255,255,255,.08);
  --txt:#e6edf7;--mut:#7d8ba3;--em:#10b981;--cr:#f43f5e;--cy:#38bdf8;--am:#f59e0b;
  --mono:ui-monospace,'Cascadia Code','JetBrains Mono',Consolas,monospace;
}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--txt);font-family:Inter,'Segoe UI',system-ui,sans-serif;font-size:13px;line-height:1.4;min-height:100vh}
.num{font-family:var(--mono);font-variant-numeric:tabular-nums}
.hdr-wrap{position:sticky;top:0;z-index:40;background:rgba(8,11,17,.94);backdrop-filter:blur(10px);border-bottom:1px solid var(--bd)}
.cmd-hdr{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;padding:10px 18px}
.brand{display:flex;align-items:center;gap:10px}
.brand-mark{width:9px;height:9px;border-radius:2px;background:var(--cy);box-shadow:0 0 10px var(--cy)}
.brand h1{font-size:13px;font-weight:700;letter-spacing:.9px;text-transform:uppercase;color:#cbd5e1}
.aim-btn{display:inline-flex;align-items:center;gap:10px;border:1px solid transparent;border-radius:8px;padding:9px 18px;font-weight:800;font-size:13px;letter-spacing:.6px;cursor:pointer;transition:.12s;user-select:none}
.aim-btn .led{width:10px;height:10px;border-radius:50%;flex:none}
.aim-btn.on{background:rgba(16,185,129,.18);border-color:var(--em);color:#34d399;box-shadow:0 0 18px rgba(16,185,129,.25)}
.aim-btn.on .led{background:var(--em);box-shadow:0 0 10px var(--em)}
.aim-btn.off{background:rgba(244,63,94,.16);border-color:var(--cr);color:#fb7185;box-shadow:0 0 16px rgba(244,63,94,.2)}
.aim-btn.off .led{background:var(--cr);box-shadow:0 0 8px var(--cr)}
.aim-btn.hold{background:rgba(245,158,11,.16);border-color:var(--am);color:#fbbf24}
.aim-btn.hold .led{background:var(--am);box-shadow:0 0 8px var(--am)}
.aim-btn .ktag{font-size:11px;font-family:var(--mono);opacity:.9;padding:2px 6px;border-radius:4px;background:rgba(0,0,0,.35)}
.hdr-pills{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.pill{background:var(--card);border:1px solid var(--bd);border-radius:6px;padding:5px 10px;font-size:11px;color:var(--mut);display:inline-flex;gap:6px;align-items:center}
.pill b{color:var(--txt);font-family:var(--mono);font-variant-numeric:tabular-nums}
.pill.ok{border-color:rgba(16,185,129,.38)}.pill.ok b{color:var(--em)}
.pill.bad{border-color:rgba(244,63,94,.42)}.pill.bad b{color:var(--cr)}
.tele-strip{display:flex;gap:14px;flex-wrap:wrap;align-items:center;padding:6px 18px;border-top:1px solid var(--bd);background:#0a0e16;font-size:11px;color:var(--mut)}
.tele-item{display:inline-flex;gap:6px;align-items:center}
.tele-item span{letter-spacing:.5px;text-transform:uppercase;font-size:10px}
.tele-item b{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--txt)}
.tele-item.ok b{color:var(--em)}.tele-item.cy b{color:var(--cy)}.tele-item.am b{color:var(--am)}
.prof-bar{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap;padding:9px 18px;background:#0c111b;border-bottom:1px solid var(--bd)}
.prof-left{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.prof-chips{display:flex;gap:6px;flex-wrap:wrap}
.pchip{background:var(--in);border:1px solid var(--bd);color:#cbd5e1;padding:5px 11px;border-radius:999px;font-size:12px;cursor:pointer;transition:.1s}
.pchip:hover{border-color:rgba(56,189,248,.5);color:#fff}
.pchip.active{background:rgba(56,189,248,.16);border-color:var(--cy);color:var(--cy);font-weight:700}
.guard-badge{font-size:10px;color:var(--em);background:rgba(16,185,129,.1);border:1px solid rgba(16,185,129,.3);border-radius:4px;padding:3px 7px;white-space:nowrap}
.prof-actions{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.btn{background:var(--in);border:1px solid var(--bd);color:var(--txt);padding:6px 11px;border-radius:6px;font-size:12px;cursor:pointer;font-weight:600}
.btn:hover{border-color:rgba(255,255,255,.22);filter:brightness(1.1)}
.btn.cy{background:rgba(56,189,248,.14);border-color:rgba(56,189,248,.45);color:var(--cy)}
.btn.danger{background:rgba(244,63,94,.16);border-color:rgba(244,63,94,.55);color:#fb7185}
.btn.danger:hover{background:rgba(244,63,94,.28);color:#fff}
.layout{display:grid;grid-template-columns:minmax(0,1fr) 340px;gap:16px;padding:16px 18px 28px;max-width:1420px;margin:0 auto;align-items:start}
@media(max-width:980px){.layout{grid-template-columns:1fr}.scope-col{position:static!important}}
.tabs{display:flex;gap:6px;flex-wrap:wrap;margin-bottom:14px}
.tab-btn{background:var(--card);border:1px solid var(--bd);color:var(--mut);padding:8px 13px;border-radius:7px;font-size:12px;font-weight:600;cursor:pointer}
.tab-btn.active{background:rgba(56,189,248,.14);border-color:var(--cy);color:var(--cy)}
.pane{display:none;gap:14px;grid-template-columns:repeat(auto-fit,minmax(310px,1fr))}
.pane.active{display:grid}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:15px}
.card h3{font-size:11px;text-transform:uppercase;letter-spacing:.9px;color:var(--mut);margin-bottom:12px;display:flex;justify-content:space-between;align-items:center}
.card h3 .tag{font-family:var(--mono);font-size:10px;color:var(--cy);background:rgba(56,189,248,.1);padding:2px 6px;border-radius:4px}
.row{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:9px 0}
.row label{color:#cbd5e1;font-size:12.5px}
.srow{margin:10px 0}
.srow-top{display:flex;justify-content:space-between;align-items:center;margin-bottom:4px;font-size:12px}
.srow-top label{color:#cbd5e1}
.srow-top .val{font-family:var(--mono);font-variant-numeric:tabular-nums;color:var(--cy);font-weight:600;min-width:56px;text-align:right}
input[type=range]{width:100%;height:5px;border-radius:99px;background:var(--in);accent-color:var(--cy);cursor:pointer}
input[type=number],input[type=text],select{background:var(--in);border:1px solid var(--bd);color:var(--txt);border-radius:6px;padding:6px 8px;font-size:12.5px;font-family:var(--mono)}
input[type=number]{width:92px}input[type=text]{width:140px}select{width:155px;font-family:inherit}
.seg{display:inline-flex;background:var(--in);border:1px solid var(--bd);border-radius:7px;padding:2px;gap:2px}
.seg button{background:transparent;border:0;color:var(--mut);padding:5px 10px;border-radius:5px;font-size:11.5px;font-weight:600;cursor:pointer}
.seg button.active{background:var(--cy);color:#04131c}
.seg.am button.active{background:var(--am);color:#1f1302}
.sw{position:relative;display:inline-block;width:38px;height:20px;flex:none}
.sw input{opacity:0;width:0;height:0}
.sw span{position:absolute;inset:0;background:#1f2937;border:1px solid var(--bd);border-radius:99px;cursor:pointer;transition:.15s}
.sw span:before{content:"";position:absolute;width:14px;height:14px;left:2px;top:2px;background:#94a3b8;border-radius:50%;transition:.15s}
.sw input:checked+span{background:rgba(16,185,129,.28);border-color:var(--em)}
.sw input:checked+span:before{transform:translateX(18px);background:var(--em)}
.chips{display:flex;gap:6px;flex-wrap:wrap}
.chip{background:var(--in);border:1px solid var(--bd);color:var(--mut);padding:5px 10px;border-radius:6px;font-size:11.5px;font-weight:700;cursor:pointer}
.chip.active{background:rgba(56,189,248,.18);border-color:var(--cy);color:var(--cy)}
.chip.warn.active{background:rgba(244,63,94,.2);border-color:var(--cr);color:#fb7185}
.hue-bar{position:relative;height:20px;border-radius:6px;margin:8px 0 12px;border:1px solid var(--bd);
  background:linear-gradient(90deg,#ff0000 0%,#ffff00 16.7%,#00ff00 33.3%,#00ffff 50%,#0000ff 66.7%,#ff00ff 83.3%,#ff0000 100%)}
.hue-win{position:absolute;top:-2px;bottom:-2px;border:2px solid #fff;border-radius:4px;box-shadow:0 0 0 9999px rgba(8,11,17,.62);pointer-events:none}
.hue-wrap{overflow:hidden;border-radius:6px;position:relative}
.note{font-size:11px;color:var(--mut);background:rgba(245,158,11,.08);border:1px solid rgba(245,158,11,.25);border-radius:6px;padding:7px 9px;margin:6px 0 10px}
.scope-col{position:sticky;top:148px;display:flex;flex-direction:column;gap:14px}
canvas.scope{width:100%;height:260px;background:#06090f;border:1px solid var(--bd);border-radius:8px;display:block}
canvas.spark{width:100%;height:150px;background:#06090f;border:1px solid var(--bd);border-radius:8px;display:block}
.legend{display:flex;gap:10px;flex-wrap:wrap;font-size:10.5px;color:var(--mut);margin-top:8px}
.legend i{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:4px;vertical-align:middle}
.sync-row{display:flex;justify-content:space-between;font-size:11.5px;margin:5px 0;color:var(--mut)}
.sync-row b{color:var(--txt);font-family:var(--mono)}
#toast{position:fixed;right:18px;bottom:18px;background:#0f172a;border:1px solid var(--em);color:#34d399;padding:8px 14px;border-radius:8px;font-size:12px;font-weight:600;opacity:0;pointer-events:none;transition:.18s;z-index:80}
#toast.show{opacity:1}
#toast.err{border-color:var(--cr);color:#fb7185}
</style>
</head>
)HUD";

const char* kHudPart2HeaderAndTabs12 = R"HUD(<body>
<div class="hdr-wrap">
  <div class="cmd-hdr">
    <div class="brand">
      <div class="brand-mark"></div>
      <h1>MousebotCpp // Tactical HUD</h1>
    </div>
    <button id="aimBadge" class="aim-btn off" onclick="toggleAim()">
      <span class="led"></span>
      <span id="aimBadgeTxt">AIM TOGGLE: OFF</span>
      <span id="aimBadgeBtn" class="ktag">Mouse 5</span>
    </button>
    <div class="hdr-pills">
      <div id="pUdp" class="pill">UDP <b id="vFps">0.0 FPS</b></div>
      <div id="pSer" class="pill">MAKCU <b id="vSer">OFF</b></div>
      <div id="pAge" class="pill">AGE <b id="vAge">0.0 ms</b></div>
      <div id="pDrp" class="pill">DROP <b id="vDrp">0</b></div>
    </div>
  </div>
  <div class="tele-strip">
    <div id="tPipe" class="tele-item ok"><span>PIPELINE</span><b id="vPipe">OK 0%</b></div>
    <div class="tele-item"><span>DECODE</span><b id="vDec">0.00 ms</b></div>
    <div class="tele-item"><span>DETECT</span><b id="vDet">0.00 ms</b></div>
    <div class="tele-item am"><span>ABCURVES</span><b id="vAim">0.00 ms</b></div>
    <div class="tele-item cy"><span>EFF LAG</span><b id="vLag">28.0 ms</b></div>
    <div class="tele-item ok"><span>1KHZ TICK</span><b id="vTick">1.00 ms</b></div>
    <div class="tele-item"><span>MODE</span><b id="vMode">ABCurves</b></div>
  </div>
</div>

<div class="prof-bar">
  <div class="prof-left">
    <div id="profChips" class="prof-chips"></div>
    <span class="guard-badge">Giữ nguyên Hardware / UDP / HSV</span>
  </div>
  <div class="prof-actions">
    <input id="profNewName" type="text" placeholder="Profile name..." style="width:128px"/>
    <button class="btn cy" onclick="saveProfile()">+ Save As</button>
    <button class="btn danger" onclick="unlockMakcu()">Unlock MAKCU Locks</button>
  </div>
</div>

<div class="layout">
  <div>
    <div class="tabs">
      <button class="tab-btn active" onclick="openTab('t1',this)">01. Aim &amp; Curves</button>
      <button class="tab-btn" onclick="openTab('t2',this)">02. Detection &amp; HSV</button>
      <button class="tab-btn" onclick="openTab('t3',this)">03. Assist &amp; Safety</button>
      <button class="tab-btn" onclick="openTab('t4',this)">04. Telemetry &amp; System</button>
    </div>

    <div id="t1" class="pane active">
      <div class="card">
        <h3>Aim Activation <span class="tag">CORE</span></h3>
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
            <option value="0">Mouse 1 (LMB)</option><option value="1">Mouse 2 (RMB)</option>
            <option value="2">Mouse 3 (MMB)</option><option value="3">Mouse 4 (Side 4)</option><option value="4">Mouse 5 (Side 5)</option>
          </select>
        </div>
        <div class="srow"><div class="srow-top"><label>Main FOV</label><span class="val" id="o_fovsize">25.0 px</span></div><input id="fovsize" type="range" min="5" max="180" step="0.5" oninput="onSlider('fovsize',+this.value,' px')"/></div>
        <div class="row"><label>Deadzone FOV</label><label class="sw"><input id="deadzone_fov_enabled" type="checkbox" onchange="onField('deadzone_fov_enabled',this.checked)"/><span></span></label></div>
        <div class="srow"><div class="srow-top"><label>Deadzone Radius</label><span class="val" id="o_deadzone_fovsize">2.5 px</span></div><input id="deadzone_fovsize" type="range" min="0" max="25" step="0.25" oninput="onSlider('deadzone_fovsize',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Firing Deadzone Boost</label><span class="val" id="o_firing_deadzone_boost">0.0 px</span></div><input id="firing_deadzone_boost" type="range" min="0" max="12" step="0.25" oninput="onSlider('firing_deadzone_boost',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Offset X</label><span class="val" id="o_aim_offset_x">0.0 px</span></div><input id="aim_offset_x" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_x',+this.value,' px')"/></div>
        <div class="srow"><div class="srow-top"><label>Offset Y</label><span class="val" id="o_aim_offset_y">0.0 px</span></div><input id="aim_offset_y" type="range" min="-20" max="20" step="0.5" oninput="onSlider('aim_offset_y',+this.value,' px')"/></div>
      </div>

      <div class="card">
        <h3>ABCurves &amp; Motion <span class="tag">1 KHZ</span></h3>
        <div class="row"><label>Aim Mode</label>
          <div class="seg am" id="segMode">
            <button data-v="ABCurves" onclick="setSeg('mode','ABCurves')">ABCurves</button>
            <button data-v="Normal" onclick="setSeg('mode','Normal')">Normal</button>
            <button data-v="WindMouse" onclick="setSeg('mode','WindMouse')">WindMouse</button>
            <button data-v="PID" onclick="setSeg('mode','PID')">PID</button>
          </div>
        </div>
        <div class="row"><label>Commitment</label>
          <div class="seg am" id="segComm">
            <button data-v="8" onclick="setSeg('abcurves_commitment_ms',8)">8 ms</button>
            <button data-v="16" onclick="setSeg('abcurves_commitment_ms',16)">16 ms</button>
            <button data-v="32" onclick="setSeg('abcurves_commitment_ms',32)">32 ms</button>
          </div>
        </div>
        <div class="srow"><div class="srow-top"><label>ABCurves X Speed</label><span class="val" id="o_abcurves_x_speed">1.50</span></div><input id="abcurves_x_speed" type="range" min="0.2" max="4.0" step="0.05" oninput="onSlider('abcurves_x_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>ABCurves Y Speed</label><span class="val" id="o_abcurves_y_speed">1.05</span></div><input id="abcurves_y_speed" type="range" min="0.2" max="4.0" step="0.05" oninput="onSlider('abcurves_y_speed',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>ABCurves Max Step</label><span class="val" id="o_abcurves_max_step">35 px</span></div><input id="abcurves_max_step" type="range" min="5" max="120" step="1" oninput="onSlider('abcurves_max_step',+this.value,' px')"/></div>
        <div class="row"><label>In-Game Sens / DPI</label>
          <span style="display:flex;gap:6px"><input id="in_game_sens" type="number" step="0.01" onchange="onField('in_game_sens',+this.value)"/><input id="mouse_dpi" type="number" step="50" onchange="onField('mouse_dpi',+this.value)"/></span>
        </div>
        <div class="row"><label>Head Ratio</label><input id="head_estimate_ratio" type="number" step="0.01" onchange="onField('head_estimate_ratio',+this.value)"/></div>
        <div class="row"><label>Triggerbot</label><label class="sw"><input id="trigger_enabled" type="checkbox" onchange="onField('trigger_enabled',this.checked)"/><span></span></label></div>
      </div>
    </div>

    <div id="t2" class="pane">
      <div class="card">
        <h3>Color Preset &amp; Hue Window <span class="tag">HSV</span></h3>
        <div class="row"><label>Preset</label>
          <div class="chips" id="presetChips">
            <button class="chip" data-v="purple" onclick="applyPreset('purple')">Purple xUDP</button>
            <button class="chip" data-v="yellow" onclick="applyPreset('yellow')">Yellow</button>
            <button class="chip" data-v="red" onclick="applyPreset('red')">Red</button>
            <button class="chip" data-v="custom" onclick="applyPreset('custom')">Custom</button>
          </div>
        </div>
        <div class="hue-wrap"><div class="hue-bar"><div id="hueWin" class="hue-win"></div></div></div>
        <div class="srow"><div class="srow-top"><label>Hue Min</label><span class="val" id="o_custom_hsv_min_h">120</span></div><input id="custom_hsv_min_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_min_h',+this.value)"/></div>
        <div class="srow"><div class="srow-top"><label>Hue Max</label><span class="val" id="o_custom_hsv_max_h">160</span></div><input id="custom_hsv_max_h" type="range" min="0" max="179" step="1" oninput="onHsvSlider('custom_hsv_max_h',+this.value)"/></div>
        <div class="srow"><div class="srow-top"><label>Sat Min / Max</label><span class="val" id="o_sat_pair">95..255</span></div>
          <div style="display:flex;gap:8px"><input id="custom_hsv_min_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_s',+this.value)"/><input id="custom_hsv_max_s" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_s',+this.value)"/></div>
        </div>
        <div class="srow"><div class="srow-top"><label>Val Min / Max</label><span class="val" id="o_val_pair">70..255</span></div>
          <div style="display:flex;gap:8px"><input id="custom_hsv_min_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_min_v',+this.value)"/><input id="custom_hsv_max_v" type="range" min="0" max="255" step="1" oninput="onHsvSlider('custom_hsv_max_v',+this.value)"/></div>
        </div>
      </div>

      <div class="card">
        <h3>Morphology &amp; Filters <span class="tag">2B / 2C</span></h3>
        <div class="row"><label>Morph Mode</label>
          <div class="seg" id="segMorph">
            <button data-v="legacy" onclick="setSeg('detection_morph_mode','legacy')">Legacy (Head)</button>
            <button data-v="stable" onclick="setSeg('detection_morph_mode','stable')">Stable</button>
          </div>
        </div>
        <div class="row"><label>Anti-Smoke Convex Hull (2B)</label><label class="sw"><input id="anti_smoke_enabled" type="checkbox" onchange="onField('anti_smoke_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Target Temporal Smoother (2C)</label><label class="sw"><input id="enable_target_temporal_smoothing" type="checkbox" onchange="onField('enable_target_temporal_smoothing',this.checked)"/><span></span></label></div>
        <div class="row"><label>Anti-VFX Orb Filter</label><label class="sw"><input id="detection_anti_vfx_enabled" type="checkbox" onchange="onField('detection_anti_vfx_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Hollow Outline Filter</label><label class="sw"><input id="detection_hollow_filter_enabled" type="checkbox" onchange="onField('detection_hollow_filter_enabled',this.checked)"/><span></span></label></div>
      </div>
    </div>
)HUD";

const char* kHudPart3Tabs34AndScope = R"HUD(
    <div id="t3" class="pane">
      <div class="card">
        <h3>Capture Lag &amp; Velocity Lead <span class="tag">2E</span></h3>
        <div class="row"><label>Dynamic Capture Lag</label><label class="sw"><input id="dynamic_capture_lag_enabled" type="checkbox" onchange="onField('dynamic_capture_lag_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Velocity Lead</label><label class="sw"><input id="velocity_lead_enabled" type="checkbox" onchange="onField('velocity_lead_enabled',this.checked)"/><span></span></label></div>
        <div class="note">Hand-diverging guard: bộ ước lượng tự cắt phần lead khi tay người kéo ngược chiều vector mục tiêu để tránh giật tâm.</div>
        <div class="srow"><div class="srow-top"><label>Lead Gain</label><span class="val" id="o_velocity_lead_gain">0.25</span></div><input id="velocity_lead_gain" type="range" min="0" max="1.0" step="0.05" oninput="onSlider('velocity_lead_gain',+this.value,'')"/></div>
        <div class="srow"><div class="srow-top"><label>Lead Max Px</label><span class="val" id="o_velocity_lead_max_px">5.0 px</span></div><input id="velocity_lead_max_px" type="range" min="0" max="20" step="0.5" oninput="onSlider('velocity_lead_max_px',+this.value,' px')"/></div>
      </div>

      <div class="card">
        <h3>MAKCU Button Masking &amp; Axis Lock <span class="tag">4A</span></h3>
        <div class="row"><label>Enable Button Mask</label><label class="sw"><input id="button_mask_enabled" type="checkbox" onchange="onField('button_mask_enabled',this.checked)"/><span></span></label></div>
        <div class="row"><label>Masked Buttons</label>
          <div class="chips">
            <button id="m_l" class="chip warn" onclick="toggleBool('mask_left_button')">LMB</button>
            <button id="m_r" class="chip warn" onclick="toggleBool('mask_right_button')">RMB</button>
            <button id="m_m" class="chip warn" onclick="toggleBool('mask_middle_button')">MMB</button>
            <button id="m_4" class="chip warn" onclick="toggleBool('mask_side4_button')">M4</button>
            <button id="m_5" class="chip warn" onclick="toggleBool('mask_side5_button')">M5</button>
          </div>
        </div>
        <div class="row"><label>Lock Aim Axis X</label><label class="sw"><input id="mouse_lock_main_x" type="checkbox" onchange="onField('mouse_lock_main_x',this.checked)"/><span></span></label></div>
        <div class="row"><label>Lock Aim Axis Y</label><label class="sw"><input id="mouse_lock_main_y" type="checkbox" onchange="onField('mouse_lock_main_y',this.checked)"/><span></span></label></div>
      </div>
    </div>

    <div id="t4" class="pane">
      <div class="card" style="grid-column:1/-1">
        <h3>Frame Pipeline Latency Sparkline <span class="tag">BUDGET 6.94 MS @ 144HZ</span></h3>
        <canvas id="sparkCanvas" class="spark" width="640" height="150"></canvas>
      </div>
      <div class="card">
        <h3>xUDP Receiver (PC1 -&gt; PC2)</h3>
        <div class="row"><label>Bind IP</label><input id="udp_ip" type="text" onchange="onField('udp_ip',this.value)"/></div>
        <div class="row"><label>UDP Port</label><input id="udp_port" type="number" onchange="onField('udp_port',parseInt(this.value,10))"/></div>
        <div class="row"><label>Target FPS</label><input id="target_fps" type="number" onchange="onField('target_fps',parseInt(this.value,10))"/></div>
        <div class="row"><label>Endpoint</label><span class="num" id="vUdpEp">-</span></div>
        <div class="row"><button class="btn cy" onclick="postAct('/api/reconnect/udp','Reconnected xUDP')">Reconnect xUDP</button></div>
      </div>
      <div class="card">
        <h3>Serial Hardware (MAKCU / CH34x)</h3>
        <div class="row"><label>Mouse API</label>
          <select id="mouse_api" onchange="onField('mouse_api',this.value)"><option value="Serial">Serial (MAKCU)</option><option value="SendInput">SendInput (Host)</option></select>
        </div>
        <div class="row"><label>COM Port</label><input id="serial_port_mode" type="text" onchange="onField('serial_port_mode',this.value)"/></div>
        <div class="row"><label>Active Port</label><span class="num" id="vComPort">-</span></div>
        <div class="row" style="gap:8px;justify-content:flex-start">
          <button class="btn cy" onclick="postAct('/api/reconnect/mouse','Reconnected Serial')">Reconnect COM</button>
          <button class="btn" onclick="postAct('/api/mouse/4m','Switched 4M Baud')">Switch 4M</button>
        </div>
      </div>
    </div>
  </div>

  <div class="scope-col">
    <div class="card">
      <h3>Live FOV &amp; ABCurves Scope <span class="tag">CANVAS 2D</span></h3>
      <canvas id="scopeCanvas" class="scope" width="310" height="260"></canvas>
      <div class="legend">
        <span><i style="background:#38bdf8"></i>Main FOV</span>
        <span><i style="background:#10b981"></i>Deadzone</span>
        <span><i style="background:#f59e0b"></i>Firing Boost / Curve</span>
        <span><i style="background:#f43f5e"></i>Offset</span>
      </div>
    </div>
    <div class="card">
      <h3>Sync Status <span class="tag" id="syncState">READY</span></h3>
      <div class="sync-row"><span>Active Profile</span><b id="vProf">Default</b></div>
      <div class="sync-row"><span>Last config.json sync</span><b id="vSyncAge">0s ago</b></div>
      <div class="sync-row"><span>Targets in FOV</span><b id="vTgt">0</b></div>
      <div class="sync-row"><span>ABCurves DLL</span><b id="vAbc">-</b></div>
    </div>
  </div>
</div>
<div id="toast"></div>
)HUD";

const char* kHudPart4Script = R"HUD(<script>
const BTN_NAMES=['Mouse 1','Mouse 2','Mouse 3','Mouse 4','Mouse 5'];
let S={config:{},profiles:['Default'],active_profile:'Default',aimbot_activation_type:'toggle'};
let dirtyPatch={},saveTimer=null,activeDrag=null,pollTimer=null;
const latHist=[];

function toast(msg,isErr){
  const el=document.getElementById('toast');
  el.textContent=msg; el.className='show'+(isErr?' err':'');
  clearTimeout(el._t); el._t=setTimeout(()=>el.className='',2200);
}
function openTab(id,btn){
  document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));
  document.querySelectorAll('.tab-btn').forEach(b=>b.classList.remove('active'));
  document.getElementById(id).classList.add('active');
  btn.classList.add('active');
  if(id==='t4') drawSpark();
}
function queuePatch(patch){
  Object.assign(S.config,patch);
  Object.assign(dirtyPatch,patch);
  document.getElementById('syncState').textContent='SAVING...';
  drawScope(); updateHueBar(); renderMaskChips();
  clearTimeout(saveTimer);
  saveTimer=setTimeout(flushPatch,80);
}
async function flushPatch(){
  const payload=dirtyPatch; dirtyPatch={};
  if(!Object.keys(payload).length) return;
  try{
    const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});
    document.getElementById('syncState').textContent=r.ok?'SYNCED':'ERR';
    if(!r.ok) toast('Config validation failed',true);
  }catch(e){ document.getElementById('syncState').textContent='OFFLINE'; }
}
function onField(k,v){ queuePatch({[k]:v}); }
function onSlider(k,v,unit){
  const o=document.getElementById('o_'+k);
  if(o) o.textContent=(Number.isInteger(v)&&unit===' px'&&k==='abcurves_max_step'?v:v.toFixed(k.includes('speed')||k.includes('gain')?2:1))+unit;
  queuePatch({[k]:v});
}
function onHsvSlider(k,v){
  S.config[k]=v;
  if(k==='custom_hsv_min_h'||k==='custom_hsv_max_h') document.getElementById('o_'+k).textContent=v;
  document.getElementById('o_sat_pair').textContent=(S.config.custom_hsv_min_s??0)+'..'+(S.config.custom_hsv_max_s??255);
  document.getElementById('o_val_pair').textContent=(S.config.custom_hsv_min_v??0)+'..'+(S.config.custom_hsv_max_v??255);
  queuePatch({color:'custom',[k]:v});
  renderPresetChips();
}
function setSeg(k,v){ queuePatch({[k]:v}); renderSegs(); }
function toggleBool(k){ queuePatch({[k]:!S.config[k]}); }
function applyPreset(p){
  const map={purple:[120,160,95,255,70,255],yellow:[20,30,100,255,100,255],red:[0,10,100,255,20,255]};
  const patch={color:p};
  if(map[p]){
    const [h0,h1,s0,s1,v0,v1]=map[p];
    Object.assign(patch,{custom_hsv_min_h:h0,custom_hsv_max_h:h1,custom_hsv_min_s:s0,custom_hsv_max_s:s1,custom_hsv_min_v:v0,custom_hsv_max_v:v1});
  }
  queuePatch(patch); syncInputsFromConfig();
}
async function toggleAim(){
  if((S.aimbot_activation_type||S.config.aimbot_activation_type)!=='toggle') return;
  await fetch('/api/toggle',{method:'POST'});
  pollState();
}
async function loadProfile(name){
  const r=await fetch('/api/profile/load',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});
  if(r.ok){ toast('Loaded profile: '+name); pollState(true); }
  else toast('Invalid or missing profile',true);
}
async function saveProfile(){
  const inp=document.getElementById('profNewName');
  const name=(inp.value||'').trim();
  if(!name) return toast('Enter profile name first',true);
  const r=await fetch('/api/profile/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name})});
  if(r.ok){ inp.value=''; toast('Saved profile: '+name); pollState(true); }
  else toast('Invalid name (use A-Z 0-9 _ - .)',true);
}
async function unlockMakcu(){
  const r=await fetch('/api/unlock',{method:'POST'});
  if(r.ok){ toast('Unlocked all MAKCU locks & axes'); pollState(true); }
}
async function postAct(url,msg){
  await fetch(url,{method:'POST'}); toast(msg); pollState();
}
function renderSegs(){
  const c=S.config;
  const mark=(id,val)=>document.querySelectorAll('#'+id+' button').forEach(b=>b.classList.toggle('active',String(b.dataset.v)===String(val)));
  mark('segAct',c.aimbot_activation_type||'toggle');
  mark('segMode',c.mode||'ABCurves');
  mark('segComm',c.abcurves_commitment_ms||16);
  mark('segMorph',c.detection_morph_mode||'legacy');
}
function renderPresetChips(){
  document.querySelectorAll('#presetChips .chip').forEach(b=>b.classList.toggle('active',b.dataset.v===(S.config.color||'custom')));
}
function renderMaskChips(){
  const c=S.config;
  [['m_l','mask_left_button'],['m_r','mask_right_button'],['m_m','mask_middle_button'],['m_4','mask_side4_button'],['m_5','mask_side5_button']]
    .forEach(([id,k])=>{ const el=document.getElementById(id); if(el) el.classList.toggle('active',!!c[k]); });
}
function updateHueBar(){
  const c=S.config;
  const h0=Math.max(0,Math.min(179,c.custom_hsv_min_h??120));
  const h1=Math.max(h0,Math.min(179,c.custom_hsv_max_h??160));
  const w=document.getElementById('hueWin');
  if(!w) return;
  w.style.left=(h0/179*100)+'%';
  w.style.width=Math.max(2,(h1-h0)/179*100)+'%';
}
function syncInputsFromConfig(force){
  const c=S.config||{};
  for(const [k,v] of Object.entries(c)){
    const el=document.getElementById(k);
    if(!el) continue;
    if(!force && (el===document.activeElement || activeDrag===k)) continue;
    if(el.type==='checkbox') el.checked=!!v;
    else el.value=v;
  }
  const setO=(id,txt)=>{ const e=document.getElementById(id); if(e) e.textContent=txt; };
  setO('o_fovsize',(+(c.fovsize??25)).toFixed(1)+' px');
  setO('o_deadzone_fovsize',(+(c.deadzone_fovsize??2.5)).toFixed(1)+' px');
  setO('o_firing_deadzone_boost',(+(c.firing_deadzone_boost??0)).toFixed(1)+' px');
  setO('o_aim_offset_x',(+(c.aim_offset_x??0)).toFixed(1)+' px');
  setO('o_aim_offset_y',(+(c.aim_offset_y??0)).toFixed(1)+' px');
  setO('o_abcurves_x_speed',(+(c.abcurves_x_speed??1.5)).toFixed(2));
  setO('o_abcurves_y_speed',(+(c.abcurves_y_speed??1.05)).toFixed(2));
  setO('o_abcurves_max_step',Math.round(+(c.abcurves_max_step??35))+' px');
  setO('o_velocity_lead_gain',(+(c.velocity_lead_gain??0.25)).toFixed(2));
  setO('o_velocity_lead_max_px',(+(c.velocity_lead_max_px??5)).toFixed(1)+' px');
  setO('o_custom_hsv_min_h',c.custom_hsv_min_h??120);
  setO('o_custom_hsv_max_h',c.custom_hsv_max_h??160);
  setO('o_sat_pair',(c.custom_hsv_min_s??95)+'..'+(c.custom_hsv_max_s??255));
  setO('o_val_pair',(c.custom_hsv_min_v??70)+'..'+(c.custom_hsv_max_v??255));
  renderSegs(); renderPresetChips(); renderMaskChips(); updateHueBar(); drawScope();
}
function drawScope(){
  const cv=document.getElementById('scopeCanvas'); if(!cv) return;
  const ctx=cv.getContext('2d'),W=cv.width,H=cv.height,cx=W/2,cy=H/2;
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle='rgba(255,255,255,.05)'; ctx.lineWidth=1;
  for(let g=25;g<W;g+=25){ ctx.beginPath();ctx.moveTo(g,0);ctx.lineTo(g,H);ctx.stroke(); }
  for(let g=25;g<H;g+=25){ ctx.beginPath();ctx.moveTo(0,g);ctx.lineTo(W,g);ctx.stroke(); }
  const c=S.config||{};
  const fov=Math.max(5,+(c.fovsize??25));
  const dz=c.deadzone_fov_enabled?Math.max(0,+(c.deadzone_fovsize??2.5)):0;
  const fb=c.deadzone_fov_enabled?Math.max(0,+(c.firing_deadzone_boost??0)):0;
  const scale=Math.min(110/Math.max(fov,25),2.8);
  // Main FOV
  ctx.beginPath(); ctx.arc(cx,cy,fov*scale,0,Math.PI*2);
  ctx.strokeStyle='#38bdf8'; ctx.lineWidth=1.8; ctx.stroke();
  ctx.fillStyle='rgba(56,189,248,.06)'; ctx.fill();
  // Firing deadzone boost
  if(fb>0){
    ctx.save(); ctx.setLineDash([4,4]);
    ctx.beginPath(); ctx.arc(cx,cy,(dz+fb)*scale,0,Math.PI*2);
    ctx.strokeStyle='#f59e0b'; ctx.lineWidth=1.4; ctx.stroke();
    ctx.restore();
  }
  // Deadzone
  if(dz>0){
    ctx.beginPath(); ctx.arc(cx,cy,dz*scale,0,Math.PI*2);
    ctx.strokeStyle='#10b981'; ctx.lineWidth=1.6; ctx.stroke();
    ctx.fillStyle='rgba(16,185,129,.12)'; ctx.fill();
  }
  // Simulated ABCurves trajectory from target near FOV edge -> center
  const comm=+(c.abcurves_commitment_ms??16);
  const xs=+(c.abcurves_x_speed??1.5), ys=+(c.abcurves_y_speed??1.05);
  const tx=cx+fov*scale*0.72, ty=cy-fov*scale*0.42;
  const bow=(comm===8?0.10:comm===16?0.22:0.36)*(ys/Math.max(0.4,xs));
  ctx.beginPath(); ctx.moveTo(cx,cy);
  ctx.quadraticCurveTo(cx+(tx-cx)*0.55-(ty-cy)*bow, cy+(ty-cy)*0.55+(tx-cx)*bow, tx, ty);
  ctx.strokeStyle='#f59e0b'; ctx.lineWidth=2; ctx.stroke();
  ctx.beginPath(); ctx.arc(tx,ty,4,0,Math.PI*2); ctx.fillStyle='#f59e0b'; ctx.fill();
  // Crosshair + Offset marker
  ctx.strokeStyle='rgba(255,255,255,.4)'; ctx.lineWidth=1;
  ctx.beginPath(); ctx.moveTo(cx-8,cy); ctx.lineTo(cx+8,cy); ctx.moveTo(cx,cy-8); ctx.lineTo(cx,cy+8); ctx.stroke();
  const ox=cx+(+(c.aim_offset_x??0))*scale, oy=cy+(+(c.aim_offset_y??0))*scale;
  ctx.beginPath(); ctx.arc(ox,oy,3,0,Math.PI*2); ctx.fillStyle='#f43f5e'; ctx.fill();
}
function drawSpark(){
  const cv=document.getElementById('sparkCanvas'); if(!cv) return;
  const ctx=cv.getContext('2d'),W=cv.width,H=cv.height;
  ctx.clearRect(0,0,W,H);
  const maxY=10.0;
  const budgetY=H-(6.94/maxY)*(H-20)-10;
  ctx.save(); ctx.setLineDash([5,4]); ctx.strokeStyle='rgba(244,63,94,.75)';
  ctx.beginPath(); ctx.moveTo(0,budgetY); ctx.lineTo(W,budgetY); ctx.stroke(); ctx.restore();
  ctx.fillStyle='#fb7185'; ctx.font='11px monospace'; ctx.fillText('6.94 ms (144 Hz budget)',8,budgetY-5);
  if(latHist.length<2) return;
  ctx.beginPath();
  latHist.forEach((v,i)=>{
    const x=(i/(latHist.length-1))*W;
    const y=H-(Math.min(maxY,v)/maxY)*(H-20)-10;
    if(i===0) ctx.moveTo(x,y); else ctx.lineTo(x,y);
  });
  ctx.strokeStyle='#38bdf8'; ctx.lineWidth=2; ctx.stroke();
}
function renderState(d,forceSync){
  S=d;
  const act=d.aimbot_activation_type||'toggle';
  const btnName=BTN_NAMES[d.selected_mouse_button??0]||'Mouse 1';
  const badge=document.getElementById('aimBadge');
  document.getElementById('aimBadgeBtn').textContent=btnName;
  if(act==='toggle'){
    const enabled=(d.enableaim!==false);
    const on=!!d.aim_toggle_active && enabled;
    badge.className='aim-btn '+(on?'on':'off');
    document.getElementById('aimBadgeTxt').textContent=enabled?('AIM TOGGLE: '+(on?'ON':'OFF')):'AIM DISABLED (Click ON)';
    badge.style.cursor='pointer';
  }else{
    const armed=!!d.aim_armed;
    badge.className='aim-btn '+(armed?'on':'hold');
    document.getElementById('aimBadgeTxt').textContent='AIM HOLD: '+(armed?'ACTIVE':'STANDBY');
    badge.style.cursor='default';
  }
  document.getElementById('vFps').textContent=(d.fps||0).toFixed(1)+' FPS';
  document.getElementById('pUdp').className='pill '+(d.udp_connected?'ok':'bad');
  document.getElementById('vSer').textContent=d.serial_connected?(d.mouse_port+' 1kHz'):'OFF';
  document.getElementById('pSer').className='pill '+(d.serial_connected?'ok':'bad');
  document.getElementById('vAge').textContent=(d.age_ms||0).toFixed(1)+' ms';
  document.getElementById('pAge').className='pill '+((d.age_ms||0)<8?'ok':'bad');
  document.getElementById('vDrp').textContent=d.udp_drop||0;
  document.getElementById('pDrp').className='pill '+((d.udp_drop||0)===0?'ok':'bad');
  const tot=(d.decode_ms||0)+(d.detect_ms||0)+(d.aim_ms||0);
  const pct=Math.min(199,Math.round((tot/6.94)*100));
  document.getElementById('vPipe').textContent=(tot<=6.94?'OK ':'HIGH ')+pct+'%';
  document.getElementById('tPipe').className='tele-item '+(tot<=6.94?'ok':'am');
  document.getElementById('vDec').textContent=(d.decode_ms||0).toFixed(2)+' ms';
  document.getElementById('vDet').textContent=(d.detect_ms||0).toFixed(2)+' ms';
  document.getElementById('vAim').textContent=(d.aim_ms||0).toFixed(2)+' ms';
  document.getElementById('vLag').textContent=(d.eff_lag_ms||0).toFixed(1)+' ms';
  document.getElementById('vTick').textContent=(d.tick_1khz_ms||1).toFixed(2)+' ms';
  document.getElementById('vMode').textContent=(d.config&&d.config.mode)||'ABCurves';
  document.getElementById('vProf').textContent=d.active_profile||'Default';
  document.getElementById('vSyncAge').textContent=Math.max(0,Math.round(d.last_sync_age_s||0))+'s ago';
  document.getElementById('vTgt').textContent=d.target_count||0;
  document.getElementById('vAbc').textContent=d.abcurves_ready?'READY':'OFF';
  document.getElementById('vUdpEp').textContent=d.udp_endpoint||'-';
  document.getElementById('vComPort').textContent=d.serial_connected?(d.mouse_port+' @ '+d.mouse_baud):'Disconnected';
  const pc=document.getElementById('profChips');
  if(pc && d.profiles){
    pc.replaceChildren();
    d.profiles.forEach(p=>{
      const b=document.createElement('button');
      b.className='pchip'+(p===d.active_profile?' active':'');
      b.textContent=p;
      b.addEventListener('click',()=>loadProfile(p));
      pc.appendChild(b);
    });
  }
  latHist.push(tot); if(latHist.length>80) latHist.shift();
  if(document.getElementById('t4').classList.contains('active')) drawSpark();
  if(!Object.keys(dirtyPatch).length) syncInputsFromConfig(forceSync);
}
async function pollState(forceSync){
  if(document.hidden && !forceSync) return;
  try{
    const r=await fetch('/api/state');
    if(r.ok) renderState(await r.json(),forceSync);
  }catch(e){}
}
document.querySelectorAll('input[type=range]').forEach(el=>{
  el.addEventListener('pointerdown',()=>{ activeDrag=el.id; });
  window.addEventListener('pointerup',()=>{ if(activeDrag===el.id) activeDrag=null; });
});
document.addEventListener('visibilitychange',()=>{ if(!document.hidden) pollState(); });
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
    while (active_clients_.load(std::memory_order_relaxed) > 0) {
        Sleep(5);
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

std::string LocalWebServer::build_config_json() const {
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
    };
    return j.dump();
}

std::string LocalWebServer::build_state_json() const {
    EngineTelemetry t = engine_.telemetry();
    AppConfig c = config_store_.snapshot();
    json cfg_obj = json::parse(build_config_json());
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
        {"eff_lag_ms", t.effective_lag_ms},
        {"tick_1khz_ms", t.tick_1khz_ms},
        {"udp_connected", t.udp_connected},
        {"serial_connected", t.mouse_connected},
        {"mouse_connected", t.mouse_connected},
        {"abcurves_ready", t.abcurves_ready},
        {"abcurves_status", t.abcurves_status},
        {"target_count", t.target_count},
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
        });

        udp_changed = (updated.udp_ip != prev_udp_ip || updated.udp_port != prev_udp_port);
        serial_changed = (updated.serial_port_mode != prev_serial);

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
    if (method == "GET" && (path == "/" || path == "/index.html")) {
        std::string html;
        html.reserve(24000);
        html.append(kHudPart1HeadCss);
        html.append(kHudPart2HeaderAndTabs12);
        html.append(kHudPart3Tabs34AndScope);
        html.append(kHudPart4Script);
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

    // Block cross-site browser CSRF POST requests while allowing LAN PC1 same-origin & local CLI
    if (method == "POST") {
        std::string fetch_site = ascii_lower(find_header_ci(headers, "sec-fetch-site"));
        if (fetch_site == "cross-site") {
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
