#include "hsv_detector.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <emmintrin.h> // SSE2 — always available on x64 MSVC

namespace mousebot {

namespace {

double steady_now_sec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

inline int overlap_len(int a0, int a1, int b0, int b1) {
    return std::max(0, std::min(a1, b1) - std::max(a0, b0));
}

inline bool touches_border(const Rect& r, int img_w, int img_h, int margin) {
    return r.x <= margin || r.y <= margin ||
           (r.x + r.w) >= (img_w - margin) ||
           (r.y + r.h) >= (img_h - margin);
}

inline int count_nonzero_subrect(const uint8_t* mask, int img_w, int img_h,
                                 int x1, int y1, int x2, int y2) {
    int rx1 = std::clamp(x1, 0, img_w);
    int rx2 = std::clamp(x2, 0, img_w);
    int ry1 = std::clamp(y1, 0, img_h);
    int ry2 = std::clamp(y2, 0, img_h);
    if (rx2 <= rx1 || ry2 <= ry1) return 0;
    int cnt = 0;
    for (int y = ry1; y < ry2; ++y) {
        const uint8_t* row = mask + y * img_w + rx1;
        for (int x = 0; x < (rx2 - rx1); ++x) {
            cnt += (row[x] != 0);
        }
    }
    return cnt;
}

inline bool in_ranges(uint8_t h, uint8_t s, uint8_t v, const std::vector<HsvRange>& ranges) {
    for (const auto& rg : ranges) {
        if (h >= rg.h_min && h <= rg.h_max &&
            s >= rg.s_min && s <= rg.s_max &&
            v >= rg.v_min && v <= rg.v_max) {
            return true;
        }
    }
    return false;
}

void stabilize_axis_edges(int e1, int e2, int pe1, int pe2, int hold_count, int shimmer_tol,
                          int& out_e1, int& out_e2, bool& out_held) {
    int d1 = e1 - pe1;
    int d2 = e2 - pe2;
    // Rigid translation (both edges moving in same direction = active strafe):
    // pass straight through with 0-frame lag instead of freezing at 144 FPS.
    if ((d1 > 0 && d2 > 0) || (d1 < 0 && d2 < 0)) {
        out_e1 = e1;
        out_e2 = e2;
        out_held = false;
        return;
    }
    int ad1 = std::abs(d1);
    int ad2 = std::abs(d2);
    int max_d = std::max(ad1, ad2);
    int min_d = std::min(ad1, ad2);
    double center_shift = 0.5 * std::abs(static_cast<double>(d1 + d2));
    if ((max_d <= 1 && center_shift <= 0.5) ||
        (min_d == 0 && max_d <= shimmer_tol && center_shift <= 0.75 && hold_count < 2)) {
        out_e1 = pe1;
        out_e2 = pe2;
        out_held = true;
        return;
    }
    if (max_d <= 2 && center_shift <= 1.0) {
        out_e1 = static_cast<int>(std::lround(pe1 + 0.75 * d1));
        out_e2 = static_cast<int>(std::lround(pe2 + 0.75 * d2));
        out_held = false;
        return;
    }
    out_e1 = e1;
    out_e2 = e2;
    out_held = false;
}

} // namespace

void HsvDetector::bgr_to_hsv_pixel(uint8_t b, uint8_t g, uint8_t r,
                                   uint8_t& h, uint8_t& s, uint8_t& v) {
    static const std::array<uint32_t, 256> kInv255 = []() {
        std::array<uint32_t, 256> t{};
        t[0] = 0;
        for (int i = 1; i < 256; ++i) t[i] = (255u << 16) / static_cast<uint32_t>(i);
        return t;
    }();
    static const std::array<uint32_t, 256> kInv30 = []() {
        std::array<uint32_t, 256> t{};
        t[0] = 0;
        for (int i = 1; i < 256; ++i) t[i] = (30u << 16) / static_cast<uint32_t>(i);
        return t;
    }();

    const uint8_t vmax = (r >= g) ? ((r >= b) ? r : b) : ((g >= b) ? g : b);
    const uint8_t vmin = (r <= g) ? ((r <= b) ? r : b) : ((g <= b) ? g : b);
    const int diff = static_cast<int>(vmax) - static_cast<int>(vmin);

    v = vmax;
    if (diff == 0) {
        s = 0;
        h = 0;
        return;
    }

    s = static_cast<uint8_t>((static_cast<uint32_t>(diff) * kInv255[vmax] + 32768u) >> 16);

    int delta = 0;
    int base = 0;
    if (vmax == r) {
        delta = static_cast<int>(g) - static_cast<int>(b);
        base = 0;
    } else if (vmax == g) {
        delta = static_cast<int>(b) - static_cast<int>(r);
        base = 60;
    } else {
        delta = static_cast<int>(r) - static_cast<int>(g);
        base = 120;
    }
    const int64_t prod = static_cast<int64_t>(delta) * static_cast<int64_t>(kInv30[diff]);
    const int h_off = (prod >= 0)
                          ? static_cast<int>((prod + 32768) >> 16)
                          : -static_cast<int>(((-prod) + 32768) >> 16);
    int hue = base + h_off;
    if (hue < 0) hue += 180;
    if (hue >= 180) hue -= 180;
    h = static_cast<uint8_t>(hue);
}

std::vector<HsvRange> HsvDetector::resolve_ranges(const AppConfig& cfg) {
    if (cfg.color == "yellow") {
        return {HsvRange{20, 100, 100, 30, 255, 255}};
    }
    if (cfg.color == "purple") {
        return {HsvRange{120, 95, 70, 160, 255, 255}};
    }
    if (cfg.color == "red") {
        return {
            HsvRange{0, 100, 20, 10, 255, 255},
            HsvRange{160, 100, 20, 180, 255, 255},
        };
    }
    return {HsvRange{
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_min_h, 0, 179)),
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_min_s, 0, 255)),
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_min_v, 0, 255)),
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_max_h, 0, 179)),
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_max_s, 0, 255)),
        static_cast<uint8_t>(std::clamp(cfg.custom_hsv_max_v, 0, 255)),
    }};
}

void HsvDetector::reset_temporal_state() {
    prev_stable_.clear();
    prev_stable_ts_ = 0.0;
    prev_stable_w_ = 0;
    prev_stable_h_ = 0;
}

