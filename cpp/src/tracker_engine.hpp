#pragma once

#include "abcurves_engine.hpp"
#include "aim_controller.hpp"
#include "config.hpp"
#include "hsv_detector.hpp"
#include "serial_mouse.hpp"
#include "tracking_assist.hpp"
#include "xudp_receiver.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mousebot {

class RollingAverage {
public:
    void push(double v) {
        buf_[pos_] = v;
        pos_ = (pos_ + 1) % kN;
        if (count_ < kN) ++count_;
    }
    double avg() const {
        if (count_ == 0) return 0.0;
        double sum = 0.0;
        for (int i = 0; i < count_; ++i) sum += buf_[i];
        return sum / count_;
    }
    double max_val() const {
        double m = 0.0;
        for (int i = 0; i < count_; ++i) m = (buf_[i] > m) ? buf_[i] : m;
        return m;
    }
private:
    static constexpr int kN = 100;
    double buf_[kN] = {};
    int pos_ = 0;
    int count_ = 0;
};

struct EngineTelemetry {
    bool udp_connected = false;
    bool mouse_connected = false;
    bool abcurves_ready = false;
    bool aim_toggled_on = false;
    bool aim_armed = false;
    double rx_fps = 0.0;
    double track_fps = 0.0;
    double decode_ms = 0.0;
    double detect_ms = 0.0;
    double aim_ms = 0.0;
    double frame_age_ms = 0.0;
    double effective_lag_ms = 28.0;
    double tick_1khz_ms = 1.0;
    uint64_t drained_drops = 0;
    uint64_t reassembly_drops = 0;
    double udp_loss_rate = 0.0;
    std::string udp_connection_state;
    int target_count = 0;
    int frame_width = 0;
    int frame_height = 0;
    bool decoder_ready = false;
    std::string decoder_backend;
    std::string abcurves_status;
    std::string udp_endpoint;
    std::string mouse_port;
    int mouse_baud = 0;
    std::string mouse_error;

    // Rolling averages (last 100 frames)
    bool profiling_enabled = true;
    double avg_decode_ms = 0.0;
    double avg_detect_ms = 0.0;
    double avg_aim_ms = 0.0;
    double avg_total_ms = 0.0;
    double max_total_ms = 0.0;

    // Live target position (px offset from frame center)
    bool has_target = false;
    float target_dx = 0.0f;
    float target_dy = 0.0f;
};

struct PreviewFrameRgba {
    int width = 0;
    int height = 0;
    uint64_t seq = 0;
    std::vector<uint8_t> rgba;
};

// Pipeline handoff: detect thread → aim thread (single-slot, latest-only)
struct DetectionSlot {
    BgrFrame frame;
    DetectionResult detection;
    AppConfig config;
    double effective_lag_s = 0.0;
    double decode_ms = 0.0;
    bool has_data = false;
};

class TrackerEngine {
public:
    explicit TrackerEngine(ConfigStore& config_store);
    ~TrackerEngine();

    bool start();
    void stop();

    bool reconnect_udp();
    bool reconnect_mouse();
    bool switch_mouse_4m();

    EngineTelemetry telemetry() const;
    bool copy_preview_if_newer(uint64_t last_seq, PreviewFrameRgba& out) const;
    bool is_mouse_button_pressed(int idx) const { return mouse_.is_button_pressed(idx); }
    void set_show_preview(bool enabled) { show_preview_.store(enabled, std::memory_order_relaxed); }

    // Strictly read-only atomic getters (never mutate toggle state)
    bool is_aim_toggle_active() const { return aim_toggle_state_.load(std::memory_order_relaxed); }
    bool is_aim_armed() const { return aim_armed_.load(std::memory_order_relaxed); }

    // Explicit mutators for UI/API click-to-toggle, emergency unlock, and tests
    bool toggle_aim_state();
    void set_aim_toggle_state(bool active);
    void emergency_unlock_locks();

    // Public only so the suite can pin the drop accounting below; nothing else calls it.
    void enqueue_move_steps(const std::vector<CoalescedStep>& steps,
                            int& dropped_dx, int& dropped_dy);

private:
    bool update_aim_activation(const AppConfig& cfg);
    void detect_loop();
    void tracking_loop();
    void move_queue_loop();
    void handle_button_mask(const AppConfig& cfg);
    void flush_move_queue(int& flushed_dx, int& flushed_dy);
    void update_preview(const BgrFrame& frame, const DetectionResult& det, const AppConfig& cfg);

    ConfigStore& config_store_;
    XUdpReceiver udp_;
    HsvDetector detector_;
    SerialMouse mouse_;
    AimController aim_;
    AbCurvesController abcurves_;
    WindMouseController windmouse_;
    TargetSmoother target_smoother_;
    CaptureLagEstimator lag_estimator_;
    TriggerbotController trigger_;
    std::atomic<bool> had_active_masks_{false};
    std::atomic<bool> show_preview_{false};

    std::atomic<bool> running_{false};
    std::thread detect_thread_;
    std::thread track_thread_;
    std::thread move_thread_;

    // Detection pipeline slot (producer: detect_loop, consumer: tracking_loop)
    std::mutex det_slot_mutex_;
    std::condition_variable det_slot_cv_;
    DetectionSlot det_slot_;

    // 1 kHz humanized step queue for ABCurves
    std::mutex move_q_mutex_;
    std::condition_variable move_q_cv_;
    std::deque<CoalescedStep> move_q_;

    std::atomic<bool> aim_toggle_state_{false};
    std::atomic<bool> aim_armed_{false};
    std::atomic<double> tick_1khz_ms_{1.0};
    uint64_t last_aim_btn_seq_ = 0;
    bool prev_host_aim_btn_ = false;

    // Target lock continuity (atomics: written by tracking_loop, read by detect_loop)
    std::atomic<bool> has_locked_target_{false};
    std::atomic<float> locked_x_{0.0f};
    std::atomic<float> locked_y_{0.0f};
    int missing_target_frames_ = 0;
    double trigger_release_at_s_ = 0.0;

    mutable std::mutex telem_mutex_;
    EngineTelemetry telem_;

    // Per-frame rolling profiler (fed every frame, read at telemetry intervals)
    RollingAverage prof_decode_;
    RollingAverage prof_detect_;
    RollingAverage prof_aim_;
    RollingAverage prof_total_;

    mutable std::mutex preview_mutex_;
    PreviewFrameRgba preview_;
};

} // namespace mousebot
