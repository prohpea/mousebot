#include "xudp_receiver.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <chrono>
#include <cstring>

namespace mousebot {

// One second of silence releases a sender's claim: far longer than a frame gap at the
// lowest supported rate (15 fps, 67 ms), short enough that a genuine address change costs
// a second of stream rather than the session.
constexpr double kSenderClaimIdleSec = 1.0;

bool xudp_source_accepted(bool have_sender, uint32_t claimed_ip, uint32_t incoming_ip,
                          double since_claim_s, double idle_grace_s) {
    if (!have_sender || incoming_ip == claimed_ip) return true;
    return since_claim_s >= idle_grace_s;
}

namespace {

double now_seconds() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

// TurboJPEG C API signatures
using fn_tjInitDecompress = void* (*)();
using fn_tjDecompressHeader3 = int (*)(void*, const unsigned char*, unsigned long, int*, int*, int*, int*);
using fn_tjDecompress2 = int (*)(void*, const unsigned char*, unsigned long, unsigned char*, int, int, int, int, int);
using fn_tjDestroy = int (*)(void*);

constexpr int kTJPF_BGR = 1;

bool parse_xudp_header(const uint8_t* data, size_t len, XUdpProtocolHeader& out) {
    if (len < kXudpHeaderSize) return false;
    uint32_t magic;
    std::memcpy(&magic, data, 4);
    if (magic != kXudpMagic) return false;
    std::memcpy(&out.sequence, data + 4, 4);
    std::memcpy(&out.frame_size, data + 8, 2);
    out.flags = data[10];
    out.quality = data[11];
    return true;
}

} // namespace

// ---------------- XUdpFragmentAssembler ----------------

XUdpFragmentAssembler::XUdpFragmentAssembler(double timeout_sec)
    : timeout_sec_(timeout_sec) {}

void XUdpFragmentAssembler::reset(bool mark_dropped) {
    if (mark_dropped && !chunks_.empty()) {
        ++drops_;
    }
    chunks_.clear();
    total_size_ = 0;
    total_frags_ = 0;
    started_at_ = 0.0;
    buffered_bytes_ = 0;
}

bool XUdpFragmentAssembler::try_reassemble(const uint8_t* data, size_t len, double now_sec,
                                           std::vector<uint8_t>& out_jpeg, bool& out_is_fragment) {
    out_is_fragment = false;
    if (!data || len < 8) {
        return false;
    }

    uint32_t total_size = 0;
    uint16_t frag_idx = 0;
    uint16_t total_frags = 0;
    std::memcpy(&total_size, data, 4);
    std::memcpy(&frag_idx, data + 4, 2);
    std::memcpy(&total_frags, data + 6, 2);

    if (!(total_size > 65000u && total_size < 10000000u &&
          total_frags > 1u && total_frags <= 1000u &&
          frag_idx < total_frags &&
          static_cast<uint64_t>(total_size) <= static_cast<uint64_t>(total_frags) * 65535ull)) {
        return false;
    }

    out_is_fragment = true;

    if (!chunks_.empty() && (now_sec - started_at_ > timeout_sec_)) {
        reset(true);
    }

    if (!chunks_.empty() &&
        (total_size_ != total_size || total_frags_ != total_frags || chunks_.count(frag_idx) > 0)) {
        reset(true);
    }

    const size_t payload_len = len - 8;
    if (payload_len == 0 || payload_len > total_size) {
        ++drops_;
        return false;
    }

    if (chunks_.empty()) {
        total_size_ = total_size;
        total_frags_ = total_frags;
        started_at_ = now_sec;
        buffered_bytes_ = 0;
    }

    if (buffered_bytes_ + payload_len > total_size) {
        reset(true);
        return false;
    }

    chunks_[frag_idx].assign(data + 8, data + len);
    buffered_bytes_ += payload_len;

    if (chunks_.size() == total_frags_) {
        out_jpeg.clear();
        out_jpeg.reserve(total_size_);
        for (uint16_t i = 0; i < total_frags_; ++i) {
            const auto& c = chunks_[i];
            out_jpeg.insert(out_jpeg.end(), c.begin(), c.end());
        }
        const uint32_t expected = total_size_;
        reset(false);
        if (out_jpeg.size() == expected && out_jpeg.size() >= 2 &&
            out_jpeg[0] == 0xFF && out_jpeg[1] == 0xD8) {
            return true;
        }
        ++drops_;
        out_jpeg.clear();
        return false;
    }
    return false;
}

// ---------------- TurboJpegDecoder ----------------

TurboJpegDecoder::TurboJpegDecoder() = default;

TurboJpegDecoder::~TurboJpegDecoder() {
    close();
}

bool TurboJpegDecoder::init() {
    std::lock_guard<std::mutex> lk(mutex_);
    if (handle_) return true;

    std::vector<std::string> candidates;
    char exe_buf[MAX_PATH] = {};
    DWORD exe_len = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
    if (exe_len > 0 && exe_len < MAX_PATH) {
        std::string exe_dir(exe_buf, exe_len);
        size_t slash = exe_dir.find_last_of("\\/");
        if (slash != std::string::npos) {
            candidates.push_back(exe_dir.substr(0, slash + 1) + "turbojpeg.dll");
        }
    }
    candidates.push_back("turbojpeg.dll");
    candidates.push_back("..\\..\\..\\turbojpeg.dll");
    candidates.push_back("C:\\libjpeg-turbo64\\bin\\turbojpeg.dll");
    candidates.push_back("C:\\Program Files\\obs-studio\\bin\\64bit\\turbojpeg.dll");

    HMODULE mod = nullptr;
    std::string loaded_path;
    for (const auto& path : candidates) {
        mod = LoadLibraryA(path.c_str());
        if (mod) {
            loaded_path = path;
            break;
        }
    }
    if (!mod) {
        backend_name_ = "turbojpeg.dll NOT FOUND";
        return false;
    }

    auto init_fn = reinterpret_cast<fn_tjInitDecompress>(GetProcAddress(mod, "tjInitDecompress"));
    void* hdr_fn = reinterpret_cast<void*>(GetProcAddress(mod, "tjDecompressHeader3"));
    void* dec_fn = reinterpret_cast<void*>(GetProcAddress(mod, "tjDecompress2"));
    void* dst_fn = reinterpret_cast<void*>(GetProcAddress(mod, "tjDestroy"));
    if (!init_fn || !hdr_fn || !dec_fn || !dst_fn) {
        FreeLibrary(mod);
        backend_name_ = "turbojpeg.dll invalid";
        return false;
    }

    void* h = init_fn();
    if (!h) {
        FreeLibrary(mod);
        backend_name_ = "tjInitDecompress failed";
        return false;
    }

    dll_ = mod;
    handle_ = h;
    fn_header_ = hdr_fn;
    fn_decomp_ = dec_fn;
    fn_destroy_ = dst_fn;
    backend_name_ = std::string("TurboJPEG (") + loaded_path + ")";
    return true;
}

void TurboJpegDecoder::close() {
    std::lock_guard<std::mutex> lk(mutex_);
    if (handle_ && fn_destroy_) {
        reinterpret_cast<fn_tjDestroy>(fn_destroy_)(handle_);
        handle_ = nullptr;
    }
    fn_header_ = nullptr;
    fn_decomp_ = nullptr;
    fn_destroy_ = nullptr;
    if (dll_) {
        FreeLibrary(static_cast<HMODULE>(dll_));
        dll_ = nullptr;
    }
}

bool TurboJpegDecoder::decode_bgr(const uint8_t* jpeg_data, size_t jpeg_len,
                                  int& out_w, int& out_h, std::vector<uint8_t>& out_bgr) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (!handle_ || !fn_header_ || !fn_decomp_ || !jpeg_data || jpeg_len < 16) return false;

