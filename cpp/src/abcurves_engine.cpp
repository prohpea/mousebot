#include "abcurves_engine.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mousebot {

namespace {

// Exact C ABI v1.5 structures matching abcurves_native/__init__.py
struct AbcVec2 {
    double x;
    double y;
};

struct AbcSample {
    int64_t timestamp_us;
    AbcVec2 position;
    AbcVec2 displacement;
};

struct AbcReport {
    int16_t dx;
    int16_t dy;
};

struct AbcVersion {
    uint32_t struct_size;
    uint32_t api_version;
    uint32_t abi_major;
    uint32_t abi_minor;
    uint32_t engine_major;
    uint32_t engine_minor;
    uint32_t engine_patch;
    uint32_t model_format_version;
    uint32_t sample_size;
    uint32_t vec2_size;
    uint32_t report_size;
    uint32_t options_size;
    uint32_t model_info_size;
    uint32_t state_size;
    uint32_t tensor_info_size;
    uint32_t reserved;
    uint64_t capabilities;
};

struct AbcOptions {
    uint32_t struct_size;
    uint32_t flags;
    uint64_t seed;
    AbcVec2 initial_position;
    const AbcVec2* history;
    uint64_t history_count;
};

struct AbcState {
    uint32_t struct_size;
    uint32_t mode;
    int64_t numerical_time_us;
    int64_t requested_time_us;
    int64_t last_decision_us;
    int64_t last_target_receipt_us;
    uint64_t decision_count;
    uint64_t motor_evaluations;
    uint64_t samples_emitted;
    int32_t selected_head;
    int32_t selected_brake_head;
    uint32_t pending_samples;
    uint32_t failed;
    AbcVec2 position;
};

// C ABI function pointers
using fn_check_abi = int32_t (*)(uint32_t, uint32_t);
using fn_get_version = int32_t (*)(AbcVersion*);
using fn_last_error = const char* (*)();
using fn_model_load_embedded = int32_t (*)(uint32_t, uint64_t*);
using fn_model_release = int32_t (*)(uint64_t);
using fn_planner_options_init = int32_t (*)(AbcOptions*, uint32_t);
using fn_planner_create = int32_t (*)(uint64_t, const AbcOptions*, uint64_t*);
using fn_planner_destroy = int32_t (*)(uint64_t);
using fn_planner_reinitialize = int32_t (*)(uint64_t, const AbcOptions*);
using fn_planner_update_target = int32_t (*)(uint64_t, AbcVec2, int64_t);
using fn_planner_clear_target = int32_t (*)(uint64_t, int64_t);
using fn_planner_get_state = int32_t (*)(uint64_t, AbcState*);
using fn_planner_required_capacity = int32_t (*)(uint64_t, int64_t, uint64_t*);
using fn_planner_advance = int32_t (*)(uint64_t, int64_t, AbcSample*, uint64_t, uint64_t*);
using fn_renderer_create_embedded = int32_t (*)(uint64_t*);
using fn_renderer_destroy = int32_t (*)(uint64_t);
using fn_renderer_set_profile = int32_t (*)(uint64_t, const AbcReport*, uint64_t);
using fn_renderer_reset = int32_t (*)(uint64_t, uint64_t);
using fn_renderer_step = int32_t (*)(uint64_t, AbcVec2, AbcReport*);

constexpr double kRefEdpi = 280.0;
constexpr double kBaseCountsPerPx = 1.40;
constexpr double kIdleResetSeconds = 0.25;
constexpr double kCaptureLagSeconds = 0.028;
constexpr double kInflightWeight = 1.00;
constexpr int64_t kMinStepUs = 1000;
constexpr int64_t kMaxStepUs = 20000;

int rewind_axis(int old_val, int new_val, int flushed) {
    if (flushed > 0) return std::min(old_val, new_val);
    if (flushed < 0) return std::max(old_val, new_val);
    return old_val;
}

} // namespace

struct AbCurvesController::Impl {
    HMODULE dll = nullptr;

    fn_check_abi check_abi = nullptr;
    fn_get_version get_version = nullptr;
    fn_last_error last_error = nullptr;
    fn_model_load_embedded model_load_embedded = nullptr;
    fn_model_release model_release = nullptr;
    fn_planner_options_init planner_options_init = nullptr;
    fn_planner_create planner_create = nullptr;
    fn_planner_destroy planner_destroy = nullptr;
    fn_planner_reinitialize planner_reinitialize = nullptr;
    fn_planner_update_target planner_update_target = nullptr;
    fn_planner_clear_target planner_clear_target = nullptr;
    fn_planner_get_state planner_get_state = nullptr;
    fn_planner_required_capacity planner_required_capacity = nullptr;
    fn_planner_advance planner_advance = nullptr;
    fn_renderer_create_embedded renderer_create_embedded = nullptr;
    fn_renderer_destroy renderer_destroy = nullptr;
    fn_renderer_set_profile renderer_set_profile = nullptr;
    fn_renderer_reset renderer_reset = nullptr;
    fn_renderer_step renderer_step = nullptr;

