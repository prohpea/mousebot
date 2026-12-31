#include "abcurves_engine.hpp"
#include "aim_controller.hpp"
#include "config.hpp"
#include "hsv_detector.hpp"
#include "tracker_engine.hpp"
#include "tracking_assist.hpp"
#include "web_server.hpp"
#include "xudp_receiver.hpp"

#include <nlohmann/json.hpp>

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#include <immintrin.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <iostream>
#include <thread>
#include <vector>

#undef assert
#define assert(cond)                                                                               \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::cerr << "[FAIL] Assertion failed at " << __FILE__ << ":" << __LINE__ << ": "      \
                      << #cond << "\n";                                                            \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

using namespace mousebot;

namespace {

void paint_rect_bgr(std::vector<uint8_t>& bgr, int w, int h,
                    int rx, int ry, int rw, int rh,
                    uint8_t b, uint8_t g, uint8_t r) {
    for (int y = ry; y < ry + rh && y < h; ++y) {
        if (y < 0) continue;
        for (int x = rx; x < rx + rw && x < w; ++x) {
            if (x < 0) continue;
            size_t off = (static_cast<size_t>(y) * w + x) * 3;
            bgr[off + 0] = b;
            bgr[off + 1] = g;
            bgr[off + 2] = r;
        }
    }
}

void test_bgr_to_hsv() {
    uint8_t h = 0, s = 0, v = 0;
    // Pure purple (BGR = 255, 0, 200) -> H around 143, S=255, V=255
    HsvDetector::bgr_to_hsv_pixel(255, 0, 200, h, s, v);
    assert(h >= 135 && h <= 155);
    assert(s == 255);
    assert(v == 255);

    // Pure yellow (BGR = 0, 255, 255) -> H=30, S=255, V=255
    HsvDetector::bgr_to_hsv_pixel(0, 255, 255, h, s, v);
    assert(h == 30 && s == 255 && v == 255);
    std::cout << "[PASS] test_bgr_to_hsv\n";
}

void test_xudp_fragment_reassembly() {
    XUdpFragmentAssembler asm_(0.005);
    const uint32_t total_size = 70000;
    std::vector<uint8_t> payload(total_size, 0xAB);
    payload[0] = 0xFF;
    payload[1] = 0xD8;
    payload[total_size - 2] = 0xFF;
    payload[total_size - 1] = 0xD9;

    const uint16_t total_frags = 2;
    const size_t half = total_size / 2;

    std::vector<uint8_t> out;
    bool is_frag = false;

    for (uint16_t idx = 0; idx < total_frags; ++idx) {
        std::vector<uint8_t> pkt(8 + half);
        std::memcpy(pkt.data(), &total_size, 4);
        std::memcpy(pkt.data() + 4, &idx, 2);
        std::memcpy(pkt.data() + 6, &total_frags, 2);
        std::memcpy(pkt.data() + 8, payload.data() + idx * half, half);

        bool done = asm_.try_reassemble(pkt.data(), pkt.size(), 1.0 + idx * 0.001, out, is_frag);
        assert(is_frag);
        if (idx == 0) {
            assert(!done);
        } else {
            assert(done);
            assert(out.size() == total_size);
            assert(out[0] == 0xFF && out[1] == 0xD8);
        }
    }
    // Source claim: no claim yet, or the same host, is always accepted; another host is
    // dropped while the claim is fresh and accepted once it has gone stale, so a PC1
    // address change costs a second of stream rather than the session.
    const uint32_t ip_a = 0x0100A8C0u, ip_b = 0x0200A8C0u;
    assert(xudp_source_accepted(false, 0u, ip_b, 0.0, 1.0));
    assert(xudp_source_accepted(true, ip_a, ip_a, 5.0, 1.0));
    assert(!xudp_source_accepted(true, ip_a, ip_b, 0.2, 1.0));
    assert(xudp_source_accepted(true, ip_a, ip_b, 1.5, 1.0));

    std::cout << "[PASS] test_xudp_fragment_reassembly\n";
}

void paint_outline_bgr(std::vector<uint8_t>& bgr, int w, int h,
                       int rx, int ry, int rw, int rh, int thick,
                       uint8_t b, uint8_t g, uint8_t r) {
    paint_rect_bgr(bgr, w, h, rx, ry, rw, thick, b, g, r);
    paint_rect_bgr(bgr, w, h, rx, ry + rh - thick, rw, thick, b, g, r);
    paint_rect_bgr(bgr, w, h, rx, ry, thick, rh, b, g, r);
    paint_rect_bgr(bgr, w, h, rx + rw - thick, ry, thick, rh, b, g, r);
}

void test_hsv_detect_and_split_wide() {
    const int W = 320, H = 320;
    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 20);

    // Draw two adjacent hollow purple player outlines (like real Valorant enemies) joined at lower waist
    paint_outline_bgr(bgr, W, H, 120, 120, 24, 60, 4, 255, 0, 200);
    paint_outline_bgr(bgr, W, H, 156, 120, 24, 60, 4, 255, 0, 200);
    paint_rect_bgr(bgr, W, H, 144, 162, 12, 8, 255, 0, 200);

    AppConfig cfg;
    cfg.color = "purple";
    cfg.detection_morph_mode = "stable";
    cfg.fovsize = 60.0f;

    HsvDetector det;
    auto res = det.detect(bgr.data(), W, H, cfg, false, 0, 0, false);
    assert(res.targets.size() == 2);
    std::cout << "[PASS] test_hsv_detect_and_split_wide (targets=" << res.targets.size()
              << ", " << res.detect_ms << " ms)\n";
}

void test_anti_vfx_and_crown_head_refinement() {
    const int W = 320, H = 320;
    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 20);

    // 1. Solid square purple orb (Reyna Leer VFX) -> must be REJECTED by hollow/anti-VFX filter
    paint_rect_bgr(bgr, W, H, 140, 140, 36, 36, 255, 0, 200);

    AppConfig cfg;
    cfg.color = "purple";
    cfg.detection_morph_mode = "stable";
    cfg.fovsize = 40.0f;

    HsvDetector det;
    auto orb_res = det.detect(bgr.data(), W, H, cfg);
    assert(orb_res.targets.empty());

    // 2. Real hollow enemy with narrow head crown at x=150..162 and wide outstretched arm x=150..186
    std::fill(bgr.begin(), bgr.end(), 20);
    // Narrow head crown (top 12%): x=150..162, y=110..120 -> true head center X = 156
    paint_rect_bgr(bgr, W, H, 150, 110, 12, 10, 255, 0, 200);
    // Hollow torso + outstretched right arm/gun below head
    paint_outline_bgr(bgr, W, H, 146, 120, 40, 56, 4, 255, 0, 200);

    det.reset_temporal_state();
    auto enemy_res = det.detect(bgr.data(), W, H, cfg);
    assert(enemy_res.targets.size() == 1);
    // Bbox center would be ~166, but crown refinement must pull head_x close to ~156!
    assert(std::abs(enemy_res.targets[0].head_x - 156.0f) < 4.5f);
    std::cout << "[PASS] test_anti_vfx_and_crown_head_refinement (head_x="
              << enemy_res.targets[0].head_x << " vs true=156)\n";
}

void test_aim_and_trigger_controllers() {
    AppConfig cfg;
    cfg.fovsize = 40.0f;
    cfg.deadzone_fov_enabled = true;
    cfg.deadzone_fovsize = 2.5f;
    cfg.mode = "Normal";

    AimController aim;
    // Inside deadzone -> no move
    auto s0 = aim.compute(1.0f, 1.0f, 0.007, cfg);
    assert(!s0.moved);

    // Valid target -> moves towards +X, -Y
    auto s1 = aim.compute(20.0f, -10.0f, 0.007, cfg);
    assert(s1.moved && s1.dx > 0 && s1.dy <= 0);

    // Triggerbot confirm frames
    cfg.trigger_enabled = true;
    cfg.trigger_confirm_frames = 2;
    cfg.trigger_min_pixels = 4;
    TriggerbotController trig;
    assert(!trig.update(6, 1.000, cfg, true));
    assert(trig.update(6, 1.007, cfg, true));
    assert(!trig.update(6, 1.014, cfg, true)); // cooldown active
    std::cout << "[PASS] test_aim_and_trigger_controllers\n";
}

void benchmark_hsv_320x320() {
    const int W = 320, H = 320;
    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 25);
    paint_outline_bgr(bgr, W, H, 145, 130, 26, 64, 4, 255, 0, 200);

    AppConfig cfg;
    cfg.color = "purple";
    cfg.detection_morph_mode = "stable";
    cfg.fovsize = 25.0f; // Matches user's config.json (triggers Dynamic FOV ROI 146x230)

    HsvDetector det;
    // Warmup
    for (int i = 0; i < 10; ++i) det.detect(bgr.data(), W, H, cfg);

    constexpr int kIters = 200;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kIters; ++i) {
        auto r = det.detect(bgr.data(), W, H, cfg);
        assert(!r.targets.empty());
    }
    const double total_ms = std::chrono::duration<double, std::milli>(
                                std::chrono::steady_clock::now() - t0)
                                .count();
    const double avg_ms = total_ms / kIters;
    std::cout << "[BENCH] 320x320 Dynamic-ROI HSV+Morph+AntiVFX+Crown (" << kIters << " iters): avg = "
              << avg_ms << " ms/frame (" << (1000.0 / avg_ms) << " FPS max)\n";
}

} // namespace

