#include "config.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace mousebot {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

template <typename T>
void read_opt(const json& j, const char* key, T& dst) {
    auto it = j.find(key);
    if (it != j.end() && !it->is_null()) {
        try {
            dst = it->get<T>();
        } catch (...) {
        }
    }
}

int clamp_int(int v, int lo, int hi) {
    return std::max(lo, std::min(hi, v));
}

void apply_json_to_config(const json& j, AppConfig& c) {
    read_opt(j, "udp_ip", c.udp_ip);
    read_opt(j, "udp_port", c.udp_port);
    read_opt(j, "target_fps", c.target_fps);
    read_opt(j, "udp_fov_enabled", c.udp_fov_enabled);
    read_opt(j, "udp_fov", c.udp_fov);

    read_opt(j, "color", c.color);
    read_opt(j, "custom_hsv_min_h", c.custom_hsv_min_h);
    read_opt(j, "custom_hsv_min_s", c.custom_hsv_min_s);
    read_opt(j, "custom_hsv_min_v", c.custom_hsv_min_v);
    read_opt(j, "custom_hsv_max_h", c.custom_hsv_max_h);
    read_opt(j, "custom_hsv_max_s", c.custom_hsv_max_s);
    read_opt(j, "custom_hsv_max_v", c.custom_hsv_max_v);

    read_opt(j, "detection_morph_mode", c.detection_morph_mode);
    read_opt(j, "detection_open_kernel", c.detection_open_kernel);
    read_opt(j, "detection_close_kernel", c.detection_close_kernel);
    read_opt(j, "detection_mask_blur", c.detection_mask_blur);
    read_opt(j, "detection_legacy_kernel_h", c.detection_legacy_kernel_h);
    read_opt(j, "detection_legacy_dilate_iterations", c.detection_legacy_dilate_iterations);
    read_opt(j, "detection_min_width", c.detection_min_width);
    read_opt(j, "detection_min_height", c.detection_min_height);
    read_opt(j, "detection_min_bbox_area", c.detection_min_bbox_area);
    read_opt(j, "detection_min_contour_area", c.detection_min_contour_area);
    read_opt(j, "detection_edge_reject_area", c.detection_edge_reject_area);
    read_opt(j, "detection_edge_min_contour_area", c.detection_edge_min_contour_area);
    read_opt(j, "detection_edge_min_side", c.detection_edge_min_side);
    read_opt(j, "detection_border_margin", c.detection_border_margin);
    read_opt(j, "detection_merge_distance", c.detection_merge_distance);
    read_opt(j, "min_detection_bbox_area", c.min_detection_bbox_area);
    read_opt(j, "detection_min_fill_ratio", c.detection_min_fill_ratio);
    read_opt(j, "detection_min_aspect", c.detection_min_aspect);
    read_opt(j, "detection_max_aspect", c.detection_max_aspect);
    read_opt(j, "detection_upright_filter_enabled", c.detection_upright_filter_enabled);
    read_opt(j, "detection_hollow_filter_enabled", c.detection_hollow_filter_enabled);
    read_opt(j, "detection_anti_vfx_enabled", c.detection_anti_vfx_enabled);
    read_opt(j, "detection_disable_empty_fallback", c.detection_disable_empty_fallback);
    read_opt(j, "anti_smoke_enabled", c.anti_smoke_enabled);
    read_opt(j, "hsv_lighting_guard_enabled", c.hsv_lighting_guard_enabled);
    read_opt(j, "dynamic_capture_lag_enabled", c.dynamic_capture_lag_enabled);
    read_opt(j, "head_estimate_ratio", c.head_estimate_ratio);
    read_opt(j, "head_refine_min_pixels", c.head_refine_min_pixels);
    read_opt(j, "enable_target_temporal_smoothing", c.enable_target_temporal_smoothing);

    read_opt(j, "enableaim", c.enableaim);
    read_opt(j, "mode", c.mode);
    read_opt(j, "aim_type", c.aim_type);
    read_opt(j, "aimbot_activation_type", c.aimbot_activation_type);
    read_opt(j, "selected_mouse_button", c.selected_mouse_button);
    read_opt(j, "fovsize", c.fovsize);
    read_opt(j, "ads_fov_enabled", c.ads_fov_enabled);
    read_opt(j, "ads_fovsize", c.ads_fovsize);
    read_opt(j, "deadzone_fov_enabled", c.deadzone_fov_enabled);
    read_opt(j, "deadzone_fovsize", c.deadzone_fovsize);
    read_opt(j, "firing_deadzone_boost", c.firing_deadzone_boost);
    read_opt(j, "aim_offsetX", c.aim_offset_x);
    read_opt(j, "aim_offsetY", c.aim_offset_y);
    read_opt(j, "aim_offset_x", c.aim_offset_x);
    read_opt(j, "aim_offset_y", c.aim_offset_y);
    read_opt(j, "aim_offset_distance_scaling", c.aim_offset_distance_scaling);
    read_opt(j, "aim_offset_ref_height", c.aim_offset_ref_height);
    read_opt(j, "mouse_lock_main_x", c.mouse_lock_main_x);
    read_opt(j, "mouse_lock_main_y", c.mouse_lock_main_y);

    read_opt(j, "enableaim_sec", c.enableaim_sec);
    read_opt(j, "mode_sec", c.mode_sec);
    read_opt(j, "aim_type_sec", c.aim_type_sec);
    read_opt(j, "aimbot_activation_type_sec", c.aimbot_activation_type_sec);
    read_opt(j, "selected_mouse_button_sec", c.selected_mouse_button_sec);
    read_opt(j, "fovsize_sec", c.fovsize_sec);
    read_opt(j, "deadzone_fov_enabled_sec", c.deadzone_fov_enabled_sec);
    read_opt(j, "deadzone_fovsize_sec", c.deadzone_fovsize_sec);

    read_opt(j, "in_game_sens", c.in_game_sens);
    read_opt(j, "mouse_dpi", c.mouse_dpi);
    read_opt(j, "abcurves_commitment_ms", c.abcurves_commitment_ms);
    read_opt(j, "abcurves_x_speed", c.abcurves_x_speed);
    read_opt(j, "abcurves_y_speed", c.abcurves_y_speed);
    read_opt(j, "abcurves_max_step", c.abcurves_max_step);
    read_opt(j, "abcurves_seed", c.abcurves_seed);
    read_opt(j, "velocity_lead_enabled", c.velocity_lead_enabled);
    read_opt(j, "velocity_lead_gain", c.velocity_lead_gain);
    read_opt(j, "velocity_lead_max_px", c.velocity_lead_max_px);

    read_opt(j, "button_mask_enabled", c.button_mask_enabled);
    read_opt(j, "mask_left_button", c.mask_left_button);
    read_opt(j, "mask_right_button", c.mask_right_button);
    read_opt(j, "mask_middle_button", c.mask_middle_button);
    read_opt(j, "mask_side4_button", c.mask_side4_button);
    read_opt(j, "mask_side5_button", c.mask_side5_button);

    read_opt(j, "pid_kp", c.pid_kp);
    read_opt(j, "pid_ki", c.pid_ki);
    read_opt(j, "pid_kd", c.pid_kd);
    read_opt(j, "pid_x_speed", c.pid_x_speed);
    read_opt(j, "pid_y_speed", c.pid_y_speed);
    read_opt(j, "pid_max_output", c.pid_max_output);
    read_opt(j, "normal_x_speed", c.normal_x_speed);
    read_opt(j, "normal_y_speed", c.normal_y_speed);
    read_opt(j, "normalsmooth", c.normalsmooth);
    read_opt(j, "normalsmoothfov", c.normalsmoothfov);
    c.max_step = c.abcurves_max_step;
    read_opt(j, "max_step", c.max_step);

    read_opt(j, "wm_gravity", c.wm_gravity);
    read_opt(j, "wm_wind", c.wm_wind);
    read_opt(j, "wm_min_delay", c.wm_min_delay);
    read_opt(j, "wm_max_delay", c.wm_max_delay);
    read_opt(j, "wm_max_step", c.wm_max_step);
    read_opt(j, "wm_min_step", c.wm_min_step);
    read_opt(j, "wm_distance_threshold", c.wm_distance_threshold);
    read_opt(j, "bezier_segments", c.bezier_segments);
    read_opt(j, "bezier_ctrl_x", c.bezier_ctrl_x);
    read_opt(j, "bezier_ctrl_y", c.bezier_ctrl_y);
    read_opt(j, "bezier_delay", c.bezier_delay);
    read_opt(j, "bezier_speed", c.bezier_speed);

    read_opt(j, "ncaf_near_radius", c.ncaf_near_radius);
    read_opt(j, "ncaf_snap_radius", c.ncaf_snap_radius);
    read_opt(j, "ncaf_alpha", c.ncaf_alpha);
    read_opt(j, "ncaf_snap_boost", c.ncaf_snap_boost);
    read_opt(j, "ncaf_max_step", c.ncaf_max_step);
    read_opt(j, "ncaf_min_speed_multiplier", c.ncaf_min_speed_multiplier);
    read_opt(j, "ncaf_max_speed_multiplier", c.ncaf_max_speed_multiplier);

    read_opt(j, "enablercs", c.enablercs);
    read_opt(j, "rcs_keybind", c.rcs_keybind);
    read_opt(j, "rcs_activation_delay", c.rcs_activation_delay);
    read_opt(j, "rcs_rapid_click_threshold", c.rcs_rapid_click_threshold);
    read_opt(j, "rcs_pull_speed", c.rcs_pull_speed);
    read_opt(j, "rcs_release_y_enabled", c.rcs_release_y_enabled);
    read_opt(j, "rcs_release_y_duration", c.rcs_release_y_duration);

    read_opt(j, "trigger_enabled", c.trigger_enabled);
    read_opt(j, "trigger_button", c.trigger_button);
    read_opt(j, "trigger_type", c.trigger_type);
    read_opt(j, "trigger_activation_type", c.trigger_activation_type);
    read_opt(j, "tbfovsize", c.tbfovsize);
    read_opt(j, "trigger_roi_size", c.trigger_roi_size);
    read_opt(j, "trigger_confirm_frames", c.trigger_confirm_frames);
    read_opt(j, "trigger_min_pixels", c.trigger_min_pixels);
    read_opt(j, "trigger_min_ratio", c.trigger_min_ratio);
    read_opt(j, "rgb_color_profile", c.rgb_color_profile);
    read_opt(j, "trigger_strafe_mode", c.trigger_strafe_mode);
    read_opt(j, "trigger_strafe_manual_neutral_ms", c.trigger_strafe_manual_neutral_ms);

    read_opt(j, "enable_magnet_trigger", c.enable_magnet_trigger);
    read_opt(j, "magnet_activation_type", c.magnet_activation_type);
    read_opt(j, "magnet_keybind", c.magnet_keybind);
    read_opt(j, "magnet_fov", c.magnet_fov);
    read_opt(j, "magnet_fire_radius", c.magnet_fire_radius);
    read_opt(j, "magnet_pull_x", c.magnet_pull_x);
    read_opt(j, "magnet_pull_y", c.magnet_pull_y);
    read_opt(j, "magnet_cooldown_ms", c.magnet_cooldown_ms);
    read_opt(j, "magnet_trigger_confirm_frames", c.magnet_trigger_confirm_frames);
    read_opt(j, "magnet_trigger_hold_min", c.magnet_trigger_hold_min_ms);
    read_opt(j, "magnet_trigger_hold_max", c.magnet_trigger_hold_max_ms);

    read_opt(j, "mouse_api", c.mouse_api);
    read_opt(j, "serial_port_mode", c.serial_port_mode);
    read_opt(j, "auto_connect_mouse_api", c.auto_connect_mouse_api);

    ConfigStore::clamp_config(c);
}