void HsvDetector::erode_rect(const uint8_t* src, uint8_t* dst, int w, int h, int kw, int kh) {
    const int rx = kw / 2;
    const int ry = kh / 2;
    tmp1_.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    for (int y = 0; y < h; ++y) {
        const uint8_t* srow = src + y * w;
        uint8_t* drow = tmp1_.data() + y * w;
        int zero_cnt = 0;
        for (int x = -rx; x <= rx; ++x) {
            if (srow[std::clamp(x, 0, w - 1)] == 0) ++zero_cnt;
        }
        for (int x = 0; x < w; ++x) {
            drow[x] = (zero_cnt == 0) ? 255 : 0;
            if (srow[std::clamp(x - rx, 0, w - 1)] == 0) --zero_cnt;
            if (srow[std::clamp(x + rx + 1, 0, w - 1)] == 0) ++zero_cnt;
        }
    }

    col_acc_.assign(w, 0);
    for (int y = -ry; y <= ry; ++y) {
        const uint8_t* row = tmp1_.data() + std::clamp(y, 0, h - 1) * w;
        for (int x = 0; x < w; ++x) col_acc_[x] += (row[x] == 0);
    }
    for (int y = 0; y < h; ++y) {
        uint8_t* drow = dst + y * w;
        for (int x = 0; x < w; ++x) drow[x] = (col_acc_[x] == 0) ? 255 : 0;
        const uint8_t* out_row = tmp1_.data() + std::clamp(y - ry, 0, h - 1) * w;
        const uint8_t* in_row = tmp1_.data() + std::clamp(y + ry + 1, 0, h - 1) * w;
        for (int x = 0; x < w; ++x) {
            col_acc_[x] += (in_row[x] == 0) - (out_row[x] == 0);
        }
    }
}

void HsvDetector::dilate_rect(const uint8_t* src, uint8_t* dst, int w, int h, int kw, int kh) {
    const int rx = kw / 2;
    const int ry = kh / 2;
    tmp1_.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    for (int y = 0; y < h; ++y) {
        const uint8_t* srow = src + y * w;
        uint8_t* drow = tmp1_.data() + y * w;
        int nz_cnt = 0;
        for (int x = -rx; x <= rx; ++x) {
            if (srow[std::clamp(x, 0, w - 1)] != 0) ++nz_cnt;
        }
        for (int x = 0; x < w; ++x) {
            drow[x] = (nz_cnt > 0) ? 255 : 0;
            if (srow[std::clamp(x - rx, 0, w - 1)] != 0) --nz_cnt;
            if (srow[std::clamp(x + rx + 1, 0, w - 1)] != 0) ++nz_cnt;
        }
    }

    col_acc_.assign(w, 0);
    for (int y = -ry; y <= ry; ++y) {
        const uint8_t* row = tmp1_.data() + std::clamp(y, 0, h - 1) * w;
        for (int x = 0; x < w; ++x) col_acc_[x] += (row[x] != 0);
    }
    for (int y = 0; y < h; ++y) {
        uint8_t* drow = dst + y * w;
        for (int x = 0; x < w; ++x) drow[x] = (col_acc_[x] > 0) ? 255 : 0;
        const uint8_t* out_row = tmp1_.data() + std::clamp(y - ry, 0, h - 1) * w;
        const uint8_t* in_row = tmp1_.data() + std::clamp(y + ry + 1, 0, h - 1) * w;
        for (int x = 0; x < w; ++x) {
            col_acc_[x] += (in_row[x] != 0) - (out_row[x] != 0);
        }
    }
}

bool HsvDetector::boxes_overlap(const Rect& a, const Rect& b) {
    return (a.x < b.x + b.w && a.x + a.w > b.x) &&
           (a.y < b.y + b.h && a.y + a.h > b.y);
}

bool HsvDetector::boxes_should_merge(const Rect& r1, const Rect& r2, int dist_threshold) {
    const int x1r = r1.x + r1.w, y1r = r1.y + r1.h;
    const int x2r = r2.x + r2.w, y2r = r2.y + r2.h;
    const int h_overlap = overlap_len(r1.x, x1r, r2.x, x2r);
    const int merged_w = std::max(x1r, x2r) - std::min(r1.x, r2.x);
    const int merged_h = std::max(y1r, y2r) - std::min(r1.y, r2.y);

    if (r1.h >= 22 && r2.h >= 22 && std::min(r1.w, r2.w) >= 12) {
        if (h_overlap < 0.45 * std::min(r1.w, r2.w) &&
            merged_w > 0.82 * std::max(1, merged_h)) {
            return false;
        }
    }

    if (boxes_overlap(r1, r2)) return true;

    const int h_gap = std::max(0, std::max(r1.x, r2.x) - std::min(x1r, x2r));
    const int v_gap = std::max(0, std::max(r1.y, r2.y) - std::min(y1r, y2r));
    const int v_overlap = overlap_len(r1.y, y1r, r2.y, y2r);

    const int a1 = std::max(1, r1.area());
    const int a2 = std::max(1, r2.area());
    const double size_ratio = static_cast<double>(std::min(a1, a2)) /
                              static_cast<double>(std::max(a1, a2));
    if (size_ratio > 0.80) return false;

    const int intra_dist = (merged_w <= 0.80 * std::max(1, merged_h))
                               ? std::max(dist_threshold, 8)
                               : dist_threshold;
    const bool close_h = (h_gap <= intra_dist) && (v_overlap >= 0.55 * std::min(r1.h, r2.h));
    const bool close_v = (v_gap <= intra_dist) && (h_overlap >= 0.45 * std::min(r1.w, r2.w));
    return close_h || close_v;
}

std::vector<Rect> HsvDetector::merge_close_rects(std::vector<Rect> rects, int dist_threshold) {
    if (rects.size() <= 1) return rects;

    std::sort(rects.begin(), rects.end(),
              [](const Rect& a, const Rect& b) { return a.area() > b.area(); });

    std::vector<bool> used(rects.size(), false);
    std::vector<Rect> merged;
    for (size_t i = 0; i < rects.size(); ++i) {
        if (used[i]) continue;
        int nx1 = rects[i].x, ny1 = rects[i].y;
        int nx2 = rects[i].right(), ny2 = rects[i].bottom();

        bool changed = true;
        while (changed) {
            changed = false;
            Rect cur{nx1, ny1, nx2 - nx1, ny2 - ny1};
            for (size_t j = 0; j < rects.size(); ++j) {
                if (i == j || used[j]) continue;
                if (boxes_should_merge(cur, rects[j], dist_threshold)) {
                    nx1 = std::min(nx1, rects[j].x);
                    ny1 = std::min(ny1, rects[j].y);
                    nx2 = std::max(nx2, rects[j].right());
                    ny2 = std::max(ny2, rects[j].bottom());
                    used[j] = true;
                    changed = true;
                }
            }
        }
        used[i] = true;
        merged.push_back(Rect{nx1, ny1, std::max(1, nx2 - nx1), std::max(1, ny2 - ny1)});
    }

    std::sort(merged.begin(), merged.end(),
              [](const Rect& a, const Rect& b) { return a.area() > b.area(); });
    return merged;
}

