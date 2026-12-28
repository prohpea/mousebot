# MousebotCpp — Native C++17 Rewrite Design Spec

**Date:** 2026-11-30
**Authors:** Software Architect (`engineering-software-architect`) + Ponytail Senior Dev
**Goal:** Build a lightweight, standalone Windows x64 C++17 executable (`MousebotCpp.exe`) modeled after `CapkfaPlus`'s native DirectX 11 + Dear ImGui runtime architecture, while preserving `mousebot-main`'s real-world in-game detection, xUDP capture, and MAKCU/Serial mouse logic.

---

## 1. Architecture & Threading Model

Three decoupled threads with zero Python/GIL overhead:

```
[PC1 OBS xUDP] ──UDP──▶ CaptureThread (WS2_32 + TurboJPEG)
                              │  latest-frame slot (size=1, seq counter)
                              ▼
                        TrackingThread (timeBeginPeriod(1) + QPC)
                          ├── HsvDetector (AVX2 C++17: BGR->HSV, inRange, morph,
                          │                split wide, merge fragments, far foveated)
                          ├── AimController (PID/Smooth + subpixel carry + deadzone)
                          ├── Triggerbot (center ROI pixel count + confirm frames)
                          └── SerialMouse (Win32 COMx: km.move / km.left + button mask)
                              │  atomic telemetry + optional preview BGR slot
                              ▼
                        MainThread (Win32 + Direct3D 11 + Dear ImGui ~60 FPS)
                          └── Config live-sync <-> config.json
```

## 2. Key Architectural Decisions (ADRs)

- **ADR-001 (Zero-OpenCV-SDK Detection):** Instead of requiring a 300+ MB OpenCV C++ SDK install, `HsvDetector` implements OpenCV-compatible `BGR->HSV`, `inRange`, separable morphology (`OPEN`/`CLOSE`/`dilate`/`3x3 median`), connected components, and `detection.py`'s exact game heuristics in self-contained C++17 (`/O2 /arch:AVX2`). *Trade-off:* No arbitrary OpenCV DNN/AI ops, which is an explicit non-goal on this PC2.
- **ADR-002 (Dynamic TurboJPEG):** Load existing `turbojpeg.dll` at runtime via `LoadLibraryA` (`tjInitDecompress`, `tjDecompressHeader3`, `tjDecompress2` with `TJPF_BGR`). Zero link-time dependency on `libjpeg-turbo`.
- **ADR-003 (Direct `config.json` Interop):** Read and update the existing workspace `config.json` using `nlohmann/json`, preserving unknown keys so Python `mousebot` remains 100% compatible.
- **ADR-004 (CapkfaPlus-Style UI):** Compact `632x481` DirectX 11 + Dear ImGui window with `imgui.ini` persistence, dark theme, tabs (`Aim`, `HSV`, `Capture`, `Mouse`, `Preview`), no auth screen, no AI tabs.

## 3. Module Breakdown (`cpp/`)

| File | Responsibility |
| :--- | :--- |
| `cpp/CMakeLists.txt` | MSVC x64 C++17 build, FetchContent (`imgui`, `nlohmann_json`), `MousebotCpp.exe` + `mousebot_tests.exe` |
| `cpp/src/config.hpp/.cpp` | Load/save `config.json` (preserving unrelated keys), thread-safe snapshot |
| `cpp/src/xudp_receiver.hpp/.cpp` | WinSock2 UDP (8 MB `SO_RCVBUF`), `<IHH` 8-byte fragment reassembly (5 ms timeout), dynamic `turbojpeg.dll` decoder, size-1 latest-frame slot |
| `cpp/src/hsv_detector.hpp/.cpp` | Exact port of `detection.py`: `XUDP_HSV_PRESETS`, `stable`/`legacy` morph, connected components, `split_wide_multi_target_rects`, `merge_close_rects`, `recover_far_foveated_rects`, head estimator |
| `cpp/src/serial_mouse.hpp/.cpp` | SetupAPI auto-detect (`1A86:55D3` MAKCU / CH343 / CH340 / CH347 / CP2102), baud probe (`4M`/`2M`/`115200`), `km.version()`, `km.buttons(1)` listener thread, `km.move`/`km.left` |
| `cpp/src/aim_controller.hpp/.cpp` | Smooth/PID controller with subpixel carry, deadzone FOV, hold/toggle activation, Triggerbot |
| `cpp/src/tracker_engine.hpp/.cpp` | Orchestrates `CaptureThread` + `TrackingThread`, `timeBeginPeriod(1)` + `QPC` pacing, telemetry & preview frame |
| `cpp/src/ui_app.hpp/.cpp` | Win32 + Direct3D 11 + Dear ImGui compact window + optional D3D11 preview texture |
| `cpp/src/main.cpp` | Entry point (`MousebotCpp.exe`) |
| `cpp/tests/test_core.cpp` | Unit tests + performance benchmark for xUDP reassembly, HSV detection, split/merge, foveated recovery, and AimController |

## 4. Non-Goals
- No YOLO/ONNX/TensorRT/OpenVINO AI inference.
- No local screen capture (DXGI/MSS) or NDI/CaptureCard (PC2 uses `xUDP_OBS`).
- No license/HWID auth screen.