void test_abcurves_native_closed_loop() {
    AppConfig cfg;
    cfg.mode = "ABCurves";
    cfg.in_game_sens = 0.23f;
    cfg.mouse_dpi = 1100.0f;
    cfg.abcurves_commitment_ms = 16;
    cfg.abcurves_x_speed = 1.5f;
    cfg.abcurves_y_speed = 1.05f;
    cfg.abcurves_max_step = 35.0f;
    cfg.abcurves_seed = 942;

    AbCurvesController abc;
    bool ok = abc.init(cfg.abcurves_commitment_ms, cfg.abcurves_seed);
    assert(ok && abc.is_ready());

    // Simulate closed-loop tracking towards a target at (+40 px, -15 px) over 20 frames @ 144 Hz
    double rem_x = 40.0;
    double rem_y = -15.0;
    int total_steps = 0;
    int sum_dx = 0;
    int sum_dy = 0;

    const auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < 20; ++f) {
        double sim_t = 1.0 + f * 0.007;
        auto out = abc.step(static_cast<float>(rem_x), static_cast<float>(rem_y), sim_t, cfg);
        assert(out.used_native);
        total_steps += static_cast<int>(out.steps.size());
        sum_dx += out.total_dx;
        sum_dy += out.total_dy;
        // Approximate plant feedback (~2.1 counts/px)
        rem_x -= out.total_dx / 2.1;
        rem_y -= out.total_dy / 1.5;
    }
    const double total_ms = std::chrono::duration<double, std::milli>(
                                std::chrono::steady_clock::now() - t0)
                                .count();

    assert(total_steps > 0);
    assert(sum_dx > 0);
    assert(sum_dy <= 0);
    assert(std::abs(rem_x) < 20.0); // converged significantly towards target

    // Verify hold + reset do not crash
    abc.hold(1.20);
    abc.reset();
    std::cout << "[PASS] test_abcurves_native_closed_loop (steps=" << total_steps
              << ", sum_dx=" << sum_dx << ", sum_dy=" << sum_dy
              << ", avg=" << (total_ms / 20.0) << " ms/frame)\n";
}

void test_selected_features_1a_2b_2c_2e() {
    AppConfig cfg;

    // 1A: WindMouse generates bounded humanized steps towards target
    WindMouseController wm;
    auto steps = wm.generate_path(45.0f, -18.0f, cfg);
    assert(!steps.empty());
    int sum_x = 0, sum_y = 0;
    for (const auto& s : steps) {
        sum_x += s.dx;
        sum_y += s.dy;
    }
    assert(sum_x > 25 && sum_y < -8);

    // 2B: AntiSmokeFilter rejects wide dense smoke cloud while accepting upright hollow enemy
    DetectionResult det;
    det.full_width = 320;
    det.full_height = 320;
    det.width = 320;
    det.height = 320;
    det.mask.assign(320u * 320u, 0);
    // Dense wide smoke rectangle (80x30, fill ~1.0)
    for (int y = 50; y < 80; ++y)
        for (int x = 50; x < 130; ++x)
            det.mask[y * 320 + x] = 255;
    // Upright hollow player outline (24x60)
    for (int y = 120; y < 180; ++y) {
        for (int x = 150; x < 174; ++x) {
            if (y < 124 || y >= 176 || x < 154 || x >= 170) {
                det.mask[y * 320 + x] = 255;
            }
        }
    }
    assert(!AntiSmokeFilter::is_bbox_plausible(Rect{50, 50, 80, 30}, det));
    assert(AntiSmokeFilter::is_bbox_plausible(Rect{150, 120, 24, 60}, det));

    // 2C: TargetSmoother holds old target against 1-frame far jump, switches after 3 confirms
    TargetSmoother smoother(0.5f, 3, 18.0f);
    AppConfig scfg;
    DetectedTarget tA{Rect{150, 140, 20, 50}, 160.0f, 150.0f, 10.0f};
    DetectedTarget tB{Rect{210, 140, 20, 50}, 220.0f, 150.0f, 60.0f};
    auto r0 = smoother.stabilize({tA}, 160.0f, 160.0f, scfg);
    assert(std::abs(r0[0].head_x - 160.0f) < 1e-3f);
    auto r1 = smoother.stabilize({tB}, 160.0f, 160.0f, scfg); // confirm 1 -> stays on tA
    assert(std::abs(r1[0].head_x - 160.0f) < 1e-3f);
    auto r2 = smoother.stabilize({tB}, 160.0f, 160.0f, scfg); // confirm 2 -> stays on tA
    assert(std::abs(r2[0].head_x - 160.0f) < 1e-3f);
    auto r3 = smoother.stabilize({tB}, 160.0f, 160.0f, scfg); // confirm 3 -> moves towards tB
    assert(r3[0].head_x > 180.0f);

    // The smoother rewrites dist_to_center and runs BEFORE the FOV gate, so its metric has
    // to be the shared one. While it owned a private hypot, a square FOV silently went back
    // to being a circle -- the gate never saw the shape at all.
    {
        TargetSmoother sq(1.0f, 1, 6.0f);
        AppConfig c2;
        DetectedTarget t{Rect{190, 190, 20, 50}, 230.0f, 220.0f, 0.0f}; // +70, +60 off centre
        c2.fov_shape = "circle";
        const float circ = sq.stabilize({t}, 160.0f, 160.0f, c2)[0].dist_to_center;
        TargetSmoother sq2(1.0f, 1, 6.0f);
        c2.fov_shape = "square";
        const float squa = sq2.stabilize({t}, 160.0f, 160.0f, c2)[0].dist_to_center;
        assert(std::abs(circ - std::hypot(70.0f, 60.0f)) < 0.01f);
        assert(std::abs(squa - 70.0f) < 0.01f);
    }

    // 2E: CaptureLagEstimator stays bounded in [10ms, 65ms]
    CaptureLagEstimator lag;
    double l1 = lag.update(1.2, 0.2, 1.1);
    assert(l1 >= 0.010 && l1 <= 0.065);

    std::cout << "[PASS] test_selected_features_1a_2b_2c_2e (wm_steps=" << steps.size()
              << ", lag=" << (l1 * 1000.0) << " ms)\n";
}

void test_hollow_thin_outline_and_strafe_responsiveness() {
    constexpr int W = 320, H = 320;
    auto make_hollow_frame = [&](int ox, int oy, int ow, int oh, int thick) {
        std::vector<uint8_t> bgr(W * H * 3, 25);
        for (int y = oy; y < oy + oh; ++y) {
            for (int x = ox; x < ox + ow; ++x) {
                bool on_border = (x < ox + thick || x >= ox + ow - thick ||
                                  y < oy + thick || y >= oy + oh - thick);
                if (on_border && x >= 0 && x < W && y >= 0 && y < H) {
                    size_t off = (static_cast<size_t>(y) * W + x) * 3;
                    bgr[off + 0] = 255;
                    bgr[off + 1] = 20;
                    bgr[off + 2] = 200;
                }
            }
        }
        return bgr;
    };

    // 1. 1px-thin hollow outline (22x58, raw fill ~0.122 < 0.16) must be detected in BOTH stable & legacy
    for (const char* mode : {"stable", "legacy"}) {
        AppConfig cfg;
        cfg.color = "purple";
        cfg.detection_morph_mode = mode;
        cfg.detection_min_fill_ratio = 0.16f;
        cfg.detection_min_contour_area = 40;
        cfg.fovsize = 60.0f;

        HsvDetector det;
        auto frame = make_hollow_frame(150, 130, 22, 58, 1);
        auto res = det.detect(frame.data(), W, H, cfg, false, 0, 0, true);
        assert(!res.targets.empty());
    }

    // 2. 1 px/frame strafe at 144 Hz must track immediately (0-frame freeze in stabilize_axis_edges)
    AppConfig cfg;
    cfg.color = "purple";
    cfg.detection_morph_mode = "legacy";
    cfg.fovsize = 60.0f;
    HsvDetector det;

    int prev_x = -1;
    for (int f = 0; f < 5; ++f) {
        auto frame = make_hollow_frame(148 + f, 130, 22, 58, 2);
        auto res = det.detect(frame.data(), W, H, cfg, false, 0, 0, true);
        assert(!res.targets.empty());
        int cur_x = res.targets[0].bbox.x;
        if (prev_x >= 0) {
            assert(cur_x == prev_x + 1);
        }
        prev_x = cur_x;
    }
    std::cout << "[PASS] test_hollow_thin_outline_and_strafe_responsiveness\n";
}