    auto header_fn = reinterpret_cast<fn_tjDecompressHeader3>(fn_header_);
    auto decomp_fn = reinterpret_cast<fn_tjDecompress2>(fn_decomp_);

    int w = 0, h = 0, subsamp = 0, colorspace = 0;
    if (header_fn(handle_, jpeg_data, static_cast<unsigned long>(jpeg_len),
                  &w, &h, &subsamp, &colorspace) != 0) {
        return false;
    }
    if (w <= 0 || h <= 0 || w > 3840 || h > 2160 ||
        static_cast<uint64_t>(w) * static_cast<uint64_t>(h) > 3840ull * 2160ull) {
        return false;
    }

    try {
        out_bgr.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 3u);
    } catch (const std::bad_alloc&) {
        return false;
    }
    if (decomp_fn(handle_, jpeg_data, static_cast<unsigned long>(jpeg_len),
                  out_bgr.data(), w, 0, h, kTJPF_BGR, 0) != 0) {
        return false;
    }
    out_w = w;
    out_h = h;
    return true;
}

// ---------------- XUdpReceiver ----------------

XUdpReceiver::XUdpReceiver() {
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

XUdpReceiver::~XUdpReceiver() {
    stop();
    WSACleanup();
}

bool XUdpReceiver::start(const std::string& ip, int port) {
    stop();

    decoder_.init();

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        return false;
    }

    int rcvbuf = 8 * 1024 * 1024;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&rcvbuf), sizeof(rcvbuf));

    DWORD timeout_ms = 200;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    // Disable WSAECONNRESET on UDP
    DWORD bytes_ret = 0;
    BOOL new_behavior = FALSE;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &new_behavior, sizeof(new_behavior),
             nullptr, 0, &bytes_ret, nullptr, nullptr);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    std::string bind_ip = ip.empty() ? "0.0.0.0" : ip;
    if (inet_pton(AF_INET, bind_ip.c_str(), &addr.sin_addr) != 1) {
        bind_ip = "0.0.0.0";
        addr.sin_addr.s_addr = INADDR_ANY;
    }

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        // Fallback to 0.0.0.0
        bind_ip = "0.0.0.0";
        addr.sin_addr.s_addr = INADDR_ANY;
        if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
            closesocket(s);
            return false;
        }
    }

    // Non-blocking socket for zero-backlog drain loop (always keep latest frame only!)
    u_long non_blocking = 1;
    ioctlsocket(s, FIONBIO, &non_blocking);

    sock_ = static_cast<uintptr_t>(s);
    running_.store(true);
    connected_.store(true);
    assembler_.reset(false);

    packets_received_.store(0);
    drained_drops_.store(0);
    reassembly_drops_.store(0);
    queue_drops_.store(0);
    decode_errors_.store(0);
    rx_fps_.store(0.0);
    last_decode_ms_.store(0.0);
    last_frame_age_ms_.store(0.0);
    loss_rate_.store(0.0);
    frames_lost_.store(0);
    sender_quality_.store(0);
    suggested_quality_.store(0);
    last_packet_time_.store(0.0);

    {
        std::lock_guard<std::mutex> lk(stats_mutex_);
        decoder_ready_ = decoder_.is_ready();
        decoder_backend_ = decoder_.backend_name();
        bound_endpoint_ = bind_ip + ":" + std::to_string(port);
    }

    recv_thread_ = std::thread(&XUdpReceiver::recv_loop, this);
    decode_thread_ = std::thread(&XUdpReceiver::decode_loop, this);
    return true;
}

