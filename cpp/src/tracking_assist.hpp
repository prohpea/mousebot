#pragma once

#include "abcurves_engine.hpp"
#include "config.hpp"
#include "hsv_detector.hpp"

#include <mutex>
#include <random>
#include <vector>

namespace mousebot {

// 1A: WindMouse humanized trajectory generator (exact port of windmouse_smooth.py)
class WindMouseController {
public:
    WindMouseController();

    std::vector<CoalescedStep> generate_path(float dx, float dy, const AppConfig& cfg);
    void reset();

private:
    std::mt19937 rng_;
    double carry_x_ = 0.0;
    double carry_y_ = 0.0;
};

// 2B: Lightweight bbox/mask Anti-Smoke Detector (exact port of anti_smoke_detector.py:is_bbox_plausible)
class AntiSmokeFilter {
public:
    static bool is_bbox_plausible(const Rect& bbox, const DetectionResult& det);
    static std::vector<DetectedTarget> filter(const std::vector<DetectedTarget>& targets,
                                              const DetectionResult& det,
                                              bool enabled);
};

// 2C: Target Hysteresis + EMA Smoother (exact port of target_smoother.py)
class TargetSmoother {
public:
    explicit TargetSmoother(float ema_alpha = 0.35f,
                            int switch_confirm_frames = 3,
                            float switch_radius_px = 18.0f);

    void reset();
    // cfg only to measure dist_to_center with fov_distance: this rewrites the value the
    // detector set, and it runs before the FOV gate, so owning a private metric here
    // silently turned a square FOV back into a circle.
    std::vector<DetectedTarget> stabilize(const std::vector<DetectedTarget>& targets,
                                          float center_x, float center_y, const AppConfig& cfg);
    std::vector<DetectedTarget> stabilize(const std::vector<DetectedTarget>& targets,
                                          float center_x, float center_y, const AppConfig& cfg,
                                          float ema_alpha, int switch_confirm_frames, float switch_radius);

private:
    float ema_alpha_ = 0.35f;
    int switch_confirm_frames_ = 3;
    float switch_radius_px_ = 18.0f;

    bool has_last_ = false;
    float last_x_ = 0.0f;
    float last_y_ = 0.0f;
    Rect last_bbox_{};

    bool has_cand_ = false;
    float cand_x_ = 0.0f;
    float cand_y_ = 0.0f;
    int stable_count_ = 0;
};

// 2E: Dynamic Capture Lag Estimator (exact port of pipeline_profiler.py:CaptureLagEstimator)
class CaptureLagEstimator {
public:
    explicit CaptureLagEstimator(double base_transport_s = 0.024, double alpha = 0.15);

    double update(double decode_ms, double grab_ms, double detect_ms);
    double lag_seconds() const;
    void reset();

private:
    static constexpr double kDefaultLagS = 0.028;
    static constexpr double kMinLagS = 0.010;
    static constexpr double kMaxLagS = 0.065;

    double base_transport_s_ = 0.024;
    double alpha_ = 0.15;
    double lag_s_ = kDefaultLagS;
    mutable std::mutex mutex_;
};

} // namespace mousebot