void test_1khz_timer_and_udp_drain_latency() {
    // 1. Verify the pause-spin cadence really is ~1.00 ms per step, not the 15.6 ms
    //    default timer slice. A 1 ms step never reaches the Sleep() path in the engine
    //    (tracker_engine.cpp only sleeps above 2.5 ms), so this spins the same way.
    timeBeginPeriod(1);
    using clock = std::chrono::steady_clock;
    auto now_s = []() {
        return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
    };
    constexpr int kTicks = 50;
    std::vector<double> tick_ms;
    tick_ms.reserve(kTicks);
    const double t0 = now_s();
    double prev_tick_t = t0;
    for (int i = 0; i < kTicks; ++i) {
        const double target_t = now_s() + 0.001;
        while (now_s() < target_t) {
            _mm_pause();
        }
        const double tick_end = now_s();
        tick_ms.push_back((tick_end - prev_tick_t) * 1000.0);
        prev_tick_t = tick_end;
    }
    const double elapsed_ms = (now_s() - t0) * 1000.0;
    timeEndPeriod(1);
    const double avg_tick_ms = elapsed_ms / kTicks;

    // Median, not mean. Roughly 5% of these ticks are scheduler preemptions of 4-7 ms, and
    // the mean has no defence against them: on a 4-core box with every core busy it crossed
    // 1.50 ms in a quarter of runs and reddened the build at random, while the median held
    // at 1.000 ms at every load level. The engine's own 1 kHz loop guards itself the same
    // way -- THREAD_PRIORITY_HIGHEST, and samples outside (0.1, 20.0) ms dropped before its
    // EMA -- so a raw mean at default priority was never what this test wanted to measure.
    std::nth_element(tick_ms.begin(), tick_ms.begin() + kTicks / 2, tick_ms.end());
    const double med_tick_ms = tick_ms[kTicks / 2];
    assert(med_tick_ms >= 0.90 && med_tick_ms <= 1.50);

    // 2. End-to-end TurboJPEG encode -> xUDP loopback burst -> non-blocking drain -> decode -> HSV detect
    HMODULE tj = LoadLibraryA("turbojpeg.dll");
    if (!tj) tj = LoadLibraryA("..\\..\\..\\turbojpeg.dll");
    assert(tj != nullptr);
    {
        using tjInitCompressFn = void* (*)();
        using tjCompress2Fn = int (*)(void*, const unsigned char*, int, int, int, int,
                                      unsigned char**, unsigned long*, int, int, int);
        using tjFreeFn = void (*)(unsigned char*);
        using tjDestroyFn = int (*)(void*);
        auto fnInit = reinterpret_cast<tjInitCompressFn>(GetProcAddress(tj, "tjInitCompress"));
        auto fnComp = reinterpret_cast<tjCompress2Fn>(GetProcAddress(tj, "tjCompress2"));
        auto fnFree = reinterpret_cast<tjFreeFn>(GetProcAddress(tj, "tjFree"));
        auto fnDest = reinterpret_cast<tjDestroyFn>(GetProcAddress(tj, "tjDestroy"));
        assert(fnInit && fnComp && fnFree && fnDest);

        constexpr int W = 320, H = 320;
        std::vector<uint8_t> bgr(W * H * 3, 25);
        // Paint hollow purple enemy at center
        for (int y = 130; y < 190; ++y) {
            for (int x = 148; x < 172; ++x) {
                if (x < 151 || x >= 169 || y < 133 || y >= 187) {
                    size_t off = (static_cast<size_t>(y) * W + x) * 3;
                    bgr[off + 0] = 255;
                    bgr[off + 1] = 20;
                    bgr[off + 2] = 200;
                }
            }
        }

        void* comp = fnInit();
        unsigned char* jpeg_buf = nullptr;
        unsigned long jpeg_size = 0;
        // TJPF_BGR = 1, TJSAMP_420 = 2
        int rc = fnComp(comp, bgr.data(), W, W * 3, H, 1, &jpeg_buf, &jpeg_size, 2, 85, 0);
        assert(rc == 0 && jpeg_buf && jpeg_size > 100);

        XUdpReceiver rx;
        assert(rx.start("127.0.0.1", 49876));

        SOCKET tx = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        assert(tx != INVALID_SOCKET);
        sockaddr_in dst{};
        dst.sin_family = AF_INET;
        dst.sin_port = htons(49876);
        inet_pton(AF_INET, "127.0.0.1", &dst.sin_addr);

        // Blast 15 frames rapidly: the receiver must drop the stale ones and decode only
        // the newest, rather than queueing them and handing out a frame 14 behind.
        for (int i = 0; i < 15; ++i) {
            sendto(tx, reinterpret_cast<const char*>(jpeg_buf), static_cast<int>(jpeg_size), 0,
                   reinterpret_cast<const sockaddr*>(&dst), sizeof(dst));
        }

        BgrFrame out;
        bool got = rx.wait_next_frame(0, 200, out);
        assert(got && out.width == W && out.height == H);
        auto st = rx.stats();
        assert(st.decode_errors == 0);
        // The drop count, not frame_age_ms. That age spans the decoder thread's condition
        // variable wakeup, so one scheduling stall on a busy box pushed it past any fixed
        // budget (~3% of runs with every core loaded) while the drain itself never faltered:
        // 14 of 15 frames dropped in all 35 runs measured. The drop count is the real
        // evidence that the drain is non-blocking; the age stays in the printout below.
        assert(st.drained_drops >= 1);

        // Confirm TJPF_BGR roundtrip matches HsvDetector purple preset
        AppConfig cfg;
        cfg.color = "purple";
        cfg.detection_morph_mode = "legacy";
        cfg.fovsize = 60.0f;
        HsvDetector det;
        auto dres = det.detect(out.bgr.data(), out.width, out.height, cfg, false, 0, 0, true);
        assert(!dres.targets.empty());

        closesocket(tx);
        rx.stop();
        fnFree(jpeg_buf);
        fnDest(comp);
        FreeLibrary(tj);

        std::cout << "[PASS] test_1khz_timer_and_udp_drain_latency (1kHz_tick_med="
                  << med_tick_ms << " ms, mean=" << avg_tick_ms
                  << " ms, pkts=" << st.packets_received << ", decode=" << st.decode_ms
                  << " ms, age=" << st.frame_age_ms << " ms, drained=" << st.drained_drops
                  << ", backend=" << st.decoder_backend << ")\n";
    }
}

void test_toggle_status_readonly_and_json() {
    ConfigStore store;
    const std::string tmp_cfg = "_test_tmp_config.json";
    store.load(tmp_cfg); // isolate from workspace config.json
    AppConfig cfg = store.snapshot();
    cfg.enableaim = true;
    cfg.aimbot_activation_type = "toggle";
    cfg.selected_mouse_button = 4; // Mouse 5
    cfg.mouse_lock_main_x = true;
    cfg.mouse_lock_main_y = true;
    cfg.button_mask_enabled = true;
    store.update(cfg);

    TrackerEngine engine(store);
    LocalWebServer web(store, engine);

    // 1. Offline HUD HTML check (zero CDN)
    auto html_resp = web.dispatch_api("GET", "/", "");
    assert(html_resp.status_code == 200);
    assert(html_resp.body.find("Stealth Operator") != std::string::npos);
    assert(html_resp.body.find("https://") == std::string::npos);
    assert(html_resp.body.find("http://") == std::string::npos);

    // 2. Initial state is OFF; reading getters and GET /api/state repeatedly must NEVER flip state
    for (int i = 0; i < 20; ++i) {
        assert(!engine.is_aim_toggle_active());
        assert(!engine.is_aim_armed());
        auto st = web.dispatch_api("GET", "/api/state", "");
        assert(st.status_code == 200);
        auto j = nlohmann::json::parse(st.body);
        assert(j.contains("config") && j["config"].is_object());
        assert(j.contains("profiles") && j["profiles"].is_array());
        assert(j.contains("active_profile"));
        assert(j.at("aimbot_activation_type").get<std::string>() == "toggle");
        assert(j.at("selected_mouse_button").get<int>() == 4);
        assert(j.at("aim_toggle_active").get<bool>() == false);
        assert(j.at("aim_armed").get<bool>() == false);
        assert(j.contains("fps") && j.contains("decode_ms") && j.contains("detect_ms"));
        assert(j.contains("aim_ms") && j.contains("age_ms") && j.contains("udp_drop"));
        assert(j.contains("eff_lag_ms") && j.contains("tick_1khz_ms"));
        // This engine was never started, so turbojpeg.dll was never loaded -- the only way
        // to exercise the missing-decoder state. It cannot be reproduced by deleting the
        // copy beside the exe: the loader's last-resort candidates include
        // C:\\libjpeg-turbo64 and the OBS install, and a dev box has one of them.
        assert(j.contains("decoder_backend"));
        assert(j.at("decoder_ready").get<bool>() == false);
        assert(j.contains("udp_connected") && j.contains("serial_connected"));
    }

    // 3. POST /api/toggle -> ON; repeated reads must remain ON without mutating
    auto t1 = web.dispatch_api("POST", "/api/toggle", "");
    assert(t1.status_code == 200);
    auto j1 = nlohmann::json::parse(t1.body);
    assert(j1.at("aim_toggle_active").get<bool>() == true);
    for (int i = 0; i < 20; ++i) {
        assert(engine.is_aim_toggle_active());
        assert(engine.is_aim_armed());
        auto j = nlohmann::json::parse(web.build_state_json());
        assert(j.at("aim_toggle_active").get<bool>() == true);
        assert(j.at("aim_armed").get<bool>() == true);
    }

    // 4. POST /api/toggle -> OFF again
    auto t2 = web.dispatch_api("POST", "/api/toggle", "");
    assert(t2.status_code == 200);
    assert(!engine.is_aim_toggle_active());
    assert(!engine.is_aim_armed());

    // 5. Path traversal + Win32 reserved device name protection on /api/profile/*
    for (const char* bad : {"../config", "..\\config", "a/b", ".hidden", "bad:name", "", "CON", "NUL", "COM1", "LPT1.txt", "trail."}) {
        nlohmann::json req = {{"name", bad}};
        auto r_load = web.dispatch_api("POST", "/api/profile/load", req.dump());
        assert(r_load.status_code == 400);
        auto r_save = web.dispatch_api("POST", "/api/profile/save", req.dump());
        assert(r_save.status_code == 400);
    }

    // 6. POST /api/config strict clamping + persistence (including trigger_enabled, normal_x_speed, serial_port_mode)
    auto r_cfg = web.dispatch_api(
        "POST", "/api/config",
        R"({"fovsize":9999,"custom_hsv_min_h":500,"abcurves_commitment_ms":99,"firing_deadzone_boost":4.5,"trigger_enabled":true,"trigger_button":2,"serial_port_mode":"PIPE\\evil"})");
    assert(r_cfg.status_code == 200);
    AppConfig clamped = store.snapshot();
    assert(clamped.fovsize <= 320.0f);
    assert(clamped.custom_hsv_min_h <= 179);
    assert(clamped.abcurves_commitment_ms == 16);
    assert(std::abs(clamped.firing_deadzone_boost - 4.5f) < 1e-4f);
    assert(clamped.trigger_enabled == true);
    assert(clamped.trigger_button == 2);
    assert(clamped.serial_port_mode == "Auto"); // malicious non-COM string rejected

    ConfigStore reloaded;
    assert(reloaded.load("_test_tmp_config.json"));
    assert(reloaded.snapshot().trigger_enabled == true);
    assert(reloaded.snapshot().trigger_button == 2);

    // 7. POST /api/unlock clears MAKCU locks & axis locks
    auto r_unlock = web.dispatch_api("POST", "/api/unlock", "");
    assert(r_unlock.status_code == 200);
    AppConfig after_unlock = store.snapshot();
    assert(!after_unlock.mouse_lock_main_x && !after_unlock.mouse_lock_main_y);
    assert(!after_unlock.button_mask_enabled);
    DeleteFileA("_test_tmp_config.json");

    std::cout << "[PASS] test_toggle_status_readonly_and_json\n";
}