fs::path resolve_profiles_dir(const std::string& config_path) {
    fs::path base = fs::path(config_path).parent_path();
    if (base.empty()) base = ".";
    fs::path pdir = base / "profiles";
    if (fs::is_directory(pdir)) return pdir;
    if (fs::is_directory("profiles")) return "profiles";
    return pdir;
}

} // namespace

bool ConfigStore::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        std::lock_guard<std::mutex> lk(mutex_);
        path_ = path;
        return false;
    }

    json j;
    try {
        in >> j;
    } catch (...) {
        return false;
    }

    AppConfig c;
    apply_json_to_config(j, c);

    std::lock_guard<std::mutex> lk(mutex_);
    cfg_ = c;
    path_ = path;
    return true;
}

bool ConfigStore::save(const std::string& path) const {
    AppConfig c = snapshot();

    json j = json::object();
    {
        std::ifstream in(path);
        if (in.is_open()) {
            try {
                in >> j;
                if (!j.is_object()) j = json::object();
            } catch (...) {
                j = json::object();
            }
        }
    }

    j["udp_ip"] = c.udp_ip;
    j["udp_port"] = c.udp_port;
    j["target_fps"] = c.target_fps;
    j["udp_fov_enabled"] = c.udp_fov_enabled;
    j["udp_fov"] = c.udp_fov;

    j["color"] = c.color;
    j["custom_hsv_min_h"] = c.custom_hsv_min_h;
    j["custom_hsv_min_s"] = c.custom_hsv_min_s;
    j["custom_hsv_min_v"] = c.custom_hsv_min_v;
    j["custom_hsv_max_h"] = c.custom_hsv_max_h;
    j["custom_hsv_max_s"] = c.custom_hsv_max_s;
    j["custom_hsv_max_v"] = c.custom_hsv_max_v;

    j["detection_morph_mode"] = c.detection_morph_mode;
    j["detection_merge_distance"] = c.detection_merge_distance;
    j["detection_upright_filter_enabled"] = c.detection_upright_filter_enabled;
    j["detection_hollow_filter_enabled"] = c.detection_hollow_filter_enabled;
    j["detection_anti_vfx_enabled"] = c.detection_anti_vfx_enabled;
    j["anti_smoke_enabled"] = c.anti_smoke_enabled;
    j["hsv_lighting_guard_enabled"] = c.hsv_lighting_guard_enabled;
    j["dynamic_capture_lag_enabled"] = c.dynamic_capture_lag_enabled;
    j["enable_target_temporal_smoothing"] = c.enable_target_temporal_smoothing;
    j["head_estimate_ratio"] = c.head_estimate_ratio;

    j["enableaim"] = c.enableaim;
    j["mode"] = c.mode;
    j["aim_type"] = c.aim_type;
    j["aimbot_activation_type"] = c.aimbot_activation_type;
    j["selected_mouse_button"] = c.selected_mouse_button;
    j["fovsize"] = c.fovsize;
    j["ads_fov_enabled"] = c.ads_fov_enabled;
    j["ads_fovsize"] = c.ads_fovsize;
    j["deadzone_fov_enabled"] = c.deadzone_fov_enabled;
    j["deadzone_fovsize"] = c.deadzone_fovsize;
    j["firing_deadzone_boost"] = c.firing_deadzone_boost;
    j["aim_offsetX"] = c.aim_offset_x;
    j["aim_offsetY"] = c.aim_offset_y;
    j["mouse_lock_main_x"] = c.mouse_lock_main_x;
    j["mouse_lock_main_y"] = c.mouse_lock_main_y;

    j["enableaim_sec"] = c.enableaim_sec;
    j["mode_sec"] = c.mode_sec;
    j["fovsize_sec"] = c.fovsize_sec;
    j["selected_mouse_button_sec"] = c.selected_mouse_button_sec;

    j["in_game_sens"] = c.in_game_sens;
    j["mouse_dpi"] = c.mouse_dpi;
    j["abcurves_commitment_ms"] = c.abcurves_commitment_ms;
    j["abcurves_x_speed"] = c.abcurves_x_speed;
    j["abcurves_y_speed"] = c.abcurves_y_speed;
    j["abcurves_max_step"] = c.abcurves_max_step;
    j["abcurves_seed"] = c.abcurves_seed;
    j["velocity_lead_enabled"] = c.velocity_lead_enabled;
    j["velocity_lead_gain"] = c.velocity_lead_gain;
    j["velocity_lead_max_px"] = c.velocity_lead_max_px;

    j["button_mask_enabled"] = c.button_mask_enabled;
    j["mask_left_button"] = c.mask_left_button;
    j["mask_right_button"] = c.mask_right_button;
    j["mask_middle_button"] = c.mask_middle_button;
    j["mask_side4_button"] = c.mask_side4_button;
    j["mask_side5_button"] = c.mask_side5_button;

    j["pid_kp"] = c.pid_kp;
    j["pid_ki"] = c.pid_ki;
    j["pid_kd"] = c.pid_kd;
    j["pid_x_speed"] = c.pid_x_speed;
    j["pid_y_speed"] = c.pid_y_speed;
    j["pid_max_output"] = c.pid_max_output;
    j["normal_x_speed"] = c.normal_x_speed;
    j["normal_y_speed"] = c.normal_y_speed;
    j["normalsmooth"] = c.normalsmooth;
    j["normalsmoothfov"] = c.normalsmoothfov;
    j["max_step"] = c.max_step;

    j["wm_gravity"] = c.wm_gravity;
    j["wm_wind"] = c.wm_wind;
    j["wm_min_delay"] = c.wm_min_delay;
    j["wm_max_delay"] = c.wm_max_delay;
    j["wm_max_step"] = c.wm_max_step;
    j["wm_min_step"] = c.wm_min_step;
    j["wm_distance_threshold"] = c.wm_distance_threshold;
    j["bezier_segments"] = c.bezier_segments;
    j["bezier_ctrl_x"] = c.bezier_ctrl_x;
    j["bezier_ctrl_y"] = c.bezier_ctrl_y;
    j["bezier_delay"] = c.bezier_delay;
    j["bezier_speed"] = c.bezier_speed;
    j["ncaf_near_radius"] = c.ncaf_near_radius;
    j["ncaf_snap_radius"] = c.ncaf_snap_radius;
    j["ncaf_alpha"] = c.ncaf_alpha;
    j["ncaf_snap_boost"] = c.ncaf_snap_boost;
    j["ncaf_max_step"] = c.ncaf_max_step;

    j["enablercs"] = c.enablercs;
    j["rcs_keybind"] = c.rcs_keybind;
    j["rcs_activation_delay"] = c.rcs_activation_delay;
    j["rcs_rapid_click_threshold"] = c.rcs_rapid_click_threshold;
    j["rcs_pull_speed"] = c.rcs_pull_speed;
    j["rcs_release_y_enabled"] = c.rcs_release_y_enabled;
    j["rcs_release_y_duration"] = c.rcs_release_y_duration;

    j["trigger_enabled"] = c.trigger_enabled;
    j["trigger_button"] = c.trigger_button;
    j["trigger_type"] = c.trigger_type;
    j["trigger_activation_type"] = c.trigger_activation_type;
    j["tbfovsize"] = c.tbfovsize;
    j["trigger_roi_size"] = c.trigger_roi_size;
    j["trigger_confirm_frames"] = c.trigger_confirm_frames;
    j["trigger_min_pixels"] = c.trigger_min_pixels;
    j["trigger_min_ratio"] = c.trigger_min_ratio;
    j["rgb_color_profile"] = c.rgb_color_profile;
    j["trigger_strafe_mode"] = c.trigger_strafe_mode;

    j["enable_magnet_trigger"] = c.enable_magnet_trigger;
    j["magnet_activation_type"] = c.magnet_activation_type;
    j["magnet_keybind"] = c.magnet_keybind;
    j["magnet_fov"] = c.magnet_fov;
    j["magnet_fire_radius"] = c.magnet_fire_radius;
    j["magnet_pull_x"] = c.magnet_pull_x;
    j["magnet_pull_y"] = c.magnet_pull_y;
    j["magnet_cooldown_ms"] = c.magnet_cooldown_ms;

    j["mouse_api"] = c.mouse_api;
    j["serial_port_mode"] = c.serial_port_mode;

    // Atomic write via temp file + replace so concurrent readers never see half-written JSON
    const std::string tmp_path = path + ".tmp";
    {
        std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out << j.dump(2) << "\n";
        out.flush();
        if (!out.good()) return false;
    }
    std::error_code ec;
    fs::rename(tmp_path, path, ec);
    if (ec) {
        // Fallback overwrite on Windows when target exists
        fs::copy_file(tmp_path, path, fs::copy_options::overwrite_existing, ec);
        std::error_code rm_ec;
        fs::remove(tmp_path, rm_ec);
        if (ec) return false;
    }
    return true;
}

