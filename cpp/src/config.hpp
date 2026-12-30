#pragma once

#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace mousebot {

struct HsvRange {
    uint8_t h_min = 120;
    uint8_t s_min = 95;
    uint8_t v_min = 70;
    uint8_t h_max = 160;
    uint8_t s_max = 255;
    uint8_t v_max = 255;
};

struct AppConfig {
    // Capture (xUDP_OBS)
    std::string udp_ip = "192.168.10.25";
    int udp_port = 5000;
    int target_fps = 240;
    bool udp_fov_enabled = false;
    int udp_fov = 144;

    // Detection (HSV)
    std::string color = "custom"; // "purple", "yellow", "red", "custom"
    int custom_hsv_min_h = 120;
    int custom_hsv_min_s = 95;
    int custom_hsv_min_v = 70;
    int custom_hsv_max_h = 160;
    int custom_hsv_max_s = 255;
    int custom_hsv_max_v = 255;

    std::string detection_morph_mode = "legacy"; // "stable" or "legacy"
    int detection_close_kernel = 5;
    int detection_legacy_kernel_h = 9;
    int detection_legacy_dilate_iterations = 1;
    int detection_min_width = 6;
    int detection_min_height = 8;
    int detection_min_bbox_area = 120;
    int detection_min_contour_area = 40;
    int detection_edge_reject_area = 220;
    int detection_edge_min_contour_area = 140;
    int detection_edge_min_side = 10;
    int detection_border_margin = 1;
    int detection_merge_distance = 28;
    int min_detection_bbox_area = 150;
    float detection_min_fill_ratio = 0.16f;
    float detection_min_aspect = 0.12f;
    float detection_max_aspect = 2.8f;
    bool detection_upright_filter_enabled = true;
    bool detection_hollow_filter_enabled = true;
    bool detection_anti_vfx_enabled = true;
    bool detection_disable_empty_fallback = true;
    bool anti_smoke_enabled = true;
    bool use_gpu_detect = false; // GPU-accelerated HSV range check (DirectCompute)
    bool dynamic_capture_lag_enabled = true;
    float head_estimate_ratio = 0.095f;
    int head_refine_min_pixels = 20;
    bool enable_target_temporal_smoothing = true;
    float target_ema_alpha = 0.35f;
    int target_switch_frames = 3;
    float target_switch_radius = 18.0f;

    // Main Aim
    bool enableaim = true;
    std::string mode = "ABCurves"; // ABCurves, PID, Normal, WindMouse, Flick
    std::string aim_type = "head"; // head, body, nearest
    std::string aimbot_activation_type = "toggle"; // toggle, hold_enable, hold_disable
    int selected_mouse_button = 4; // 0=L, 1=R, 2=M, 3=S4, 4=S5
    float fovsize = 16.0f;
    std::string fov_shape = "circle"; // "circle" or "square"
    bool deadzone_fov_enabled = true;
    float deadzone_fovsize = 2.5f;
    float firing_deadzone_boost = 1.5f;
    bool zone_x_speed_enabled = true;
    float zone_x_near_px = 5.0f;
    float zone_x_far_px = 12.5f;
    float zone_x_near_mult = 0.80f;
    float zone_x_mid_mult = 1.00f;
    float zone_x_far_mult = 1.18f;
    float aim_offset_x = 0.0f;
    float aim_offset_y = 1.5f;
    bool aim_offset_distance_scaling = true;
    float aim_offset_ref_height = 64.0f;
    bool mouse_lock_main_x = false;
    bool mouse_lock_main_y = false;
    bool distance_adaptive_speed = false;

    // ABCurves params
    float in_game_sens = 0.23f;
    float mouse_dpi = 1100.0f;
    int abcurves_commitment_ms = 16; // 8, 16, or 32
    float abcurves_x_speed = 1.32f;
    float abcurves_y_speed = 0.94f;
    float abcurves_max_step = 35.0f;
    int abcurves_seed = 942;
    bool velocity_lead_enabled = true;
    float velocity_lead_gain = 0.18f;
    float velocity_lead_max_px = 3.5f;

    // 4A: Button Masking (MAKCU km.lock_*)
    bool button_mask_enabled = false;
    bool mask_left_button = false;
    bool mask_right_button = false;
    bool mask_middle_button = false;
    bool mask_side4_button = false;
    bool mask_side5_button = false;