void test_runtime_assets_loaded() {
    const char* cfg_candidates[] = {"config.json", "..\\..\\..\\config.json"};
    std::string cfg_path;
    for (const char* p : cfg_candidates) {
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) {
            cfg_path = p;
            break;
        }
    }
    assert(!cfg_path.empty());

    ConfigStore prod;
    assert(prod.load(cfg_path));
    AppConfig base = prod.snapshot();
    auto profs = prod.list_profiles();
    bool has_prohpea = false;
    for (const auto& p : profs) {
        if (p == "prohpea") has_prohpea = true;
    }
    assert(has_prohpea);
    assert(prod.load_profile_overlay("prohpea"));
    AppConfig overlaid = prod.snapshot();
    // Safe overlay must keep hardware/UDP/HSV unchanged
    assert(overlaid.udp_ip == base.udp_ip);
    assert(overlaid.udp_port == base.udp_port);
    assert(overlaid.color == base.color);

    // Negative xUDP fragment checks: timeout drop & oversize-claim rejection
    XUdpFragmentAssembler bad_asm(0.005);
    std::vector<uint8_t> bogus(16, 0);
    uint32_t huge_sz = 9000000u;
    uint16_t fidx = 0, fcnt = 2; // 2 fragments cannot carry 9 MB!
    std::memcpy(bogus.data(), &huge_sz, 4);
    std::memcpy(bogus.data() + 4, &fidx, 2);
    std::memcpy(bogus.data() + 6, &fcnt, 2);
    std::vector<uint8_t> out_j;
    bool is_f = false;
    assert(!bad_asm.try_reassemble(bogus.data(), bogus.size(), 1.0, out_j, is_f));
    assert(!is_f);

    assert(ConfigStore::is_valid_serial_port_mode("Auto"));
    assert(ConfigStore::is_valid_serial_port_mode("COM12"));
    assert(!ConfigStore::is_valid_serial_port_mode("PIPE\\evil"));

    std::cout << "[PASS] test_runtime_assets_loaded (profiles=" << profs.size() << ", config.json OK)\n";
}

void test_clamp_config_string_enums() {
    // aimbot_activation_type -> "toggle"
    { AppConfig c; c.aimbot_activation_type = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.aimbot_activation_type == "toggle"); }
    { AppConfig c; c.aimbot_activation_type = "hold_enable"; ConfigStore::clamp_config(c); assert(c.aimbot_activation_type == "hold_enable"); }
    // detection_morph_mode -> "legacy"
    { AppConfig c; c.detection_morph_mode = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.detection_morph_mode == "legacy"); }
    { AppConfig c; c.detection_morph_mode = "stable"; ConfigStore::clamp_config(c); assert(c.detection_morph_mode == "stable"); }
    // fov_shape -> "circle"
    { AppConfig c; c.fov_shape = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.fov_shape == "circle"); }
    { AppConfig c; c.fov_shape = "square"; ConfigStore::clamp_config(c); assert(c.fov_shape == "square"); }
    // color -> "custom"
    { AppConfig c; c.color = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.color == "custom"); }
    { AppConfig c; c.color = "purple"; ConfigStore::clamp_config(c); assert(c.color == "purple"); }
    // mouse_api -> "Serial"
    { AppConfig c; c.mouse_api = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.mouse_api == "Serial"); }
    { AppConfig c; c.mouse_api = "SendInput"; ConfigStore::clamp_config(c); assert(c.mouse_api == "SendInput"); }
    // serial_port_mode -> "Auto"
    { AppConfig c; c.serial_port_mode = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.serial_port_mode == "Auto"); }
    { AppConfig c; c.serial_port_mode = "COM3"; ConfigStore::clamp_config(c); assert(c.serial_port_mode == "COM3"); }
    // mode -> "ABCurves"
    { AppConfig c; c.mode = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.mode == "ABCurves"); }
    { AppConfig c; c.mode = "Flick"; ConfigStore::clamp_config(c); assert(c.mode == "Flick"); }
    // aim_type -> "head"
    { AppConfig c; c.aim_type = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.aim_type == "head"); }
    { AppConfig c; c.aim_type = "body"; ConfigStore::clamp_config(c); assert(c.aim_type == "body"); }
    // trigger_activation_type -> "hold_enable"
    { AppConfig c; c.trigger_activation_type = "INVALID_VALUE"; ConfigStore::clamp_config(c); assert(c.trigger_activation_type == "hold_enable"); }
    { AppConfig c; c.trigger_activation_type = "toggle"; ConfigStore::clamp_config(c); assert(c.trigger_activation_type == "toggle"); }
    // abcurves_commitment_ms -> 16
    { AppConfig c; c.abcurves_commitment_ms = 99; ConfigStore::clamp_config(c); assert(c.abcurves_commitment_ms == 16); }
    { AppConfig c; c.abcurves_commitment_ms = 32; ConfigStore::clamp_config(c); assert(c.abcurves_commitment_ms == 32); }

    std::cout << "[PASS] test_clamp_config_string_enums\n";
}

void test_clamp_config_numeric_boundaries() {
    // fovsize [2.0, 320.0]
    { AppConfig c; c.fovsize = -100.0f; ConfigStore::clamp_config(c); assert(c.fovsize == 2.0f); }
    { AppConfig c; c.fovsize = 9999.0f; ConfigStore::clamp_config(c); assert(c.fovsize == 320.0f); }
    // selected_mouse_button [0, 4]
    { AppConfig c; c.selected_mouse_button = -1; ConfigStore::clamp_config(c); assert(c.selected_mouse_button == 0); }
    { AppConfig c; c.selected_mouse_button = 10; ConfigStore::clamp_config(c); assert(c.selected_mouse_button == 4); }
    // udp_port [1, 65535]
    { AppConfig c; c.udp_port = 0; ConfigStore::clamp_config(c); assert(c.udp_port == 1); }
    { AppConfig c; c.udp_port = 70000; ConfigStore::clamp_config(c); assert(c.udp_port == 65535); }
    // custom_hsv_min_h [0, 179]
    { AppConfig c; c.custom_hsv_min_h = -1; ConfigStore::clamp_config(c); assert(c.custom_hsv_min_h == 0); }
    { AppConfig c; c.custom_hsv_min_h = 500; c.custom_hsv_max_h = 179; ConfigStore::clamp_config(c); assert(c.custom_hsv_min_h <= 179); }
    // pid_kp [0.0, 50.0]
    { AppConfig c; c.pid_kp = -5.0f; ConfigStore::clamp_config(c); assert(c.pid_kp == 0.0f); }
    { AppConfig c; c.pid_kp = 100.0f; ConfigStore::clamp_config(c); assert(c.pid_kp == 50.0f); }
    // detection_close_kernel [1, 31]
    { AppConfig c; c.detection_close_kernel = 0; ConfigStore::clamp_config(c); assert(c.detection_close_kernel == 1); }
    { AppConfig c; c.detection_close_kernel = 100; ConfigStore::clamp_config(c); assert(c.detection_close_kernel == 31); }
    // HSV min/max swap: set min_h=170, max_h=10 -> after clamp, min_h <= max_h
    { AppConfig c; c.custom_hsv_min_h = 170; c.custom_hsv_max_h = 10; ConfigStore::clamp_config(c); assert(c.custom_hsv_min_h <= c.custom_hsv_max_h); }

    // The engine reads only the min of each trigger pair, so dragging the unread "Max"
    // below it must not rewrite the min.
    {
        AppConfig c;
        c.trigger_hold_min_ms = 80.0f;  c.trigger_hold_max_ms = 10.0f;
        c.trigger_delay_min_ms = 50.0f; c.trigger_delay_max_ms = 5.0f;
        ConfigStore::clamp_config(c);
        assert(std::abs(c.trigger_hold_min_ms - 80.0f) < 1e-4f);
        assert(std::abs(c.trigger_delay_min_ms - 50.0f) < 1e-4f);
        assert(c.trigger_hold_max_ms >= c.trigger_hold_min_ms);
        assert(c.trigger_delay_max_ms >= c.trigger_delay_min_ms);
    }

    std::cout << "[PASS] test_clamp_config_numeric_boundaries\n";
}

// --- 2C: profile smoothing ladder guard -----------------------------------
// TargetSmoother applies a = alpha + (1 - alpha) * min(1, err / radius), so the
// per-frame correction depends on BOTH knobs. Lowering radius to make a profile
// "stickier" also makes it snap harder; that coupling once inverted the ladder so
// that safe_sentinel corrected faster than aggro_duelist above ~7 px of error.
// Measure the real smoother here rather than restating the formula.

std::string find_prod_config_path() {
    const char* candidates[] = {"config.json", "..\\..\\..\\config.json"};
    for (const char* p : candidates) {
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) return std::string(p);
    }
    return std::string();
}

// Fraction of a pure positional error the smoother corrects on the next frame.
// Higher = snappier. Equals the effective alpha for err <= switch_radius.
float measured_step_ratio(const AppConfig& c, float err) {
    TargetSmoother sm;
    DetectedTarget t{};
    t.bbox = Rect{200, 200, 24, 48};
    t.head_x = 200.0f;
    t.head_y = 200.0f;
    std::vector<DetectedTarget> v{t};
    sm.stabilize(v, 0.0f, 0.0f, c, c.target_ema_alpha, c.target_switch_frames, c.target_switch_radius);
    v[0].head_x = 200.0f + err;
    auto out = sm.stabilize(v, 0.0f, 0.0f, c, c.target_ema_alpha, c.target_switch_frames,
                            c.target_switch_radius);
    assert(out.size() == 1);
    return (out[0].head_x - 200.0f) / err;
}

// --- head aim point must be body-relative, not pixel-constant --------------
// A profile tuned at one range has to still aim at the head at every other range,
// so the head point must land at the same fraction of the bbox regardless of how
// many pixels tall the enemy is. Both the size ratio and the user offset feed that
// fraction, so measure the fraction out of the real detector rather than either
// term on its own.

float detected_head_fraction(HsvDetector& det, const AppConfig& cfg, int bh, int W, int H) {
    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 20);
    const int bw = std::max(10, bh * 45 / 100);
    paint_outline_bgr(bgr, W, H, W / 2 - bw / 2, H / 2 - bh / 2, bw, bh, 3, 255, 0, 200);
    det.reset_temporal_state();
    auto res = det.detect(bgr.data(), W, H, cfg);
    assert(res.targets.size() == 1);
    const auto& t = res.targets[0];
    assert(t.bbox.h >= 36); // keep every probe on the full-body branch of the size curve
    return (t.head_y - static_cast<float>(t.bbox.y)) / static_cast<float>(t.bbox.h);
}

