#include "tracker_engine.hpp"

#include <windows.h>
#include <mmsystem.h>
#include <immintrin.h>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace mousebot {

namespace {

double now_sec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

void draw_rect_rgba(uint8_t* rgba, int w, int h, const Rect& r,
                    uint8_t cr, uint8_t cg, uint8_t cb) {
    int x0 = std::clamp(r.x, 0, w - 1);
    int y0 = std::clamp(r.y, 0, h - 1);
    int x1 = std::clamp(r.right() - 1, 0, w - 1);
    int y1 = std::clamp(r.bottom() - 1, 0, h - 1);
    auto set_px = [&](int x, int y) {
        size_t off = (static_cast<size_t>(y) * w + x) * 4;
        rgba[off + 0] = cr;
        rgba[off + 1] = cg;
        rgba[off + 2] = cb;
        rgba[off + 3] = 255;
    };
    for (int x = x0; x <= x1; ++x) {
        set_px(x, y0);
        set_px(x, y1);
    }
    for (int y = y0; y <= y1; ++y) {
        set_px(x0, y);
        set_px(x1, y);
    }
}

void draw_circle_rgba(uint8_t* rgba, int w, int h, int cx, int cy, int radius,
                      uint8_t cr, uint8_t cg, uint8_t cb) {
    auto set_px = [&](int x, int y) {
        if (x >= 0 && x < w && y >= 0 && y < h) {
            size_t off = (static_cast<size_t>(y) * w + x) * 4;
            rgba[off + 0] = cr;
            rgba[off + 1] = cg;
            rgba[off + 2] = cb;
            rgba[off + 3] = 255;
        }
    };
    int x = 0, y = radius, d = 1 - radius;
    while (x <= y) {
        set_px(cx + x, cy + y); set_px(cx - x, cy + y);
        set_px(cx + x, cy - y); set_px(cx - x, cy - y);
        set_px(cx + y, cy + x); set_px(cx - y, cy + x);
        set_px(cx + y, cy - x); set_px(cx - y, cy - x);
        if (d < 0) {
            d += 2 * x + 3;
        } else {
            d += 2 * (x - y) + 5;
            --y;
        }
        ++x;
    }
}

void draw_cross_rgba(uint8_t* rgba, int w, int h, int cx, int cy, int rad,
                     uint8_t cr, uint8_t cg, uint8_t cb) {
    for (int d = -rad; d <= rad; ++d) {
        int x = cx + d;
        int y = cy + d;
        if (x >= 0 && x < w && cy >= 0 && cy < h) {
            size_t off = (static_cast<size_t>(cy) * w + x) * 4;
            rgba[off + 0] = cr;
            rgba[off + 1] = cg;
            rgba[off + 2] = cb;
            rgba[off + 3] = 255;
        }
        if (cx >= 0 && cx < w && y >= 0 && y < h) {
            size_t off = (static_cast<size_t>(y) * w + cx) * 4;
            rgba[off + 0] = cr;
            rgba[off + 1] = cg;
            rgba[off + 2] = cb;
            rgba[off + 3] = 255;
        }
    }
}

} // namespace

TrackerEngine::TrackerEngine(ConfigStore& config_store)
    : config_store_(config_store) {}

TrackerEngine::~TrackerEngine() {
    stop();
}

bool TrackerEngine::start() {
    if (running_.load()) return true;

    AppConfig cfg = config_store_.snapshot();
    udp_.start(cfg.udp_ip, cfg.udp_port);
    if (cfg.auto_connect_mouse_api) {
        mouse_.connect(cfg.serial_port_mode);
    }
    abcurves_.init(cfg.abcurves_commitment_ms, static_cast<uint64_t>(std::max(1, cfg.abcurves_seed)));

    running_.store(true);
    move_thread_ = std::thread(&TrackerEngine::move_queue_loop, this);
    detect_thread_ = std::thread(&TrackerEngine::detect_loop, this);
    track_thread_ = std::thread(&TrackerEngine::tracking_loop, this);
    return true;
}