std::vector<Rect> HsvDetector::filter_false_positive_rects(const std::vector<Rect>& rects,
                                                           const uint8_t* raw_mask,
                                                           int img_w, int img_h,
                                                           const AppConfig& cfg) {
    if (!cfg.detection_upright_filter_enabled &&
        !cfg.detection_hollow_filter_enabled &&
        !cfg.detection_disable_empty_fallback &&
        !cfg.detection_anti_vfx_enabled) {
        return rects;
    }

    std::vector<Rect> kept;
    kept.reserve(rects.size());
    for (const auto& r : rects) {
        if (r.w <= 0 || r.h <= 0) continue;

        if (cfg.detection_upright_filter_enabled &&
            (static_cast<double>(r.w) / static_cast<double>(r.h)) > 2.2) {
            continue;
        }

        int rx1 = std::max(0, r.x);
        int ry1 = std::max(0, r.y);
        int rx2 = std::min(img_w, r.right());
        int ry2 = std::min(img_h, r.bottom());
        int raw_px = count_nonzero_subrect(raw_mask, img_w, img_h, rx1, ry1, rx2, ry2);
        int min_raw_px = (r.w <= 22 && r.h <= 30) ? 3 : 8;
        if (cfg.detection_disable_empty_fallback && raw_px < min_raw_px) {
            continue;
        }

        // Hollow interior check: reject solid purple VFX/UI blocks on medium/close targets
        if (cfg.detection_hollow_filter_enabled && r.w >= 18 && r.h >= 32) {
            int cx1 = r.x + static_cast<int>(std::lround(r.w * 0.30));
            int cx2 = r.x + static_cast<int>(std::lround(r.w * 0.70));
            int cy1 = r.y + static_cast<int>(std::lround(r.h * 0.28));
            int cy2 = r.y + static_cast<int>(std::lround(r.h * 0.68));
            int core_area = std::max(0, cx2 - cx1) * std::max(0, cy2 - cy1);
            if (core_area >= 16) {
                double core_fill = static_cast<double>(count_nonzero_subrect(raw_mask, img_w, img_h, cx1, cy1, cx2, cy2)) / core_area;
                int box_area = std::max(1, (rx2 - rx1) * (ry2 - ry1));
                double raw_box_fill = static_cast<double>(raw_px) / box_area;
                if (core_fill >= 0.55 && raw_box_fill >= 0.38) {
                    continue;
                }
            }
        }

        // Valorant Anti-VFX filter: reject circular orbs (Reyna Leer, Astra Star, Omen Blind)
        // and low ground-only ability strips
        if (cfg.detection_anti_vfx_enabled && r.w >= 22 && r.h >= 28) {
            double aspect = static_cast<double>(r.w) / static_cast<double>(r.h);
            if (aspect >= 0.78 && aspect <= 1.35 && r.h <= 85) {
                int cx1 = r.x + static_cast<int>(std::lround(r.w * 0.25));
                int cx2 = r.x + static_cast<int>(std::lround(r.w * 0.75));
                int cy1 = r.y + static_cast<int>(std::lround(r.h * 0.25));
                int cy2 = r.y + static_cast<int>(std::lround(r.h * 0.75));
                int c_area = std::max(0, cx2 - cx1) * std::max(0, cy2 - cy1);
                if (c_area >= 12) {
                    double c_fill = static_cast<double>(count_nonzero_subrect(raw_mask, img_w, img_h, cx1, cy1, cx2, cy2)) / c_area;
                    if (c_fill >= 0.35) continue;
                }
            }
            if (r.w >= 20 && r.h >= 42) {
                int top_y2 = std::min(img_h, ry1 + std::max(4, r.h / 4));
                int bot_y1 = std::max(0, ry2 - std::max(4, r.h / 4));
                int top_area = std::max(1, (rx2 - rx1) * std::max(1, top_y2 - ry1));
                int bot_area = std::max(1, (rx2 - rx1) * std::max(1, ry2 - bot_y1));
                double top_fill = static_cast<double>(count_nonzero_subrect(raw_mask, img_w, img_h, rx1, ry1, rx2, top_y2)) / top_area;
                double bot_fill = static_cast<double>(count_nonzero_subrect(raw_mask, img_w, img_h, rx1, bot_y1, rx2, ry2)) / bot_area;
                if (top_fill < 0.015 && bot_fill >= 0.28) continue;
            }
        }

        // Scatter filter: count horizontal pixel runs across sampled rows.
        // Particles/sparkles produce many short disconnected runs; a person outline has 1-2 per row.
        if (cfg.detection_anti_vfx_enabled && r.w >= 14 && r.h >= 18) {
            int runs = 0;
            int sample_step = std::max(1, (ry2 - ry1) / 8);
            for (int sy = ry1; sy < ry2; sy += sample_step) {
                bool in_run = false;
                for (int sx = rx1; sx < rx2; ++sx) {
                    bool px = raw_mask[sy * img_w + sx] != 0;
                    if (px && !in_run) { ++runs; in_run = true; }
                    else if (!px) in_run = false;
                }
            }
            if (runs >= 28) continue;
        }

        kept.push_back(r);
    }
    return kept;
}

std::vector<Rect> HsvDetector::stabilize_detected_rects(const std::vector<Rect>& rects,
                                                        int full_w, int full_h, double now_sec) {
    if ((now_sec - prev_stable_ts_) > 0.25 || prev_stable_.empty() ||
        (prev_stable_w_ != 0 && (prev_stable_w_ != full_w || prev_stable_h_ != full_h))) {
        prev_stable_.clear();
        for (const auto& r : rects) {
            prev_stable_.push_back(StableRect{r.x, r.y, r.w, r.h, 0});
        }
        prev_stable_ts_ = now_sec;
        prev_stable_w_ = full_w;
        prev_stable_h_ = full_h;
        return rects;
    }

    std::vector<bool> used(prev_stable_.size(), false);
    std::vector<Rect> stabilized;
    std::vector<StableRect> next_state;
    stabilized.reserve(rects.size());
    next_state.reserve(rects.size());

    for (const auto& r : rects) {
        double cx = r.x + 0.5 * r.w;
        double cy = r.y + 0.5 * r.h;
        double max_center_dist = std::max(8.0, 0.25 * std::max(r.w, r.h));

        int best_idx = -1;
        double best_dist = 1e9;
        for (size_t i = 0; i < prev_stable_.size(); ++i) {
            if (used[i]) continue;
            const auto& p = prev_stable_[i];
            if (std::abs(r.w - p.w) > std::max(10.0, 0.35 * p.w) ||
                std::abs(r.h - p.h) > std::max(12.0, 0.35 * p.h)) {
                continue;
            }
            double dist = std::hypot(cx - (p.x + 0.5 * p.w), cy - (p.y + 0.5 * p.h));
            if (dist <= max_center_dist && dist < best_dist) {
                best_dist = dist;
                best_idx = static_cast<int>(i);
            }
        }

        if (best_idx < 0) {
            stabilized.push_back(r);
            next_state.push_back(StableRect{r.x, r.y, r.w, r.h, 0});
            continue;
        }

        used[best_idx] = true;
        const auto& p = prev_stable_[best_idx];
        int sx1, sx2, sy1, sy2;
        bool held_x = false, held_y = false;
        stabilize_axis_edges(r.x, r.right(), p.x, p.x + p.w, p.hold_count, 2, sx1, sx2, held_x);
        stabilize_axis_edges(r.y, r.bottom(), p.y, p.y + p.h, p.hold_count, 2, sy1, sy2, held_y);
        int sw = std::max(1, sx2 - sx1);
        int sh = std::max(1, sy2 - sy1);
        int new_hold = (held_x || held_y) ? (p.hold_count + 1) : 0;
        stabilized.push_back(Rect{sx1, sy1, sw, sh});
        next_state.push_back(StableRect{sx1, sy1, sw, sh, new_hold});
    }

    prev_stable_.swap(next_state);
    prev_stable_ts_ = now_sec;
    prev_stable_w_ = full_w;
    prev_stable_h_ = full_h;
    return stabilized;
}

