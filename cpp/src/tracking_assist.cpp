#include "tracking_assist.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace mousebot {

// ---------------- 1A: WindMouseController ----------------

WindMouseController::WindMouseController() : rng_(0x5EED1337u) {}

void WindMouseController::reset() {
    carry_x_ = 0.0;
    carry_y_ = 0.0;
}

std::vector<CoalescedStep> WindMouseController::generate_path(float dx, float dy, const AppConfig& cfg) {
    std::vector<CoalescedStep> path;
    const double dist0 = std::hypot(static_cast<double>(dx), static_cast<double>(dy));
    if (dist0 < 1.0) return path;

    double current_x = 0.0;
    double current_y = 0.0;
    const double dest_x = static_cast<double>(dx);
    const double dest_y = static_cast<double>(dy);
    double vx = 0.0, vy = 0.0, wx = 0.0, wy = 0.0;
    double total_time = 0.0;

    const double sqrt3 = std::sqrt(3.0);
    constexpr double kDrag = 0.995;
    const double gravity = std::max(0.5, static_cast<double>(cfg.wm_gravity));
    const double wind = std::max(0.0, static_cast<double>(cfg.wm_wind));
    const double dist_thresh = std::max(0.0, static_cast<double>(cfg.wm_distance_threshold));
    const double max_step = std::max(static_cast<double>(cfg.wm_min_step),
                                     std::min(static_cast<double>(cfg.wm_max_step),
                                              static_cast<double>(cfg.max_step)));
    const double min_wait = std::max(0.0005, static_cast<double>(cfg.wm_min_delay));
    const double max_wait = std::max(min_wait, static_cast<double>(cfg.wm_max_delay));
    const double target_area = cfg.deadzone_fov_enabled
                                   ? std::max(1.5, static_cast<double>(cfg.deadzone_fovsize))
                                   : 2.0;

    std::uniform_real_distribution<double> u01(0.0, 1.0);
    std::uniform_real_distribution<double> uwait(min_wait, max_wait);

    for (int iter = 0; iter < 80; ++iter) {
        double rem_x = dest_x - current_x;
        double rem_y = dest_y - current_y;
        double dist_sq = rem_x * rem_x + rem_y * rem_y;
        if (dist_sq < target_area * target_area) break;

        double dist = (dist_sq > 1.0) ? std::sqrt(dist_sq) : 0.0;
        double eff_wind = (dist_thresh > 0.0 && dist < dist_thresh) ? (wind * 0.3) : wind;
        double eff_grav = (dist_thresh > 0.0 && dist < dist_thresh) ? (gravity * 1.5) : gravity;

        wx = wx / sqrt3 + (u01(rng_) - 0.5) * eff_wind * 2.0;
        wy = wy / sqrt3 + (u01(rng_) - 0.5) * eff_wind * 2.0;

        double gx = (dist > 1.0) ? (eff_grav * rem_x / dist) : 0.0;
        double gy = (dist > 1.0) ? (eff_grav * rem_y / dist) : 0.0;

        vx = (vx + wx + gx) * kDrag;
        vy = (vy + wy + gy) * kDrag;

        double step_sq = vx * vx + vy * vy;
        if (step_sq > max_step * max_step) {
            double sc = max_step / std::sqrt(step_sq);
            vx *= sc;
            vy *= sc;
        }

        double next_x = current_x + vx;
        double next_y = current_y + vy;
        double delay = uwait(rng_);

        carry_x_ += (next_x - current_x);
        carry_y_ += (next_y - current_y);
        int out_dx = static_cast<int>(std::lround(carry_x_));
        int out_dy = static_cast<int>(std::lround(carry_y_));
        carry_x_ -= out_dx;
        carry_y_ -= out_dy;

        if (out_dx != 0 || out_dy != 0) {
            path.push_back(CoalescedStep{out_dx, out_dy, delay});
        }

        current_x = next_x;
        current_y = next_y;
        total_time += delay;
        if (path.size() >= 48 || total_time > 0.12) break;
    }

    return path;
}