void TrackerEngine::stop() {
    running_.store(false);
    udp_.stop();
    move_q_cv_.notify_all();
    det_slot_cv_.notify_all();
    if (detect_thread_.joinable()) {
        detect_thread_.join();
    }
    if (track_thread_.joinable()) {
        track_thread_.join();
    }
    if (move_thread_.joinable()) {
        move_thread_.join();
    }
    if (trigger_release_at_s_ > 0.0) {
        mouse_.left(false);
        trigger_release_at_s_ = 0.0;
    }
    mouse_.unlock_all_buttons();
    abcurves_.shutdown();
    mouse_.disconnect();
}

void TrackerEngine::handle_button_mask(const AppConfig& cfg) {
    // 4A: Port of main.py:_handle_button_mask (transition-only serial writes, zero bus flood)
    if (!cfg.button_mask_enabled || !cfg.enableaim) {
        if (had_active_masks_.exchange(false, std::memory_order_relaxed)) {
            mouse_.unlock_all_buttons();
        }
        return;
    }
    if (!mouse_.is_connected()) return;

    const bool want[5] = {
        cfg.mask_left_button,
        cfg.mask_right_button,
        cfg.mask_middle_button,
        cfg.mask_side4_button,
        cfg.mask_side5_button,
    };
    bool any_mask = false;
    for (int i = 0; i < 5; ++i) {
        mouse_.lock_button(i, want[i]);
        any_mask = any_mask || want[i];
    }
    had_active_masks_.store(any_mask, std::memory_order_relaxed);
}

void TrackerEngine::enqueue_move_steps(const std::vector<CoalescedStep>& steps,
                                       int& dropped_dx, int& dropped_dy) {
    dropped_dx = 0;
    dropped_dy = 0;
    if (steps.empty()) return;
    {
        std::lock_guard<std::mutex> lk(move_q_mutex_);
        for (const auto& s : steps) {
            if (move_q_.size() >= 64) {
                // The cap throws away the tail of a trajectory, but abcurves_ books every step
                // it returns as sent the moment it returns it (abcurves_engine.cpp:798,
                // cum_sent_ += out.total_dx). Silently dropping them leaves cum_sent_
                // overstating what reached the device, and that value drives the inflight
                // subtraction and the world model (:569, :614) -- so the controller
                // under-corrects by the dropped amount for the rest of the session, with
                // nothing that ever reconciles it. Report the loss so the caller can rewind
                // the ledger. Keep counting rather than breaking: the whole tail is lost, and
                // a partial figure would rewind by less than was actually dropped.
                dropped_dx += s.dx;
                dropped_dy += s.dy;
                continue;
            }
            move_q_.push_back(s);
        }
    }
    move_q_cv_.notify_one();
}

void TrackerEngine::flush_move_queue(int& flushed_dx, int& flushed_dy) {
    flushed_dx = 0;
    flushed_dy = 0;
    std::lock_guard<std::mutex> lk(move_q_mutex_);
    for (const auto& s : move_q_) {
        flushed_dx += s.dx;
        flushed_dy += s.dy;
    }
    move_q_.clear();
}

void TrackerEngine::move_queue_loop() {
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (running_.load(std::memory_order_relaxed)) {
        CoalescedStep step{};
        {
            std::unique_lock<std::mutex> lk(move_q_mutex_);
            move_q_cv_.wait_for(lk, std::chrono::milliseconds(20), [&] {
                return !move_q_.empty() || !running_.load(std::memory_order_relaxed);
            });
            if (!running_.load(std::memory_order_relaxed)) break;
            if (move_q_.empty()) continue;
            step = move_q_.front();
            move_q_.pop_front();
        }

        if (step.dx != 0 || step.dy != 0) {
            mouse_.move(step.dx, step.dy);
        }

        // High-resolution QPC hybrid sleep + pause-spin for genuine 1.00 ms 1 kHz cadence
        if (step.delay_sec > 0.0001) {
            const double t_step0 = now_sec();
            const double target_t = t_step0 + step.delay_sec;
            if (step.delay_sec > 0.0025) {
                Sleep(static_cast<DWORD>((step.delay_sec - 0.002) * 1000.0));
            }
            while (now_sec() < target_t && running_.load(std::memory_order_relaxed)) {
                _mm_pause();
            }
            const double actual_ms = (now_sec() - t_step0) * 1000.0;
            if (actual_ms > 0.1 && actual_ms < 20.0) {
                double prev = tick_1khz_ms_.load(std::memory_order_relaxed);
                tick_1khz_ms_.store(prev * 0.85 + actual_ms * 0.15, std::memory_order_relaxed);
            }
        }
    }

    timeEndPeriod(1);
}