void test_head_aim_distance_invariance() {
    const int W = 320, H = 320;
    AppConfig cfg;
    cfg.color = "purple";
    cfg.detection_morph_mode = "stable";
    cfg.fovsize = 60.0f;
    cfg.head_estimate_ratio = 0.095f;
    cfg.aim_offset_x = 0.0f;
    cfg.aim_offset_y = 2.0f;
    cfg.aim_offset_distance_scaling = true;
    cfg.aim_offset_ref_height = 64.0f;

    HsvDetector det;
    const int heights[] = {40, 64, 96, 128, 160};

    // 1. Same body fraction at every range. A pixel-constant offset drifts instead:
    //    on a 40px silhouette it lands most of a head-depth low, on a 160px one high.
    float lo = 1.0f, hi = 0.0f;
    for (int bh : heights) {
        const float f = detected_head_fraction(det, cfg, bh, W, H);
        lo = std::min(lo, f);
        hi = std::max(hi, f);
    }
    if (hi - lo > 0.004f) {
        std::cerr << "[FAIL] head aim drifts with distance: body fraction spans " << lo
                  << ".." << hi << " over bbox heights 40..160px\n";
        std::exit(1);
    }

    // 2. head_estimate_ratio must actually reach the output. The size curve used to
    //    min() it away, so every value above 0.095 behaved identically.
    const float at_low = detected_head_fraction(det, cfg, 96, W, H);
    AppConfig hi_cfg = cfg;
    hi_cfg.head_estimate_ratio = 0.160f;
    const float at_high = detected_head_fraction(det, hi_cfg, 96, W, H);
    if (at_high - at_low < 0.050f) {
        std::cerr << "[FAIL] head_estimate_ratio 0.095 -> 0.160 moved the aim point by only "
                  << (at_high - at_low) << " of bbox height; the setting is clamped away\n";
        std::exit(1);
    }

    std::cout << "[PASS] test_head_aim_distance_invariance (fraction=" << lo
              << ", slider delta=" << (at_high - at_low) << ")\n";
}

void test_aim_type_picks_the_bone() {
    // aim_type was a three-button segment in the HUD that changed nothing at all. It now
    // chooses the point the whole pipeline calls the target, so this measures the point the
    // detector actually hands out -- the same field the FOV gate and the aim error read.
    const int W = 420, H = 420;
    const int bw = 28, bh = 62;
    const int ox = W / 2 - bw / 2; // centred on X so only the Y bone differs

    auto probe = [&](const char* aim_type, int oy, DetectedTarget& out) {
        std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 25);
        for (int y = oy; y < oy + bh; ++y) {
            for (int x = ox; x < ox + bw; ++x) {
                const bool border = (x < ox + 2 || x >= ox + bw - 2 ||
                                     y < oy + 2 || y >= oy + bh - 2);
                if (!border) continue;
                const size_t o = (static_cast<size_t>(y) * W + x) * 3;
                bgr[o] = 255; bgr[o + 1] = 20; bgr[o + 2] = 200;
            }
        }
        AppConfig cfg;
        cfg.color = "purple";
        cfg.fovsize = 300.0f;
        cfg.aim_type = aim_type;
        cfg.aim_offset_x = 0.0f;
        cfg.aim_offset_y = 0.0f;
        ConfigStore::clamp_config(cfg);
        assert(std::string(cfg.aim_type) == aim_type); // all three must survive the clamp
        HsvDetector det;
        det.reset_temporal_state();
        DetectionResult res = det.detect(bgr.data(), W, H, cfg, false, 0.0f, 0.0f, true);
        assert(!res.targets.empty());
        out = res.targets[0];
    };

    // Target ABOVE the crosshair: the head sits near the top of the box, so it is the FAR
    // bone and the body centre is the near one.
    const int oy_above = 100;
    DetectedTarget head_a{}, body_a{}, near_a{};
    probe("head", oy_above, head_a);
    probe("body", oy_above, body_a);
    probe("nearest", oy_above, near_a);

    const float body_y = static_cast<float>(body_a.bbox.y) + 0.5f * static_cast<float>(body_a.bbox.h);
    if (std::abs(body_a.head_y - body_y) > 0.01f) {
        std::cerr << "[FAIL] aim_type body aimed at " << body_a.head_y
                  << ", expected the bbox centre " << body_y << "\n";
        std::exit(1);
    }
    assert(head_a.head_y < body_y - 1.0f);            // head really is the upper bone
    assert(std::abs(near_a.head_y - body_a.head_y) < 0.01f); // nearest took the body here

    // Target BELOW the crosshair: now the head is the NEAR bone, so nearest must keep it.
    DetectedTarget head_b{}, body_b{}, near_b{};
    probe("head", 250, head_b);
    probe("body", 250, body_b);
    probe("nearest", 250, near_b);
    assert(near_b.dist_to_center <= body_b.dist_to_center + 0.01f);
    if (std::abs(near_b.head_y - head_b.head_y) > 0.01f) {
        std::cerr << "[FAIL] aim_type nearest took " << near_b.head_y
                  << " but the head at " << head_b.head_y << " was the closer bone\n";
        std::exit(1);
    }

    // Whatever it picks, it must be the point the gate measures -- not a second opinion.
    assert(near_a.dist_to_center <= head_a.dist_to_center + 0.01f);

    std::cout << "[PASS] test_aim_type_picks_the_bone (head=" << head_a.head_y
              << " body=" << body_a.head_y << ")\n";
}

void test_zone_x_gain_curve() {
    // compute_zone_x_multiplier shipped complete and was never called by anything. It is a
    // horizontal SPEED gain, so tracker_engine scales the x speed knobs by it; scaling err_x
    // instead would lie to the trajectory model, which is the bug 8e2b1ef removed.
    AppConfig cfg;

    // Off must be exactly 1.0 -- that is what makes the new wiring a no-op when disabled.
    cfg.zone_x_speed_enabled = false;
    assert(compute_zone_x_multiplier(0.0f, cfg) == 1.0f);
    assert(compute_zone_x_multiplier(999.0f, cfg) == 1.0f);

    cfg.zone_x_speed_enabled = true;
    cfg.zone_x_near_px = 5.0f;
    cfg.zone_x_far_px = 12.5f;
    cfg.zone_x_near_mult = 0.80f;
    cfg.zone_x_mid_mult = 1.00f;
    cfg.zone_x_far_mult = 1.18f;

    // Flat inside the near zone and flat past the far edge: the gain cannot run away at
    // either end, which is what keeps it safe to multiply a speed knob by.
    assert(std::abs(compute_zone_x_multiplier(0.0f, cfg) - 0.80f) < 1e-4f);
    assert(std::abs(compute_zone_x_multiplier(5.0f, cfg) - 0.80f) < 1e-4f);
    assert(std::abs(compute_zone_x_multiplier(12.5f, cfg) - 1.18f) < 1e-4f);
    assert(std::abs(compute_zone_x_multiplier(5000.0f, cfg) - 1.18f) < 1e-4f);
    assert(std::abs(compute_zone_x_multiplier(8.75f, cfg) - 1.00f) < 1e-4f); // the mid point

    // Monotone across the whole span, so no error distance is ever aimed at more slowly
    // than a nearer one.
    float prev = -1.0f;
    for (float e = 0.0f; e <= 20.0f; e += 0.25f) {
        const float m = compute_zone_x_multiplier(e, cfg);
        assert(m >= prev - 1e-4f);
        prev = m;
    }

    std::cout << "[PASS] test_zone_x_gain_curve\n";
}

void test_every_hud_slider_reaches_its_clamp() {
    // The HUD is the only place numbers can be tuned at all -- ui_app.cpp carries no slider.
    // A slider whose travel runs past clamp_config's bound looks like it does something and
    // does not: head_estimate_ratio ran 0..1 against a [0.05, 0.40] clamp, so 60% of the
    // travel on the knob that aims at the head was dead. Rather than re-list the bounds here
    // (a third copy, free to drift like the last three did), parse the real shipped HTML and
    // push the sliders through POST /api/config -- the exact path the browser uses -- then
    // read them back. Any slider added later with an unchecked bound fails here.
    //
    // All sliders are pushed to the same end at once, not one at a time, because several
    // bounds are a pair: clamp_config swaps wm_min_step past wm_max_step (config.cpp:585)
    // and custom_hsv_min_h past max_h. Driving the whole panel to one end keeps every pair
    // ordered, so what is left is a slider fighting its own bound -- which is the bug.
    // POST /api/config persists through config_store_.save(loaded_path())
    // (web_server.cpp:1341), and a default-constructed ConfigStore has path_ "config.json".
    // Without this the test rewrites the real config with 54 sliders at their extremes --
    // it did exactly that once. load() sets path_ even for a file that does not exist, so
    // this aims the writes at a throwaway and leaves cfg_ at defaults.
    const std::string tmp_cfg = "_test_slider_sweep.json";
    std::remove(tmp_cfg.c_str());
    ConfigStore store;
    store.load(tmp_cfg);
    assert(store.loaded_path() == tmp_cfg);
    TrackerEngine engine(store);
    LocalWebServer web(store, engine);

    const std::string html = web.dispatch_api("GET", "/", "").body;
    assert(html.find("<input id=\"") != std::string::npos);

    struct Slider { std::string id; double lo; double hi; };
    std::vector<Slider> sliders;
    const std::string tag = "<input id=\"";
    for (size_t pos = 0; (pos = html.find(tag, pos)) != std::string::npos;) {
        pos += tag.size();
        const size_t id_end = html.find('"', pos);
        const std::string id = html.substr(pos, id_end - pos);
        const size_t tag_end = html.find('>', id_end);
        const std::string attrs = html.substr(id_end, tag_end - id_end);
        pos = tag_end;
        if (attrs.find("type=\"range\"") == std::string::npos) continue;

        auto attr = [&](const char* name, double& out) -> bool {
            const size_t a = attrs.find(std::string(name) + "=\"");
            if (a == std::string::npos) return false;
            const size_t v0 = attrs.find('"', a + std::strlen(name)) + 1;
            out = std::stod(attrs.substr(v0, attrs.find('"', v0) - v0));
            return true;
        };
        Slider sl{id, 0.0, 0.0};
        if (attr("min", sl.lo) && attr("max", sl.hi)) sliders.push_back(sl);
    }
    assert(sliders.size() > 20);

    int checked = 0;
    for (int end_idx = 0; end_idx < 2; ++end_idx) {
        nlohmann::json body;
        for (const auto& sl : sliders) body[sl.id] = (end_idx == 0 ? sl.lo : sl.hi);
        web.dispatch_api("POST", "/api/config", body.dump());
        const nlohmann::json back =
            nlohmann::json::parse(web.dispatch_api("GET", "/api/config", "").body);

        for (const auto& sl : sliders) {
            // A control that is not a config key is the wiring test's business, not this one.
            if (!back.contains(sl.id) || !back[sl.id].is_number()) continue;
            const double want = (end_idx == 0 ? sl.lo : sl.hi);
            const double got = back[sl.id].get<double>();
            if (std::abs(got - want) > 1e-3) {
                std::cerr << "[FAIL] slider '" << sl.id << "' drags to " << want
                          << " but the config comes back " << got
                          << " -- that end of the slider does nothing\n";
                std::exit(1);
            }
            ++checked;
        }
    }
    assert(checked > 40);
    std::remove(tmp_cfg.c_str());
    std::cout << "[PASS] test_every_hud_slider_reaches_its_clamp (" << checked
              << " slider ends)\n";
}

