# MousebotCpp (C++17 x64)

Low-latency 2-PC color tracking and mouse control engine rewritten in **C++17 / AVX2 / Win32 + DirectX 11 (Dear ImGui)** with an embedded **Obsidian Tactical HUD** web interface (`http://127.0.0.1:8080` and LAN `http://<PC2-IP>:8080`).

## Architecture Overview

- **xUDP Receiver (`cpp/src/xudp_receiver.cpp`)**: Non-blocking WinSock2 UDP socket drain (latest-frame-only, zero FIFO backlog) + `<IHH` 8-byte fragment reassembly + `turbojpeg.dll` (`TJPF_BGR`) SIMD decode.
- **HSV Detector (`cpp/src/hsv_detector.cpp`)**: AVX2/Q16 LUT BGR→HSV conversion, Dynamic FOV ROI crop, `legacy`/`stable` morphology, enclosed-area hollow outline filtering, multi-target splitting, anti-VFX filtering, and crown-refined head estimation.
- **1 kHz Aim & Serial Output (`cpp/src/tracker_engine.cpp`, `abcurves_engine.cpp`, `serial_mouse.cpp`)**: Native `abcurves.dll` (C ABI v1.5: 8/16/32 ms models), `WindMouse` (`1A`), `Anti-Smoke` (`2B`), `Target Smoother` (`2C`), `Dynamic Capture Lag + Velocity Lead` (`2E`), `Button Masking + Axis Lock` (`4A`), Multi-Profile (`5A`), and `FILE_FLAG_OVERLAPPED` full-duplex MAKCU/CH34x Win32 serial I/O.
- **Desktop UI + Embedded Web HUD (`cpp/src/ui_app.cpp`, `cpp/src/web_server.cpp`)**: Live `AIM TOGGLE: ON / OFF` banner, D3D11 preview tab, zero-dependency offline Web HUD with live FOV/ABCurves Canvas scope and REST JSON API.

## Quick Start

1. **Run directly**: double-click [`run.bat`](run.bat) (launches `cpp\build\Release\MousebotCpp.exe`).
2. **Open Web Config HUD**:
   - On PC2: `http://127.0.0.1:8080` (or click **Web Config** inside the app)
   - On PC1 (LAN): `http://<PC2-IP>:8080` (allow TCP port `8080` in Windows Firewall on PC2)
3. **1-Click Rebuild + Tests**: run [`build.bat`](build.bat) (requires Visual Studio 2022 C++ x64 BuildTools; CMake FetchContent requires internet only on first configure into `cpp/build/`).

## Runtime Files

- `turbojpeg.dll` & `abcurves.dll` — native decoders/models automatically copied beside `MousebotCpp.exe` and `mousebot_tests.exe`
- `config.json` — main persistent settings (atomic save)
- `profiles/*.json` — Aim-only profile overlays (preserving Hardware / UDP / HSV)
- Legacy Python archive backup tag in Git: `backup-before-python-cleanup`
