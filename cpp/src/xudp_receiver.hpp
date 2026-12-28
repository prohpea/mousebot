#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace mousebot {

struct BgrFrame {
    int width = 0;
    int height = 0;
    uint64_t seq = 0;
    double recv_ts_sec = 0.0;
    std::vector<uint8_t> bgr; // width * height * 3, contiguous BGR
};

struct XUdpStats {
    bool connected = false;
    double rx_fps = 0.0;
    double decode_ms = 0.0;
    double frame_age_ms = 0.0;
    uint64_t packets_received = 0;
    uint64_t drained_drops = 0;
    uint64_t reassembly_drops = 0;
    uint64_t queue_drops = 0;
    uint64_t decode_errors = 0;
    std::string decoder_backend;
    std::string bound_endpoint;
};

// Standalone xUDP 8-byte (<IHH) fragment reassembler (unit-testable without sockets).
class XUdpFragmentAssembler {
public:
    explicit XUdpFragmentAssembler(double timeout_sec = 0.005);

    // Returns {handled_as_fragment, assembled_jpeg_if_complete}
    // If handled_as_fragment == false, caller should treat datagram as single-packet JPEG.
    bool try_reassemble(const uint8_t* data, size_t len, double now_sec,
                        std::vector<uint8_t>& out_jpeg, bool& out_is_fragment);

    void reset(bool mark_dropped = false);
    uint64_t drops() const { return drops_; }

private:
    double timeout_sec_ = 0.005;
    uint32_t total_size_ = 0;
    uint16_t total_frags_ = 0;
    double started_at_ = 0.0;
    size_t buffered_bytes_ = 0;
    std::unordered_map<uint16_t, std::vector<uint8_t>> chunks_;
    uint64_t drops_ = 0;
};

class TurboJpegDecoder {
public:
    TurboJpegDecoder();
    ~TurboJpegDecoder();

    TurboJpegDecoder(const TurboJpegDecoder&) = delete;
    TurboJpegDecoder& operator=(const TurboJpegDecoder&) = delete;

    bool init();
    void close();
    bool is_ready() const { return handle_ != nullptr; }
    std::string backend_name() const { return backend_name_; }

    bool decode_bgr(const uint8_t* jpeg_data, size_t jpeg_len,
                    int& out_w, int& out_h, std::vector<uint8_t>& out_bgr);

private:
    void* dll_ = nullptr;
    void* handle_ = nullptr;
    void* fn_header_ = nullptr;
    void* fn_decomp_ = nullptr;
    void* fn_destroy_ = nullptr;
    std::string backend_name_ = "Unavailable";
    std::mutex mutex_;
};

class XUdpReceiver {
public:
    XUdpReceiver();
    ~XUdpReceiver();

    bool start(const std::string& ip, int port);
    void stop();
    bool is_connected() const { return connected_.load(std::memory_order_relaxed); }

    // Wait up to wait_ms for a frame newer than last_seq. Returns true if a new frame was copied.
    bool wait_next_frame(uint64_t last_seq, int wait_ms, BgrFrame& out_frame);

    XUdpStats stats() const;

private:
    void recv_loop();
    void decode_loop();
    void submit_raw_jpeg(std::vector<uint8_t>&& jpeg, double recv_ts);

    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    uintptr_t sock_ = ~static_cast<uintptr_t>(0);

    std::thread recv_thread_;
    std::thread decode_thread_;

    TurboJpegDecoder decoder_;
    XUdpFragmentAssembler assembler_;

    // Size-1 latest raw JPEG slot (zero FIFO queue lag)
    std::mutex raw_mutex_;
    std::condition_variable raw_cv_;
    bool has_pending_raw_ = false;
    std::vector<uint8_t> pending_raw_;
    double pending_raw_ts_ = 0.0;

    // Decoded latest BGR frame slot
    mutable std::mutex frame_mutex_;
    std::condition_variable frame_cv_;
    BgrFrame latest_frame_;

    // Lock-free hot-path telemetry counters
    std::atomic<uint64_t> packets_received_{0};
    std::atomic<uint64_t> drained_drops_{0};
    std::atomic<uint64_t> reassembly_drops_{0};
    std::atomic<uint64_t> queue_drops_{0};
    std::atomic<uint64_t> decode_errors_{0};
    std::atomic<double> rx_fps_{0.0};
    std::atomic<double> last_decode_ms_{0.0};
    std::atomic<double> last_frame_age_ms_{0.0};

    // Static connection metadata
    mutable std::mutex stats_mutex_;
    std::string decoder_backend_;
    std::string bound_endpoint_;
};

} // namespace mousebot
