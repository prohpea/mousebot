#pragma once

#include "config.hpp"
#include "hsv_detector.hpp"

#include <utility>

namespace mousebot {

struct AimStep {
    int dx = 0;
    int dy = 0;
    bool moved = false;
};

class AimController {
public:
    void reset();

    // Compute integer mouse delta from target offset (err_x, err_y) in pixels
    AimStep compute(float err_x, float err_y, double dt_sec, const AppConfig& cfg);

private:
    float integral_x_ = 0.0f;
    float integral_y_ = 0.0f;
    float prev_err_x_ = 0.0f;
    float prev_err_y_ = 0.0f;
    bool has_prev_ = false;

    // Subpixel carry accumulator so tiny smooth movements never stall at 0
    float carry_x_ = 0.0f;
    float carry_y_ = 0.0f;
};

class TriggerbotController {
public:
    void reset();

    // Returns true on the exact frame a click pulse should fire
    bool update(int center_pixels, double now_sec, const AppConfig& cfg, bool trigger_active);

private:
    int confirm_streak_ = 0;
    double next_allowed_sec_ = 0.0;
};

} // namespace mousebot