void HsvDetector::split_single_wide_rect(const Rect& rect,
                                         const uint8_t* raw_mask,
                                         const uint8_t* mask,
                                         int img_w, int img_h,
                                         int depth,
                                         std::vector<Rect>& out) const {
    const int x = rect.x, y = rect.y, w = rect.w, h = rect.h;
    if (depth >= 2 || h < 32 || w < 48 || (static_cast<double>(w) / h) < 0.85) {
        out.push_back(rect);
        return;
    }

    const int upper_h = std::max(8, static_cast<int>(h * 0.45));
    std::vector<double> cols(w, 0.0);
    for (int ry = y; ry < std::min(img_h, y + upper_h); ++ry) {
        const uint8_t* row = raw_mask + ry * img_w + x;
        for (int cx = 0; cx < w; ++cx) {
            if (row[cx] > 0) cols[cx] += 1.0;
        }
    }

    std::vector<double> smooth(w, 0.0);
    for (int i = 0; i < w; ++i) {
        double sum = cols[i];
        if (i > 0) sum += cols[i - 1];
        if (i + 1 < w) sum += cols[i + 1];
        smooth[i] = sum / 3.0;
    }

    const int min_sub_w = std::max(14, static_cast<int>(h * 0.42));
    if (w < 2 * min_sub_w + 2) {
        out.push_back(rect);
        return;
    }

    int best_split = -1;
    double best_score = 1e9;
    for (int k = min_sub_w; k < w - min_sub_w; ++k) {
        double l_peak = 0.0;
        for (int i = std::max(0, k - 30); i < std::max(1, k - 2); ++i)
            l_peak = std::max(l_peak, smooth[i]);
        double r_peak = 0.0;
        for (int i = std::min(w - 1, k + 2); i < std::min(w, k + 30); ++i)
            r_peak = std::max(r_peak, smooth[i]);
        double val = smooth[k];
        if (l_peak >= 4.0 && r_peak >= 4.0 && val <= 0.35 * std::min(l_peak, r_peak)) {
            double score = val / std::max(1.0, std::min(l_peak, r_peak));
            if (score < best_score) {
                best_score = score;
                best_split = k;
            }
        }
    }

    if (best_split < 0) {
        out.push_back(rect);
        return;
    }

    std::vector<Rect> children;
    int spans[2][2] = {{0, best_split}, {best_split, w}};
    for (auto& sp : spans) {
        int x0 = sp[0], x1 = sp[1];
        int min_x = img_w, min_y = img_h, max_x = -1, max_y = -1;
        int cnt = 0;
        for (int ry = y; ry < std::min(img_h, y + h); ++ry) {
            const uint8_t* row = mask + ry * img_w;
            for (int rx = x + x0; rx < std::min(img_w, x + x1); ++rx) {
                if (row[rx] > 0) {
                    ++cnt;
                    min_x = std::min(min_x, rx);
                    max_x = std::max(max_x, rx);
                    min_y = std::min(min_y, ry);
                    max_y = std::max(max_y, ry);
                }
            }
        }
        if (cnt < 20) continue;
        int nw = max_x - min_x + 1;
        int nh = max_y - min_y + 1;
        if (nw >= 10 && nh >= 16 && nw * nh >= 120) {
            split_single_wide_rect(Rect{min_x, min_y, nw, nh}, raw_mask, mask,
                                   img_w, img_h, depth + 1, children);
        }
    }

    if (children.size() >= 2) {
        out.insert(out.end(), children.begin(), children.end());
    } else {
        out.push_back(rect);
    }
}

std::vector<Rect> HsvDetector::split_wide_multi_target_rects(const std::vector<Rect>& rects,
                                                             const uint8_t* raw_mask,
                                                             const uint8_t* mask,
                                                             int img_w, int img_h) const {
    std::vector<Rect> out;
    out.reserve(rects.size());
    for (const auto& r : rects) {
        split_single_wide_rect(r, raw_mask, mask, img_w, img_h, 0, out);
    }
    return out;
}