void XUdpReceiver::stop() {
    running_.store(false);
    connected_.store(false);

    raw_cv_.notify_all();
    frame_cv_.notify_all();

    // Join worker threads BEFORE closing socket (2 ms select timeout keeps shutdown snappy)
    if (recv_thread_.joinable()) recv_thread_.join();
    if (decode_thread_.joinable()) decode_thread_.join();

    if (sock_ != ~static_cast<uintptr_t>(0)) {
        closesocket(static_cast<SOCKET>(sock_));
        sock_ = ~static_cast<uintptr_t>(0);
    }
}

void XUdpReceiver::submit_raw_jpeg(std::vector<uint8_t>&& jpeg, double recv_ts) {
    if (jpeg.size() < 100 || jpeg.size() > 10u * 1024u * 1024u) return;
    {
        std::lock_guard<std::mutex> lk(raw_mutex_);
        if (has_pending_raw_) {
            queue_drops_.fetch_add(1, std::memory_order_relaxed);
        }
        pending_raw_ = std::move(jpeg);
        pending_raw_ts_ = recv_ts;
        has_pending_raw_ = true;
    }
    raw_cv_.notify_one();
}

void XUdpReceiver::recv_loop() {
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    std::vector<uint8_t> buf(65536);
    std::vector<uint8_t> assembled;
    std::vector<uint8_t> mjpeg_stream;
    std::vector<uint8_t> latest_batch_jpeg;

    // Protocol v1: sequence tracking & adaptive quality (all local to this thread)
    uint32_t last_xudp_seq = 0;
    bool first_xudp_packet = true;
    uint32_t window_expected = 0;
    uint32_t window_received = 0;
    double window_start_t = now_seconds();
    double low_loss_start_t = 0.0;
    uint8_t cur_suggested_quality = 80;
    double last_quality_send_t = 0.0;
    sockaddr_in sender_addr{};
    bool have_sender = false;
    double sender_claim_t = 0.0;

    while (running_.load(std::memory_order_relaxed)) {
        SOCKET s = static_cast<SOCKET>(sock_);
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(s, &rfds);
        timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 2000; // 2ms wait so stop() is snappy and CPU stays near 0% when idle
        int ready = select(0, &rfds, nullptr, nullptr, &tv);
        if (ready <= 0) continue;

        // Non-blocking drain ALL datagrams queued in the kernel socket buffer
        // so we NEVER fall behind by 100-300ms of stale FIFO frames!
        latest_batch_jpeg.clear();
        double latest_ts = 0.0;
        int frames_in_batch = 0;

        for (int drain_iter = 0; drain_iter < 128; ++drain_iter) {
            sockaddr_in from_addr{};
            int from_len = sizeof(from_addr);
            int n = recvfrom(s, reinterpret_cast<char*>(buf.data()),
                             static_cast<int>(buf.size()), 0,
                             reinterpret_cast<sockaddr*>(&from_addr), &from_len);
            if (n <= 0) break;

            const double t_now = now_seconds();
            // Ahead of the counters, so a flood from another host cannot keep the link
            // looking alive while the real sender is gone.
            if (!xudp_source_accepted(have_sender, sender_addr.sin_addr.s_addr,
                                      from_addr.sin_addr.s_addr, t_now - sender_claim_t,
                                      kSenderClaimIdleSec)) {
                continue;
            }
            packets_received_.fetch_add(1, std::memory_order_relaxed);
            last_packet_time_.store(t_now, std::memory_order_relaxed);

            // --- Protocol v1: XUDP header detection (magic 0x58554450) ---
            XUdpProtocolHeader xhdr;
            if (n >= static_cast<int>(kXudpHeaderSize + 100) &&
                parse_xudp_header(buf.data(), static_cast<size_t>(n), xhdr)) {

                const uint8_t* jpeg_ptr = buf.data() + kXudpHeaderSize;
                const size_t jpeg_len = static_cast<size_t>(n) - kXudpHeaderSize;

                // Sequence tracking
                if (!first_xudp_packet) {
                    if (xhdr.sequence > last_xudp_seq) {
                        uint32_t gap = xhdr.sequence - last_xudp_seq;
                        window_expected += gap;
                        window_received += 1;
                        if (gap > 1) {
                            frames_lost_.fetch_add(gap - 1, std::memory_order_relaxed);
                        }
                    } else {
                        window_expected += 1;
                        window_received += 1;
                    }
                } else {
                    first_xudp_packet = false;
                    window_expected = 1;
                    window_received = 1;
                }
                last_xudp_seq = xhdr.sequence;
                sender_quality_.store(xhdr.quality, std::memory_order_relaxed);
                sender_addr = from_addr;
                have_sender = true;
                sender_claim_t = t_now;

                if (jpeg_ptr[0] == 0xFF && jpeg_ptr[1] == 0xD8) {
                    if (frames_in_batch > 0) drained_drops_.fetch_add(1, std::memory_order_relaxed);
                    latest_batch_jpeg.assign(jpeg_ptr, jpeg_ptr + jpeg_len);
                    latest_ts = t_now;
                    ++frames_in_batch;
                    mjpeg_stream.clear();
                }
                continue;
            }

            // --- Legacy: fragment reassembly ---
            bool is_frag = false;
            if (assembler_.try_reassemble(buf.data(), static_cast<size_t>(n), t_now, assembled, is_frag)) {
                if (frames_in_batch > 0) drained_drops_.fetch_add(1, std::memory_order_relaxed);
                latest_batch_jpeg.swap(assembled);
                latest_ts = t_now;
                ++frames_in_batch;
                mjpeg_stream.clear();
                continue;
            }
            if (is_frag) {
                reassembly_drops_.store(assembler_.drops(), std::memory_order_relaxed);
                continue;
            }

            // Fast path: complete single-packet JPEG (starts with FF D8, ends with FF D9)
            if (n >= 100 && buf[0] == 0xFF && buf[1] == 0xD8 &&
                buf[n - 2] == 0xFF && buf[n - 1] == 0xD9) {
                if (frames_in_batch > 0) drained_drops_.fetch_add(1, std::memory_order_relaxed);
                latest_batch_jpeg.assign(buf.begin(), buf.begin() + n);
                latest_ts = t_now;
                ++frames_in_batch;
                mjpeg_stream.clear();
                continue;
            }

            // Fallback: chunked MJPEG stream (matches OBS_UDP.py lines 671-714)
            if (mjpeg_stream.size() + static_cast<size_t>(n) > 2u * 1024u * 1024u) {
                mjpeg_stream.clear();
            }
            mjpeg_stream.insert(mjpeg_stream.end(), buf.begin(), buf.begin() + n);
            for (int f = 0; f < 4; ++f) {
                auto soi = std::search(mjpeg_stream.begin(), mjpeg_stream.end(),
                                       reinterpret_cast<const uint8_t*>("\xFF\xD8"),
                                       reinterpret_cast<const uint8_t*>("\xFF\xD8") + 2);
                if (soi == mjpeg_stream.end()) {
                    if (mjpeg_stream.size() > 2048) mjpeg_stream.clear();
                    break;
                }
                if (soi != mjpeg_stream.begin()) {
                    mjpeg_stream.erase(mjpeg_stream.begin(), soi);
                }
                if (mjpeg_stream.size() < 4) break;
                auto eoi = std::search(mjpeg_stream.begin() + 2, mjpeg_stream.end(),
                                       reinterpret_cast<const uint8_t*>("\xFF\xD9"),
                                       reinterpret_cast<const uint8_t*>("\xFF\xD9") + 2);
                if (eoi == mjpeg_stream.end()) break;
                size_t frame_len = static_cast<size_t>((eoi - mjpeg_stream.begin()) + 2);
                if (frame_len >= 100) {
                    if (frames_in_batch > 0) drained_drops_.fetch_add(1, std::memory_order_relaxed);
                    latest_batch_jpeg.assign(mjpeg_stream.begin(), mjpeg_stream.begin() + frame_len);
                    latest_ts = t_now;
                    ++frames_in_batch;
                }
                mjpeg_stream.erase(mjpeg_stream.begin(), mjpeg_stream.begin() + frame_len);
            }
        }

        if (!latest_batch_jpeg.empty()) {
            submit_raw_jpeg(std::move(latest_batch_jpeg), latest_ts);
        }

        // --- Protocol v1: loss rate & adaptive quality (runs each select wake) ---
        const double t_check = now_seconds();
        if (t_check - window_start_t >= 2.0 && window_expected > 0) {
            double rate = 1.0 - static_cast<double>(window_received) / static_cast<double>(window_expected);
            if (rate < 0.0) rate = 0.0;
            loss_rate_.store(rate, std::memory_order_relaxed);

            uint8_t sq = sender_quality_.load(std::memory_order_relaxed);
            if (sq == 0) sq = 80;
            if (rate > 0.05) {
                cur_suggested_quality = static_cast<uint8_t>(std::max(10, static_cast<int>(sq) - 10));
                low_loss_start_t = 0.0;
            } else if (rate < 0.01) {
                if (low_loss_start_t <= 0.0) low_loss_start_t = t_check;
                else if (t_check - low_loss_start_t >= 5.0)
                    cur_suggested_quality = static_cast<uint8_t>(std::min(100, static_cast<int>(sq) + 5));
            } else {
                low_loss_start_t = 0.0;
            }
            suggested_quality_.store(cur_suggested_quality, std::memory_order_relaxed);
            window_expected = 0;
            window_received = 0;
            window_start_t = t_check;
        }

        // Send quality suggestion reply to sender (1 Hz)
        if (have_sender && t_check - last_quality_send_t >= 1.0) {
            uint8_t reply[6];
            uint32_t magic = kXudpMagic;
            std::memcpy(reply, &magic, 4);
            reply[4] = kXudpCmdQualitySuggest;
            reply[5] = cur_suggested_quality;
            sendto(s, reinterpret_cast<const char*>(reply), 6, 0,
                   reinterpret_cast<const sockaddr*>(&sender_addr), sizeof(sender_addr));
            last_quality_send_t = t_check;
        }
    }
    timeEndPeriod(1);
}