    // PID / Normal params
    float pid_kp = 3.7f;
    float pid_ki = 13.0f;
    float pid_kd = 0.05f;
    float pid_x_speed = 2.403f;
    float pid_y_speed = 0.247f;
    float pid_max_output = 32.84f;
    float normal_x_speed = 0.65f;
    float normal_y_speed = 0.45f;
    float normalsmooth = 12.0f;
    float normalsmoothfov = 30.0f;
    float max_step = 35.0f;

    // WindMouse params
    float wm_gravity = 9.0f;
    float wm_wind = 3.0f;
    float wm_min_delay = 0.001f;
    float wm_max_delay = 0.003f;
    float wm_max_step = 15.0f;
    float wm_min_step = 2.0f;
    float wm_distance_threshold = 50.0f;

    // Triggerbot params
    bool trigger_enabled = false;
    std::string trigger_activation_type = "hold_enable"; // hold_enable, hold_disable, toggle
    int trigger_button = 3; // S4 default
    float tbfovsize = 5.0f;
    int trigger_roi_size = 8;
    int trigger_confirm_frames = 2;
    int trigger_min_pixels = 4;
    float trigger_min_ratio = 0.03f;
    float trigger_delay_min_ms = 80.0f;
    float trigger_delay_max_ms = 150.0f;
    float trigger_hold_min_ms = 40.0f;
    float trigger_hold_max_ms = 60.0f;
    float trigger_cooldown_min_ms = 0.0f;
    float trigger_cooldown_max_ms = 0.0f;

    // Mouse (Serial / SendInput)
    std::string mouse_api = "Serial"; // "Serial" or "SendInput"
    std::string serial_port_mode = "Auto"; // "Auto" or "COMx"
    bool auto_connect_mouse_api = true;

    // UI / Preview
    bool show_preview = false;

    // Profiling
    bool profiling_enabled = true;
};

// Distance from the crosshair under the active FOV shape. Every gate must measure with
// this one function: a square FOV wants the Chebyshev distance so the gates agree with
// the box the preview draws, and three separate copies of that ternary had already
// drifted apart once -- the deadzone kept measuring a circle inside a square FOV.
inline float fov_distance(float dx, float dy, const AppConfig& cfg) {
    const float ax = dx < 0.0f ? -dx : dx;
    const float ay = dy < 0.0f ? -dy : dy;
    return cfg.fov_shape == "square" ? (ax > ay ? ax : ay) : std::hypot(ax, ay);
}

// Compute C1 smoothstep Zone X horizontal gain multiplier from |err_x| in pixels.
float compute_zone_x_multiplier(float abs_err_x, const AppConfig& cfg);

class ConfigStore {
public:
    bool load(const std::string& path);
    // overlay_only: keep an existing profile file to the keys it already lists.
    bool save(const std::string& path, bool overlay_only = false) const;

    // Multi-profile support (scans profiles/*.json with 1.5s metadata cache)
    std::vector<std::string> list_profiles() const;
    bool load_profile_overlay(const std::string& profile_name);
    bool save_profile(const std::string& profile_name);
    bool delete_profile(const std::string& profile_name);
    std::string profile_note(const std::string& profile_name) const;
    static bool is_valid_profile_name(const std::string& name);
    static bool is_valid_serial_port_mode(const std::string& mode);
    static void clamp_config(AppConfig& c);
    std::string active_profile() const;

    AppConfig snapshot() const;
    void update(const AppConfig& cfg);
    template <typename Fn>
    AppConfig mutate(Fn&& fn) {
        std::lock_guard<std::mutex> lk(mutex_);
        fn(cfg_);
        clamp_config(cfg_);
        return cfg_;
    }

    std::string loaded_path() const;

private:
    mutable std::mutex mutex_;
    AppConfig cfg_;
    std::string path_ = "config.json";
    std::string active_profile_ = "Default";
    std::string active_profile_note_;

    mutable std::vector<std::string> cached_profiles_;
    mutable double cached_profiles_at_s_ = -10.0;
    void invalidate_profiles_cache_locked() const;
};

} // namespace mousebot