bool ConfigStore::is_valid_serial_port_mode(const std::string& mode) {
    if (mode.empty() || mode.size() > 16) return false;
    std::string up = mode;
    for (char& ch : up) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    }
    if (up == "AUTO") return true;
    if (up.size() >= 4 && up.size() <= 6 && up.rfind("COM", 0) == 0) {
        for (size_t i = 3; i < up.size(); ++i) {
            if (up[i] < '0' || up[i] > '9') return false;
        }
        return true;
    }
    return false;
}

void ConfigStore::clamp_config(AppConfig& c) {
    if (c.aimbot_activation_type != "toggle" &&
        c.aimbot_activation_type != "hold_enable" &&
        c.aimbot_activation_type != "hold_disable") {
        c.aimbot_activation_type = "toggle";
    }
    if (c.detection_morph_mode != "legacy" && c.detection_morph_mode != "stable") {
        c.detection_morph_mode = "legacy";
    }
    if (c.color != "purple" && c.color != "yellow" && c.color != "red" && c.color != "custom") {
        c.color = "custom";
    }
    if (c.mouse_api != "Serial" && c.mouse_api != "SendInput") {
        c.mouse_api = "Serial";
    }
    if (!is_valid_serial_port_mode(c.serial_port_mode)) {
        c.serial_port_mode = "Auto";
    }
    if (c.abcurves_commitment_ms != 8 && c.abcurves_commitment_ms != 16 && c.abcurves_commitment_ms != 32) {
        c.abcurves_commitment_ms = 16;
    }
    c.selected_mouse_button = clamp_int(c.selected_mouse_button, 0, 4);
    c.trigger_button = clamp_int(c.trigger_button, 0, 4);
    c.fovsize = std::clamp(c.fovsize, 2.0f, 320.0f);
    c.deadzone_fovsize = std::clamp(c.deadzone_fovsize, 0.0f, 60.0f);
    c.firing_deadzone_boost = std::clamp(c.firing_deadzone_boost, 0.0f, 20.0f);
    c.head_estimate_ratio = std::clamp(c.head_estimate_ratio, 0.05f, 0.40f);
    c.in_game_sens = std::clamp(c.in_game_sens, 0.01f, 10.0f);
    c.mouse_dpi = std::clamp(c.mouse_dpi, 100.0f, 25600.0f);
    c.abcurves_x_speed = std::clamp(c.abcurves_x_speed, 0.1f, 6.0f);
    c.abcurves_y_speed = std::clamp(c.abcurves_y_speed, 0.1f, 6.0f);
    c.abcurves_max_step = std::clamp(c.abcurves_max_step, 1.0f, 200.0f);
    c.velocity_lead_gain = std::clamp(c.velocity_lead_gain, 0.0f, 2.0f);
    c.velocity_lead_max_px = std::clamp(c.velocity_lead_max_px, 0.0f, 30.0f);
    c.aim_offset_x = std::clamp(c.aim_offset_x, -40.0f, 40.0f);
    c.aim_offset_y = std::clamp(c.aim_offset_y, -40.0f, 40.0f);
    c.normal_x_speed = std::clamp(c.normal_x_speed, 0.05f, 10.0f);
    c.normal_y_speed = std::clamp(c.normal_y_speed, 0.05f, 10.0f);
    c.normalsmooth = std::clamp(c.normalsmooth, 1.0f, 60.0f);
    c.max_step = std::clamp(c.max_step, 1.0f, 200.0f);
    c.udp_port = clamp_int(c.udp_port, 1, 65535);
    c.target_fps = clamp_int(c.target_fps, 15, 1000);
    c.trigger_roi_size = clamp_int(c.trigger_roi_size, 2, 64);
    c.trigger_min_pixels = clamp_int(c.trigger_min_pixels, 1, 500);
    c.trigger_confirm_frames = clamp_int(c.trigger_confirm_frames, 1, 20);
    c.custom_hsv_min_h = clamp_int(c.custom_hsv_min_h, 0, 179);
    c.custom_hsv_max_h = clamp_int(c.custom_hsv_max_h, 0, 179);
    if (c.custom_hsv_min_h > c.custom_hsv_max_h) std::swap(c.custom_hsv_min_h, c.custom_hsv_max_h);
    c.custom_hsv_min_s = clamp_int(c.custom_hsv_min_s, 0, 255);
    c.custom_hsv_max_s = clamp_int(c.custom_hsv_max_s, 0, 255);
    if (c.custom_hsv_min_s > c.custom_hsv_max_s) std::swap(c.custom_hsv_min_s, c.custom_hsv_max_s);
    c.custom_hsv_min_v = clamp_int(c.custom_hsv_min_v, 0, 255);
    c.custom_hsv_max_v = clamp_int(c.custom_hsv_max_v, 0, 255);
    if (c.custom_hsv_min_v > c.custom_hsv_max_v) std::swap(c.custom_hsv_min_v, c.custom_hsv_max_v);
}