void XUdpReceiver::decode_loop() {
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    std::vector<uint8_t> jpeg;
    std::vector<uint8_t> bgr_scratch;
    int fps_count = 0;
    double fps_t0 = now_seconds();

    while (running_.load(std::memory_order_relaxed)) {
        double recv_ts = 0.0;
        {
            std::unique_lock<std::mutex> lk(raw_mutex_);
            raw_cv_.wait_for(lk, std::chrono::milliseconds(50), [&] {
                return has_pending_raw_ || !running_.load(std::memory_order_relaxed);
            });
            if (!running_.load(std::memory_order_relaxed)) break;
            if (!has_pending_raw_) continue;
            jpeg.swap(pending_raw_);
            recv_ts = pending_raw_ts_;
            has_pending_raw_ = false;
        }

        const double t0 = now_seconds();
        int w = 0, h = 0;
        bool ok = decoder_.decode_bgr(jpeg.data(), jpeg.size(), w, h, bgr_scratch);
        const double t_done = now_seconds();
        const double dec_ms = (t_done - t0) * 1000.0;

        if (!ok) {
            decode_errors_.fetch_add(1, std::memory_order_relaxed);
            continue;
        }

        last_decode_ms_.store(dec_ms, std::memory_order_relaxed);
        last_frame_age_ms_.store((t_done - recv_ts) * 1000.0, std::memory_order_relaxed);

        {
            std::lock_guard<std::mutex> flk(frame_mutex_);
            latest_frame_.width = w;
            latest_frame_.height = h;
            latest_frame_.recv_ts_sec = recv_ts;
            latest_frame_.seq += 1;
            latest_frame_.bgr.swap(bgr_scratch);
        }
        frame_cv_.notify_all();

        ++fps_count;
        if (t_done - fps_t0 >= 0.5) {
            rx_fps_.store(static_cast<double>(fps_count) / (t_done - fps_t0), std::memory_order_relaxed);
            fps_count = 0;
            fps_t0 = t_done;
        }
    }
    timeEndPeriod(1);
}