    uint64_t model_h = 0;
    uint64_t planner_h = 0;
    uint64_t renderer_h = 0;

    AbcVec2 prev_pos{0.0, 0.0};
    AbcVec2 rendered_pos{0.0, 0.0};
    std::vector<AbcSample> sample_buf;

    bool load_dll(std::string& out_status) {
        if (dll) return true;

        std::vector<std::string> candidates;
        char exe_buf[MAX_PATH] = {};
        DWORD exe_len = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
        if (exe_len > 0 && exe_len < MAX_PATH) {
            std::string exe_dir(exe_buf, exe_len);
            size_t slash = exe_dir.find_last_of("\\/");
            if (slash != std::string::npos) {
                candidates.push_back(exe_dir.substr(0, slash + 1) + "abcurves.dll");
            }
        }
        candidates.push_back("abcurves.dll");
        candidates.push_back("..\\..\\..\\abcurves.dll");
        for (const auto& p : candidates) {
            dll = LoadLibraryA(p.c_str());
            if (dll) break;
        }
        if (!dll) {
            out_status = "abcurves.dll not found";
            return false;
        }

        auto load_sym = [&](auto& fn, const char* name) -> bool {
            fn = reinterpret_cast<std::decay_t<decltype(fn)>>(GetProcAddress(dll, name));
            return fn != nullptr;
        };

        bool ok =
            load_sym(check_abi, "abc_check_abi") &&
            load_sym(get_version, "abc_get_version") &&
            load_sym(last_error, "abc_last_error") &&
            load_sym(model_load_embedded, "abc_model_load_embedded") &&
            load_sym(model_release, "abc_model_release") &&
            load_sym(planner_options_init, "abc_planner_options_init") &&
            load_sym(planner_create, "abc_planner_create") &&
            load_sym(planner_destroy, "abc_planner_destroy") &&
            load_sym(planner_reinitialize, "abc_planner_reinitialize") &&
            load_sym(planner_update_target, "abc_planner_update_target") &&
            load_sym(planner_clear_target, "abc_planner_clear_target") &&
            load_sym(planner_get_state, "abc_planner_get_state") &&
            load_sym(planner_required_capacity, "abc_planner_required_capacity") &&
            load_sym(planner_advance, "abc_planner_advance") &&
            load_sym(renderer_create_embedded, "abc_renderer_create_embedded") &&
            load_sym(renderer_destroy, "abc_renderer_destroy") &&
            load_sym(renderer_set_profile, "abc_renderer_set_profile") &&
            load_sym(renderer_reset, "abc_renderer_reset") &&
            load_sym(renderer_step, "abc_renderer_step");

        if (!ok) {
            out_status = "abcurves.dll missing ABI 1.5 symbols";
            FreeLibrary(dll);
            dll = nullptr;
            return false;
        }

        if (check_abi(1, 0) != 0) {
            out_status = "abcurves.dll ABI check failed";
            FreeLibrary(dll);
            dll = nullptr;
            return false;
        }

        AbcVersion ver{};
        ver.struct_size = sizeof(AbcVersion);
        if (get_version(&ver) != 0 || ver.abi_minor < 5 ||
            ver.sample_size != sizeof(AbcSample) ||
            ver.vec2_size != sizeof(AbcVec2) ||
            ver.report_size != sizeof(AbcReport) ||
            ver.options_size != sizeof(AbcOptions) ||
            ver.state_size != sizeof(AbcState)) {
            out_status = "abcurves.dll struct layout mismatch";
            FreeLibrary(dll);
            dll = nullptr;
            return false;
        }

        return true;
    }

    void destroy_handles() {
        if (planner_h && planner_destroy) {
            planner_destroy(planner_h);
            planner_h = 0;
        }
        if (renderer_h && renderer_destroy) {
            renderer_destroy(renderer_h);
            renderer_h = 0;
        }
        if (model_h && model_release) {
            model_release(model_h);
            model_h = 0;
        }
    }