// ---------------- 2B: AntiSmokeFilter ----------------

namespace {

struct Pt2i {
    int x;
    int y;
    bool operator<(const Pt2i& o) const { return (x != o.x) ? (x < o.x) : (y < o.y); }
};

int64_t cross2d(const Pt2i& o, const Pt2i& a, const Pt2i& b) {
    return static_cast<int64_t>(a.x - o.x) * (b.y - o.y) -
           static_cast<int64_t>(a.y - o.y) * (b.x - o.x);
}

// Andrew's monotone chain 2D convex hull polygon area
double convex_hull_area(std::vector<Pt2i> pts) {
    if (pts.size() < 3) return static_cast<double>(pts.size());
    std::sort(pts.begin(), pts.end());
    std::vector<Pt2i> hull;
    hull.reserve(pts.size() * 2);
    for (const auto& p : pts) {
        while (hull.size() >= 2 && cross2d(hull[hull.size() - 2], hull.back(), p) <= 0)
            hull.pop_back();
        hull.push_back(p);
    }
    const size_t lower_sz = hull.size() + 1;
    for (int i = static_cast<int>(pts.size()) - 2; i >= 0; --i) {
        while (hull.size() >= lower_sz && cross2d(hull[hull.size() - 2], hull.back(), pts[i]) <= 0)
            hull.pop_back();
        hull.push_back(pts[i]);
    }
    if (hull.size() < 3) return 0.0;
    int64_t area2 = 0;
    for (size_t i = 0; i + 1 < hull.size(); ++i) {
        area2 += static_cast<int64_t>(hull[i].x) * hull[i + 1].y -
                 static_cast<int64_t>(hull[i + 1].x) * hull[i].y;
    }
    return 0.5 * static_cast<double>(std::abs(area2));
}

} // namespace

