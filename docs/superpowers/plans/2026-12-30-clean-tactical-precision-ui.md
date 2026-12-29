# Clean Tactical Precision UI/UX Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Upgrade both the embedded Web Config HUD (`cpp/src/web_server.cpp`) and Desktop Win32/DirectX11 ImGui app (`cpp/src/ui_app.cpp`) to the approved Clean Tactical Precision design with Dark/Light themes, crisp DPI-aware typography, zero dead placeholders, and progressive disclosure.

**Architecture:** Keep the zero-dependency architecture intact: `web_server.cpp` serves the single-page HTML/CSS/JS HUD via chunked C++ raw string literals (<16 KB per literal for MSVC C2026 compliance) backed by existing `/api/*` endpoints plus Zone-X config fields; `ui_app.cpp` renders the 780×540 DPI-scaled DirectX 11 Dear ImGui window with Win32 DPI scaling, DWM rounded corners, persistent theme state, and 3 TrueType fonts.

**Tech Stack:** C++17, Win32 API, DirectX 11, Dear ImGui v1.91.5, Vanilla HTML5/CSS3/Canvas/JS (offline, zero CDN), MSVC / CMake.

**Spec:** `docs/superpowers/specs/2026-12-30-clean-tactical-precision-ui-design.md`

## Global Constraints
- Zero external URLs (`http://` or `https://`) anywhere inside the served HTML response (`GET /`), preserving strict CSP and `test_toggle_status_readonly_and_json`.
- Keep `"Stealth Operator"` in `<title>` for backward compatibility with existing test assertions.
- Every raw string literal in `cpp/src/web_server.cpp` MUST remain `< 15,500` bytes to satisfy MSVC `C2026`.
- Do NOT touch tracking, detection, or serial algorithms (`tracker_engine.cpp`, `hsv_detector.cpp`, `aim_controller.cpp`, `abcurves_engine.cpp`, `serial_mouse.cpp`).

## Review Focus
1. **MSVC C2026 String Literal Limit:** HTML chunks in `web_server.cpp` exceeding 16,380 bytes fail compilation on MSVC; keep each chunk under 14 KB.
2. **Zero-URL Offline Invariant:** Even decorative text like `"http://localhost:8080"` inside HTML static markup would trip `html_resp.body.find("http://") == std::string::npos`; render URLs dynamically or omit scheme in static HTML.
3. **250 ms Poll Input Race on Web Sliders:** Dragging a slider or focusing a number input while `/api/state` polls every 250 ms must not snap the slider back (`activeDrag` + `dirtyUntil` grace window).
4. **Hold vs Toggle Aim Precedence:** When `enableaim == false`, both Desktop and Web must display `DISABLED` (not `HOLD STANDBY` or `AIM ON`), and clicking the Aim button in Toggle mode when disabled re-enables and activates cleanly.
5. **Missing Font Fallback on Windows:** If `CascadiaMono.ttf` is absent on older Windows 10 machines, fall back cleanly to `consola.ttf` and default ImGui font without crashing or null dereference.

---

### Task 1: Web Config HUD & Zone-X JSON Contract (TDD)

**Files:**
- Modify: `cpp/tests/test_core.cpp`
- Modify: `cpp/src/web_server.cpp`

**Interfaces:**
- Produces: `GET /` HTML containing `data-theme`, `#themeToggle`, `<details class="acc">`, `toggleAllAcc`, `zone_x_speed_enabled`, and `GET /api/config` + `POST /api/config` round-tripping `zone_x_speed_enabled`, `zone_x_near_px`, `zone_x_far_px`, `zone_x_near_mult`, `zone_x_mid_mult`, `zone_x_far_mult`.

- [ ] **Step 1: Write failing test `test_tactical_precision_web_hud_contract()` in `cpp/tests/test_core.cpp`**
- [ ] **Step 2: Build and run `mousebot_tests.exe` to verify RED failure**
- [ ] **Step 3: Implement Clean Tactical Precision Web HUD & Zone-X JSON bindings in `cpp/src/web_server.cpp`**
- [ ] **Step 4: Build and run `mousebot_tests.exe` to verify GREEN pass**

---

### Task 2: Desktop Win32 + Dear ImGui Clean Tactical Precision UI

**Files:**
- Modify: `cpp/src/ui_app.cpp`

**Interfaces:**
- Consumes: `ConfigStore`, `TrackerEngine`, `LocalWebServer` (`url()`, `lan_url()`, `notify_config_updated()`).
- Produces: `run_ui_app()` with Per-Monitor DPI scaling, DWM rounded corners (`DWMWA_WINDOW_CORNER_PREFERENCE`), 3 fonts (`ui_reg`, `ui_bold`, `mono`), Dark/Light theme persistence (`ui_theme.txt`), functional `Pin` + `Theme` titlebar buttons, dynamic `AIM [M1..M5]` + clickable `TRIGGER` strip, 2×2 actionable metric cards (`xUDP`, `Engine 1kHz`, `MAKCU`, `Remote Web HUD` with `Copy URL`), mouse keycaps with red mask indicators + `Emergency Unlock`, wrapping profile chips + `SAVE`, and clean `Live Preview` viewfinder.

- [ ] **Step 1: Implement DPI, DWM corner preference, font loader, theme palette struct, and redesigned layout in `cpp/src/ui_app.cpp`**
- [ ] **Step 2: Build Release `MousebotCpp.exe` & `mousebot_tests.exe` via `build.bat` and verify zero compiler errors/warnings**
- [ ] **Step 3: Sync `dist/MousebotCpp.exe` if `dist/` tracks the latest Release binary, and run full test verification + code review**
