#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace mousebot {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

double steady_sec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

std::string ascii_lower_copy(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return s;
}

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

float smoothstep01(float t) {
    float x = std::clamp(t, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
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
    read_opt(j, "detection_close_kernel", c.detection_close_kernel);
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
    read_opt(j, "use_gpu_detect", c.use_gpu_detect);
    read_opt(j, "dynamic_capture_lag_enabled", c.dynamic_capture_lag_enabled);
    read_opt(j, "head_estimate_ratio", c.head_estimate_ratio);
    read_opt(j, "head_refine_min_pixels", c.head_refine_min_pixels);
    read_opt(j, "enable_target_temporal_smoothing", c.enable_target_temporal_smoothing);
    read_opt(j, "target_ema_alpha", c.target_ema_alpha);
    read_opt(j, "target_switch_frames", c.target_switch_frames);
    read_opt(j, "target_switch_radius", c.target_switch_radius);

    read_opt(j, "enableaim", c.enableaim);
    read_opt(j, "mode", c.mode);
    read_opt(j, "aim_type", c.aim_type);
    read_opt(j, "aimbot_activation_type", c.aimbot_activation_type);
    read_opt(j, "selected_mouse_button", c.selected_mouse_button);
    read_opt(j, "fovsize", c.fovsize);
    read_opt(j, "fov_shape", c.fov_shape);
    read_opt(j, "deadzone_fov_enabled", c.deadzone_fov_enabled);
    read_opt(j, "deadzone_fovsize", c.deadzone_fovsize);
    read_opt(j, "firing_deadzone_boost", c.firing_deadzone_boost);
    read_opt(j, "zone_x_speed_enabled", c.zone_x_speed_enabled);
    read_opt(j, "zone_x_near_px", c.zone_x_near_px);
    read_opt(j, "zone_x_far_px", c.zone_x_far_px);
    read_opt(j, "zone_x_near_mult", c.zone_x_near_mult);
    read_opt(j, "zone_x_mid_mult", c.zone_x_mid_mult);
    read_opt(j, "zone_x_far_mult", c.zone_x_far_mult);
    read_opt(j, "aim_offsetX", c.aim_offset_x);
    read_opt(j, "aim_offsetY", c.aim_offset_y);
    read_opt(j, "aim_offset_x", c.aim_offset_x);
    read_opt(j, "aim_offset_y", c.aim_offset_y);
    read_opt(j, "aim_offset_distance_scaling", c.aim_offset_distance_scaling);
    read_opt(j, "aim_offset_ref_height", c.aim_offset_ref_height);
    read_opt(j, "mouse_lock_main_x", c.mouse_lock_main_x);
    read_opt(j, "mouse_lock_main_y", c.mouse_lock_main_y);
    read_opt(j, "distance_adaptive_speed", c.distance_adaptive_speed);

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
    if (j.contains("abcurves_max_step") && !j.contains("max_step")) {
        c.max_step = c.abcurves_max_step;
    }
    read_opt(j, "max_step", c.max_step);

    read_opt(j, "wm_gravity", c.wm_gravity);
    read_opt(j, "wm_wind", c.wm_wind);
    read_opt(j, "wm_min_delay", c.wm_min_delay);
    read_opt(j, "wm_max_delay", c.wm_max_delay);
    read_opt(j, "wm_max_step", c.wm_max_step);
    read_opt(j, "wm_min_step", c.wm_min_step);
    read_opt(j, "wm_distance_threshold", c.wm_distance_threshold);

    read_opt(j, "trigger_enabled", c.trigger_enabled);
    read_opt(j, "trigger_button", c.trigger_button);
    read_opt(j, "trigger_activation_type", c.trigger_activation_type);
    read_opt(j, "tbfovsize", c.tbfovsize);
    read_opt(j, "trigger_roi_size", c.trigger_roi_size);
    read_opt(j, "trigger_confirm_frames", c.trigger_confirm_frames);
    read_opt(j, "trigger_min_pixels", c.trigger_min_pixels);
    read_opt(j, "trigger_min_ratio", c.trigger_min_ratio);
    read_opt(j, "trigger_delay_min_ms", c.trigger_delay_min_ms);
    read_opt(j, "trigger_delay_max_ms", c.trigger_delay_max_ms);
    read_opt(j, "trigger_hold_min_ms", c.trigger_hold_min_ms);
    read_opt(j, "trigger_hold_max_ms", c.trigger_hold_max_ms);
    read_opt(j, "trigger_cooldown_min_ms", c.trigger_cooldown_min_ms);
    read_opt(j, "trigger_cooldown_max_ms", c.trigger_cooldown_max_ms);

    read_opt(j, "mouse_api", c.mouse_api);
    read_opt(j, "serial_port_mode", c.serial_port_mode);
    read_opt(j, "auto_connect_mouse_api", c.auto_connect_mouse_api);
    read_opt(j, "show_preview", c.show_preview);
    read_opt(j, "profiling_enabled", c.profiling_enabled);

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

std::string read_note_from_file(const fs::path& file_path) {
    std::ifstream in(file_path);
    if (!in.is_open()) return {};
    json j;
    try {
        in >> j;
    } catch (...) {
        return {};
    }
    if (j.is_object()) {
        auto it = j.find("_profile_note");
        if (it != j.end() && it->is_string()) {
            return it->get<std::string>();
        }
    }
    return {};
}

} // namespace

float compute_zone_x_multiplier(float abs_err_x, const AppConfig& cfg) {
    if (!cfg.zone_x_speed_enabled) return 1.0f;
    const float near_px = std::max(0.5f, cfg.zone_x_near_px);
    const float far_px = std::max(near_px + 0.5f, cfg.zone_x_far_px);
    const float near_m = std::clamp(cfg.zone_x_near_mult, 0.2f, 3.0f);
    const float mid_m = std::clamp(cfg.zone_x_mid_mult, 0.2f, 3.0f);
    const float far_m = std::clamp(cfg.zone_x_far_mult, 0.2f, 3.5f);

    const float mid_px = 0.5f * (near_px + far_px);
    if (abs_err_x <= near_px) {
        return near_m;
    }
    if (abs_err_x <= mid_px) {
        float t = smoothstep01((abs_err_x - near_px) / std::max(0.25f, mid_px - near_px));
        return near_m + t * (mid_m - near_m);
    }
    if (abs_err_x < far_px) {
        float t = smoothstep01((abs_err_x - mid_px) / std::max(0.25f, far_px - mid_px));
        return mid_m + t * (far_m - mid_m);
    }
    return far_m;
}

void ConfigStore::invalidate_profiles_cache_locked() const {
    cached_profiles_.clear();
    cached_profiles_at_s_ = -10.0;
}

bool ConfigStore::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        std::lock_guard<std::mutex> lk(mutex_);
        path_ = path;
        invalidate_profiles_cache_locked();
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
    std::string note;
    if (j.is_object() && j.contains("_profile_note") && j["_profile_note"].is_string()) {
        note = j["_profile_note"].get<std::string>();
    }

    std::lock_guard<std::mutex> lk(mutex_);
    cfg_ = c;
    path_ = path;
    if (active_profile_ == "Default") {
        active_profile_note_ = note;
    }
    invalidate_profiles_cache_locked();
    return true;
}