bool AntiSmokeFilter::is_bbox_plausible(const Rect& bbox, const DetectionResult& det) {
    if (bbox.w <= 0 || bbox.h <= 0 || det.mask.empty() || det.width <= 0 || det.height <= 0) {
        return true;
    }
    const int x1 = std::clamp(bbox.x - det.roi_x0, 0, det.width - 1);
    const int y1 = std::clamp(bbox.y - det.roi_y0, 0, det.height - 1);
    const int x2 = std::clamp(bbox.right() - det.roi_x0, x1 + 1, det.width);
    const int y2 = std::clamp(bbox.bottom() - det.roi_y0, y1 + 1, det.height);
    const int bw = x2 - x1;
    const int bh = y2 - y1;
    const double bbox_area = static_cast<double>(std::max(1, bw * bh));
    if (bbox_area < 48.0) return false;

    // 8-connected components inside bbox on det.mask
    const size_t n = static_cast<size_t>(bw) * static_cast<size_t>(bh);
    std::vector<uint8_t> vis(n, 0);
    std::vector<int> q;

    int valid_components = 0;
    int largest_area = 0;
    int largest_min_x = bw, largest_max_x = -1, largest_min_y = bh, largest_max_y = -1;
    std::vector<Pt2i> largest_pts;

    for (int y = 0; y < bh; ++y) {
        for (int x = 0; x < bw; ++x) {
            const uint8_t mval = det.mask[(y1 + y) * det.width + (x1 + x)];
            const int lidx = y * bw + x;
            if (!mval || vis[lidx]) continue;

            q.clear();
            q.push_back(lidx);
            vis[lidx] = 1;
            int min_x = x, max_x = x, min_y = y, max_y = y;
            std::vector<Pt2i> comp_pts;

            for (size_t head = 0; head < q.size(); ++head) {
                int cur = q[head];
                int cy = cur / bw;
                int cx = cur % bw;
                min_x = std::min(min_x, cx);
                max_x = std::max(max_x, cx);
                min_y = std::min(min_y, cy);
                max_y = std::max(max_y, cy);
                bool is_boundary = (cx == 0 || cy == 0 || cx == bw - 1 || cy == bh - 1);
                for (int dy = -1; dy <= 1; ++dy) {
                    int ny = cy + dy;
                    if (ny < 0 || ny >= bh) continue;
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = cx + dx;
                        if (nx < 0 || nx >= bw) continue;
                        if (det.mask[(y1 + ny) * det.width + (x1 + nx)] == 0) {
                            is_boundary = true;
                        } else {
                            int nidx = ny * bw + nx;
                            if (!vis[nidx]) {
                                vis[nidx] = 1;
                                q.push_back(nidx);
                            }
                        }
                    }
                }
                if (is_boundary) comp_pts.push_back(Pt2i{cx, cy});
            }

            int comp_area = static_cast<int>(q.size());
            if (comp_area >= 12) {
                ++valid_components;
                if (comp_area > largest_area) {
                    largest_area = comp_area;
                    largest_min_x = min_x;
                    largest_max_x = max_x;
                    largest_min_y = min_y;
                    largest_max_y = max_y;
                    largest_pts.swap(comp_pts);
                }
            }
        }
    }

    if (valid_components == 0 || largest_area <= 0) return false;

    const double fill_ratio = static_cast<double>(largest_area) / bbox_area;
    if (fill_ratio < 0.08) return false;

    const int lw = largest_max_x - largest_min_x + 1;
    const int lh = largest_max_y - largest_min_y + 1;
    if (lh <= 0) return false;
    const double aspect = static_cast<double>(lw) / static_cast<double>(lh);

    const double hull_area = convex_hull_area(std::move(largest_pts));
    const double solidity = (hull_area > 0.0) ? (static_cast<double>(largest_area) / hull_area) : 0.0;
    const double frame_area = static_cast<double>(std::max(1, det.full_width * det.full_height));
    const double bbox_area_ratio = bbox_area / frame_area;

    if (aspect >= 1.7 && fill_ratio >= 0.16) return false;
    if (solidity < 0.33 && fill_ratio >= 0.16) return false;
    if (fill_ratio >= 0.78 && valid_components <= 2) return false;
    if (bbox_area_ratio >= 0.08 && fill_ratio >= 0.30) return false;

    // Too many scattered components = particle/VFX noise
    if (valid_components >= 6 && fill_ratio < 0.50) return false;

    // Largest component too short relative to bbox = flat smoke/ground effect
    if (bh >= 25 && lh > 0) {
        double height_cover = static_cast<double>(lh) / static_cast<double>(bh);
        if (height_cover < 0.25 && fill_ratio >= 0.10) return false;
    }

    return true;
}

std::vector<DetectedTarget> AntiSmokeFilter::filter(const std::vector<DetectedTarget>& targets,
                                                    const DetectionResult& det,
                                                    bool enabled) {
    if (!enabled || targets.empty()) return targets;
    std::vector<DetectedTarget> kept;
    kept.reserve(targets.size());
    for (const auto& t : targets) {
        if (is_bbox_plausible(t.bbox, det)) {
            kept.push_back(t);
        }
    }
    return kept;
}

// ---------------- 2C: TargetSmoother ----------------

TargetSmoother::TargetSmoother(float ema_alpha, int switch_confirm_frames, float switch_radius_px)
    : ema_alpha_(std::clamp(ema_alpha, 0.0f, 1.0f)),
      switch_confirm_frames_(std::max(1, switch_confirm_frames)),
      switch_radius_px_(std::max(6.0f, switch_radius_px)) {}

void TargetSmoother::reset() {
    has_last_ = false;
    has_cand_ = false;
    stable_count_ = 0;
}