bool TrackerEngine::reconnect_udp() {
    AppConfig cfg = config_store_.snapshot();
    return udp_.start(cfg.udp_ip, cfg.udp_port);
}

bool TrackerEngine::reconnect_mouse() {
    AppConfig cfg = config_store_.snapshot();
    return mouse_.connect(cfg.serial_port_mode);
}

bool TrackerEngine::switch_mouse_4m() {
    return mouse_.switch_to_4m();
}

bool TrackerEngine::toggle_aim_state() {
    bool expected = aim_toggle_state_.load(std::memory_order_relaxed);
    while (!aim_toggle_state_.compare_exchange_weak(expected, !expected, std::memory_order_acq_rel)) {
    }
    const bool next = !expected;
    const AppConfig cfg = config_store_.snapshot();
    if (cfg.aimbot_activation_type == "toggle") {
        aim_armed_.store(cfg.enableaim && next, std::memory_order_relaxed);
    }
    return next;
}

void TrackerEngine::set_aim_toggle_state(bool active) {
    aim_toggle_state_.store(active, std::memory_order_relaxed);
    const AppConfig cfg = config_store_.snapshot();
    if (cfg.aimbot_activation_type == "toggle") {
        aim_armed_.store(cfg.enableaim && active, std::memory_order_relaxed);
    }
}

void TrackerEngine::emergency_unlock_locks() {
    mouse_.unlock_all_buttons();
    had_active_masks_.store(false, std::memory_order_relaxed);
    config_store_.mutate([](AppConfig& c) {
        c.button_mask_enabled = false;
        c.mask_left_button = false;
        c.mask_right_button = false;
        c.mask_middle_button = false;
        c.mask_side4_button = false;
        c.mask_side5_button = false;
        c.mouse_lock_main_x = false;
        c.mouse_lock_main_y = false;
    });
    config_store_.save(config_store_.loaded_path());
}

bool TrackerEngine::update_aim_activation(const AppConfig& cfg) {
    static constexpr int kMouseVk[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    const int aim_btn = std::clamp(cfg.selected_mouse_button, 0, 4);
    const bool host_down = (GetAsyncKeyState(kMouseVk[aim_btn]) & 0x8000) != 0;
    const bool host_rising = host_down && !prev_host_aim_btn_;
    prev_host_aim_btn_ = host_down;

    bool aim_active = false;
    if (cfg.aimbot_activation_type == "toggle") {
        const uint64_t seq = mouse_.button_press_seq(aim_btn);
        if (seq != last_aim_btn_seq_ || host_rising) {
            last_aim_btn_seq_ = seq;
            if (cfg.enableaim) {
                bool expected = aim_toggle_state_.load(std::memory_order_relaxed);
                while (!aim_toggle_state_.compare_exchange_weak(expected, !expected, std::memory_order_acq_rel)) {
                }
            }
        }
        aim_active = cfg.enableaim && aim_toggle_state_.load(std::memory_order_relaxed);
    } else if (cfg.aimbot_activation_type == "hold_disable") {
        const bool btn_down = mouse_.is_button_pressed(aim_btn) || host_down;
        aim_active = cfg.enableaim && !btn_down;
    } else {
        const bool btn_down = mouse_.is_button_pressed(aim_btn) || host_down;
        aim_active = cfg.enableaim && btn_down;
    }

    aim_armed_.store(aim_active, std::memory_order_relaxed);
    return aim_active;
}

void TrackerEngine::update_preview(const BgrFrame& frame, const DetectionResult& det, const AppConfig& cfg) {
    if ((!cfg.show_preview && !show_preview_.load(std::memory_order_relaxed)) ||
        frame.width <= 0 || frame.height <= 0) return;

    const int w = frame.width;
    const int h = frame.height;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
    for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
        rgba[i * 4 + 0] = frame.bgr[i * 3 + 2]; // R
        rgba[i * 4 + 1] = frame.bgr[i * 3 + 1]; // G
        rgba[i * 4 + 2] = frame.bgr[i * 3 + 0]; // B
        rgba[i * 4 + 3] = 255;
    }

    // Draw dynamic FOV ROI border (subtle teal) if cropped
    if (det.roi_x0 > 0 || det.roi_y0 > 0) {
        draw_rect_rgba(rgba.data(), w, h, Rect{det.roi_x0, det.roi_y0, det.width, det.height},
                       40, 120, 130);
    }

    // Draw crosshair center
    draw_cross_rgba(rgba.data(), w, h, w / 2, h / 2, 4, 255, 255, 255);

    // Draw the FOV in the shape that is actually being tested against
    int fov_r = static_cast<int>(std::lround(cfg.fovsize));
    if (fov_r > 2) {
        if (cfg.fov_shape == "square") {
            draw_rect_rgba(rgba.data(), w, h,
                           Rect{w / 2 - fov_r, h / 2 - fov_r, fov_r * 2, fov_r * 2},
                           0, 255, 255);
        } else {
            draw_circle_rgba(rgba.data(), w, h, w / 2, h / 2, fov_r, 0, 255, 255);
        }
    }

    // Draw targets & estimated heads
    for (size_t i = 0; i < det.targets.size(); ++i) {
        const auto& t = det.targets[i];
        bool primary = (i == 0);
        draw_rect_rgba(rgba.data(), w, h, t.bbox,
                       primary ? 0 : 255, primary ? 255 : 200, primary ? 128 : 0);
        draw_cross_rgba(rgba.data(), w, h,
                        static_cast<int>(std::lround(t.head_x)),
                        static_cast<int>(std::lround(t.head_y)),
                        3, 255, 50, 50);
    }

    std::lock_guard<std::mutex> lk(preview_mutex_);
    preview_.width = w;
    preview_.height = h;
    preview_.seq += 1;
    preview_.rgba.swap(rgba);
}