void test_deadzone_follows_fov_shape_and_firing_boost() {
    // Two defects lived here, both because the deadzone decision existed in two copies that
    // drifted: tracker_engine measured it with hypot while a square FOV was selected, and
    // AimController never saw the firing boost at all.
    AppConfig cfg;
    cfg.fovsize = 100.0f;

    // 1. One metric, following fov_shape. 3-4-5 triangle makes the two shapes unmistakable.
    cfg.fov_shape = "circle";
    assert(std::abs(fov_distance(30.0f, 40.0f, cfg) - 50.0f) < 1e-3f);
    cfg.fov_shape = "square";
    assert(std::abs(fov_distance(30.0f, 40.0f, cfg) - 40.0f) < 1e-3f);
    // Sign must not matter: err is signed, every gate wants the magnitude.
    assert(std::abs(fov_distance(-30.0f, -40.0f, cfg) - 40.0f) < 1e-3f);
    assert(std::abs(fov_distance(0.0f, 0.0f, cfg)) < 1e-6f);

    // 2. AimController reads the deadzone straight off cfg, so tracker_engine must hand it the
    // boosted value while firing. Pin the contract at 4 px: the raw 3 px deadzone lets the aim
    // move, the boosted 5 px holds it. Before the fix the second case still moved.
    cfg.fov_shape = "circle";
    cfg.mode = "Normal";
    cfg.deadzone_fov_enabled = true;
    AimController aim;

    cfg.deadzone_fovsize = 3.0f;
    assert(aim.compute(4.0f, 0.0f, 0.007, cfg).moved);

    aim.reset(); // clear the subpixel carry the move above left behind
    cfg.deadzone_fovsize = 3.0f + 2.0f; // what eff_deadzone becomes with a 2 px firing boost
    assert(!aim.compute(4.0f, 0.0f, 0.007, cfg).moved);

    std::cout << "[PASS] test_deadzone_follows_fov_shape_and_firing_boost\n";
}

void test_move_queue_drop_is_reported() {
    // The 64-step cap is not optional: a 32 ms commitment model can return more steps than
    // that in one burst. What matters is that the loss is reported, because abcurves_ has
    // already added every returned step to cum_sent_ and that figure drives the inflight
    // subtraction and the world model. An unreported drop biases the controller for the rest
    // of the session, so this pins the number the caller rewinds the ledger by.
    ConfigStore store;
    TrackerEngine engine(store);

    std::vector<CoalescedStep> steps;
    for (int i = 0; i < 100; ++i) {
        CoalescedStep s;
        s.dx = 1;
        s.dy = 2;
        steps.push_back(s);
    }

    int ddx = -1, ddy = -1;
    engine.enqueue_move_steps(steps, ddx, ddy);
    // 64 queued, 36 refused.
    if (ddx != 36 || ddy != 72) {
        std::cerr << "[FAIL] first enqueue reported dropped (" << ddx << ", " << ddy
                  << "), expected (36, 72)\n";
        std::exit(1);
    }

    // Queue is full, so a second burst is lost whole -- the case the old `break` hid most
    // completely, since it dropped every step without ever touching an accumulator.
    engine.enqueue_move_steps(steps, ddx, ddy);
    if (ddx != 100 || ddy != 200) {
        std::cerr << "[FAIL] second enqueue reported dropped (" << ddx << ", " << ddy
                  << "), expected (100, 200)\n";
        std::exit(1);
    }

    // An empty burst must still clear the out-params rather than leave the caller's values.
    ddx = 7; ddy = 9;
    engine.enqueue_move_steps({}, ddx, ddy);
    assert(ddx == 0 && ddy == 0);

    std::cout << "[PASS] test_move_queue_drop_is_reported\n";
}

void test_square_fov_uses_chebyshev_distance() {
    // dist_to_center is what the FOV gate, the proximity score and the lock priority
    // all read, so the shape lives in that one measurement. A target off the crosshair
    // diagonally sits further away under hypot than under max(|dx|,|dy|): that gap is
    // the difference between a round FOV and the box the preview draws.
    const int W = 420, H = 420;
    const int bw = 28, bh = 62;
    // Off-centre on both axes, so the two metrics cannot agree.
    const int ox = W / 2 + 60, oy = H / 2 + 50;

    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 25);
    for (int y = oy; y < oy + bh; ++y) {
        for (int x = ox; x < ox + bw; ++x) {
            bool border = (x < ox + 2 || x >= ox + bw - 2 ||
                           y < oy + 2 || y >= oy + bh - 2);
            if (!border) continue;
            size_t o = (static_cast<size_t>(y) * W + x) * 3;
            bgr[o] = 255; bgr[o + 1] = 20; bgr[o + 2] = 200;
        }
    }

    float dist[2] = {0.0f, 0.0f};
    const char* shapes[2] = {"circle", "square"};
    for (int i = 0; i < 2; ++i) {
        AppConfig cfg;
        cfg.color = "purple";
        cfg.fovsize = 300.0f;          // wide enough that the ROI holds the whole frame
        cfg.fov_shape = shapes[i];
        cfg.aim_offset_x = 0.0f;
        cfg.aim_offset_y = 0.0f;

        HsvDetector det;
        det.reset_temporal_state();
        DetectionResult res = det.detect(bgr.data(), W, H, cfg, false, 0.0f, 0.0f, true);
        assert(!res.targets.empty());

        const DetectedTarget& tg = res.targets[0];
        const double dx = std::abs(static_cast<double>(tg.head_x) - W * 0.5);
        const double dy = std::abs(static_cast<double>(tg.head_y) - H * 0.5);
        const double want = (i == 0) ? std::hypot(dx, dy) : std::max(dx, dy);
        if (std::abs(static_cast<double>(tg.dist_to_center) - want) > 0.01) {
            std::cerr << "[FAIL] fov_shape '" << shapes[i] << "': dist_to_center "
                      << tg.dist_to_center << ", expected " << want << "\n";
            std::exit(1);
        }
        dist[i] = tg.dist_to_center;
    }

    // Diagonally placed, so the square metric must read strictly nearer. Equal values
    // would mean the shape never reached the measurement.
    if (!(dist[1] < dist[0] - 0.5f)) {
        std::cerr << "[FAIL] square fov_shape did not shorten the distance: circle="
                  << dist[0] << " square=" << dist[1] << "\n";
        std::exit(1);
    }

    std::cout << "[PASS] test_square_fov_uses_chebyshev_distance (circle=" << dist[0]
              << " square=" << dist[1] << ")\n";
}

void test_head_aim_x_is_centred() {
    // A symmetric silhouette must give a head point on its own centre line. The crown
    // refinement takes an inclusive column span and used to halve (min + max), which lands
    // half a pixel left of centre: column k covers [k, k+1), so the span really runs from
    // min to max + 1. Measured at exactly -0.50 px at every size in both morph modes.
    const int W = 420, H = 420;

    for (const char* mode : {"stable", "legacy"}) {
        for (int bh : {24, 40, 64, 96}) {
            for (int bw : {18, 28, 44}) {
                if (bw > bh) continue;
                const int ox = (W - bw) / 2, oy = (H - bh) / 2;

                std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 25);
                for (int y = oy; y < oy + bh; ++y) {
                    for (int x = ox; x < ox + bw; ++x) {
                        bool border = (x < ox + 2 || x >= ox + bw - 2 ||
                                       y < oy + 2 || y >= oy + bh - 2);
                        if (!border) continue;
                        size_t o = (static_cast<size_t>(y) * W + x) * 3;
                        bgr[o] = 255; bgr[o + 1] = 20; bgr[o + 2] = 200;
                    }
                }

                AppConfig cfg;
                cfg.color = "purple";
                cfg.fovsize = 300.0f;
                cfg.detection_morph_mode = mode;
                cfg.aim_offset_x = 0.0f;   // isolate the engine from the user nudge
                cfg.aim_offset_y = 0.0f;

                HsvDetector det;
                det.reset_temporal_state();
                DetectionResult res = det.detect(bgr.data(), W, H, cfg, false, 0.0f, 0.0f, true);
                assert(!res.targets.empty());

                const float centre = static_cast<float>(ox) + static_cast<float>(bw) * 0.5f;
                const float off = res.targets[0].head_x - centre;
                if (off < -0.01f || off > 0.01f) {
                    std::cerr << "[FAIL] morph '" << mode << "' " << bw << "x" << bh
                              << ": head_x off centre by " << off << " px\n";
                    std::exit(1);
                }
            }
        }
    }

    std::cout << "[PASS] test_head_aim_x_is_centred\n";
}