    bool init_handles(int commit_ms, uint64_t seed, std::string& out_status) {
        destroy_handles();

        if (model_load_embedded(static_cast<uint32_t>(commit_ms), &model_h) != 0) {
            out_status = std::string("model_load_embedded failed: ") + (last_error ? last_error() : "");
            return false;
        }

        AbcOptions opts{};
        planner_options_init(&opts, sizeof(AbcOptions));
        opts.seed = seed;
        opts.initial_position = AbcVec2{0.0, 0.0};
        if (planner_create(model_h, &opts, &planner_h) != 0) {
            out_status = std::string("planner_create failed: ") + (last_error ? last_error() : "");
            destroy_handles();
            return false;
        }

        if (renderer_create_embedded(&renderer_h) != 0) {
            out_status = std::string("renderer_create_embedded failed: ") + (last_error ? last_error() : "");
            destroy_handles();
            return false;
        }

        // Canonical 256-tick 1 kHz physical profile (matching _load_default_profile fallback)
        std::vector<AbcReport> profile(256, AbcReport{0, 0});
        for (size_t i = 0; i < 256; i += 2) {
            profile[i].dx = 1;
            profile[i].dy = 0;
        }
        if (renderer_set_profile(renderer_h, profile.data(), profile.size()) != 0 ||
            renderer_reset(renderer_h, seed + 94) != 0) {
            out_status = "renderer profile/reset failed";
            destroy_handles();
            return false;
        }

        prev_pos = AbcVec2{0.0, 0.0};
        rendered_pos = AbcVec2{0.0, 0.0};
        out_status = "Native C++ ABCurves (" + std::to_string(commit_ms) + "ms)";
        return true;
    }

    void reset_stream(uint64_t seed) {
        if (!planner_h || !renderer_h) return;
        AbcOptions opts{};
        planner_options_init(&opts, sizeof(AbcOptions));
        opts.seed = seed;
        opts.initial_position = AbcVec2{0.0, 0.0};
        planner_reinitialize(planner_h, &opts);
        renderer_reset(renderer_h, seed + 94);
        prev_pos = AbcVec2{0.0, 0.0};
        rendered_pos = AbcVec2{0.0, 0.0};
    }

    void seed_onset(uint64_t seed, double vx0, double vy0) {
        if (!planner_h) return;
        double svx = std::clamp(vx0, -0.30, 0.30);
        double svy = std::clamp(vy0, -0.30, 0.30);
        if (std::abs(svx) < 1e-4 && std::abs(svy) < 1e-4) {
            svx = 0.02;
        }
        std::vector<AbcVec2> hist(160, AbcVec2{svx, svy});
        AbcOptions opts{};
        planner_options_init(&opts, sizeof(AbcOptions));
        opts.seed = seed;
        opts.initial_position = prev_pos;
        opts.history = hist.data();
        opts.history_count = hist.size();
        planner_reinitialize(planner_h, &opts);
    }

    bool is_stopped_mode() const {
        if (!planner_h || !planner_get_state) return false;
        AbcState st{};
        st.struct_size = sizeof(AbcState);
        if (planner_get_state(planner_h, &st) != 0) return false;
        return st.mode == 2;
    }
};

AbCurvesController::AbCurvesController() : impl_(new Impl()) {}

AbCurvesController::~AbCurvesController() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

int AbCurvesController::normalize_commitment_ms(int ms) {
    if (ms == 8 || ms == 16 || ms == 32) return ms;
    return 16;
}

bool AbCurvesController::init(int commitment_ms, uint64_t seed) {
    int norm_ms = normalize_commitment_ms(commitment_ms);
    if (!impl_->load_dll(status_text_)) {
        ready_ = false;
        return false;
    }
    if (!impl_->init_handles(norm_ms, seed, status_text_)) {
        ready_ = false;
        return false;
    }
    commitment_ms_ = norm_ms;
    seed_ = seed;
    ready_ = true;
    reset();
    return true;
}

void AbCurvesController::shutdown() {
    if (impl_) {
        impl_->destroy_handles();
        if (impl_->dll) {
            FreeLibrary(impl_->dll);
            impl_->dll = nullptr;
        }
    }
    ready_ = false;
}

bool AbCurvesController::ensure_model_matches(int commitment_ms, uint64_t seed) {
    int norm_ms = normalize_commitment_ms(commitment_ms);
    if (ready_ && norm_ms == commitment_ms_ && seed == seed_) {
        return true;
    }
    return init(norm_ms, seed);
}

