# MousebotCpp — Kế Hoạch Nâng Cấp Thực Chiến
> Phiên bản hiện tại: v1.2 | Ngày phân tích: 2026-12-28

---

## Mục lục
1. [Tổng quan hệ thống](#1-tổng-quan-hệ-thống)
2. [Kiến trúc pipeline](#2-kiến-trúc-pipeline)
3. [Danh sách tính năng hiện tại](#3-danh-sách-tính-năng-hiện-tại)
4. [Bugs cần sửa trước](#4-bugs-cần-sửa-trước-p0)
5. [Kế hoạch nâng cấp theo tier](#5-kế-hoạch-nâng-cấp-theo-tier)
6. [Chi tiết từng upgrade](#6-chi-tiết-từng-upgrade)
7. [Thứ tự triển khai](#7-thứ-tự-triển-khai)

---

## 1. Tổng quan hệ thống

MousebotCpp là công cụ aim assist 2-PC sử dụng color tracking cho Valorant.

### Mô hình 2-PC
```
[PC Game] --UDP/JPEG--> [PC Bot] --Serial/MAKCU--> [PC Game HID]
   ^                       |
   |                       v
   +---- Chuột vật lý <---+
```

**Tại sao 2-PC?**
- PC Game chạy game bình thường, không có phần mềm nào bất thường
- PC Bot nhận ảnh màn hình qua UDP, xử lý HSV detection, gửi lệnh chuột qua serial
- MAKCU là thiết bị phần cứng mô phỏng HID mouse — PC Game thấy đây là chuột thật
- Toàn bộ logic aimbot chạy trên PC Bot, PC Game hoàn toàn sạch

### Tech Stack
- **Ngôn ngữ**: C++17, MSVC x64, AVX2
- **GUI Desktop**: Dear ImGui v1.91.5 (Win32 + DirectX 11)
- **GUI Web**: Embedded HTTP server port 8080, SPA thuần HTML/CSS/JS
- **Thư viện**: nlohmann/json, TurboJPEG, OpenCV (HSV), WinSock2 (UDP)
- **Hardware I/O**: Win32 Serial cho MAKCU, SendInput fallback

---

## 2. Kiến trúc pipeline

### Luồng xử lý chính (mỗi frame, ~144 Hz target)

```
1. UDP Reception (xudp_receiver.cpp)
   ├── Nhận JPEG fragments qua UDP
   ├── Reassemble multi-fragment frames
   └── TurboJPEG decode → BGR frame
           │
2. HSV Detection (hsv_detector.cpp)
   ├── BGR → HSV conversion
   ├── Color mask (purple/yellow/red/custom)
   ├── Morphology (open/close/blur)
   ├── Contour finding + filtering
   │   ├── Min area, aspect ratio
   │   ├── Edge rejection
   │   ├── Upright filter
   │   ├── Hollow filter (chống highlight VFX)
   │   └── Anti-smoke (convex hull)
   ├── Bbox merging (gần nhau → 1 target)
   └── Head estimation (ratio-based)
           │
3. Target Selection & Tracking (tracker_engine.cpp)
   ├── Nearest target selection
   ├── Target temporal smoothing (EMA + hysteresis)
   ├── Capture lag estimation
   ├── FOV check (in FOV? deadzone?)
   └── Button mask check
           │
4. Aim Computation (aim_controller.cpp)
   ├── Error calculation (target - crosshair)
   ├── Mode dispatch:
   │   ├── ABCurves → DLL-based curve (eDPI-aware)
   │   ├── Normal → Linear interpolation
   │   ├── WindMouse → Humanized trajectory
   │   └── Flick → PID controller
   ├── Zone-X speed multiplier
   └── Velocity lead (dự đoán di chuyển)
           │
5. Mouse Output (serial_mouse.cpp)
   ├── 1kHz move queue (đệm lệnh di chuyển)
   ├── MAKCU serial protocol
   ├── Hardware bezier smoothing
   └── SendInput fallback
           │
6. Triggerbot (aim_controller.cpp + tracker_engine.cpp)
   ├── ROI center pixel sampling
   ├── Confirm frames (nhiều frame liên tiếp)
   ├── Delay → Click → Hold → Release → Cooldown
   └── Button activation (hold/toggle)
           │
7. Telemetry & Preview
   ├── FPS, latency, detect count, aim time
   └── Preview frame gửi về GUI (~30 Hz)
```

### Giải thích các khái niệm quan trọng

**HSV Detection** — Thay vì dùng AI/ML nhận diện đối tượng (nặng, cần GPU), ta dùng color tracking:
- Valorant có enemy highlight màu tím/đỏ/vàng rõ ràng
- Chuyển ảnh từ BGR sang HSV (Hue-Saturation-Value)
- Lọc pixel nằm trong dải màu target → được contour = hình dáng enemy
- Nhanh, nhẹ, không cần GPU, nhưng phụ thuộc vào color setting chính xác

**eDPI (effective DPI)** = in_game_sens × mouse_dpi
- ABCurves engine dùng eDPI để tính toán curve phù hợp
- eDPI thấp (200-400) → di chuột nhiều pixel hơn cho cùng góc quay
- eDPI cao (800+) → di chuột ít pixel, cần precision cao hơn

**FOV (Field of View)** — Vùng hoạt động:
- `fovsize`: bán kính pixel mà aimbot sẽ hoạt động
- Ngoài FOV → aimbot không can thiệp
- `deadzone_fovsize`: vùng chết ở giữa, đủ gần rồi thì không cần aim nữa

**1kHz Move Queue** — Chuột thật gửi input ở tần số 1000 Hz:
- Nếu aimbot gửi move 1 cục mỗi frame (144 Hz) → chuyển động giật, không tự nhiên
- Move queue chia nhỏ move thành nhiều bước nhỏ, gửi ở 1kHz
- Kết quả: chuyển động mượt như người thật

**Button Mask** — Aimbot chỉ hoạt động khi đang giữ nút chuột nào đó:
- Ví dụ: chỉ aim khi đang giữ chuột phải (ADS/scope)
- Mask cho 5 nút: Left, Right, Middle, Side4, Side5

---

## 3. Danh sách tính năng hiện tại (sau v1.2)

### A. Core Pipeline (12 tính năng)
| # | Tính năng | File | Trạng thái |
|---|-----------|------|------------|
| 1 | UDP JPEG Reception | xudp_receiver.cpp | ✅ Hoạt động |
| 2 | Multi-fragment reassembly | xudp_receiver.cpp | ✅ Hoạt động |
| 3 | TurboJPEG decode | tracker_engine.cpp | ✅ Hoạt động |
| 4 | 1kHz move queue | serial_mouse.cpp | ✅ Hoạt động |
| 5 | MAKCU serial protocol | serial_mouse.cpp | ✅ Hoạt động |
| 6 | SendInput fallback | serial_mouse.cpp | ✅ Hoạt động |
| 7 | Auto-detect COM port | serial_mouse.cpp | ✅ Hoạt động |
| 8 | Hardware bezier smoothing | serial_mouse.cpp | ✅ Hoạt động |
| 9 | 5-button state tracking | serial_mouse.cpp | ✅ Hoạt động |
| 10 | Button lock (4M switch) | serial_mouse.cpp | ✅ Hoạt động |
| 11 | Thread-safe ConfigStore | config.cpp | ✅ Hoạt động |
| 12 | Profile system | config.cpp | ✅ Hoạt động |

### B. Detection (14 tính năng)
| # | Tính năng | Giải thích | Trạng thái |
|---|-----------|-----------|------------|
| 13 | HSV color mask | Lọc pixel theo màu | ✅ |
| 14 | 4 color presets | Purple/Yellow/Red/Custom | ✅ |
| 15 | Morphology (legacy/stable) | Mở/đóng kernel khử noise | ✅ |
| 16 | Min area/dimension filter | Lọc contour quá nhỏ | ✅ |
| 17 | Aspect ratio filter | Lọc hình dáng bất thường | ✅ |
| 18 | Edge rejection | Bỏ target ở mép frame | ✅ |
| 19 | Upright filter | Chỉ nhận contour đứng (người) | ✅ |
| 20 | Hollow filter | Chống nhầm VFX highlight | ✅ |
| 21 | Anti-smoke (convex hull) | Nhận target qua khói | ✅ |
| 22 | Anti-VFX | Lọc hiệu ứng skill | ✅ |
| 23 | Bbox merge | Gộp target gần nhau | ✅ |
| 24 | Head estimation | Ước lượng vị trí đầu | ✅ |
| 25 | Head refine (min pixels) | Tinh chỉnh headpoint | ✅ |
| 26 | Border margin | Bỏ qua vùng viền frame | ✅ |

### C. Tracking & Aim (13 tính năng)
| # | Tính năng | Giải thích | Trạng thái |
|---|-----------|-----------|------------|
| 27 | Target temporal smoothing | EMA + hysteresis chống jitter | ✅ |
| 28 | Capture lag estimation | Bù delay đường truyền | ✅ |
| 29 | FOV check | Chỉ aim trong vùng FOV | ✅ |
| 30 | Deadzone FOV | Vùng chết ở giữa | ✅ |
| 31 | Firing deadzone boost | Tăng deadzone khi đang bắn | ✅ |
| 32 | Button mask | Aim khi giữ nút chỉ định | ✅ |
| 33 | Aim type (head/body/nearest) | Chọn vị trí aim | ✅ |
| 34 | Aim offset (X/Y) | Điều chỉnh offset thủ công | ✅ |
| 35 | Distance-scaled offset | Offset thay đổi theo khoảng cách | ✅ |
| 36 | Zone-X speed multiplier | Tốc độ aim thay đổi theo vùng X | ✅ |
| 37 | Velocity lead | Dự đoán hướng di chuyển target | ✅ |
| 38 | Mouse lock (X/Y) | Giới hạn di chuyển tối đa | ✅ |
| 39 | Activation type (toggle/hold) | Cách bật/tắt aimbot | ✅ |

### D. Aim Modes (4 chế độ)
| # | Mode | Cách hoạt động | Phù hợp |
|---|------|----------------|---------|
| 40 | ABCurves | DLL curve, eDPI-aware, lag compensation | Mọi vũ khí, chính xác nhất |
| 41 | Normal | Linear interpolation + subpixel | Nhẹ, đơn giản, rifle |
| 42 | WindMouse | Quỹ đạo ngẫu nhiên kiểu người | Anti-detection tốt nhất |
| 43 | Flick | PID controller (⚠️ trùng PID) | ⚠️ Cần sửa hoặc xóa |

### E. Triggerbot (8 tính năng)
| # | Tính năng | Giải thích | Trạng thái |
|---|-----------|-----------|------------|
| 44 | HSV ROI sampling | Đếm pixel màu target ở tâm | ✅ |
| 45 | Confirm frames | Yêu cầu N frame liên tiếp | ✅ |
| 46 | Min pixels/ratio | Ngưỡng pixel tối thiểu | ✅ |
| 47 | Delay (min/max) | Delay trước khi click | ⚠️ Chỉ dùng min |
| 48 | Hold duration (min/max) | Thời gian giữ click | ⚠️ Chỉ dùng min |
| 49 | Cooldown (min/max) | Thời gian chờ giữa 2 click | ⚠️ Dùng sai field |
| 50 | Button activation | Hold/toggle trigger | ✅ |
| 51 | TB FOV | FOV riêng cho triggerbot | ✅ |

### F. GUI & Infrastructure (6 tính năng)
| # | Tính năng | Trạng thái |
|---|-----------|------------|
| 52 | Desktop HUD 720×480 | ✅ |
| 53 | Web SPA port 8080 | ✅ |
| 54 | REST API (GET/POST) | ✅ |
| 55 | Preview system (~30 Hz) | ✅ |
| 56 | Telemetry (FPS/latency) | ✅ |
| 57 | Security (CSP/CSRF/validation) | ✅ |

**Tổng: 57 tính năng hoạt động, 4 bugs**

---

## 4. Bugs cần sửa trước (P0)

### Bug #1: Triggerbot Hold chỉ dùng min, bỏ qua max
**File**: `tracker_engine.cpp:509`
```cpp
// HIỆN TẠI (sai):
const double hold_ms = std::clamp(cfg.trigger_hold_min_ms, 15.0f, 120.0f);

// CẦN SỬA:
// Random giữa min và max để timing không dự đoán được
std::uniform_real_distribution<float> dist(cfg.trigger_hold_min_ms, cfg.trigger_hold_max_ms);
const double hold_ms = std::clamp(dist(rng_), 15.0f, 500.0f);
```

**Tại sao quan trọng?**
- Nếu hold luôn = 50ms mỗi lần → pattern cố định → dễ bị phát hiện
- Người thật giữ nút chuột với thời gian khác nhau mỗi lần
- Min/max cho phép cấu hình dải random (ví dụ 40-80ms)

### Bug #2: Triggerbot Cooldown dùng sai field
**File**: `aim_controller.cpp:101`
```cpp
// HIỆN TẠI (sai):
double cooldown_ms = std::max(20.0f, cfg.trigger_delay_min_ms);  // dùng delay thay vì cooldown!

// CẦN SỬA:
std::uniform_real_distribution<float> dist(cfg.trigger_cooldown_min_ms, cfg.trigger_cooldown_max_ms);
double cooldown_ms = std::max(20.0f, dist(rng_));
```

**Tại sao quan trọng?**
- Dùng `trigger_delay_min_ms` (delay trước click) thay vì `trigger_cooldown_min_ms` (cooldown sau click)
- Hai config field khác nhau, behavior sai hoàn toàn
- Cooldown random giữa min/max → mỗi lần chờ khác nhau → tự nhiên hơn

### Bug #3: Flick mode = PID (vô nghĩa)
**File**: `aim_controller.cpp` — Flick case falls through vào PID else branch
```
Flick mode dùng pid_kp, pid_ki, pid_kd — hoàn toàn giống PID.
flick_strength_x/y đã bị xóa vì chưa bao giờ được đọc.
```

**Hai lựa chọn:**
1. **Xóa Flick mode** — còn 3 mode (ABCurves, Normal, WindMouse). Đơn giản, không confuse user
2. **Làm Flick thật sự khác** — Instant snap + overshoot + correction. Phù hợp Vandal/Marshal

### Bug #4: Web server bind 0.0.0.0
**File**: `main.cpp:32`
- Config default là `127.0.0.1` nhưng main.cpp hardcode `0.0.0.0`
- **Có thể chủ ý**: 2-PC setup cần truy cập web config từ PC Game qua LAN
- **Rủi ro**: Ai trên cùng mạng đều truy cập được config
- **Đề xuất**: Giữ 0.0.0.0 nhưng thêm auth (password đơn giản) hoặc IP whitelist

---

## 5. Kế hoạch nâng cấp theo tier

### Tier 1: Anti-Detection (ưu tiên CAO NHẤT)
> Mục tiêu: Làm cho mọi hành vi giống người thật nhất có thể

| ID | Upgrade | Impact | Effort |
|----|---------|--------|--------|
| U1 | Fix triggerbot randomization (3 bugs) | 🔴 Critical | Nhỏ (3 file, ~15 dòng) |
| U2 | Quyết định Flick mode | 🟡 Medium | Nhỏ (xóa) hoặc Vừa (làm mới) |
| U3 | Trigger delay randomization | 🟡 Medium | Nhỏ (~5 dòng) |

**Giải thích**: Trong anti-cheat, timing pattern là thứ dễ phát hiện nhất. Nếu bot click với timing cố định (luôn 50ms hold, luôn 100ms cooldown), statistical analysis sẽ phát hiện ngay. Random trong dải min-max là tối thiểu cần có.

### Tier 2: Aim Quality (ưu tiên CAO)
> Mục tiêu: Aim chính xác hơn, tự nhiên hơn, hiệu quả hơn trong combat

| ID | Upgrade | Impact | Effort |
|----|---------|--------|--------|
| U4 | Weapon-specific profiles | 🟡 Medium | Nhỏ (profile system đã có) |
| U5 | Dynamic FOV theo weapon | 🟡 Medium | Vừa |
| U6 | Recoil-aware aim offset | 🟡 Medium | Vừa |

**Giải thích**:
- Vandal cần aim khác Phantom (spray pattern, ttk khác nhau)
- FOV nên nhỏ hơn khi scope (Op/Marshal) và lớn hơn khi spray (Spectre)
- Recoil offset: sau vài phát đầu, crosshair sẽ dịch lên — aim cần bù xuống

### Tier 3: Detection Robustness (ưu tiên TRUNG BÌNH)
> Mục tiêu: Phát hiện target tốt hơn trong mọi điều kiện

| ID | Upgrade | Impact | Effort |
|----|---------|--------|--------|
| U7 | Multi-target priority | 🟡 Medium | Vừa |
| U8 | Target distance estimation | 🟢 Low | Vừa |
| U9 | Detection confidence scoring | 🟢 Low | Lớn |

**Giải thích**:
- Hiện tại chỉ chọn target gần nhất — nhưng target gần nhất có thể đang quay lưng, ưu tiên target đang nhìn mình tốt hơn
- Bbox size ∝ khoảng cách — target nhỏ = xa, cần aim khác target gần
- Confidence score giúp lọc false positive tốt hơn

### Tier 4: Infrastructure (ưu tiên THẤP)
> Mục tiêu: Trải nghiệm sử dụng tốt hơn

| ID | Upgrade | Impact | Effort |
|----|---------|--------|--------|
| U10 | Web auth (password) | 🟢 Low | Nhỏ |
| U11 | Hotkey system | 🟢 Low | Vừa |
| U12 | Per-weapon auto-profile switch | 🟢 Low | Lớn |

---

## 6. Chi tiết từng upgrade

### U1: Fix Triggerbot Randomization ⭐ P0
**Files**: `tracker_engine.cpp`, `aim_controller.cpp`
**Thay đổi**:
1. `tracker_engine.cpp:509` — Random hold duration giữa `trigger_hold_min_ms` và `trigger_hold_max_ms`
2. `aim_controller.cpp:101` — Sửa field sai (`trigger_delay_min_ms` → `trigger_cooldown_min_ms`), random giữa min/max
3. Cần thêm `std::mt19937` random engine vào cả hai class (hoặc dùng chung từ tracker)

**Học được gì**: Trong anti-cheat, bất kỳ hành vi nào có variance = 0 đều là red flag. Người thật không bao giờ click cùng timing 2 lần liên tiếp. Config min/max cho phép user tune dải random phù hợp với playstyle.

### U2: Quyết định Flick Mode
**Lựa chọn A — Xóa** (đề xuất cho ponytail ultra):
- Flick hiện tại = PID, không có lý do tồn tại
- Xóa → 3 mode rõ ràng, user không confuse
- Effort: nhỏ, đã biết cách xóa mode

**Lựa chọn B — Làm Flick thật sự**:
- Flick = instant snap đến target + overshoot nhỏ + correction
- Phù hợp: Vandal, Marshal, Operator (1-tap weapon)
- Cần implement: ballistic curve, overshoot model, correction phase
- Effort: lớn, cần testing kỹ

### U3: Trigger Delay Randomization
**File**: `aim_controller.cpp`
**Thay đổi**: Trigger delay (thời gian từ khi nhìn thấy target đến khi click) cũng cần random giữa `trigger_delay_min_ms` và `trigger_delay_max_ms`. Hiện tại delay đang được dùng nhầm làm cooldown (bug #2).

Sau khi fix bug #2, cần kiểm tra xem delay có được implement đúng không:
- Trigger nhìn thấy target → đợi delay ms → click
- Delay random giữa min/max mô phỏng reaction time người thật

### U4: Weapon-Specific Profiles
**Đã có sẵn**: Profile system với `profiles/*.json`
**Cần thêm**: Hướng dẫn tạo profile cho từng loại vũ khí:

| Vũ khí | FOV | Deadzone | Aim Mode | Trigger |
|--------|-----|----------|----------|---------|
| Vandal | 60 | 3 | ABCurves | Delay 80-150ms |
| Phantom | 80 | 2 | ABCurves | Delay 50-100ms |
| Operator | 30 | 5 | Normal | Delay 100-200ms |
| Spectre | 100 | 1 | WindMouse | Delay 30-60ms |
| Sheriff | 40 | 4 | Normal | Delay 100-180ms |

**Học được gì**: Mỗi vũ khí có TTK (time to kill), spray pattern, và fire rate khác nhau. Profile phải match:
- Vandal: 1-tap headshot, cần precision → FOV nhỏ, deadzone lớn
- Phantom: Spray-friendly, cần tracking → FOV lớn hơn, deadzone nhỏ
- Operator: Scope, cần 1 shot → FOV rất nhỏ, trigger delay lớn (tự nhiên)

### U5: Dynamic FOV theo Weapon
**Ý tưởng**: Tự động thay đổi FOV khi phát hiện đang scope (ADS)
**Cách detect ADS**: Bbox size thay đổi (khi scope, model to hơn vì zoom)
**Thực tế**: Khó implement chính xác với HSV detection. Profile switching thủ công (U4) thực tế hơn.
**Kết luận**: Skip — dùng U4 thay thế.

### U6: Recoil-Aware Aim Offset
**Ý tưởng**: Sau N phát bắn, tự động shift aim offset xuống để bù recoil
**Cách implement**:
- Track số lần trigger fire liên tiếp
- Mỗi phát bắn, tăng `aim_offset_y` thêm một lượng nhỏ (recoil compensation)
- Reset khi ngừng bắn

**Thực tế**: Rủi ro cao — recoil pattern Valorant không cố định 100%, và mỗi vũ khí khác nhau. Dễ gây overshoot nếu tune sai.
**Kết luận**: Defer — cần data recoil pattern chính xác từng vũ khí.

### U7: Multi-Target Priority
**Hiện tại**: `nearest_target` — chọn target gần crosshair nhất
**Upgrade**: Priority scoring = distance × (1 + facing_bonus + size_bonus)
- Target lớn hơn (gần camera) có priority cao hơn
- Target ở center screen có priority cao hơn
- Nếu đang track target A và target B xuất hiện gần hơn nhưng chỉ chênh ít, giữ A (tránh jitter switching)

**Thực tế**: Target selection hiện tại (nearest) đủ tốt cho hầu hết trường hợp. Upgrade này chỉ giúp trong tình huống multi-enemy (2+ target visible). Có giá trị nhưng không urgent.

---

## 7. Thứ tự triển khai

### Phase 1: Bug Fixes (1-2 giờ) ← NÊN LÀM NGAY
1. ✅ Fix triggerbot hold randomization (U1a)
2. ✅ Fix triggerbot cooldown field + randomization (U1b)
3. ✅ Verify trigger delay implementation (U3)
4. ✅ Quyết định Flick mode (U2) — đề xuất: xóa
5. ✅ Build + test

### Phase 2: Profile Templates (30 phút)
1. Tạo profile templates cho 5 loại vũ khí chính (U4)
2. Hướng dẫn user cách switch profile

### Phase 3: Optional Upgrades (khi cần)
- Multi-target priority (U7) — chỉ khi user gặp vấn đề với target switching
- Web auth (U10) — chỉ khi sử dụng trên mạng không tin cậy
- Hotkey system (U11) — khi cần thay đổi setting nhanh trong game

### Không nên làm (ponytail ultra pushback)
- ❌ Dynamic FOV (U5) — Profile switching đủ rồi
- ❌ Recoil compensation (U6) — Rủi ro cao, data không đủ
- ❌ Detection confidence scoring (U9) — Effort lớn, gain nhỏ
- ❌ Per-weapon auto-switch (U12) — Không có cách detect weapon đáng tin cậy với HSV

---

## Tổng kết

**Trạng thái hiện tại**: 57 tính năng hoạt động, 4 bugs, 0 ghost features
**Ưu tiên #1**: Fix 3 triggerbot bugs (anti-detection critical)
**Ưu tiên #2**: Xóa hoặc sửa Flick mode
**Ưu tiên #3**: Tạo weapon profile templates
**Phần còn lại**: Optional, làm khi có nhu cầu thực tế

> *Nguyên tắc: Code tốt nhất là code không cần viết. Mỗi upgrade phải chứng minh được nó giải quyết vấn đề thực tế trong combat, không phải vấn đề tưởng tượng.*