std::vector<Rect> HsvDetector::recover_far_foveated_rects(const uint8_t* bgr,
                                                          int img_w, int img_h,
                                                          const std::vector<HsvRange>& ranges) {
    if (ranges.empty() || img_w < 16 || img_h < 16) return {};
    const auto& r0 = ranges[0];
    HsvRange far{};
    int core_s_min = 80, core_v_min = 90;

    if (r0.h_min >= 110 && r0.h_min <= 135 && r0.h_max >= 145 && r0.s_min >= 70) {
        far = HsvRange{
            static_cast<uint8_t>(std::max(118, static_cast<int>(r0.h_min) - 2)),
            72,
            static_cast<uint8_t>(std::max(82, static_cast<int>(r0.v_min) - 8)),
            static_cast<uint8_t>(std::min(166, std::max(static_cast<int>(r0.h_max), 165))),
            r0.s_max,
            r0.v_max,
        };
        core_s_min = 80;
        core_v_min = 90;
    } else if (r0.h_min >= 14 && r0.h_min <= 26 && r0.h_max <= 38 && r0.s_min >= 70) {
        far = HsvRange{
            static_cast<uint8_t>(std::max(17, static_cast<int>(r0.h_min) - 2)),
            74,
            static_cast<uint8_t>(std::max(85, static_cast<int>(r0.v_min) - 10)),
            static_cast<uint8_t>(std::min(34, static_cast<int>(r0.h_max) + 4)),
            r0.s_max,
            r0.v_max,
        };
        core_s_min = 84;
        core_v_min = 92;
    } else {
        return {};
    }

    const int cx = img_w / 2;
    const int cy = img_h / 2;
    const int x0 = std::max(0, cx - 40);
    const int x1 = std::min(img_w, cx + 40);
    const int y0 = std::max(0, cy - 44);
    const int y1 = std::min(img_h, cy + 44);
    const int pw = x1 - x0;
    const int ph = y1 - y0;
    if (pw < 8 || ph < 8) return {};

    std::vector<uint8_t> patch(static_cast<size_t>(pw) * ph, 0);
    std::vector<uint8_t> core(static_cast<size_t>(pw) * ph, 0);
    for (int y = 0; y < ph; ++y) {
        const uint8_t* brow = bgr + ((y0 + y) * img_w + x0) * 3;
        for (int x = 0; x < pw; ++x) {
            uint8_t h, s, v;
            bgr_to_hsv_pixel(brow[x * 3], brow[x * 3 + 1], brow[x * 3 + 2], h, s, v);
            if (h >= far.h_min && h <= far.h_max &&
                s >= far.s_min && s <= far.s_max &&
                v >= far.v_min && v <= far.v_max) {
                patch[y * pw + x] = 255;
                if (s >= core_s_min && v >= core_v_min) {
                    core[y * pw + x] = 255;
                }
            }
        }
    }

    std::vector<uint8_t> vis(static_cast<size_t>(pw) * ph, 0);
    std::vector<int> q;
    std::vector<Rect> out;
    for (int y = 0; y < ph; ++y) {
        for (int x = 0; x < pw; ++x) {
            int idx = y * pw + x;
            if (!patch[idx] || vis[idx]) continue;
            q.clear();
            q.push_back(idx);
            vis[idx] = 1;
            int min_x = x, max_x = x, min_y = y, max_y = y;
            int pix_cnt = 0, core_cnt = 0;
            for (size_t head = 0; head < q.size(); ++head) {
                int cur = q[head];
                int cy_ = cur / pw;
                int cx_ = cur % pw;
                ++pix_cnt;
                if (core[cur]) ++core_cnt;
                min_x = std::min(min_x, cx_);
                max_x = std::max(max_x, cx_);
                min_y = std::min(min_y, cy_);
                max_y = std::max(max_y, cy_);
                for (int dy = -2; dy <= 2; ++dy) {
                    for (int dx = -2; dx <= 2; ++dx) {
                        int nx = cx_ + dx, ny = cy_ + dy;
                        if (nx >= 0 && nx < pw && ny >= 0 && ny < ph) {
                            int nidx = ny * pw + nx;
                            if (patch[nidx] && !vis[nidx]) {
                                vis[nidx] = 1;
                                q.push_back(nidx);
                            }
                        }
                    }
                }
            }
            int bw = max_x - min_x + 1;
            int bh = max_y - min_y + 1;
            double aspect = static_cast<double>(bw) / std::max(1, bh);
            if (pix_cnt >= 6 && core_cnt >= 3 &&
                bw >= 4 && bw <= 24 && bh >= 7 && bh <= 40 && (bw * bh) <= 650 &&
                aspect >= 0.22 && aspect <= 1.4) {
                out.push_back(Rect{x0 + min_x, y0 + min_y, bw, bh});
            }
        }
    }
    return out;
}

void HsvDetector::estimate_head_position(const Rect& bbox,
                                         const uint8_t* mask,
                                         int mask_w, int mask_h,
                                         int roi_x0, int roi_y0,
                                         const AppConfig& cfg,
                                         float& out_hx, float& out_hy) {
    const int width = std::max(1, bbox.w);
    const int height = std::max(1, bbox.h);
    const float aspect = static_cast<float>(width) / static_cast<float>(height);

    const float base_ratio = std::clamp(cfg.head_estimate_ratio, 0.05f, 0.40f);
    float eff_ratio = base_ratio;
    // Continuous vertical head ratio from main.py:_estimate_head_positions, applied as a
    // multiplier on the configured ratio. It used to be min()/max() against base_ratio,
    // which pinned the result to the curve's own constants: any setting above 0.095 was
    // inert on every silhouette taller than 36 px. base_ratio == 0.095f reproduces the
    // original curve exactly at every height.
    if (height <= 20 && width <= 20 && aspect >= 0.72f && aspect <= 1.02f) {
        eff_ratio = std::max(base_ratio, 0.24f); // Narrow square head-only peek behind cover
    } else if (height >= 36) {
        eff_ratio = base_ratio; // Full/upper-body silhouette
    } else {
        // Short/far silhouettes aim ~10.5% deeper: the bbox top edge is noisy at low pixel counts.
        float t_h = std::clamp(static_cast<float>(height - 20) / 16.0f, 0.0f, 1.0f);
        eff_ratio = base_ratio * (1.105f - 0.105f * t_h);
    }

    float geom_hx = bbox.x + width * 0.5f;
    float geom_hy = std::max(static_cast<float>(bbox.y) + 1.0f,
                             static_cast<float>(bbox.y) + static_cast<float>(height) * eff_ratio);

    // Top 12% head crown X refinement from mask (above shoulders so arms/guns never pull X).
    // min_cx/max_cx below are an inclusive column span, so the centre is (min + max + 1) / 2:
    // column k covers [k, k+1), which puts the span's left edge at min_cx and its right edge
    // at max_cx + 1. Dropping the +1 biased every refined aim point half a pixel left,
    // measured at exactly -0.50 px on a symmetric silhouette at every size, in both morph
    // modes, and it disagreed with the geometric fallback above, which already measures
    // from the bbox edge.
    if (mask && mask_w > 0 && mask_h > 0) {
        int mx1 = std::clamp(bbox.x - roi_x0, 0, mask_w - 1);
        int my1 = std::clamp(bbox.y - roi_y0, 0, mask_h - 1);
        int mx2 = std::clamp(bbox.right() - roi_x0, mx1 + 1, mask_w);
        int my2 = std::clamp(bbox.bottom() - roi_y0, my1 + 1, mask_h);
        int bh_m = std::max(1, my2 - my1);

        int crown_h = std::max(3, static_cast<int>(std::lround(bh_m * 0.12)));
        int cy2 = std::min(my2, my1 + crown_h);
        int min_cx = mx2, max_cx = -1, crown_cnt = 0;
        for (int y = my1; y < cy2; ++y) {
            const uint8_t* row = mask + y * mask_w;
            for (int x = mx1; x < mx2; ++x) {
                if (row[x] > 0) {
                    ++crown_cnt;
                    min_cx = std::min(min_cx, x);
                    max_cx = std::max(max_cx, x);
                }
            }
        }

        int min_refine_px = std::max(4, cfg.head_refine_min_pixels);
        int min_crown_px = std::max(4, std::min(12, min_refine_px / 2));
        if (crown_cnt >= min_crown_px && max_cx >= min_cx) {
            geom_hx = static_cast<float>(roi_x0) + 0.5f * static_cast<float>(min_cx + max_cx + 1);
        } else {
            int upper_h = std::max(5, static_cast<int>(std::lround(bh_m * 0.24)));
            int uy2 = std::min(my2, my1 + upper_h);
            int umin = mx2, umax = -1, ucnt = 0;
            for (int y = my1; y < uy2; ++y) {
                const uint8_t* row = mask + y * mask_w;
                for (int x = mx1; x < mx2; ++x) {
                    if (row[x] > 0) {
                        ++ucnt;
                        umin = std::min(umin, x);
                        umax = std::max(umax, x);
                    }
                }
            }
            if (ucnt >= min_refine_px && umax >= umin) {
                geom_hx = static_cast<float>(roi_x0) + 0.5f * static_cast<float>(umin + umax + 1);
            }
        }
    }

    // Distance-scaled user offset: proportional to bbox height, so the nudge keeps the
    // same body-relative meaning at every range. The old 0.72 + 0.28 * clamp(h/ref, 0, 1)
    // curve flattened at h == ref and left a near-constant pixel offset, which pushed far
    // targets most of a head-depth low and let near ones drift back up to the crown.
    float scale = 1.0f;
    if (cfg.aim_offset_distance_scaling && cfg.aim_offset_ref_height > 16.0f) {
        scale = std::max(0.0f, static_cast<float>(height) / cfg.aim_offset_ref_height);
    }
    out_hx = geom_hx + cfg.aim_offset_x * scale;
    out_hy = geom_hy + cfg.aim_offset_y * scale;
}