void test_stable_morph_keeps_thin_far_target() {
    // The enemy outline is a 1-2 px line, and 3x3 OPEN erosion deletes any line that
    // thin: no pixel on it has all eight neighbours set. The detector used to recover
    // from that only when the mask came out completely empty, which a single target
    // satisfies but two never do -- a near target holds the mask non-empty, so a thin
    // far target was erased with nothing to put it back. Measured before the fix: with
    // open_kernel == 3 the far target vanished at every height from 14 to 40 px.
    const int W = 640, H = 420;

    auto paint_outline = [&](std::vector<uint8_t>& bgr, int ox, int oy, int bw, int bh, int thick) {
        for (int y = oy; y < oy + bh; ++y) {
            for (int x = ox; x < ox + bw; ++x) {
                bool border = (x < ox + thick || x >= ox + bw - thick ||
                               y < oy + thick || y >= oy + bh - thick);
                if (!border) continue;
                size_t o = (static_cast<size_t>(y) * W + x) * 3;
                bgr[o] = 255; bgr[o + 1] = 20; bgr[o + 2] = 200;
            }
        }
    };
    auto paint_blob = [&](std::vector<uint8_t>& bgr, int ox, int oy, int s) {
        for (int y = oy; y < oy + s; ++y) {
            for (int x = ox; x < ox + s; ++x) {
                size_t o = (static_cast<size_t>(y) * W + x) * 3;
                bgr[o] = 255; bgr[o + 1] = 20; bgr[o + 2] = 200;
            }
        }
    };

    std::vector<uint8_t> bgr(static_cast<size_t>(W) * H * 3, 25);
    paint_outline(bgr, 90, H / 2 - 60, 54, 120, 3);   // near enemy, thick enough to survive OPEN
    paint_outline(bgr, 460, H / 2 - 12, 11, 24, 2);   // far enemy, the one that used to disappear
    // Speckle the frame so this also pins the noise rejection the fix leans on: the
    // component area and size gates downstream reject these, OPEN was never needed for it.
    paint_blob(bgr, 300, 70, 6);
    paint_blob(bgr, 180, 330, 6);
    paint_blob(bgr, 560, 300, 6);

    for (const char* mode : {"stable", "legacy"}) {
        AppConfig cfg;
        cfg.color = "purple";
        cfg.fovsize = 400.0f;
        cfg.detection_morph_mode = mode;

        HsvDetector det;
        det.reset_temporal_state();
        DetectionResult res = det.detect(bgr.data(), W, H, cfg, false, 0.0f, 0.0f, true);

        bool saw_near = false, saw_far = false;
        for (const auto& t : res.targets) {
            const int cx = res.roi_x0 + t.bbox.x + t.bbox.w / 2;
            if (cx < W / 2) saw_near = true;
            else saw_far = true;
        }
        if (!saw_far) {
            std::cerr << "[FAIL] morph mode '" << mode << "' lost the thin far target ("
                      << res.targets.size() << " target(s) found)\n";
            std::exit(1);
        }
        assert(saw_near);
        // Exactly the two silhouettes: the three 6 px specks must not become targets.
        if (res.targets.size() != 2) {
            std::cerr << "[FAIL] morph mode '" << mode << "' reported " << res.targets.size()
                      << " targets, expected 2 (noise specks leaked through)\n";
            std::exit(1);
        }
    }

    std::cout << "[PASS] test_stable_morph_keeps_thin_far_target\n";
}

void test_profile_overlay_save_stays_lean() {
    const std::string lean_path = "_test_overlay.json";
    const std::string fresh_path = "_test_overlay_fresh.json";
    const std::string normal_path = "_test_overlay_normal.json";
    size_t fresh_keys = 0;

    // A hand-written overlay: two pinned knobs plus the note the profile picker shows.
    {
        std::ofstream out(lean_path, std::ios::binary | std::ios::trunc);
        assert(out.is_open());
        out << "{\n  \"_profile_note\": \"lean\",\n  \"fovsize\": 11.0,\n"
               "  \"target_ema_alpha\": 0.11\n}\n";
    }

    AppConfig c;
    c.fovsize = 33.0f;
    c.target_ema_alpha = 0.44f;
    ConfigStore store;
    store.update(c);
    assert(store.save(lean_path, true));

    {
        std::ifstream in(lean_path);
        assert(in.is_open());
        nlohmann::json pj;
        in >> pj;
        // An overlay lists only what it means to pin; every other knob must keep following
        // config.json. Saving refreshes the pinned values and adds nothing.
        if (pj.size() != 3) {
            std::cerr << "[FAIL] overlay save grew from 3 keys to " << pj.size()
                      << "; it now pins knobs the profile never claimed\n";
            std::exit(1);
        }
        assert(pj["_profile_note"] == "lean");
        assert(std::abs(pj["fovsize"].get<float>() - 33.0f) < 1e-4f);
        assert(std::abs(pj["target_ema_alpha"].get<float>() - 0.44f) < 1e-4f);
    }

    // A profile that does not exist yet has nothing to preserve, so it is written whole:
    // a half-written overlay would silently inherit the rest from the live config.json.
    // Clear it first: a leftover from an earlier failed run would become the pinned set and
    // quietly turn this into the lean case, hiding whatever regression it is meant to catch.
    DeleteFileA(fresh_path.c_str());
    DeleteFileA((fresh_path + ".bak").c_str());
    assert(store.save(fresh_path, true));
    {
        std::ifstream in(fresh_path);
        assert(in.is_open());
        nlohmann::json pj;
        in >> pj;
        assert(pj.size() > 80);
        fresh_keys = pj.size();
        // ...but never a key load_profile_overlay restores from the live config anyway, and
        // never a family this profile's own mode cannot reach. Both are unreachable, and
        // profiles/ is tracked in a public repo.
        for (const char* leaky : {"udp_ip", "udp_port", "target_fps", "color",
                                  "custom_hsv_min_h", "custom_hsv_max_h", "custom_hsv_min_s",
                                  "custom_hsv_max_s", "custom_hsv_min_v", "custom_hsv_max_v",
                                  "serial_port_mode", "mouse_api", "in_game_sens",
                                  "mouse_dpi", "show_preview",
                                  "wm_gravity", "wm_wind", "wm_min_delay", "wm_max_delay",
                                  "wm_min_step", "wm_max_step", "wm_distance_threshold",
                                  "normal_x_speed", "normal_y_speed", "normalsmooth"}) {
            if (pj.contains(leaky)) {
                std::cerr << "[FAIL] a fresh ABCurves overlay carries \"" << leaky
                          << "\"; nothing it pins there can ever be read\n";
                std::exit(1);
            }
        }
        // The two families that must survive an ABCurves profile. pid_* is the branch
        // aim_controller.cpp:34 falls into when abcurves.dll is not ready, and
        // TrackerEngine::start reads abcurves_commitment_ms before any mode is consulted.
        for (const char* kept : {"pid_kp", "pid_x_speed", "abcurves_commitment_ms",
                                 "abcurves_seed"}) {
            if (!pj.contains(kept)) {
                std::cerr << "[FAIL] a fresh ABCurves overlay dropped \"" << kept
                          << "\", which stays reachable whatever the mode is\n";
                std::exit(1);
            }
        }
    }

    // Normal mode swaps which of the two aim families is dead: it is the one mode that
    // never reaches the PID branch, and the only one that reads normal_*.
    {
        AppConfig cn = c;
        cn.mode = "Normal";
        ConfigStore nstore;
        nstore.update(cn);
        DeleteFileA(normal_path.c_str());
        DeleteFileA((normal_path + ".bak").c_str());
        assert(nstore.save(normal_path, true));
        std::ifstream in(normal_path);
        assert(in.is_open());
        nlohmann::json pj;
        in >> pj;
        assert(pj["mode"] == "Normal");
        for (const char* leaky : {"pid_kp", "pid_ki", "pid_kd", "pid_x_speed", "pid_y_speed",
                                  "pid_max_output"}) {
            if (pj.contains(leaky)) {
                std::cerr << "[FAIL] a fresh Normal overlay carries \"" << leaky
                          << "\"; Normal is the one mode the PID branch never runs for\n";
                std::exit(1);
            }
        }
        for (const char* kept : {"normal_x_speed", "normal_y_speed"}) {
            if (!pj.contains(kept)) {
                std::cerr << "[FAIL] a fresh Normal overlay dropped \"" << kept
                          << "\", the one family Normal actually reads\n";
                std::exit(1);
            }
        }
    }

    DeleteFileA(lean_path.c_str());
    DeleteFileA((lean_path + ".bak").c_str());
    DeleteFileA(fresh_path.c_str());
    DeleteFileA((fresh_path + ".bak").c_str());
    DeleteFileA(normal_path.c_str());
    DeleteFileA((normal_path + ".bak").c_str());
    std::cout << "[PASS] test_profile_overlay_save_stays_lean (fresh overlay = "
              << fresh_keys << " keys)\n";
}