bool XUdpReceiver::wait_next_frame(uint64_t last_seq, int wait_ms, BgrFrame& out_frame) {
    std::unique_lock<std::mutex> lk(frame_mutex_);
    frame_cv_.wait_for(lk, std::chrono::milliseconds(wait_ms), [&] {
        return latest_frame_.seq != last_seq || !running_.load(std::memory_order_relaxed);
    });
    if (latest_frame_.seq == last_seq || latest_frame_.bgr.empty()) {
        return false;
    }
    out_frame = latest_frame_;
    return true;
}

XUdpStats XUdpReceiver::stats() const {
    XUdpStats s;
    s.connected = connected_.load(std::memory_order_relaxed);
    s.rx_fps = rx_fps_.load(std::memory_order_relaxed);
    s.decode_ms = last_decode_ms_.load(std::memory_order_relaxed);
    s.frame_age_ms = last_frame_age_ms_.load(std::memory_order_relaxed);
    s.packets_received = packets_received_.load(std::memory_order_relaxed);
    s.drained_drops = drained_drops_.load(std::memory_order_relaxed);
    s.reassembly_drops = reassembly_drops_.load(std::memory_order_relaxed);
    s.queue_drops = queue_drops_.load(std::memory_order_relaxed);
    s.decode_errors = decode_errors_.load(std::memory_order_relaxed);
    s.loss_rate = loss_rate_.load(std::memory_order_relaxed);
    s.frames_lost = frames_lost_.load(std::memory_order_relaxed);
    s.sender_quality = sender_quality_.load(std::memory_order_relaxed);
    s.suggested_quality = suggested_quality_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(stats_mutex_);
        s.decoder_ready = decoder_ready_;
        s.decoder_backend = decoder_backend_;
        s.bound_endpoint = bound_endpoint_;
    }

    // Connection state derived from packet timing
    bool running = connected_.load(std::memory_order_relaxed);
    double last_pkt = last_packet_time_.load(std::memory_order_relaxed);
    if (!running) {
        s.connection_state = "disconnected";
    } else if (last_pkt <= 0.0) {
        s.connection_state = "connecting";
    } else if ((now_seconds() - last_pkt) < 2.0) {
        s.connection_state = "connected";
    } else {
        s.connection_state = "timeout";
    }
    return s;
}

} // namespace mousebot