int HsvDetector::count_center_roi_pixels(const DetectionResult& det, int roi_size) {
    if (det.raw_mask.empty() || det.width <= 0 || det.height <= 0) return 0;
    int half = std::max(1, roi_size / 2);
    int cx = det.full_width / 2 - det.roi_x0;
    int cy = det.full_height / 2 - det.roi_y0;
    return count_nonzero_subrect(det.raw_mask.data(), det.width, det.height,
                                 cx - half, cy - half, cx + half, cy + half);
}

DetectionResult HsvDetector::detect(const uint8_t* bgr, int full_w, int full_h, const AppConfig& cfg,
                                    bool has_locked_target, float locked_x, float locked_y,
                                    bool use_dynamic_roi) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();

    DetectionResult res;
    res.full_width = full_w;
    res.full_height = full_h;
    if (!bgr || full_w <= 0 || full_h <= 0) return res;

    // 1. Dynamic FOV ROI crop (exact port of main.py:723-743) -> ~3.5x faster & cuts edge clutter
    int roi_x0 = 0, roi_y0 = 0, width = full_w, height = full_h;
    const uint8_t* src_bgr = bgr;

    if (use_dynamic_roi) {
        float active_fov = std::max(10.0f, cfg.fovsize);
        int half_roi_x = static_cast<int>(std::ceil(active_fov + std::max(48.0f, active_fov * 0.45f)));
        int half_roi_y = std::max(half_roi_x, 115);
        if (2 * half_roi_x < full_w - 16 || 2 * half_roi_y < full_h - 16) {
            int cx0 = full_w / 2;
            int cy0 = full_h / 2;
            int x0 = std::max(0, cx0 - half_roi_x);
            int y0 = std::max(0, cy0 - half_roi_y);
            int x1 = std::min(full_w, cx0 + half_roi_x);
            int y1 = std::min(full_h, cy0 + half_roi_y);
            if ((x1 - x0) >= 32 && (y1 - y0) >= 32) {
                roi_x0 = x0;
                roi_y0 = y0;
                width = x1 - x0;
                height = y1 - y0;
                roi_bgr_.resize(static_cast<size_t>(width) * height * 3u);
                const size_t row_bytes = static_cast<size_t>(width) * 3u;
                for (int y = 0; y < height; ++y) {
                    std::memcpy(roi_bgr_.data() + y * row_bytes,
                                bgr + ((roi_y0 + y) * full_w + roi_x0) * 3u,
                                row_bytes);
                }
                src_bgr = roi_bgr_.data();
            }
        }
    }

    res.roi_x0 = roi_x0;
    res.roi_y0 = roi_y0;
    res.width = width;
    res.height = height;

    const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
    res.raw_mask.assign(total, 0);
    res.mask.assign(total, 0);
    tmp2_.assign(total, 0);

    const auto ranges = resolve_ranges(cfg);

    // 2. BGR -> HSV + range check (GPU compute or CPU SSE2)
    bool used_gpu = false;
    if (cfg.use_gpu_detect) {
        if (!gpu_init_attempted_) {
            gpu_init_attempted_ = true;
            gpu_.init();
        }
        if (gpu_.is_ready()) {
            used_gpu = gpu_.detect_mask(src_bgr, width, height, ranges, res.raw_mask.data());
        }
    }

    if (!used_gpu) {
        // CPU SSE2 path: scalar BGR→HSV + 16-wide SSE2 range check
        constexpr size_t kBatch = 16;
        alignas(16) uint8_t hb[kBatch], sb[kBatch], vb[kBatch];
        const __m128i vzero = _mm_setzero_si128();
        uint8_t* dst = res.raw_mask.data();

        size_t i = 0;
        const size_t simd_end = total - (total % kBatch);
        for (; i < simd_end; i += kBatch) {
            const uint8_t* px = src_bgr + i * 3;
            for (size_t j = 0; j < kBatch; ++j) {
                bgr_to_hsv_pixel(px[j * 3], px[j * 3 + 1], px[j * 3 + 2],
                                 hb[j], sb[j], vb[j]);
            }

            __m128i hv = _mm_load_si128(reinterpret_cast<const __m128i*>(hb));
            __m128i sv = _mm_load_si128(reinterpret_cast<const __m128i*>(sb));
            __m128i vv = _mm_load_si128(reinterpret_cast<const __m128i*>(vb));

            __m128i any = vzero;
            for (const auto& rg : ranges) {
                __m128i h_ok = _mm_cmpeq_epi8(
                    _mm_or_si128(_mm_subs_epu8(_mm_set1_epi8(static_cast<char>(rg.h_min)), hv),
                                 _mm_subs_epu8(hv, _mm_set1_epi8(static_cast<char>(rg.h_max)))),
                    vzero);
                __m128i s_ok = _mm_cmpeq_epi8(
                    _mm_or_si128(_mm_subs_epu8(_mm_set1_epi8(static_cast<char>(rg.s_min)), sv),
                                 _mm_subs_epu8(sv, _mm_set1_epi8(static_cast<char>(rg.s_max)))),
                    vzero);
                __m128i v_ok = _mm_cmpeq_epi8(
                    _mm_or_si128(_mm_subs_epu8(_mm_set1_epi8(static_cast<char>(rg.v_min)), vv),
                                 _mm_subs_epu8(vv, _mm_set1_epi8(static_cast<char>(rg.v_max)))),
                    vzero);
                any = _mm_or_si128(any, _mm_and_si128(h_ok, _mm_and_si128(s_ok, v_ok)));
            }
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i), any);
        }

        // Scalar tail for remaining pixels
        for (; i < total; ++i) {
            uint8_t h, s, v;
            bgr_to_hsv_pixel(src_bgr[i * 3], src_bgr[i * 3 + 1], src_bgr[i * 3 + 2], h, s, v);
            dst[i] = in_ranges(h, s, v, ranges) ? 255 : 0;
        }
    }

    // 3. Morphology (stable or legacy)
    if (cfg.detection_morph_mode == "stable") {
        int ck = std::clamp(cfg.detection_close_kernel, 1, 13);
        if (ck % 2 == 0) ++ck;

        // CLOSE only, straight off the raw mask. There used to be an OPEN stage ahead of
        // this, and a recovery pass behind it; both are gone, because the signal here is
        // a 1-2 px outline and 3x3 erosion deletes any line that thin -- no pixel on one
        // has all eight neighbours set. The recovery pass fired only when the mask came
        // out completely empty, which one target satisfies but two never do: a nearer
        // enemy held the mask non-empty, so a thin far target was erased with nothing to
        // put it back. Measured, open_kernel == 3 lost the far target at every height
        // from 14 to 40 px, while 5 and 7 did not -- they erase everything, so the empty
        // mask tripped the recovery and both targets came back. 3 was the worst value
        // available and it was the default.
        //
        // Speckle rejection does not need OPEN: the connected-component area and size
        // gates below (detection_min_bbox_area, detection_min_width/height,
        // detection_min_contour_area) drop noise blobs without damaging the outline, and
        // measured no worse without it -- 7 of 7 specks rejected either way, at every
        // size from 2 to 10 px.
        dilate_rect(res.raw_mask.data(), tmp2_.data(), width, height, ck, ck);
        erode_rect(tmp2_.data(), res.mask.data(), width, height, ck, ck);
    } else {
        int close_h = std::clamp(cfg.detection_legacy_kernel_h, 11, 15);
        dilate_rect(res.raw_mask.data(), tmp2_.data(), width, height, 7, close_h);
        erode_rect(tmp2_.data(), res.mask.data(), width, height, 7, close_h);
        if (cfg.detection_legacy_dilate_iterations > 0) {
            dilate_rect(res.mask.data(), tmp2_.data(), width, height, 5, 5);
            res.mask.swap(tmp2_);
        }
    }

    // 4. 8-connected components using configured thresholds from config.json
    visited_.assign(total, 0);
    bfs_queue_.clear();

    const int min_bbox_area = std::max(1, cfg.detection_min_bbox_area);
    const double min_contour_area = std::max(1.0, static_cast<double>(cfg.detection_min_contour_area));
    const int edge_reject_area = std::max(1, cfg.detection_edge_reject_area);
    const double edge_min_contour_area = std::max(1.0, static_cast<double>(cfg.detection_edge_min_contour_area));
    const double icx = width * 0.5;
    const double icy = height * 0.5;

    std::vector<Rect> rects;
    const uint8_t* mdata = res.mask.data();

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int idx = y * width + x;
            if (!mdata[idx] || visited_[idx]) continue;

            bfs_queue_.clear();
            bfs_queue_.push_back(idx);
            visited_[idx] = 1;

            int min_x = x, max_x = x, min_y = y, max_y = y;
            int raw_min_x = width, raw_max_x = -1, raw_min_y = height, raw_max_y = -1;
            int pixel_area = 0;

            for (size_t qh = 0; qh < bfs_queue_.size(); ++qh) {
                int cur = bfs_queue_[qh];
                int cy = cur / width;
                int cx = cur % width;
                ++pixel_area;
                min_x = std::min(min_x, cx);
                max_x = std::max(max_x, cx);
                min_y = std::min(min_y, cy);
                max_y = std::max(max_y, cy);
                if (res.raw_mask[cur]) {
                    raw_min_x = std::min(raw_min_x, cx);
                    raw_max_x = std::max(raw_max_x, cx);
                    raw_min_y = std::min(raw_min_y, cy);
                    raw_max_y = std::max(raw_max_y, cy);
                }

                for (int dy = -1; dy <= 1; ++dy) {
                    int ny = cy + dy;
                    if (ny < 0 || ny >= height) continue;
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = cx + dx;
                        if (nx < 0 || nx >= width) continue;
                        int nidx = ny * width + nx;
                        if (mdata[nidx] && !visited_[nidx]) {
                            visited_[nidx] = 1;
                            bfs_queue_.push_back(nidx);
                        }
                    }
                }
            }

            Rect r{min_x, min_y, max_x - min_x + 1, max_y - min_y + 1};
            int bbox_area = r.area();
            double cx_f = r.x + 0.5 * r.w;
            double cy_f = r.y + 0.5 * r.h;
            double aspect = static_cast<double>(r.w) / std::max(1.0, static_cast<double>(r.h));

            // Approximate cv2.contourArea(RETR_EXTERNAL) via horizontal scanline span sum.
            // Hollow 1-2px enemy outlines have small raw pixel_area (~0.11 fill) but full enclosed area.
            int enclosed_area = pixel_area;
            if (r.h > 0 && r.h <= 512) {
                int stack_min[512];
                int stack_max[512];
                for (int ry = 0; ry < r.h; ++ry) {
                    stack_min[ry] = width;
                    stack_max[ry] = -1;
                }
                for (int cur : bfs_queue_) {
                    int ry = (cur / width) - min_y;
                    int rx = cur % width;
                    if (rx < stack_min[ry]) stack_min[ry] = rx;
                    if (rx > stack_max[ry]) stack_max[ry] = rx;
                }
                int span_sum = 0;
                for (int ry = 0; ry < r.h; ++ry) {
                    if (stack_max[ry] >= stack_min[ry]) {
                        span_sum += (stack_max[ry] - stack_min[ry] + 1);
                    }
                }
                enclosed_area = std::max(pixel_area, span_sum);
            } else if (r.h > 512) {
                std::vector<int> row_min(static_cast<size_t>(r.h), width);
                std::vector<int> row_max(static_cast<size_t>(r.h), -1);
                for (int cur : bfs_queue_) {
                    int ry = (cur / width) - min_y;
                    int rx = cur % width;
                    if (rx < row_min[ry]) row_min[ry] = rx;
                    if (rx > row_max[ry]) row_max[ry] = rx;
                }
                int span_sum = 0;
                for (int ry = 0; ry < r.h; ++ry) {
                    if (row_max[ry] >= row_min[ry]) {
                        span_sum += (row_max[ry] - row_min[ry] + 1);
                    }
                }
                enclosed_area = std::max(pixel_area, span_sum);
            }

            bool is_foveated_compact =
                (std::hypot(cx_f - icx, cy_f - icy) <= 44.0) &&
                (r.w >= 5 && r.h >= 7) &&
                (bbox_area >= 40 && bbox_area < min_bbox_area) &&
                (aspect >= 0.25 && aspect <= 1.35) &&
                (count_nonzero_subrect(res.raw_mask.data(), width, height, r.x, r.y, r.right(), r.bottom()) >= 6);

            if (is_foveated_compact) {
                if (pixel_area < 6 || enclosed_area < 10) continue;
            } else {
                if (pixel_area < 10 || enclosed_area < min_contour_area) continue;
                if (bbox_area < min_bbox_area) continue;
                if (r.w < cfg.detection_min_width || r.h < cfg.detection_min_height) continue;
            }

            double eff_fill = is_foveated_compact
                                  ? std::min(static_cast<double>(cfg.detection_min_fill_ratio), 0.12)
                                  : static_cast<double>(cfg.detection_min_fill_ratio);
            if (static_cast<double>(enclosed_area) / std::max(1.0, static_cast<double>(bbox_area)) < eff_fill) {
                continue;
            }
            if (aspect < cfg.detection_min_aspect || aspect > cfg.detection_max_aspect) {
                continue;
            }

            if (touches_border(r, width, height, cfg.detection_border_margin)) {
                if (bbox_area < edge_reject_area ||
                    enclosed_area < edge_min_contour_area ||
                    std::min(r.w, r.h) < cfg.detection_edge_min_side) {
                    continue;
                }
            }
            // Tighten bbox to actual HSV pixels (undo morph inflation)
            if (raw_max_x >= raw_min_x) {
                const int pad = 2;
                r.x = std::max(0, raw_min_x - pad);
                r.y = std::max(0, raw_min_y - pad);
                r.w = std::max(1, std::min(width, raw_max_x + 1 + pad) - r.x);
                r.h = std::max(1, std::min(height, raw_max_y + 1 + pad) - r.y);
            }
            rects.push_back(r);
        }
    }

    // 5. Split wide multi-targets, merge fragments (using config detection_merge_distance=28),
    //    filter false positives (anti-VFX/hollow/upright), and far foveated recovery
    std::vector<Rect> merged_rects;
    if (rects.empty()) {
        merged_rects = filter_false_positive_rects(
            recover_far_foveated_rects(src_bgr, width, height, ranges),
            res.raw_mask.data(), width, height, cfg);
    } else {
        rects = split_wide_multi_target_rects(rects, res.raw_mask.data(), res.mask.data(), width, height);
        merged_rects = merge_close_rects(std::move(rects), std::max(4, cfg.detection_merge_distance));
        merged_rects = filter_false_positive_rects(merged_rects, res.raw_mask.data(), width, height, cfg);

        bool has_near_center = false;
        for (const auto& mr : merged_rects) {
            if (std::hypot((mr.x + mr.w * 0.5) - icx, (mr.y + mr.h * 0.5) - icy) <= 44.0) {
                has_near_center = true;
                break;
            }
        }
        if (!has_near_center) {
            auto far_rects = filter_false_positive_rects(
                recover_far_foveated_rects(src_bgr, width, height, ranges),
                res.raw_mask.data(), width, height, cfg);
            for (const auto& fr : far_rects) {
                bool overlaps = false;
                for (const auto& mr : merged_rects) {
                    if (boxes_overlap(fr, mr)) {
                        overlaps = true;
                        break;
                    }
                }
                if (!overlaps) merged_rects.push_back(fr);
            }
        }
    }

    // 6. Offset back to full-frame coords + temporal edge stabilization
    for (auto& r : merged_rects) {
        r.x += roi_x0;
        r.y += roi_y0;
    }
    if (!merged_rects.empty()) {
        merged_rects = stabilize_detected_rects(merged_rects, full_w, full_h, steady_now_sec());
    }

    // 7. Apply min_detection_bbox_area (with near-fovea exemption) + crown-refined head estimation
    const double fcx = full_w * 0.5;
    const double fcy = full_h * 0.5;
    res.targets.reserve(merged_rects.size());
    for (const auto& r : merged_rects) {
        int box_area = r.area();
        bool near_fovea = std::hypot((r.x + 0.5 * r.w) - fcx, (r.y + 0.5 * r.h) - fcy) <= 44.0;
        int eff_min_area = near_fovea ? std::min(cfg.min_detection_bbox_area, 35) : cfg.min_detection_bbox_area;
        if (box_area < eff_min_area) continue;

        DetectedTarget t;
        t.bbox = r;
        estimate_head_position(r, res.mask.data(), width, height, roi_x0, roi_y0, cfg, t.head_x, t.head_y);

        // aim_type picks which point on the target the WHOLE pipeline treats as the target:
        // dist_to_center right below, the FOV gate, the lock priority sort, the smoother and
        // the aim error all read head_x/head_y. Choosing here is what keeps them agreeing --
        // picking the body later, in tracker_engine, would let the aim point sit outside a FOV
        // the target was admitted into on its head distance, and the Normal-mode gate would
        // then refuse to move to a target the engine had just selected.
        // clamp_config guarantees one of head/body/nearest (config.cpp:509).
        if (cfg.aim_type != "head") {
            const float body_x = static_cast<float>(r.x) + 0.5f * static_cast<float>(r.w);
            const float body_y = static_cast<float>(r.y) + 0.5f * static_cast<float>(r.h);
            bool take_body = (cfg.aim_type == "body");
            if (cfg.aim_type == "nearest") {
                // Whichever bone needs less movement, measured with the same metric the gate
                // will use, so "nearest" means nearest to the gate as well as to the eye.
                const float d_head = fov_distance(t.head_x - static_cast<float>(fcx),
                                                 t.head_y - static_cast<float>(fcy), cfg);
                const float d_body = fov_distance(body_x - static_cast<float>(fcx),
                                                 body_y - static_cast<float>(fcy), cfg);
                take_body = (d_body < d_head);
            }
            if (take_body) {
                t.head_x = body_x;
                t.head_y = body_y;
            }
        }

        t.dist_to_center = fov_distance(static_cast<float>(t.head_x - fcx),
                                        static_cast<float>(t.head_y - fcy), cfg);
        res.targets.push_back(t);
    }

    // 8. Target lock priority (exact port of main.py:_det_priority_key)
    std::sort(res.targets.begin(), res.targets.end(),
              [&](const DetectedTarget& a, const DetectedTarget& b) {
                  auto prio = [&](const DetectedTarget& t) -> std::pair<int, double> {
                      if (has_locked_target) {
                          double dcx = t.bbox.x + 0.5 * t.bbox.w;
                          double dcy = t.bbox.y + 0.15 * t.bbox.h;
                          double lock_d = std::hypot(dcx - locked_x, dcy - locked_y);
                          if (lock_d <= std::max(28.0, std::max(t.bbox.w, t.bbox.h) * 0.85)) {
                              return {-1, lock_d};
                          }
                      }
                      return {0, static_cast<double>(t.dist_to_center)};
                  };
                  return prio(a) < prio(b);
              });

    res.detect_ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
    return res;
}

} // namespace mousebot