void TrackerEngine::detect_loop() {
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    BgrFrame frame;
    uint64_t last_seq = 0;

    while (running_.load(std::memory_order_relaxed)) {
        AppConfig cfg = config_store_.snapshot();
        int wait_ms = std::clamp(static_cast<int>(1000.0 / std::max(15, cfg.target_fps)), 2, 16);

        bool got_frame = udp_.wait_next_frame(last_seq, wait_ms, frame);
        if (!got_frame) continue;

        last_seq = frame.seq;

        // Read lock target state (written by tracking_loop via atomics)
        bool locked = has_locked_target_.load(std::memory_order_acquire);
        float lx = locked_x_.load(std::memory_order_relaxed);
        float ly = locked_y_.load(std::memory_order_relaxed);

        DetectionResult det = detector_.detect(
            frame.bgr.data(), frame.width, frame.height, cfg,
            locked, lx, ly, true);

        if (cfg.anti_smoke_enabled && !det.targets.empty()) {
            det.targets = AntiSmokeFilter::filter(det.targets, det, true);
        }

        if (cfg.enable_target_temporal_smoothing) {
            if (!det.targets.empty()) {
                det.targets = target_smoother_.stabilize(
                    det.targets, frame.width * 0.5f, frame.height * 0.5f, cfg,
                    cfg.target_ema_alpha, cfg.target_switch_frames, cfg.target_switch_radius);
            } else {
                target_smoother_.reset();
            }
        }

        auto udp_st = udp_.stats();
        double eff_lag_s = lag_estimator_.update(udp_st.decode_ms, 0.15, det.detect_ms);

        // Post to detection slot for tracking_loop (single-slot, latest-only)
        {
            std::lock_guard<std::mutex> lk(det_slot_mutex_);
            det_slot_.frame = std::move(frame);
            det_slot_.detection = std::move(det);
            det_slot_.config = std::move(cfg);
            det_slot_.effective_lag_s = eff_lag_s;
            det_slot_.decode_ms = udp_st.decode_ms;
            det_slot_.has_data = true;
        }
        det_slot_cv_.notify_one();
    }

    timeEndPeriod(1);
}