bool ConfigStore::is_valid_profile_name(const std::string& name) {
    if (name.empty() || name.size() > 64) return false;
    if (name.front() == '.' || name.back() == '.' || name.find("..") != std::string::npos) return false;
    for (unsigned char ch : name) {
        bool ok = (ch >= 'A' && ch <= 'Z') ||
                  (ch >= 'a' && ch <= 'z') ||
                  (ch >= '0' && ch <= '9') ||
                  ch == '_' || ch == '-' || ch == '.';
        if (!ok) return false;
    }
    // Block Win32 reserved device names (e.g. CON, PRN, AUX, NUL, COM1, LPT1)
    std::string stem = name;
    size_t dot = stem.find('.');
    if (dot != std::string::npos) stem = stem.substr(0, dot);
    for (char& ch : stem) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    }
    static constexpr const char* kReserved[] = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    for (const char* r : kReserved) {
        if (stem == r) return false;
    }
    return true;
}

std::vector<std::string> ConfigStore::list_profiles() const {
    std::vector<std::string> names = {"Default"};
    fs::path pdir = resolve_profiles_dir(loaded_path());
    std::error_code ec;
    if (fs::is_directory(pdir, ec)) {
        for (const auto& entry : fs::directory_iterator(pdir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_symlink(ec) && entry.is_regular_file(ec) && entry.path().extension() == ".json") {
                std::string stem = entry.path().stem().string();
                if (stem != "Default" && is_valid_profile_name(stem)) names.push_back(stem);
            }
        }
    }
    return names;
}