void AbCurvesController::compute_counts_per_px(const AppConfig& cfg, double& cpx_x, double& cpx_y) {
    double edpi = std::max(static_cast<double>(cfg.in_game_sens) * static_cast<double>(cfg.mouse_dpi), 10.0);
    double edpi_scale = std::clamp(kRefEdpi / edpi, 0.2, 5.0);
    double base = kBaseCountsPerPx * edpi_scale;
    cpx_x = std::max(0.05, base * std::max(0.05, static_cast<double>(cfg.abcurves_x_speed)));
    cpx_y = std::max(0.05, base * std::max(0.05, static_cast<double>(cfg.abcurves_y_speed)));
}

void AbCurvesController::lookup_captured_counts(double target_time_s, double& out_x, double& out_y) const {
    if (sent_history_.empty()) {
        out_x = 0.0;
        out_y = 0.0;
        return;
    }
    if (target_time_s <= sent_history_.front().ts) {
        out_x = static_cast<double>(sent_history_.front().cx);
        out_y = static_cast<double>(sent_history_.front().cy);
        return;
    }
    if (target_time_s >= sent_history_.back().ts) {
        out_x = static_cast<double>(sent_history_.back().cx);
        out_y = static_cast<double>(sent_history_.back().cy);
        return;
    }
    SentPoint prev = sent_history_.front();
    for (const auto& cur : sent_history_) {
        if (cur.ts >= target_time_s) {
            double span = cur.ts - prev.ts;
            if (span <= 1e-6) {
                out_x = static_cast<double>(cur.cx);
                out_y = static_cast<double>(cur.cy);
                return;
            }
            double frac = (target_time_s - prev.ts) / span;
            out_x = prev.cx + frac * (cur.cx - prev.cx);
            out_y = prev.cy + frac * (cur.cy - prev.cy);
            return;
        }
        prev = cur;
    }
    out_x = static_cast<double>(sent_history_.back().cx);
    out_y = static_cast<double>(sent_history_.back().cy);
}

void AbCurvesController::rewind_flushed(int flushed_dx, int flushed_dy) {
    if ((flushed_dx == 0 && flushed_dy == 0) || !active_) return;
    int new_cx = cum_sent_x_ - flushed_dx;
    int new_cy = cum_sent_y_ - flushed_dy;
    cum_sent_x_ = new_cx;
    cum_sent_y_ = new_cy;
    for (int i = static_cast<int>(sent_history_.size()) - 1; i >= 0; --i) {
        int rx = rewind_axis(sent_history_[i].cx, new_cx, flushed_dx);
        int ry = rewind_axis(sent_history_[i].cy, new_cy, flushed_dy);
        if (rx == sent_history_[i].cx && ry == sent_history_[i].cy) break;
        sent_history_[i].cx = rx;
        sent_history_[i].cy = ry;
    }
}

void AbCurvesController::reset() {
    active_ = false;
    was_held_ = false;
    activated_at_s_ = 0.0;
    last_call_s_ = 0.0;
    last_t_us_ = 0;
    cum_sent_x_ = 0;
    cum_sent_y_ = 0;
    has_ema_ = false;
    ema_tx_ = 0.0;
    ema_ty_ = 0.0;
    ema_vx_ = 0.0;
    ema_vy_ = 0.0;
    prev_dx_ = 0.0;
    prev_dy_ = 0.0;
    last_sent_px_x_ = 0.0;
    last_sent_px_y_ = 0.0;
    sig_dx_ = 0.0;
    sig_dy_ = 0.0;
    last_turn_x_s_ = -1.0;
    last_turn_y_s_ = -1.0;
    zero_frames_ = 0;
    sent_history_.clear();
    world_history_.clear();
}

void AbCurvesController::hold(double now_sec) {
    if (!active_ || !ready_) return;
    if ((now_sec - last_call_s_) > kIdleResetSeconds) {
        reset();
        return;
    }
    last_call_s_ = now_sec;
    prev_dx_ = 0.0;
    prev_dy_ = 0.0;
    sig_dx_ = 0.0;
    sig_dy_ = 0.0;
    last_sent_px_x_ = 0.0;
    last_sent_px_y_ = 0.0;
    ema_vx_ = 0.0;
    ema_vy_ = 0.0;
    was_held_ = true;
    zero_frames_ = 0;

    if (impl_->planner_h) {
        impl_->planner_clear_target(impl_->planner_h, std::max<int64_t>(0, last_t_us_));
    }
    ema_tx_ = impl_->prev_pos.x;
    ema_ty_ = impl_->prev_pos.y;
    has_ema_ = true;

    double prev_ts = sent_history_.empty() ? 0.0 : sent_history_.back().ts;
    sent_history_.push_back(SentPoint{std::max(now_sec, prev_ts), cum_sent_x_, cum_sent_y_});
    if (sent_history_.size() > 128) sent_history_.pop_front();
}

