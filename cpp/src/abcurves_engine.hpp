#pragma once

#include "config.hpp"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace mousebot {

struct CoalescedStep {
    int dx = 0;
    int dy = 0;
    double delay_sec = 0.001;
};

struct AbCurvesOutput {
    std::vector<CoalescedStep> steps;
    int total_dx = 0;
    int total_dy = 0;
    bool flush_pending = false;
    bool used_native = false;
};

// Native C ABI v1.5 wrapper around abcurves.dll (8/16/32ms embedded models + embedded H80 renderer)
// plus the closed-loop CVM controller (eDPI scaling, capture-lag inflight subtraction,
// direction-reversal onset seeding, and anti-recoil budget capping).
class AbCurvesController {
public:
    AbCurvesController();
    ~AbCurvesController();

    AbCurvesController(const AbCurvesController&) = delete;
    AbCurvesController& operator=(const AbCurvesController&) = delete;

    // Load abcurves.dll and initialize embedded model + renderer for commitment_ms (8, 16, or 32)
    bool init(int commitment_ms, uint64_t seed);
    void shutdown();

    bool is_ready() const { return ready_; }
    int loaded_commitment_ms() const { return commitment_ms_; }
    std::string status_text() const { return status_text_; }

    // Called when target is acquired and aim is active
    AbCurvesOutput step(float dx_px, float dy_px, double now_sec,
                        const AppConfig& cfg,
                        int flushed_dx_on_turn = 0, int flushed_dy_on_turn = 0,
                        double effective_lag_s = 0.028);

    // Notify controller of unexecuted steps flushed from the 1 kHz move queue
    void rewind_flushed(int flushed_dx, int flushed_dy);

    // Soft settle inside deadzone FOV
    void hold(double now_sec);

    // Full session reset when inactive / target lost
    void reset();

    // Check if next step would trigger a direction reversal requiring queue flush
    bool peek_needs_flush(float dx_px, float dy_px, double now_sec, const AppConfig& cfg) const;

private:
    struct Impl;
    Impl* impl_ = nullptr;

    bool ready_ = false;
    int commitment_ms_ = 16;
    uint64_t seed_ = 942;
    std::string status_text_ = "Not loaded";

    // Closed-loop controller state (ported from abcurves_controller.py)
    bool active_ = false;
    bool was_held_ = false;
    double activated_at_s_ = 0.0;
    double last_call_s_ = 0.0;
    int64_t last_t_us_ = 0;
    int cum_sent_x_ = 0;
    int cum_sent_y_ = 0;
    bool has_ema_ = false;
    double ema_tx_ = 0.0;
    double ema_ty_ = 0.0;
    double ema_vx_ = 0.0;
    double ema_vy_ = 0.0;
    double prev_dx_ = 0.0;
    double prev_dy_ = 0.0;
    double last_sent_px_x_ = 0.0;
    double last_sent_px_y_ = 0.0;
    double sig_dx_ = 0.0;
    double sig_dy_ = 0.0;
    double last_turn_x_s_ = -1.0;
    double last_turn_y_s_ = -1.0;
    int zero_frames_ = 0;

    struct SentPoint {
        double ts = 0.0;
        int cx = 0;
        int cy = 0;
    };
    struct WorldPoint {
        double ts = 0.0;
        double wx = 0.0;
        double wy = 0.0;
    };
    std::deque<SentPoint> sent_history_;
    std::deque<WorldPoint> world_history_;

    void lookup_captured_counts(double target_time_s, double& out_x, double& out_y) const;
    static void compute_counts_per_px(const AppConfig& cfg, double& cpx_x, double& cpx_y);
    static int normalize_commitment_ms(int ms);
    bool ensure_model_matches(int commitment_ms, uint64_t seed);
};

} // namespace mousebot