bool ConfigStore::load_profile_overlay(const std::string& profile_name) {
    if (!is_valid_profile_name(profile_name)) return false;
    if (profile_name == "Default") {
        bool ok = load(loaded_path());
        std::lock_guard<std::mutex> lk(mutex_);
        active_profile_ = "Default";
        return ok;
    }
    fs::path pfile = resolve_profiles_dir(loaded_path()) / (profile_name + ".json");
    std::ifstream in(pfile);
    if (!in.is_open()) return false;
    json j;
    try {
        in >> j;
    } catch (...) {
        return false;
    }
    std::lock_guard<std::mutex> lk(mutex_);
    // Preserve hardware/HSV/UDP settings (matches profile_manager.py safe Aim-only overlay)
    AppConfig merged = cfg_;
    std::string keep_ip = merged.udp_ip;
    int keep_port = merged.udp_port;
    std::string keep_color = merged.color;
    int kh0 = merged.custom_hsv_min_h, kh1 = merged.custom_hsv_max_h;
    int ks0 = merged.custom_hsv_min_s, ks1 = merged.custom_hsv_max_s;
    int kv0 = merged.custom_hsv_min_v, kv1 = merged.custom_hsv_max_v;
    std::string keep_serial = merged.serial_port_mode;
    std::string keep_api = merged.mouse_api;

    apply_json_to_config(j, merged);

    merged.udp_ip = keep_ip;
    merged.udp_port = keep_port;
    merged.color = keep_color;
    merged.custom_hsv_min_h = kh0; merged.custom_hsv_max_h = kh1;
    merged.custom_hsv_min_s = ks0; merged.custom_hsv_max_s = ks1;
    merged.custom_hsv_min_v = kv0; merged.custom_hsv_max_v = kv1;
    merged.serial_port_mode = keep_serial;
    merged.mouse_api = keep_api;

    cfg_ = merged;
    active_profile_ = profile_name;
    return true;
}

bool ConfigStore::save_profile(const std::string& profile_name) const {
    if (!is_valid_profile_name(profile_name)) return false;
    if (profile_name == "Default") {
        return save(loaded_path());
    }
    fs::path pdir = resolve_profiles_dir(loaded_path());
    std::error_code ec;
    fs::create_directories(pdir, ec);
    return save((pdir / (profile_name + ".json")).string());
}

std::string ConfigStore::active_profile() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return active_profile_;
}

AppConfig ConfigStore::snapshot() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return cfg_;
}

void ConfigStore::update(const AppConfig& cfg) {
    std::lock_guard<std::mutex> lk(mutex_);
    cfg_ = cfg;
}

std::string ConfigStore::loaded_path() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return path_;
}

} // namespace mousebot