bool AbCurvesController::peek_needs_flush(float dx_px, float dy_px, double now_sec,
                                          const AppConfig& cfg) const {
    if (!active_) return false;
    double dz_px = cfg.deadzone_fov_enabled ? static_cast<double>(cfg.deadzone_fovsize) : 1.5;
    double turn_thresh = std::max(2.2, 0.80 * dz_px);
    bool tx = (dx_px * sig_dx_ < 0.0) && (std::abs(dx_px) > turn_thresh) &&
              ((now_sec - last_turn_x_s_) >= 0.075);
    bool ty = (dy_px * sig_dy_ < 0.0) && (std::abs(dy_px) > turn_thresh) &&
              ((now_sec - last_turn_y_s_) >= 0.075);
    return tx || ty;
}

AbCurvesOutput AbCurvesController::step(float dx_px, float dy_px, double now_sec,
                                        const AppConfig& cfg,
                                        int flushed_dx_on_turn, int flushed_dy_on_turn,
                                        double effective_lag_s) {
    AbCurvesOutput out{};
    if (!ensure_model_matches(cfg.abcurves_commitment_ms, static_cast<uint64_t>(std::max(1, cfg.abcurves_seed)))) {
        return out;
    }
    out.used_native = true;

    double cpx_x = 1.4, cpx_y = 1.4;
    compute_counts_per_px(cfg, cpx_x, cpx_y);

    if (active_ && (now_sec - last_call_s_) > kIdleResetSeconds) {
        reset();
    }

    int64_t dt_us = 8000;
    if (!active_) {
        active_ = true;
        was_held_ = false;
        activated_at_s_ = now_sec;
        last_t_us_ = 0;
        cum_sent_x_ = 0;
        cum_sent_y_ = 0;
        double init_tx = static_cast<double>(dx_px) * cpx_x;
        double init_ty = -static_cast<double>(dy_px) * cpx_y;
        ema_tx_ = init_tx;
        ema_ty_ = init_ty;
        ema_vx_ = 0.0;
        ema_vy_ = 0.0;
        prev_dx_ = dx_px;
        prev_dy_ = dy_px;
        last_sent_px_x_ = 0.0;
        last_sent_px_y_ = 0.0;
        has_ema_ = true;
        sig_dx_ = (std::abs(dx_px) >= 3.5f) ? static_cast<double>(dx_px) : 0.0;
        sig_dy_ = (std::abs(dy_px) >= 3.5f) ? static_cast<double>(dy_px) : 0.0;
        last_turn_x_s_ = -1.0;
        last_turn_y_s_ = -1.0;
        zero_frames_ = 0;
        sent_history_.clear();
        world_history_.clear();
        sent_history_.push_back(SentPoint{now_sec, 0, 0});

        impl_->reset_stream(seed_);
        impl_->seed_onset(seed_, init_tx * 0.012, init_ty * 0.012);
        dt_us = 8000;
    } else {
        int64_t elapsed_us = static_cast<int64_t>(std::llround((now_sec - last_call_s_) * 1000000.0));
        dt_us = std::clamp(elapsed_us, kMinStepUs, kMaxStepUs);
    }
    const double prev_dx_val = prev_dx_;
    const double prev_dy_val = prev_dy_;
    const double prev_sent_px_x = last_sent_px_x_;
    const double prev_sent_px_y = last_sent_px_y_;
    last_call_s_ = now_sec;
    prev_dx_ = dx_px;
    prev_dy_ = dy_px;

    if (flushed_dx_on_turn != 0 || flushed_dy_on_turn != 0) {
        rewind_flushed(flushed_dx_on_turn, flushed_dy_on_turn);
    }

    const double lag_s = cfg.dynamic_capture_lag_enabled
                             ? std::clamp(effective_lag_s, 0.010, 0.065)
                             : kCaptureLagSeconds;
    const double inflight_scale_x = std::max(1.0, static_cast<double>(cfg.abcurves_x_speed)) * kInflightWeight;
    const double inflight_scale_y = std::max(1.0, static_cast<double>(cfg.abcurves_y_speed)) * kInflightWeight;

    double cap_cx = 0.0, cap_cy = 0.0;
    lookup_captured_counts(now_sec - lag_s, cap_cx, cap_cy);
    double inflight_x = static_cast<double>(cum_sent_x_) - cap_cx;
    double inflight_y = static_cast<double>(cum_sent_y_) - cap_cy;
    double delta_tx = static_cast<double>(dx_px) * cpx_x - inflight_scale_x * inflight_x;
    double delta_ty = static_cast<double>(dy_px) * cpx_y - inflight_scale_y * inflight_y;

    const double dz_px = cfg.deadzone_fov_enabled ? static_cast<double>(cfg.deadzone_fovsize) : 1.5;
    const double aim_dist = std::hypot(static_cast<double>(dx_px), static_cast<double>(dy_px));
    const double turn_thresh = std::max(2.2, 0.80 * dz_px);

    bool turn_x = (dx_px * sig_dx_ < 0.0) && (std::abs(dx_px) > turn_thresh) &&
                  (std::abs(delta_tx) >= std::max(2.0, turn_thresh * 0.80 * cpx_x)) &&
                  ((now_sec - last_turn_x_s_) >= 0.075);
    bool turn_y = (dy_px * sig_dy_ < 0.0) && (std::abs(dy_px) > turn_thresh) &&
                  (std::abs(delta_ty) >= std::max(2.0, turn_thresh * 0.80 * cpx_y)) &&
                  ((now_sec - last_turn_y_s_) >= 0.075);

    if (std::abs(dx_px) > turn_thresh && (dx_px * sig_dx_ >= 0.0 || turn_x)) sig_dx_ = dx_px;
    if (std::abs(dy_px) > turn_thresh && (dy_px * sig_dy_ >= 0.0 || turn_y)) sig_dy_ = dy_px;
    if (turn_x) last_turn_x_s_ = now_sec;
    if (turn_y) last_turn_y_s_ = now_sec;
    out.flush_pending = (turn_x || turn_y);

    AbcVec2 anchor = impl_->prev_pos;
    double raw_tx = anchor.x + delta_tx;
    double raw_ty = anchor.y - delta_ty;

    bool held = was_held_;
    was_held_ = false;
    double dt_s = std::max(0.001, static_cast<double>(dt_us) * 1e-6);
    double base_alpha = 1.0 - std::exp(-dt_s / 0.011);
    double alpha_x = turn_x ? 1.0 : (held ? std::max(base_alpha, 0.65) : base_alpha);
    double alpha_y = turn_y ? 1.0 : (held ? std::max(base_alpha, 0.65) : base_alpha);

    if (!has_ema_) {
        ema_tx_ = raw_tx;
        ema_ty_ = raw_ty;
        has_ema_ = true;
    } else {
        ema_tx_ += alpha_x * (raw_tx - ema_tx_);
        ema_ty_ += alpha_y * (raw_ty - ema_ty_);
    }

    // 2E: Hardware-referenced Velocity Lead (exact port of abcurves_controller.py:792-847)
    double target_tx = ema_tx_;
    double target_ty = ema_ty_;
    const double world_tx = static_cast<double>(cum_sent_x_) * inflight_scale_x + delta_tx;
    const double world_ty = -static_cast<double>(cum_sent_y_) * inflight_scale_y - delta_ty;
    if (turn_x) ema_vx_ = 0.0;
    if (turn_y) ema_vy_ = 0.0;

    if (cfg.velocity_lead_enabled) {
        const bool hand_div_x = (std::abs(dx_px) > std::abs(prev_dx_val) + 0.75) && (prev_dx_val * prev_sent_px_x >= 0.0);
        const bool hand_div_y = (std::abs(dy_px) > std::abs(prev_dy_val) + 0.75) && (prev_dy_val * prev_sent_px_y >= 0.0);
        const bool lag_settled = (now_sec - activated_at_s_) >= (lag_s + 0.025);
        world_history_.push_back(WorldPoint{now_sec, world_tx, world_ty});
        while (world_history_.size() > 8) world_history_.pop_front();

        bool has_ref = false;
        WorldPoint ref{};
        for (const auto& wh : world_history_) {
            if ((now_sec - wh.ts) >= 0.022) {
                ref = wh;
                has_ref = true;
            }
        }
        if (lag_settled && has_ref && !held) {
            const double span_s = std::max(0.020, now_sec - ref.ts);
            const double inst_vx = (world_tx - ref.wx) / span_s;
            const double inst_vy = (world_ty - ref.wy) / span_s;
            const double v_alpha = 1.0 - std::exp(-dt_s / 0.025);
            if (hand_div_x) {
                ema_vx_ *= 0.35;
            } else if (std::abs(inst_vx) <= 1200.0 && !turn_x) {
                ema_vx_ += v_alpha * (inst_vx - ema_vx_);
            }
            if (hand_div_y) {
                ema_vy_ *= 0.35;
            } else if (std::abs(inst_vy) <= 1200.0 && !turn_y) {
                ema_vy_ += v_alpha * (inst_vy - ema_vy_);
            }
            if (!turn_x && !turn_y) {
                const double lead_gain = std::clamp(static_cast<double>(cfg.velocity_lead_gain), 0.0, 1.0);
                const double max_lead_px = std::clamp(static_cast<double>(cfg.velocity_lead_max_px), 0.0, 12.0);
                const double lead_s = lag_s * lead_gain;
                const double dead_vx = 28.0 * cpx_x;
                const double dead_vy = 28.0 * cpx_y;
                const double eff_vx = std::copysign(std::max(0.0, std::abs(ema_vx_) - dead_vx), ema_vx_);
                const double eff_vy = std::copysign(std::max(0.0, std::abs(ema_vy_) - dead_vy), ema_vy_);
                const double lead_x = hand_div_x ? 0.0 : std::clamp(eff_vx * lead_s, -max_lead_px * cpx_x, max_lead_px * cpx_x);
                const double lead_y = hand_div_y ? 0.0 : std::clamp(eff_vy * lead_s, -max_lead_px * cpx_y, max_lead_px * cpx_y);
                target_tx = ema_tx_ + lead_x;
                target_ty = ema_ty_ + lead_y;
            }
        }
    }

    int64_t t_receipt_us = last_t_us_;
    int64_t t_next_us = t_receipt_us + dt_us;

    bool stalled = (impl_->is_stopped_mode() || zero_frames_ >= 4) &&
                   (aim_dist > std::max(2.0, dz_px)) &&
                   (std::hypot(delta_tx, delta_ty) >= 3.0);

    if (turn_x || turn_y || held || stalled) {
        impl_->seed_onset(seed_, delta_tx * 0.014, -delta_ty * 0.014);
        zero_frames_ = 0;
        t_receipt_us = 0;
        last_t_us_ = 0;
        t_next_us = dt_us;
        anchor = impl_->prev_pos;
        ema_tx_ = anchor.x + delta_tx;
        ema_ty_ = anchor.y - delta_ty;
        target_tx = ema_tx_;
        target_ty = ema_ty_;
    }

    if (impl_->planner_update_target(impl_->planner_h, AbcVec2{target_tx, target_ty}, std::max<int64_t>(0, t_receipt_us)) != 0) {
        reset();
        return out;
    }

    uint64_t req_cap = 0;
    if (impl_->planner_required_capacity(impl_->planner_h, t_next_us, &req_cap) != 0) {
        reset();
        return out;
    }
    if (req_cap > impl_->sample_buf.size()) {
        impl_->sample_buf.resize(static_cast<size_t>(req_cap));
    }

    uint64_t written = 0;
    if (req_cap > 0) {
        if (impl_->planner_advance(impl_->planner_h, t_next_us, impl_->sample_buf.data(),
                                   impl_->sample_buf.size(), &written) != 0) {
            reset();
            return out;
        }
    }
    last_t_us_ = t_next_us;

    // Render 1 kHz integer count reports from continuous samples
    std::vector<AbcReport> reports;
    reports.reserve(static_cast<size_t>(written));
    int net_dx = 0, net_dy = 0;
    for (uint64_t i = 0; i < written; ++i) {
        AbcVec2 pt = impl_->sample_buf[i].position;
        AbcVec2 intent{pt.x - impl_->prev_pos.x, pt.y - impl_->prev_pos.y};
        AbcReport rep{0, 0};
        if (impl_->renderer_step(impl_->renderer_h, intent, &rep) != 0) {
            break;
        }
        int16_t rx = rep.dx;
        int16_t ry = static_cast<int16_t>(-rep.dy); // screen Y-down
        impl_->prev_pos = pt;
        impl_->rendered_pos.x += static_cast<double>(rx);
        impl_->rendered_pos.y -= static_cast<double>(ry);
        reports.push_back(AbcReport{rx, ry});
        net_dx += rx;
        net_dy += ry;
    }

    // Anti-recoil landing lock + per-axis budget capping + (0,0) tick coalescing
    bool settled_x = (dx_px * sig_dx_ < 0.0) && (std::abs(dx_px) <= turn_thresh);
    bool settled_y = (dy_px * sig_dy_ < 0.0) && (std::abs(dy_px) <= turn_thresh);
    double eff_dx = settled_x ? 0.0 : delta_tx;
    double eff_dy = settled_y ? 0.0 : delta_ty;

    bool suppress_x = (std::abs(eff_dx) <= 0.45) || (eff_dx > 0.45 && net_dx < 0) || (eff_dx < -0.45 && net_dx > 0);
    bool suppress_y = (std::abs(eff_dy) <= 0.45) || (eff_dy > 0.45 && net_dy < 0) || (eff_dy < -0.45 && net_dy > 0);
    int rem_x = settled_x ? 0 : std::max(0, static_cast<int>(std::floor(std::abs(delta_tx) / std::max(1.0, inflight_scale_x) + 0.5)));
    int rem_y = settled_y ? 0 : std::max(0, static_cast<int>(std::floor(std::abs(delta_ty) / std::max(1.0, inflight_scale_y) + 0.5)));
    int acc_x = 0, acc_y = 0;
    int cap = std::max(1, static_cast<int>(std::lround(cfg.abcurves_max_step)));
    double pending_delay = 0.0;

    for (const auto& r : reports) {
        int raw_dx = suppress_x ? 0 : static_cast<int>(r.dx);
        int raw_dy = suppress_y ? 0 : static_cast<int>(r.dy);
        if ((eff_dx > 0.45 && raw_dx < 0) || (eff_dx < -0.45 && raw_dx > 0)) raw_dx = 0;
        if ((eff_dy > 0.45 && raw_dy < 0) || (eff_dy < -0.45 && raw_dy > 0)) raw_dy = 0;

        int sdx = std::clamp(raw_dx, -cap, cap);
        int sdy = std::clamp(raw_dy, -cap, cap);

        if (sdx != 0) {
            int avail = std::max(0, rem_x - acc_x);
            int mag = std::min(std::abs(sdx), avail);
            sdx = (sdx > 0) ? mag : -mag;
            acc_x += std::abs(sdx);
        }
        if (sdy != 0) {
            int avail = std::max(0, rem_y - acc_y);
            int mag = std::min(std::abs(sdy), avail);
            sdy = (sdy > 0) ? mag : -mag;
            acc_y += std::abs(sdy);
        }

        if (sdx == 0 && sdy == 0) {
            if (!out.steps.empty()) {
                out.steps.back().delay_sec = std::min(0.006, out.steps.back().delay_sec + 0.001);
            } else {
                pending_delay = std::min(0.006, pending_delay + 0.001);
            }
        } else {
            out.steps.push_back(CoalescedStep{sdx, sdy, std::min(0.006, 0.001 + pending_delay)});
            pending_delay = 0.0;
            out.total_dx += sdx;
            out.total_dy += sdy;
        }
    }

    // Re-sync EMA anchor if clipping/suppression differed from planned step
    if (!reports.empty()) {
        double planned_dx = impl_->prev_pos.x - anchor.x;
        double planned_dy_scr = -(impl_->prev_pos.y - anchor.y);
        if (std::abs(out.total_dx - planned_dx) > 0.5 || std::abs(out.total_dy - planned_dy_scr) > 0.5) {
            ema_tx_ = impl_->prev_pos.x + (delta_tx - out.total_dx * inflight_scale_x);
            ema_ty_ = impl_->prev_pos.y - (delta_ty - out.total_dy * inflight_scale_y);
        }
    }

    if (aim_dist > std::max(2.0, dz_px) && out.total_dx == 0 && out.total_dy == 0) {
        ++zero_frames_;
    } else {
        zero_frames_ = 0;
    }

    int prev_cx = cum_sent_x_;
    int prev_cy = cum_sent_y_;
    cum_sent_x_ += out.total_dx;
    cum_sent_y_ += out.total_dy;
    last_sent_px_x_ = static_cast<double>(out.total_dx) / std::max(1e-6, cpx_x);
    last_sent_px_y_ = static_cast<double>(out.total_dy) / std::max(1e-6, cpx_y);

    double prev_ts = sent_history_.empty() ? 0.0 : sent_history_.back().ts;
    if (out.total_dx != 0 || out.total_dy != 0) {
        double t_start = std::max(now_sec, prev_ts + 1e-6);
        sent_history_.push_back(SentPoint{t_start, prev_cx, prev_cy});
        sent_history_.push_back(SentPoint{t_start + 0.0005, cum_sent_x_, cum_sent_y_});
    } else {
        sent_history_.push_back(SentPoint{std::max(now_sec, prev_ts), cum_sent_x_, cum_sent_y_});
    }
    while (sent_history_.size() > 128) sent_history_.pop_front();

    return out;
}

} // namespace mousebot
