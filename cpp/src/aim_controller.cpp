#include "aim_controller.hpp"

#include <algorithm>
#include <cmath>

namespace mousebot {

void AimController::reset() {
    integral_x_ = 0.0f;
    integral_y_ = 0.0f;
    prev_err_x_ = 0.0f;
    prev_err_y_ = 0.0f;
    has_prev_ = false;
    carry_x_ = 0.0f;
    carry_y_ = 0.0f;
}

AimStep AimController::compute(float err_x, float err_y, double dt_sec, const AppConfig& cfg) {
    AimStep out{};
    // Same metric the detector used for dist_to_center, so a square FOV holds the
    // aim at the same boundary the target selection already accepted it inside.
    const float dist = (cfg.fov_shape == "square")
                           ? std::max(std::abs(err_x), std::abs(err_y))
                           : std::hypot(err_x, err_y);

    // Outside FOV or inside deadzone -> reset PID integral and hold steady
    if (dist > cfg.fovsize || (cfg.deadzone_fov_enabled && dist <= cfg.deadzone_fovsize)) {
        integral_x_ *= 0.5f;
        integral_y_ *= 0.5f;
        has_prev_ = false;
        return out;
    }

    const float dt = static_cast<float>(std::clamp(dt_sec, 0.001, 0.05));
    float fx = 0.0f;
    float fy = 0.0f;

    if (cfg.mode == "Normal") {
        fx = err_x * cfg.normal_x_speed;
        fy = err_y * cfg.normal_y_speed;
    } else {
        // PID (also used as native low-latency fallback when mode is PID/ABCurves)
        const float max_i = 50.0f;
        integral_x_ = std::clamp(integral_x_ + err_x * dt, -max_i, max_i);
        integral_y_ = std::clamp(integral_y_ + err_y * dt, -max_i, max_i);

        float deriv_x = has_prev_ ? (err_x - prev_err_x_) / dt : 0.0f;
        float deriv_y = has_prev_ ? (err_y - prev_err_y_) / dt : 0.0f;
        prev_err_x_ = err_x;
        prev_err_y_ = err_y;
        has_prev_ = true;

        // Scale down raw pixel PID output to per-frame delta
        const float raw_x = cfg.pid_kp * err_x + cfg.pid_ki * integral_x_ + cfg.pid_kd * deriv_x;
        const float raw_y = cfg.pid_kp * err_y + cfg.pid_ki * integral_y_ + cfg.pid_kd * deriv_y;

        fx = (raw_x * 0.04f) * cfg.pid_x_speed;
        fy = (raw_y * 0.04f) * cfg.pid_y_speed;

        const float max_out = std::max(1.0f, std::min(cfg.pid_max_output, cfg.max_step));
        fx = std::clamp(fx, -max_out, max_out);
        fy = std::clamp(fy, -max_out, max_out);
    }

    // Subpixel carry accumulation
    carry_x_ += fx;
    carry_y_ += fy;
    int ix = static_cast<int>(std::trunc(carry_x_));
    int iy = static_cast<int>(std::trunc(carry_y_));
    carry_x_ -= static_cast<float>(ix);
    carry_y_ -= static_cast<float>(iy);

    const int max_s = std::max(1, static_cast<int>(cfg.max_step));
    ix = std::clamp(ix, -max_s, max_s);
    iy = std::clamp(iy, -max_s, max_s);

    out.dx = ix;
    out.dy = iy;
    out.moved = (ix != 0 || iy != 0);
    return out;
}

void TriggerbotController::reset() {
    confirm_streak_ = 0;
    next_allowed_sec_ = 0.0;
}

bool TriggerbotController::update(int center_pixels, double now_sec,
                                  const AppConfig& cfg, bool trigger_active) {
    if (!cfg.trigger_enabled || !trigger_active) {
        confirm_streak_ = 0;
        return false;
    }

    if (center_pixels >= std::max(1, cfg.trigger_min_pixels)) {
        ++confirm_streak_;
    } else {
        confirm_streak_ = 0;
        return false;
    }

    if (confirm_streak_ >= std::max(1, cfg.trigger_confirm_frames) &&
        now_sec >= next_allowed_sec_) {
        confirm_streak_ = 0;
        double cooldown_ms = std::max(20.0f, cfg.trigger_delay_min_ms);
        next_allowed_sec_ = now_sec + cooldown_ms * 0.001;
        return true;
    }
    return false;
}

} // namespace mousebot