bool ConfigStore::save(const std::string& path, bool overlay_only) const {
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

    // A profile overlay lists only the knobs it means to pin; every other knob has to keep
    // following config.json, which load_profile_overlay re-reads on every switch. Remember
    // the keys it already carried so the full dump below can be trimmed back to them.
    // A file that does not exist yet has nothing to preserve and is written whole.
    const json pinned = overlay_only ? j : json::object();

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
    j["detection_close_kernel"] = c.detection_close_kernel;
    j["detection_legacy_kernel_h"] = c.detection_legacy_kernel_h;
    j["detection_legacy_dilate_iterations"] = c.detection_legacy_dilate_iterations;
    // Dropped along with the OPEN and median-blur stages of stable morph: both erased a
    // 1-2 px enemy outline outright, so neither knob has anything left to control.
    // save() merges into the file it is handed, so without these they would sit in
    // config.json for good, looking like settings that still do something.
    j.erase("detection_open_kernel");
    j.erase("detection_mask_blur");
    j["detection_min_width"] = c.detection_min_width;
    j["detection_min_height"] = c.detection_min_height;
    j["detection_min_bbox_area"] = c.detection_min_bbox_area;
    j["detection_min_contour_area"] = c.detection_min_contour_area;
    j["detection_edge_reject_area"] = c.detection_edge_reject_area;
    j["detection_edge_min_contour_area"] = c.detection_edge_min_contour_area;
    j["detection_edge_min_side"] = c.detection_edge_min_side;
    j["detection_border_margin"] = c.detection_border_margin;
    j["detection_merge_distance"] = c.detection_merge_distance;
    j["min_detection_bbox_area"] = c.min_detection_bbox_area;
    j["detection_min_fill_ratio"] = c.detection_min_fill_ratio;
    j["detection_min_aspect"] = c.detection_min_aspect;
    j["detection_max_aspect"] = c.detection_max_aspect;
    j["detection_upright_filter_enabled"] = c.detection_upright_filter_enabled;
    j["detection_hollow_filter_enabled"] = c.detection_hollow_filter_enabled;
    j["detection_anti_vfx_enabled"] = c.detection_anti_vfx_enabled;
    j["detection_disable_empty_fallback"] = c.detection_disable_empty_fallback;
    j["anti_smoke_enabled"] = c.anti_smoke_enabled;
    j["use_gpu_detect"] = c.use_gpu_detect;
    j["dynamic_capture_lag_enabled"] = c.dynamic_capture_lag_enabled;
    j["enable_target_temporal_smoothing"] = c.enable_target_temporal_smoothing;
    j["target_ema_alpha"] = c.target_ema_alpha;
    j["target_switch_frames"] = c.target_switch_frames;
    j["target_switch_radius"] = c.target_switch_radius;
    j["head_estimate_ratio"] = c.head_estimate_ratio;
    j["head_refine_min_pixels"] = c.head_refine_min_pixels;

    j["enableaim"] = c.enableaim;
    j["mode"] = c.mode;
    j["aim_type"] = c.aim_type;
    j["aimbot_activation_type"] = c.aimbot_activation_type;
    j["selected_mouse_button"] = c.selected_mouse_button;
    j["fovsize"] = c.fovsize;
    j["fov_shape"] = c.fov_shape;
    j["deadzone_fov_enabled"] = c.deadzone_fov_enabled;
    j["deadzone_fovsize"] = c.deadzone_fovsize;
    j["firing_deadzone_boost"] = c.firing_deadzone_boost;
    j["zone_x_speed_enabled"] = c.zone_x_speed_enabled;
    j["zone_x_near_px"] = c.zone_x_near_px;
    j["zone_x_far_px"] = c.zone_x_far_px;
    j["zone_x_near_mult"] = c.zone_x_near_mult;
    j["zone_x_mid_mult"] = c.zone_x_mid_mult;
    j["zone_x_far_mult"] = c.zone_x_far_mult;
    // Legacy camelCase aliases stay readable on load, but are no longer written: save()
    // merges into the existing file, so an alias left behind would freeze at its old value
    // while aim_offset_x/y moved on, and only read order would decide the winner.
    j.erase("aim_offsetX");
    j.erase("aim_offsetY");
    j["aim_offset_x"] = c.aim_offset_x;
    j["aim_offset_y"] = c.aim_offset_y;
    j["aim_offset_distance_scaling"] = c.aim_offset_distance_scaling;
    j["aim_offset_ref_height"] = c.aim_offset_ref_height;
    j["mouse_lock_main_x"] = c.mouse_lock_main_x;
    j["mouse_lock_main_y"] = c.mouse_lock_main_y;
    j["distance_adaptive_speed"] = c.distance_adaptive_speed;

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

    j["trigger_enabled"] = c.trigger_enabled;
    j["trigger_button"] = c.trigger_button;
    j["trigger_activation_type"] = c.trigger_activation_type;
    j["tbfovsize"] = c.tbfovsize;
    j["trigger_roi_size"] = c.trigger_roi_size;
    j["trigger_confirm_frames"] = c.trigger_confirm_frames;
    j["trigger_min_pixels"] = c.trigger_min_pixels;
    j["trigger_min_ratio"] = c.trigger_min_ratio;
    j["trigger_delay_min_ms"] = c.trigger_delay_min_ms;
    j["trigger_delay_max_ms"] = c.trigger_delay_max_ms;
    j["trigger_hold_min_ms"] = c.trigger_hold_min_ms;
    j["trigger_hold_max_ms"] = c.trigger_hold_max_ms;
    j["trigger_cooldown_min_ms"] = c.trigger_cooldown_min_ms;
    j["trigger_cooldown_max_ms"] = c.trigger_cooldown_max_ms;

    j["mouse_api"] = c.mouse_api;
    j["serial_port_mode"] = c.serial_port_mode;
    j["auto_connect_mouse_api"] = c.auto_connect_mouse_api;
    j["show_preview"] = c.show_preview;
    j["profiling_enabled"] = c.profiling_enabled;

    if (overlay_only) {
        // Every key load_profile_overlay hands back from the live config after applying an
        // overlay. The overlay can never set one of these, so carrying it only misleads
        // whoever reads the file; three of them also describe the machine and its LAN, and
        // profiles/ is tracked. Without this, a profile written whole (a name with no file
        // yet, so nothing to trim back to) takes the lot into the repository.
        for (const char* k : {"udp_ip", "udp_port", "target_fps", "color",
                              "custom_hsv_min_h", "custom_hsv_max_h", "custom_hsv_min_s",
                              "custom_hsv_max_s", "custom_hsv_min_v", "custom_hsv_max_v",
                              "serial_port_mode", "mouse_api", "in_game_sens", "mouse_dpi",
                              "show_preview"}) {
            j.erase(k);
        }

        // A profile pins its own mode, and each branch of the aim dispatch reads only its
        // own family, so a family the pinned mode cannot reach is dead weight in the file.
        // Two families are deliberately left in for every mode: abcurves_*, because
        // TrackerEngine::start reads abcurves_commitment_ms and abcurves_seed before any
        // mode is consulted, and pid_*, because aim_controller.cpp:34 routes every mode but
        // Normal into the PID branch -- which is what actually runs when abcurves.dll fails
        // to load. Saving an existing profile can now drop such a key, by design.
        const std::string overlay_mode = j.value("mode", std::string("ABCurves"));
        if (overlay_mode != "WindMouse") {
            for (const char* k : {"wm_gravity", "wm_wind", "wm_min_delay", "wm_max_delay",
                                  "wm_min_step", "wm_max_step", "wm_distance_threshold"}) {
                j.erase(k);
            }
        }
        if (overlay_mode != "Normal") {
            // normalsmooth and normalsmoothfov have no engine reader under any mode; they
            // sit here because they are Normal's smoothing pair and belong with it.
            for (const char* k : {"normal_x_speed", "normal_y_speed", "normalsmooth",
                                  "normalsmoothfov"}) {
                j.erase(k);
            }
        } else {
            for (const char* k : {"pid_kp", "pid_ki", "pid_kd", "pid_x_speed",
                                  "pid_y_speed", "pid_max_output"}) {
                j.erase(k);
            }
        }
    }

    if (overlay_only && !pinned.empty()) {
        for (auto it = j.begin(); it != j.end();) {
            if (pinned.contains(it.key())) ++it;
            else it = j.erase(it);
        }
    }

    {
        std::error_code bak_ec;
        const std::string bak_path = path + ".bak";
        fs::copy_file(path, bak_path, fs::copy_options::overwrite_existing, bak_ec);
    }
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
    if (c.fov_shape != "circle" && c.fov_shape != "square") {
        c.fov_shape = "circle";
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
    if (c.mode != "ABCurves" && c.mode != "Normal" && c.mode != "WindMouse" &&
        c.mode != "Flick") {
        c.mode = "ABCurves";
    }
    if (c.aim_type != "head" && c.aim_type != "body" && c.aim_type != "nearest") {
        c.aim_type = "head";
    }
    if (c.trigger_activation_type != "hold_enable" &&
        c.trigger_activation_type != "hold_disable" &&
        c.trigger_activation_type != "toggle") {
        c.trigger_activation_type = "hold_enable";
    }
    if (c.abcurves_commitment_ms != 8 && c.abcurves_commitment_ms != 16 && c.abcurves_commitment_ms != 32) {
        c.abcurves_commitment_ms = 16;
    }

    c.selected_mouse_button = clamp_int(c.selected_mouse_button, 0, 4);
    c.trigger_button = clamp_int(c.trigger_button, 0, 4);
    c.fovsize = std::clamp(c.fovsize, 2.0f, 320.0f);
    c.deadzone_fovsize = std::clamp(c.deadzone_fovsize, 0.0f, 60.0f);
    c.firing_deadzone_boost = std::clamp(c.firing_deadzone_boost, 0.0f, 20.0f);
    c.zone_x_near_px = std::clamp(c.zone_x_near_px, 0.5f, 120.0f);
    c.zone_x_far_px = std::clamp(c.zone_x_far_px, 1.0f, 160.0f);
    if (c.zone_x_near_px > c.zone_x_far_px) std::swap(c.zone_x_near_px, c.zone_x_far_px);
    c.zone_x_near_mult = std::clamp(c.zone_x_near_mult, 0.2f, 3.0f);
    c.zone_x_mid_mult = std::clamp(c.zone_x_mid_mult, 0.2f, 3.0f);
    c.zone_x_far_mult = std::clamp(c.zone_x_far_mult, 0.2f, 3.5f);

    c.head_estimate_ratio = std::clamp(c.head_estimate_ratio, 0.05f, 0.40f);
    c.in_game_sens = std::clamp(c.in_game_sens, 0.01f, 10.0f);
    c.mouse_dpi = std::clamp(c.mouse_dpi, 100.0f, 25600.0f);
    c.abcurves_x_speed = std::clamp(c.abcurves_x_speed, 0.1f, 6.0f);
    c.abcurves_y_speed = std::clamp(c.abcurves_y_speed, 0.1f, 6.0f);
    c.abcurves_max_step = std::clamp(c.abcurves_max_step, 1.0f, 200.0f);
    c.abcurves_seed = clamp_int(c.abcurves_seed, 1, 999999);
    // Bounds mirror the engine's own re-clamp at abcurves_engine.cpp:650-651; wider
    // than this is slider travel the lead calculation silently throws away.
    c.velocity_lead_gain = std::clamp(c.velocity_lead_gain, 0.0f, 1.0f);
    c.velocity_lead_max_px = std::clamp(c.velocity_lead_max_px, 0.0f, 12.0f);
    c.aim_offset_x = std::clamp(c.aim_offset_x, -40.0f, 40.0f);
    c.aim_offset_y = std::clamp(c.aim_offset_y, -40.0f, 40.0f);
    c.normal_x_speed = std::clamp(c.normal_x_speed, 0.05f, 10.0f);
    c.normal_y_speed = std::clamp(c.normal_y_speed, 0.05f, 10.0f);
    c.normalsmooth = std::clamp(c.normalsmooth, 1.0f, 60.0f);
    c.max_step = std::clamp(c.max_step, 1.0f, 200.0f);
    if (c.udp_ip.size() > 45 || c.udp_ip.find_first_of(" \t\r\n\"'\\") != std::string::npos) {
        c.udp_ip = "192.168.10.25";
    }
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

    c.aim_offset_ref_height = std::clamp(c.aim_offset_ref_height, 1.0f, 500.0f);
    c.udp_fov = clamp_int(c.udp_fov, 10, 1920);

    c.pid_kp = std::clamp(c.pid_kp, 0.0f, 50.0f);
    c.pid_ki = std::clamp(c.pid_ki, 0.0f, 100.0f);
    c.pid_kd = std::clamp(c.pid_kd, 0.0f, 10.0f);
    c.pid_x_speed = std::clamp(c.pid_x_speed, 0.01f, 20.0f);
    c.pid_y_speed = std::clamp(c.pid_y_speed, 0.01f, 20.0f);
    c.pid_max_output = std::clamp(c.pid_max_output, 1.0f, 200.0f);
    c.normalsmoothfov = std::clamp(c.normalsmoothfov, 1.0f, 320.0f);

    c.wm_gravity = std::clamp(c.wm_gravity, 0.0f, 100.0f);
    c.wm_wind = std::clamp(c.wm_wind, 0.0f, 100.0f);
    c.wm_min_delay = std::clamp(c.wm_min_delay, 0.0f, 1.0f);
    c.wm_max_delay = std::clamp(c.wm_max_delay, 0.0f, 1.0f);
    if (c.wm_min_delay > c.wm_max_delay) std::swap(c.wm_min_delay, c.wm_max_delay);
    c.wm_max_step = std::clamp(c.wm_max_step, 1.0f, 200.0f);
    c.wm_min_step = std::clamp(c.wm_min_step, 0.1f, 100.0f);
    if (c.wm_min_step > c.wm_max_step) std::swap(c.wm_min_step, c.wm_max_step);
    c.wm_distance_threshold = std::clamp(c.wm_distance_threshold, 1.0f, 500.0f);

    c.tbfovsize = std::clamp(c.tbfovsize, 1.0f, 320.0f);
    c.trigger_min_ratio = std::clamp(c.trigger_min_ratio, 0.0f, 1.0f);
    c.trigger_delay_min_ms = std::clamp(c.trigger_delay_min_ms, 0.0f, 5000.0f);
    c.trigger_delay_max_ms = std::clamp(c.trigger_delay_max_ms, 0.0f, 5000.0f);
    // The engine reads only the min of each trigger pair; every max here is unread. A swap
    // would let a drag on an unread "Max" slider silently rewrite the value the engine does
    // read, so raise the max and leave the min alone. The other min/max pairs in this
    // function have both halves read, so they keep the swap.
    c.trigger_delay_max_ms = std::max(c.trigger_delay_max_ms, c.trigger_delay_min_ms);
    c.trigger_hold_min_ms = std::clamp(c.trigger_hold_min_ms, 0.0f, 5000.0f);
    c.trigger_hold_max_ms = std::clamp(c.trigger_hold_max_ms, 0.0f, 5000.0f);
    c.trigger_hold_max_ms = std::max(c.trigger_hold_max_ms, c.trigger_hold_min_ms);
    c.trigger_cooldown_min_ms = std::clamp(c.trigger_cooldown_min_ms, 0.0f, 5000.0f);
    c.trigger_cooldown_max_ms = std::clamp(c.trigger_cooldown_max_ms, 0.0f, 5000.0f);
    c.trigger_cooldown_max_ms = std::max(c.trigger_cooldown_max_ms, c.trigger_cooldown_min_ms);

    c.detection_close_kernel = clamp_int(c.detection_close_kernel, 1, 31);
    c.detection_legacy_kernel_h = clamp_int(c.detection_legacy_kernel_h, 1, 31);
    c.detection_legacy_dilate_iterations = clamp_int(c.detection_legacy_dilate_iterations, 1, 10);
    c.detection_min_width = clamp_int(c.detection_min_width, 1, 500);
    c.detection_min_height = clamp_int(c.detection_min_height, 1, 500);
    c.detection_min_bbox_area = clamp_int(c.detection_min_bbox_area, 1, 10000);
    c.detection_min_contour_area = clamp_int(c.detection_min_contour_area, 1, 10000);
    c.detection_edge_reject_area = clamp_int(c.detection_edge_reject_area, 1, 10000);
    c.detection_edge_min_contour_area = clamp_int(c.detection_edge_min_contour_area, 1, 10000);
    c.detection_edge_min_side = clamp_int(c.detection_edge_min_side, 1, 500);
    c.detection_border_margin = clamp_int(c.detection_border_margin, 0, 100);
    c.detection_merge_distance = clamp_int(c.detection_merge_distance, 0, 500);
    c.min_detection_bbox_area = clamp_int(c.min_detection_bbox_area, 1, 10000);
    c.detection_min_fill_ratio = std::clamp(c.detection_min_fill_ratio, 0.0f, 1.0f);
    c.detection_min_aspect = std::clamp(c.detection_min_aspect, 0.01f, 10.0f);
    c.detection_max_aspect = std::clamp(c.detection_max_aspect, 0.01f, 10.0f);
    if (c.detection_min_aspect > c.detection_max_aspect) std::swap(c.detection_min_aspect, c.detection_max_aspect);
    c.head_refine_min_pixels = clamp_int(c.head_refine_min_pixels, 1, 500);

    c.target_ema_alpha = std::clamp(c.target_ema_alpha, 0.05f, 0.95f);
    c.target_switch_frames = clamp_int(c.target_switch_frames, 1, 10);
    c.target_switch_radius = std::clamp(c.target_switch_radius, 2.0f, 100.0f);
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
    std::lock_guard<std::mutex> lk(mutex_);
    const double t_now = steady_sec();
    if (!cached_profiles_.empty() && (t_now - cached_profiles_at_s_) < 1.5) {
        return cached_profiles_;
    }

    std::vector<std::string> names = {"Default"};
    fs::path pdir = resolve_profiles_dir(path_);
    std::error_code ec;
    if (fs::is_directory(pdir, ec)) {
        std::vector<std::string> extra;
        for (const auto& entry : fs::directory_iterator(pdir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_symlink(ec) && entry.is_regular_file(ec) && entry.path().extension() == ".json") {
                std::string stem = entry.path().stem().string();
                if (ascii_lower_copy(stem) != "default" && is_valid_profile_name(stem)) {
                    extra.push_back(stem);
                }
            }
        }
        std::sort(extra.begin(), extra.end());
        names.insert(names.end(), extra.begin(), extra.end());
    }
    cached_profiles_ = names;
    cached_profiles_at_s_ = t_now;
    return names;
}

bool ConfigStore::load_profile_overlay(const std::string& profile_name) {
    if (!is_valid_profile_name(profile_name)) return false;
    if (ascii_lower_copy(profile_name) == "default") {
        const std::string cur_path = loaded_path();
        bool ok = load(cur_path);
        std::lock_guard<std::mutex> lk(mutex_);
        active_profile_ = "Default";
        active_profile_note_ = read_note_from_file(cur_path);
        return ok;
    }

    const std::string base_path = loaded_path();
    fs::path pfile = resolve_profiles_dir(base_path) / (profile_name + ".json");
    std::ifstream in(pfile);
    if (!in.is_open()) return false;
    json j;
    try {
        in >> j;
    } catch (...) {
        return false;
    }

    // Load clean Default disk base first so switching A -> B never leaks A-only keys into B
    AppConfig clean_base = snapshot();
    {
        std::ifstream bin(base_path);
        if (bin.is_open()) {
            json bj;
            try {
                bin >> bj;
                AppConfig disk_base;
                apply_json_to_config(bj, disk_base);
                clean_base = disk_base;
            } catch (...) {
            }
        }
    }

    std::string note;
    if (j.is_object() && j.contains("_profile_note") && j["_profile_note"].is_string()) {
        note = j["_profile_note"].get<std::string>();
    }

    std::lock_guard<std::mutex> lk(mutex_);
    // Preserve live hardware, network, HSV, eDPI, and FPS settings across profile switches
    const std::string keep_ip = cfg_.udp_ip;
    const int keep_port = cfg_.udp_port;
    const int keep_fps = cfg_.target_fps;
    const std::string keep_color = cfg_.color;
    const int kh0 = cfg_.custom_hsv_min_h, kh1 = cfg_.custom_hsv_max_h;
    const int ks0 = cfg_.custom_hsv_min_s, ks1 = cfg_.custom_hsv_max_s;
    const int kv0 = cfg_.custom_hsv_min_v, kv1 = cfg_.custom_hsv_max_v;
    const std::string keep_serial = cfg_.serial_port_mode;
    const std::string keep_api = cfg_.mouse_api;
    const float keep_sens = cfg_.in_game_sens;
    const float keep_dpi = cfg_.mouse_dpi;
    const bool keep_preview = cfg_.show_preview;

    AppConfig merged = clean_base;
    apply_json_to_config(j, merged);

    merged.udp_ip = keep_ip;
    merged.udp_port = keep_port;
    merged.target_fps = keep_fps;
    merged.color = keep_color;
    merged.custom_hsv_min_h = kh0; merged.custom_hsv_max_h = kh1;
    merged.custom_hsv_min_s = ks0; merged.custom_hsv_max_s = ks1;
    merged.custom_hsv_min_v = kv0; merged.custom_hsv_max_v = kv1;
    merged.serial_port_mode = keep_serial;
    merged.mouse_api = keep_api;
    merged.in_game_sens = keep_sens;
    merged.mouse_dpi = keep_dpi;
    merged.show_preview = keep_preview;

    cfg_ = merged;
    active_profile_ = profile_name;
    active_profile_note_ = note;
    return true;
}

bool ConfigStore::save_profile(const std::string& profile_name) {
    if (!is_valid_profile_name(profile_name)) return false;
    if (ascii_lower_copy(profile_name) == "default") {
        bool ok = save(loaded_path());
        if (ok) {
            std::lock_guard<std::mutex> lk(mutex_);
            invalidate_profiles_cache_locked();
        }
        return ok;
    }
    fs::path pdir = resolve_profiles_dir(loaded_path());
    std::error_code ec;
    fs::create_directories(pdir, ec);
    const fs::path dst = pdir / (profile_name + ".json");
    if (!save(dst.string(), true)) return false;

    const std::string note = read_note_from_file(dst);
    std::lock_guard<std::mutex> lk(mutex_);
    active_profile_ = profile_name;
    active_profile_note_ = note;
    invalidate_profiles_cache_locked();
    return true;
}

bool ConfigStore::delete_profile(const std::string& profile_name) {
    if (!is_valid_profile_name(profile_name) || ascii_lower_copy(profile_name) == "default") {
        return false;
    }
    const std::string base_path = loaded_path();
    fs::path pfile = resolve_profiles_dir(base_path) / (profile_name + ".json");
    std::error_code ec;
    if (!fs::is_regular_file(pfile, ec)) return false;
    fs::remove(pfile, ec);
    if (ec) return false;
    std::error_code bak_ec;
    fs::remove(pfile.string() + ".bak", bak_ec);

    bool was_active = false;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        invalidate_profiles_cache_locked();
        was_active = (ascii_lower_copy(active_profile_) == ascii_lower_copy(profile_name));
        if (was_active) {
            active_profile_ = "Default";
            active_profile_note_.clear();
        }
    }
    if (was_active) {
        load(base_path);
    }
    return true;
}

std::string ConfigStore::profile_note(const std::string& profile_name) const {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (profile_name.empty() || profile_name == active_profile_) {
            if (!active_profile_note_.empty()) return active_profile_note_;
        }
    }
    const std::string base_path = loaded_path();
    if (profile_name.empty() || ascii_lower_copy(profile_name) == "default") {
        return read_note_from_file(base_path);
    }
    if (!is_valid_profile_name(profile_name)) return {};
    return read_note_from_file(resolve_profiles_dir(base_path) / (profile_name + ".json"));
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
    AppConfig clamped = cfg;
    clamp_config(clamped);
    std::lock_guard<std::mutex> lk(mutex_);
    cfg_ = clamped;
}

std::string ConfigStore::loaded_path() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return path_;
}

} // namespace mousebot
