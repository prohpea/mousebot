# Design Spec: Clean Tactical Precision UI/UX Redesign (Desktop + Web HUD)

**Date:** 2026-12-30  
**Scope:** `cpp/src/ui_app.cpp`, `cpp/src/web_server.cpp`, `cpp/tests/test_core.cpp`  
**Status:** Approved after live interactive prototype review

## 1. Intent & Motivation
The existing Desktop Win32/ImGui window (`720x480`) and embedded Web HUD (`localhost:8080`) felt dated and rough due to:
1. **Desktop (`ui_app.cpp`):** Unscaled DPI typography (single font, no monospace tabular digits, blurry on 125–150% displays), non-functional placeholder controls (dead `"Light"` label in titlebar, hardcoded `[Mouse 5]` on Aim button, dead `MAGNET: OFF` box), raw ungrouped status lines, sharp popup corners without DWM rounding, and clipped profile pills.
2. **Web HUD (`web_server.cpp`):** Heavy neon glow shadows, a dense wall of permanently expanded sliders, missing theme toggle, and lack of progressive disclosure for advanced parameters.

## 2. Goals & Non-Goals
- **Goals:**
  - Unified **Clean Tactical Precision** matte palette (`#0B0E14` / `#121722` Dark and `#F1F5F9` / `#FFFFFF` Light) across Desktop and Web with zero neon box-shadow clutter.
  - Per-Monitor DPI awareness, DWM rounded window corners on Windows 11, and 3-tier typography (`Segoe UI` Regular, `Segoe UI Semibold`, `Cascadia Mono` / `Consolas` tabular numbers) on Desktop.
  - 100% functional controls on Desktop: clickable `Pin` (`Always-on-Top`), persistent `Light/Dark` toggle (`ui_theme.txt`), dynamic Aim button key label (`M1..M5` + 4 states), live interactive `TRIGGER` status/toggle card, 2×2 metric cards with inline `Reconnect` / `4M` / `Copy URL` / `Open` actions, live mouse keycaps (`L R M M4 M5`) with red mask dot + `Emergency Unlock`, and wrapping profile chips + `SAVE` feedback.
  - Progressive-disclosure `<details class="acc">` drawers on Web HUD with live summary badges, `Expand All` / `Collapse Advanced`, Dark/Light theme toggle (`localStorage`), theme-aware `FOV Scope` & `Frame Budget Sparkline` canvases, and full offline Zero-CDN compliance (`Stealth Operator` title marker, zero `http://` or `https://` literals inside HTML).
- **Non-Goals:**
  - Modifying any tracking, HSV detection, ABCurves, WindMouse, or serial protocol logic.

## 3. Approaches Considered
1. **Clean Tactical Precision (Selected):** Matte multi-surface slate palette, 1px crisp borders, tabular monospace metrics, progressive disclosure on Web, 2×2 actionable metric cards on Desktop.
2. **Gaming Glass HUD:** Heavy gradients and gauges (rejected: visual noise on secondary monitor).
3. **Minimal Overlay Only:** Stripping Desktop to a tiny status bar (rejected: user explicitly chose full polish for both Desktop and Web).