std::vector<DetectedTarget> TargetSmoother::stabilize(const std::vector<DetectedTarget>& targets,
                                                      float center_x, float center_y,
                                                      const AppConfig& cfg) {
    if (targets.empty()) {
        has_cand_ = false;
        stable_count_ = 0;
        return {};
    }

    const auto& best = *std::min_element(
        targets.begin(), targets.end(),
        [](const DetectedTarget& a, const DetectedTarget& b) {
            return a.dist_to_center < b.dist_to_center;
        });

    if (!has_last_) {
        has_last_ = true;
        last_x_ = best.head_x;
        last_y_ = best.head_y;
        last_bbox_ = best.bbox;
        DetectedTarget out = best;
        out.dist_to_center = fov_distance(out.head_x - center_x, out.head_y - center_y, cfg);
        return {out};
    }

    const bool cand_far = std::hypot(best.head_x - last_x_, best.head_y - last_y_) > switch_radius_px_;
    float desired_x = best.head_x;
    float desired_y = best.head_y;
    Rect desired_bbox = best.bbox;

    if (cand_far) {
        if (has_cand_ && std::hypot(best.head_x - cand_x_, best.head_y - cand_y_) <= switch_radius_px_) {
            ++stable_count_;
        } else {
            has_cand_ = true;
            cand_x_ = best.head_x;
            cand_y_ = best.head_y;
            stable_count_ = 1;
        }

        if (stable_count_ < switch_confirm_frames_) {
            desired_x = last_x_;
            desired_y = last_y_;
            desired_bbox = last_bbox_;
        } else {
            has_cand_ = false;
            stable_count_ = 0;
        }
    } else {
        has_cand_ = false;
        stable_count_ = 0;
    }

    // Adaptive alpha: responsive when target is far, smooth when close
    float err = std::hypot(desired_x - last_x_, desired_y - last_y_);
    float a = ema_alpha_ + (1.0f - ema_alpha_) * std::min(1.0f, err / std::max(1.0f, switch_radius_px_));
    const float sx = last_x_ + a * (desired_x - last_x_);
    const float sy = last_y_ + a * (desired_y - last_y_);
    last_x_ = sx;
    last_y_ = sy;
    last_bbox_ = desired_bbox;

    DetectedTarget out;
    out.bbox = desired_bbox;
    out.head_x = sx;
    out.head_y = sy;
    out.dist_to_center = fov_distance(sx - center_x, sy - center_y, cfg);
    return {out};
}

std::vector<DetectedTarget> TargetSmoother::stabilize(const std::vector<DetectedTarget>& targets,
                                                      float center_x, float center_y,
                                                      const AppConfig& cfg,
                                                      float ema_alpha, int switch_confirm_frames, float switch_radius) {
    ema_alpha_ = std::clamp(ema_alpha, 0.0f, 1.0f);
    switch_confirm_frames_ = std::max(1, switch_confirm_frames);
    switch_radius_px_ = std::max(6.0f, switch_radius);
    return stabilize(targets, center_x, center_y, cfg);
}

// ---------------- 2E: CaptureLagEstimator ----------------

CaptureLagEstimator::CaptureLagEstimator(double base_transport_s, double alpha)
    : base_transport_s_(std::max(0.004, base_transport_s)),
      alpha_(std::clamp(alpha, 0.02, 0.50)),
      lag_s_(kDefaultLagS) {}

double CaptureLagEstimator::update(double decode_ms, double grab_ms, double detect_ms) {
    double sample_s = base_transport_s_ +
                      std::max(0.0, (decode_ms + grab_ms + detect_ms) * 0.001);
    sample_s = std::clamp(sample_s, kMinLagS, kMaxLagS);
    std::lock_guard<std::mutex> lk(mutex_);
    lag_s_ = lag_s_ + alpha_ * (sample_s - lag_s_);
    return lag_s_;
}

double CaptureLagEstimator::lag_seconds() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return lag_s_;
}

void CaptureLagEstimator::reset() {
    std::lock_guard<std::mutex> lk(mutex_);
    lag_s_ = kDefaultLagS;
}

} // namespace mousebot
