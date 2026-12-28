#pragma once

#include "config.hpp"
#include "gpu_hsv_detector.hpp"

#include <cstdint>
#include <vector>

namespace mousebot {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    int area() const { return (w > 0 && h > 0) ? w * h : 0; }
    int right() const { return x + w; }
    int bottom() const { return y + h; }
};

struct DetectedTarget {
    Rect bbox;
    float head_x = 0.0f;
    float head_y = 0.0f;
    float dist_to_center = 0.0f;
};

struct DetectionResult {
    std::vector<DetectedTarget> targets;
    std::vector<uint8_t> raw_mask; // roi_w * roi_h, 0 or 255
    std::vector<uint8_t> mask;     // roi_w * roi_h, 0 or 255
    int roi_x0 = 0;
    int roi_y0 = 0;
    int width = 0;   // ROI width
    int height = 0;  // ROI height
    int full_width = 0;
    int full_height = 0;
    double detect_ms = 0.0;
};

class HsvDetector {
public:
    // OpenCV-compatible integer BGR -> HSV (H: 0..179, S: 0..255, V: 0..255)
    static void bgr_to_hsv_pixel(uint8_t b, uint8_t g, uint8_t r,
                                 uint8_t& h, uint8_t& s, uint8_t& v);

    // Resolve active HSV ranges (supports single or dual wrap-around for red)
    static std::vector<HsvRange> resolve_ranges(const AppConfig& cfg);

    // Full detection pipeline matching main.py + detection.py:
    // Dynamic FOV ROI crop -> BGR->HSV -> morph -> BFS -> split -> merge ->
    // anti-VFX / hollow / upright filters -> far foveated recovery ->
    // temporal bbox edge stabilization -> crown-refined head estimation -> lock priority.
    DetectionResult detect(const uint8_t* bgr, int full_w, int full_h, const AppConfig& cfg,
                           bool has_locked_target = false,
                           float locked_x = 0.0f, float locked_y = 0.0f,
                           bool use_dynamic_roi = true);

    void reset_temporal_state();

    // Count non-zero pixels in full-frame center ROI (for Triggerbot)
    static int count_center_roi_pixels(const DetectionResult& det, int roi_size);

private:
    struct StableRect {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        int hold_count = 0;
    };

    // GPU compute path (lazy-initialized on first use_gpu_detect frame)
    GpuHsvDetector gpu_;
    bool gpu_init_attempted_ = false;

    // Reusable scratch buffers (zero per-frame heap churn)
    std::vector<uint8_t> roi_bgr_;
    std::vector<uint8_t> tmp1_;
    std::vector<uint8_t> tmp2_;
    std::vector<int> col_acc_;
    std::vector<int32_t> visited_;
    std::vector<int32_t> bfs_queue_;

    // Temporal bbox edge stabilization state (_stabilize_detected_rects)
    std::vector<StableRect> prev_stable_;
    double prev_stable_ts_ = 0.0;
    int prev_stable_w_ = 0;
    int prev_stable_h_ = 0;

    void erode_rect(const uint8_t* src, uint8_t* dst, int w, int h, int kw, int kh);
    void dilate_rect(const uint8_t* src, uint8_t* dst, int w, int h, int kw, int kh);
    void median_blur_3x3(const uint8_t* src, uint8_t* dst, int w, int h);

    std::vector<Rect> split_wide_multi_target_rects(const std::vector<Rect>& rects,
                                                    const uint8_t* raw_mask,
                                                    const uint8_t* mask,
                                                    int img_w, int img_h) const;
    void split_single_wide_rect(const Rect& rect,
                                const uint8_t* raw_mask,
                                const uint8_t* mask,
                                int img_w, int img_h,
                                int depth,
                                std::vector<Rect>& out) const;

    static bool boxes_overlap(const Rect& a, const Rect& b);
    static bool boxes_should_merge(const Rect& r1, const Rect& r2, int dist_threshold);
    static std::vector<Rect> merge_close_rects(std::vector<Rect> rects, int dist_threshold);
    static std::vector<Rect> filter_false_positive_rects(const std::vector<Rect>& rects,
                                                         const uint8_t* raw_mask,
                                                         int img_w, int img_h,
                                                         const AppConfig& cfg);
    std::vector<Rect> stabilize_detected_rects(const std::vector<Rect>& rects,
                                               int full_w, int full_h, double now_sec);

    static std::vector<Rect> recover_far_foveated_rects(const uint8_t* bgr,
                                                        int img_w, int img_h,
                                                        const std::vector<HsvRange>& ranges);

    static void estimate_head_position(const Rect& bbox,
                                       const uint8_t* mask,
                                       int mask_w, int mask_h,
                                       int roi_x0, int roi_y0,
                                       const AppConfig& cfg,
                                       float& out_hx, float& out_hy);
};

} // namespace mousebot