void test_profile_smoothing_ladder() {
    const std::string cfg_path = find_prod_config_path();
    assert(!cfg_path.empty());

    namespace fs = std::filesystem;
    fs::path pdir = fs::path(cfg_path).parent_path() / "profiles";
    if (!fs::is_directory(pdir)) pdir = fs::path("profiles");
    assert(fs::is_directory(pdir));

    // 1. Every shipped profile must pin every knob that moves the aim point. A profile
    //    that omits one inherits whatever config.json holds at switch time, and the UI
    //    rewrites config.json on every slider change -> same profile, different feel.
    int checked = 0;
    for (const auto& entry : fs::directory_iterator(pdir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        const std::string name = entry.path().stem().string();
        std::ifstream in(entry.path());
        assert(in.is_open());
        nlohmann::json pj;
        in >> pj;
        // Only knobs a profile can actually set. load_profile_overlay restores the HSV,
        // network, eDPI and FPS fields from the live config after applying the overlay, so
        // listing one of those here passes the check while pinning nothing.
        const char* required[] = {"target_ema_alpha", "target_switch_frames",
                                  "target_switch_radius", "aim_offset_x", "aim_offset_y",
                                  "aim_offset_distance_scaling", "aim_offset_ref_height",
                                  "fov_shape", "detection_morph_mode"};
        for (const char* key : required) {
            if (!pj.contains(key)) {
                std::cerr << "[FAIL] profile '" << name << "' does not pin \"" << key
                          << "\"; it would inherit the live config.json value\n";
                std::exit(1);
            }
        }
        // The loader reads aim_offsetX/Y and aim_offset_x/y into the same field, snake_case
        // last, so a profile carrying both spellings silently drops the camelCase value.
        for (const char* alias : {"aim_offsetX", "aim_offsetY"}) {
            if (pj.contains(alias)) {
                std::cerr << "[FAIL] profile '" << name << "' still carries legacy key \""
                          << alias << "\"; use the snake_case spelling only\n";
                std::exit(1);
            }
        }
        ++checked;
    }
    assert(checked >= 4);

    // 2. Snappiness must decrease monotonically along the shipped ladder.
    ConfigStore store;
    assert(store.load(cfg_path));
    const char* ladder[] = {"aggro_duelist", "balanced_flex", "safe_sentinel", "legit_rank"};
    std::vector<AppConfig> cfgs;
    for (const char* name : ladder) {
        assert(store.load_profile_overlay(name));
        cfgs.push_back(store.snapshot());
    }

    // Probe errors must stay inside the pure-EMA regime: err > switch_radius takes
    // the hysteresis branch, which holds position and measures switch confirmation.
    float min_radius = 1e9f;
    for (const auto& c : cfgs) min_radius = std::min(min_radius, c.target_switch_radius);
    if (min_radius < 12.0f) {
        std::cerr << "[FAIL] a ladder profile has switch_radius " << min_radius
                  << " px, below the 12 px probe range this test relies on\n";
        std::exit(1);
    }

    const float probes[] = {4.0f, 8.0f, 12.0f};
    for (float err : probes) {
        float prev = 2.0f;
        for (size_t i = 0; i < cfgs.size(); ++i) {
            const float r = measured_step_ratio(cfgs[i], err);
            assert(r > 0.0f && r <= 1.0f);
            if (!(r < prev)) {
                std::cerr << "[FAIL] ladder inverted at err=" << err << "px: '" << ladder[i]
                          << "' corrects " << r << " per frame, which is not less than the "
                          << "profile above it (" << prev << ")\n";
                std::exit(1);
            }
            prev = r;
        }
    }
    std::cout << "[PASS] test_profile_smoothing_ladder\n";
}

void test_config_json_roundtrip() {
    const std::string tmp_path = "_test_roundtrip.json";
    {
        AppConfig c;
        c.show_preview = true;
        c.trigger_delay_min_ms = 50.0f;
        c.trigger_hold_min_ms = 30.0f;
        c.trigger_cooldown_min_ms = 200.0f;
        c.trigger_cooldown_max_ms = 500.0f;
        c.mode = "Flick";
        c.color = "yellow";
        c.fovsize = 42.0f;

        ConfigStore store;
        store.update(c);
        assert(store.save(tmp_path));

        // save() merges into the file it is handed, so a legacy alias written here would
        // stay behind forever, frozen, while aim_offset_x/y kept moving. One spelling only.
        std::ifstream wrote_in(tmp_path);
        assert(wrote_in.is_open());
        nlohmann::json wrote;
        wrote_in >> wrote;
        assert(!wrote.contains("aim_offsetX"));
        assert(!wrote.contains("aim_offsetY"));
        assert(wrote.contains("aim_offset_x"));
        assert(wrote.contains("aim_offset_y"));
    }
    {
        ConfigStore loaded;
        assert(loaded.load(tmp_path));
        AppConfig s = loaded.snapshot();
        assert(s.show_preview == true);
        assert(std::abs(s.trigger_delay_min_ms - 50.0f) < 1e-4f);
        assert(std::abs(s.trigger_hold_min_ms - 30.0f) < 1e-4f);
        assert(std::abs(s.trigger_cooldown_min_ms - 200.0f) < 1e-4f);
        assert(s.mode == "Flick");
        assert(s.color == "yellow");
        assert(std::abs(s.fovsize - 42.0f) < 1e-4f);
    }
    DeleteFileA(tmp_path.c_str());
    std::cout << "[PASS] test_config_json_roundtrip\n";
}

void test_tactical_precision_web_hud_contract() {
    const std::string tmp_cfg = "_test_tmp_tactical_hud.json";
    DeleteFileA(tmp_cfg.c_str());

    ConfigStore store;
    assert(store.save(tmp_cfg));
    assert(store.load(tmp_cfg));

    TrackerEngine engine(store);
    LocalWebServer web(store, engine);

    // 1. HTML contract: Clean Tactical Precision theme tokens, Dark/Light toggle,
    // progressive-disclosure <details class="acc"> drawers, zero DOM XSS sinks,
    // and strict Zero-CDN / Zero-URL invariant
    auto html = web.dispatch_api("GET", "/", "");
    assert(html.status_code == 200);
    assert(html.body.find("Stealth Operator") != std::string::npos);
    assert(html.body.find("https://") == std::string::npos);
    assert(html.body.find("http://") == std::string::npos);
    assert(html.body.find("HTTPS://") == std::string::npos);
    assert(html.body.find("HTTP://") == std::string::npos);
    assert(html.body.find("ws://") == std::string::npos);
    assert(html.body.find("wss://") == std::string::npos);
    assert(html.body.find("innerHTML") == std::string::npos);
    assert(html.body.find("outerHTML") == std::string::npos);
    assert(html.body.find("eval(") == std::string::npos);
    assert(html.body.find("data-theme") != std::string::npos);
    assert(html.body.find("id=\"themeToggle\"") != std::string::npos);
    assert(html.body.find("details class=\"acc\"") != std::string::npos);
    assert(html.body.find("toggleAllAcc") != std::string::npos);
    for (const char* ctrl_id : {
             "id=\"zone_x_speed_enabled\"", "id=\"zone_x_near_px\"", "id=\"zone_x_far_px\"",
             "id=\"zone_x_near_mult\"", "id=\"zone_x_mid_mult\"", "id=\"zone_x_far_mult\"",
             "id=\"use_gpu_detect\"", "id=\"o_zone_px_pair\"", "id=\"o_zone_x_near_mult\"",
             "id=\"o_zone_x_mid_mult\"", "id=\"o_zone_x_far_mult\""}) {
        assert(html.body.find(ctrl_id) != std::string::npos);
    }

    // 2. Malformed POST /api/config rejected with 400
    auto bad_post = web.dispatch_api("POST", "/api/config", "{not valid json");
    assert(bad_post.status_code == 400);

    // 3. Zone-X & GPU-detect config fields exposed and round-tripped via /api/config and /api/state
    auto post_res = web.dispatch_api(
        "POST", "/api/config",
        R"({"zone_x_speed_enabled":false,"zone_x_near_px":6.5,"zone_x_far_px":14.0,"zone_x_near_mult":0.75,"zone_x_mid_mult":1.05,"zone_x_far_mult":1.25,"use_gpu_detect":true})");
    assert(post_res.status_code == 200);

    auto get_res = web.dispatch_api("GET", "/api/config", "");
    assert(get_res.status_code == 200);
    auto cj = nlohmann::json::parse(get_res.body);
    assert(cj.at("zone_x_speed_enabled").get<bool>() == false);
    assert(std::abs(cj.at("zone_x_near_px").get<float>() - 6.5f) < 1e-3f);
    assert(std::abs(cj.at("zone_x_far_px").get<float>() - 14.0f) < 1e-3f);
    assert(std::abs(cj.at("zone_x_near_mult").get<float>() - 0.75f) < 1e-3f);
    assert(std::abs(cj.at("zone_x_mid_mult").get<float>() - 1.05f) < 1e-3f);
    assert(std::abs(cj.at("zone_x_far_mult").get<float>() - 1.25f) < 1e-3f);
    assert(cj.at("use_gpu_detect").get<bool>() == true);

    auto st_res = web.dispatch_api("GET", "/api/state", "");
    assert(st_res.status_code == 200);
    auto sj = nlohmann::json::parse(st_res.body);
    assert(sj.at("config").at("zone_x_speed_enabled").get<bool>() == false);
    assert(sj.at("config").at("use_gpu_detect").get<bool>() == true);

    DeleteFileA(tmp_cfg.c_str());
    std::cout << "[PASS] test_tactical_precision_web_hud_contract\n";
}

// The suite runs from the repo root, beside the real config.json, and ConfigStore
// defaults path_ to "config.json" -- so any test that saves without setting a path
// overwrites the user's live tuning. That has happened twice. Snapshot it and refuse
// to report success if the bytes moved; cheaper than finding out from git status.
std::string read_file_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return {};
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int main() {
    const std::string cfg_path = "config.json";
    const std::string cfg_before = read_file_bytes(cfg_path);

    test_bgr_to_hsv();
    test_xudp_fragment_reassembly();
    test_hsv_detect_and_split_wide();
    test_anti_vfx_and_crown_head_refinement();
    test_aim_and_trigger_controllers();
    test_abcurves_native_closed_loop();
    test_selected_features_1a_2b_2c_2e();
    test_hollow_thin_outline_and_strafe_responsiveness();
    test_1khz_timer_and_udp_drain_latency();
    test_toggle_status_readonly_and_json();
    test_runtime_assets_loaded();
    test_clamp_config_string_enums();
    test_clamp_config_numeric_boundaries();
    test_config_json_roundtrip();
    test_profile_smoothing_ladder();
    test_profile_overlay_save_stays_lean();
    test_head_aim_distance_invariance();
    test_stable_morph_keeps_thin_far_target();
    test_head_aim_x_is_centred();
    test_square_fov_uses_chebyshev_distance();
    test_move_queue_drop_is_reported();
    test_deadzone_follows_fov_shape_and_firing_boost();
    test_every_hud_slider_reaches_its_clamp();
    test_aim_type_picks_the_bone();
    test_zone_x_gain_curve();
    test_tactical_precision_web_hud_contract();
    benchmark_hsv_320x320();

    if (!cfg_before.empty() && read_file_bytes(cfg_path) != cfg_before) {
        std::cerr << "[FAIL] a test rewrote " << cfg_path
                  << " -- point its ConfigStore at a throwaway path before it saves\n";
        std::exit(1);
    }
    std::cout << "ALL C++ TESTS PASSED.\n";
    return 0;
}