void TrackerEngine::tracking_loop() {
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

    double prev_t = now_sec();
    double fps_t0 = prev_t;
    int track_frames = 0;
    double last_preview_t = 0.0;

    while (running_.load(std::memory_order_relaxed)) {
        // Consume detection result from detect_loop (or timeout for aim polling)
        BgrFrame frame;
        DetectionResult det;
        AppConfig cfg;
        double eff_lag_s = 0.0;
        double slot_decode_ms = 0.0;
        bool got_detection = false;
        {
            std::unique_lock<std::mutex> lk(det_slot_mutex_);
            int wait_ms = 8;
            if (trigger_release_at_s_ > 0.0) {
                double rem_ms = (trigger_release_at_s_ - now_sec()) * 1000.0;
                wait_ms = std::clamp(static_cast<int>(std::ceil(rem_ms)), 1, wait_ms);
            }
            det_slot_cv_.wait_for(lk, std::chrono::milliseconds(wait_ms), [&] {
                return det_slot_.has_data || !running_.load(std::memory_order_relaxed);
            });
            if (!running_.load(std::memory_order_relaxed)) break;
            if (det_slot_.has_data) {
                frame = std::move(det_slot_.frame);
                det = std::move(det_slot_.detection);
                cfg = std::move(det_slot_.config);
                eff_lag_s = det_slot_.effective_lag_s;
                slot_decode_ms = det_slot_.decode_ms;
                det_slot_.has_data = false;
                got_detection = true;
            }
        }

        if (!got_detection) {
            cfg = config_store_.snapshot();
        }
        mouse_.set_use_sendinput_fallback(cfg.mouse_api == "SendInput");
        handle_button_mask(cfg);

        double t_now = now_sec();
        double dt = t_now - prev_t;
        prev_t = t_now;

        // Non-blocking Triggerbot release
        if (trigger_release_at_s_ > 0.0 && t_now >= trigger_release_at_s_) {
            mouse_.left(false);
            trigger_release_at_s_ = 0.0;
        }

        // Update toggle/hold activation state on EVERY tick
        const bool aim_active = update_aim_activation(cfg);

        if (!got_detection) {
            auto us = udp_.stats();
            std::lock_guard<std::mutex> lk(telem_mutex_);
            telem_.udp_connected = us.connected;
            telem_.mouse_connected = mouse_.is_connected();
            telem_.abcurves_ready = abcurves_.is_ready();
            telem_.abcurves_status = abcurves_.status_text();
            telem_.aim_toggled_on = aim_toggle_state_.load(std::memory_order_relaxed);
            telem_.aim_armed = aim_armed_.load(std::memory_order_relaxed);
            telem_.rx_fps = us.rx_fps;
            telem_.decode_ms = us.decode_ms;
            telem_.frame_age_ms = us.frame_age_ms;
            telem_.drained_drops = us.drained_drops;
            telem_.reassembly_drops = us.reassembly_drops;
            telem_.udp_loss_rate = us.loss_rate;
            telem_.udp_connection_state = us.connection_state;
            telem_.decoder_ready = us.decoder_ready;
            telem_.decoder_backend = us.decoder_backend;
            telem_.udp_endpoint = us.bound_endpoint;
            telem_.mouse_port = mouse_.connected_port();
            telem_.mouse_baud = mouse_.connected_baud();
            telem_.mouse_error = mouse_.last_error();
            continue;
        }

        // 2. Hardware mouse VK table for triggerbot
        static constexpr int kMouseVk[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};

        // 3. Aim movement (ABCurves 1 kHz native pipeline OR PID/Normal)
        const double aim_t0 = now_sec();
        const bool is_firing = mouse_.is_button_pressed(0) || ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
        const float eff_deadzone = cfg.deadzone_fovsize + (is_firing ? std::max(0.0f, cfg.firing_deadzone_boost) : 0.0f);
        if (aim_active) {
            // Pick best target inside active FOV (det.targets is already lock-prioritized)
            const DetectedTarget* best = nullptr;
            float best_score = -1.0f;
            for (const auto& cand : det.targets) {
                if (cand.dist_to_center > cfg.fovsize) continue;
                float prox = 1.0f - (cand.dist_to_center / std::max(1.0f, cfg.fovsize));
                float area = static_cast<float>(cand.bbox.area());
                float area_score = std::min(0.3f, area / 10000.0f);
                float score = prox + area_score;
                if (score > best_score) {
                    best_score = score;
                    best = &cand;
                }
            }

            if (best != nullptr) {
                missing_target_frames_ = 0;
                locked_x_.store(best->head_x, std::memory_order_relaxed);
                locked_y_.store(best->head_y, std::memory_order_relaxed);
                has_locked_target_.store(true, std::memory_order_release);

                float err_x = cfg.mouse_lock_main_x ? 0.0f : (best->head_x - frame.width * 0.5f);
                float err_y = cfg.mouse_lock_main_y ? 0.0f : (best->head_y - frame.height * 0.5f);

                // Distance-adaptive speed changes how fast the aim travels, never how far it
                // believes it has to go. err_x/err_y are the pixels remaining to the target and
                // every consumer treats them as exactly that -- abcurves_.step takes them as
                // dx_px and converts straight to mouse counts (abcurves_engine.cpp:522,
                // init_tx = dx_px * cpx_x). Multiplying them told the trajectory model the
                // target stood somewhere it does not: at a far target's 2.0 that is a
                // proportional loop at gain 2 around the true error, re-measured and
                // re-inflated every frame, which is the textbook overshoot condition. Scaling
                // the speed knobs reaches the same "close on distant targets faster" intent
                // with the position left honest. cfg is this frame's own copy (declared at the
                // top of the loop), so the scaling cannot accumulate across frames.
                if (cfg.distance_adaptive_speed && best->bbox.h > 0) {
                    const float ref_h = 40.0f;
                    const float ratio = std::clamp(static_cast<float>(best->bbox.h) / ref_h, 0.5f, 2.0f);
                    const float m = 1.0f / ratio;
                    // Only the active mode reads its own pair. Re-clamped to the same bounds
                    // clamp_config enforces, so scaling can never push a knob out of range.
                    cfg.abcurves_x_speed = std::clamp(cfg.abcurves_x_speed * m, 0.1f, 6.0f);
                    cfg.abcurves_y_speed = std::clamp(cfg.abcurves_y_speed * m, 0.1f, 6.0f);
                    cfg.normal_x_speed = std::clamp(cfg.normal_x_speed * m, 0.05f, 10.0f);
                    cfg.normal_y_speed = std::clamp(cfg.normal_y_speed * m, 0.05f, 10.0f);
                    cfg.pid_x_speed = std::clamp(cfg.pid_x_speed * m, 0.01f, 20.0f);
                    cfg.pid_y_speed = std::clamp(cfg.pid_y_speed * m, 0.01f, 20.0f);
                    cfg.wm_max_step = std::clamp(cfg.wm_max_step * m, 1.0f, 200.0f);
                }

                // Zone-X horizontal gain: near/mid/far multipliers smoothstepped by how far
                // off-target the aim is horizontally (config.cpp:216). It returns 1.0 when the
                // knob is off, so this is a no-op then. It is a SPEED gain, so it scales the
                // speed knobs -- scaling err_x instead would lie to the trajectory model about
                // where the target is, which is the bug 8e2b1ef removed. X axis only, and so
                // it cannot reach WindMouse: wm_max_step is isotropic, and bending it would
                // move the vertical aim too.
                const float zone_x_mult = compute_zone_x_multiplier(std::abs(err_x), cfg);
                if (zone_x_mult != 1.0f) {
                    cfg.abcurves_x_speed = std::clamp(cfg.abcurves_x_speed * zone_x_mult, 0.1f, 6.0f);
                    cfg.normal_x_speed = std::clamp(cfg.normal_x_speed * zone_x_mult, 0.05f, 10.0f);
                    cfg.pid_x_speed = std::clamp(cfg.pid_x_speed * zone_x_mult, 0.01f, 20.0f);
                }

                const float dist = fov_distance(err_x, err_y, cfg);

                if (cfg.mode == "ABCurves" && abcurves_.is_ready()) {
                    if (cfg.deadzone_fov_enabled && dist <= eff_deadzone) {
                        int fdx = 0, fdy = 0;
                        flush_move_queue(fdx, fdy);
                        abcurves_.rewind_flushed(fdx, fdy);
                        abcurves_.hold(t_now);
                    } else {
                        int fdx = 0, fdy = 0;
                        bool backlog_high = false;
                        {
                            std::lock_guard<std::mutex> lk(move_q_mutex_);
                            backlog_high = (move_q_.size() >= 24);
                        }
                        if (backlog_high || abcurves_.peek_needs_flush(err_x, err_y, t_now, cfg)) {
                            flush_move_queue(fdx, fdy);
                        }
                        AbCurvesOutput res = abcurves_.step(err_x, err_y, t_now, cfg, fdx, fdy, eff_lag_s);
                        if (!res.steps.empty()) {
                            for (auto& s : res.steps) {
                                if (cfg.mouse_lock_main_x) s.dx = 0;
                                if (cfg.mouse_lock_main_y) s.dy = 0;
                            }
                            int ddx = 0, ddy = 0;
                            enqueue_move_steps(res.steps, ddx, ddy);
                            abcurves_.rewind_flushed(ddx, ddy);
                        }
                    }
                } else if (cfg.mode == "WindMouse") {
                    if (cfg.deadzone_fov_enabled && dist <= eff_deadzone) {
                        int fdx = 0, fdy = 0;
                        flush_move_queue(fdx, fdy);
                        windmouse_.reset();
                    } else {
                        int fdx = 0, fdy = 0;
                        flush_move_queue(fdx, fdy);
                        auto steps = windmouse_.generate_path(err_x, err_y, cfg);
                        for (auto& s : steps) {
                            if (cfg.mouse_lock_main_x) s.dx = 0;
                            if (cfg.mouse_lock_main_y) s.dy = 0;
                        }
                        int ddx = 0, ddy = 0;  // WindMouse keeps no sent-ledger to rewind
                        enqueue_move_steps(steps, ddx, ddy);
                    }
                } else {
                    // ABCurves and WindMouse gate on eff_deadzone just above, but
                    // AimController re-derives the deadzone from cfg, so the firing boost
                    // silently did nothing in Normal/PID/Flick. Hand it the same value the
                    // other two branches use. cfg is this frame's own copy, so this cannot
                    // leak into the stored config or across frames.
                    cfg.deadzone_fovsize = eff_deadzone;
                    AimStep step = aim_.compute(err_x, err_y, dt, cfg);
                    if (cfg.mouse_lock_main_x) step.dx = 0;
                    if (cfg.mouse_lock_main_y) step.dy = 0;
                    if (step.dx != 0 || step.dy != 0) {
                        mouse_.move(step.dx, step.dy);
                    }
                }
            } else {
                // Grace window (4 frames ~28ms) prevents 1-frame flicker/muzzle-flash from wiping the 1 kHz curve
                ++missing_target_frames_;
                if (missing_target_frames_ >= 4) {
                    has_locked_target_.store(false, std::memory_order_relaxed);
                    aim_.reset();
                    int fdx = 0, fdy = 0;
                    flush_move_queue(fdx, fdy);
                    abcurves_.reset();
                }
            }
        } else {
            has_locked_target_.store(false, std::memory_order_relaxed);
            missing_target_frames_ = 0;
            aim_.reset();
            int fdx = 0, fdy = 0;
            flush_move_queue(fdx, fdy);
            abcurves_.reset();
        }
        const double aim_ms_now = (now_sec() - aim_t0) * 1000.0;

        // 3B. Feed per-frame profiling rolling averages
        if (cfg.profiling_enabled) {
            prof_decode_.push(slot_decode_ms);
            prof_detect_.push(det.detect_ms);
            prof_aim_.push(aim_ms_now);
            prof_total_.push(slot_decode_ms + det.detect_ms + aim_ms_now);
        }

        // 4. Triggerbot (non-blocking hold/release so TrackingThread stays @ 144 Hz)
        if (cfg.trigger_enabled && trigger_release_at_s_ <= 0.0) {
            int t_btn = std::clamp(cfg.trigger_button, 0, 4);
            bool trig_btn = mouse_.is_button_pressed(t_btn) || ((GetAsyncKeyState(kMouseVk[t_btn]) & 0x8000) != 0);
            int center_px = HsvDetector::count_center_roi_pixels(det, cfg.trigger_roi_size);
            if (trigger_.update(center_px, t_now, cfg, trig_btn)) {
                mouse_.left(true);
                const double hold_ms = std::clamp(cfg.trigger_hold_min_ms, 15.0f, 120.0f);
                trigger_release_at_s_ = t_now + hold_ms * 0.001;
            }
        }

        // 5. Optional preview frame (throttled to ~30 Hz)
        if ((cfg.show_preview || show_preview_.load(std::memory_order_relaxed)) &&
            (t_now - last_preview_t >= 0.033)) {
            last_preview_t = t_now;
            update_preview(frame, det, cfg);
        }

        // 6. Update telemetry
        ++track_frames;
        if (t_now - fps_t0 >= 0.25) {
            double tfps = static_cast<double>(track_frames) / (t_now - fps_t0);
            track_frames = 0;
            fps_t0 = t_now;
            auto us = udp_.stats();
            const double live_age_ms = (frame.recv_ts_sec > 0.0)
                                           ? std::max(0.0, (now_sec() - frame.recv_ts_sec) * 1000.0)
                                           : us.frame_age_ms;
            std::lock_guard<std::mutex> lk(telem_mutex_);
            telem_.udp_connected = us.connected;
            telem_.mouse_connected = mouse_.is_connected();
            telem_.abcurves_ready = abcurves_.is_ready();
            telem_.abcurves_status = abcurves_.status_text();
            telem_.aim_toggled_on = aim_toggle_state_.load(std::memory_order_relaxed);
            telem_.aim_armed = aim_armed_.load(std::memory_order_relaxed);
            telem_.rx_fps = us.rx_fps;
            telem_.track_fps = tfps;
            telem_.decode_ms = us.decode_ms;
            telem_.detect_ms = det.detect_ms;
            telem_.aim_ms = aim_ms_now;
            telem_.frame_age_ms = live_age_ms;
            telem_.drained_drops = us.drained_drops;
            telem_.reassembly_drops = us.reassembly_drops;
            telem_.udp_loss_rate = us.loss_rate;
            telem_.udp_connection_state = us.connection_state;
            telem_.effective_lag_ms = lag_estimator_.lag_seconds() * 1000.0;
            telem_.tick_1khz_ms = tick_1khz_ms_.load(std::memory_order_relaxed);
            telem_.target_count = static_cast<int>(det.targets.size());
            telem_.frame_width = frame.width;
            telem_.frame_height = frame.height;
            telem_.has_target = has_locked_target_.load(std::memory_order_acquire);
            if (telem_.has_target) {
                telem_.target_dx = locked_x_.load(std::memory_order_relaxed) - frame.width * 0.5f;
                telem_.target_dy = locked_y_.load(std::memory_order_relaxed) - frame.height * 0.5f;
            } else {
                telem_.target_dx = 0.0f;
                telem_.target_dy = 0.0f;
            }
            telem_.decoder_ready = us.decoder_ready;
            telem_.decoder_backend = us.decoder_backend;
            telem_.udp_endpoint = us.bound_endpoint;
            telem_.mouse_port = mouse_.connected_port();
            telem_.mouse_baud = mouse_.connected_baud();
            telem_.mouse_error = mouse_.last_error();

            telem_.profiling_enabled = cfg.profiling_enabled;
            telem_.avg_decode_ms = prof_decode_.avg();
            telem_.avg_detect_ms = prof_detect_.avg();
            telem_.avg_aim_ms = prof_aim_.avg();
            telem_.avg_total_ms = prof_total_.avg();
            telem_.max_total_ms = prof_total_.max_val();
        }
    }

    timeEndPeriod(1);
}

EngineTelemetry TrackerEngine::telemetry() const {
    std::lock_guard<std::mutex> lk(telem_mutex_);
    return telem_;
}

bool TrackerEngine::copy_preview_if_newer(uint64_t last_seq, PreviewFrameRgba& out) const {
    std::lock_guard<std::mutex> lk(preview_mutex_);
    if (preview_.seq == last_seq || preview_.rgba.empty()) {
        return false;
    }
    out = preview_;
    return true;
}

} // namespace mousebot
