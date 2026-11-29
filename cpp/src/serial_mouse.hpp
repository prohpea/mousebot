#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace mousebot {

class SerialMouse {
public:
    SerialMouse();
    ~SerialMouse();

    SerialMouse(const SerialMouse&) = delete;
    SerialMouse& operator=(const SerialMouse&) = delete;

    // Enumerate supported MAKCU / CH343 / CH340 / CH347 / CP2102 COM ports
    static std::vector<std::pair<std::string, std::string>> find_com_ports();

    // Connect to specific port (e.g. "COM3") or auto-detect if empty/"Auto"
    bool connect(const std::string& port_or_auto = "Auto");
    void disconnect();

    bool is_connected() const { return connected_.load(std::memory_order_relaxed); }
    std::string connected_port() const;
    int connected_baud() const { return baud_.load(std::memory_order_relaxed); }
    std::string last_error() const;

    // Mouse actions (km.move / km.left / km.right / hardware Bezier / button lock)
    void set_use_sendinput_fallback(bool enabled) { use_sendinput_.store(enabled, std::memory_order_relaxed); }
    bool is_sendinput_fallback() const { return use_sendinput_.load(std::memory_order_relaxed); }

    void move(int dx, int dy);
    void move_bezier(int dx, int dy, int segments, int ctrl_x, int ctrl_y);
    void left(bool down);
    void right(bool down);
    void lock_button(int idx, bool locked);
    void unlock_all_buttons();
    bool switch_to_4m();

    // Hardware button state from km.buttons(1) stream (0=L, 1=R, 2=M, 3=S4, 4=S5)
    bool is_button_pressed(int idx) const;
    uint64_t button_press_seq(int idx) const;

private:
    void listener_loop();
    bool connect_locked(const std::string& port_or_auto);
    void disconnect_locked();
    bool write_raw(const void* data, size_t len);
    bool probe_km_version(void* handle);
    static bool is_valid_com_port(const std::string& port);
    static void* open_com_handle(const std::string& port_name, int baud, int read_timeout_ms);

    void* handle_ = nullptr;         // HANDLE opened with FILE_FLAG_OVERLAPPED
    void* read_event_ = nullptr;     // Manual-reset OVERLAPPED event for listener_loop
    void* write_event_ = nullptr;    // Manual-reset OVERLAPPED event for write_raw
    mutable std::mutex lifecycle_mutex_;
    mutable std::mutex write_mutex_; // Protects concurrent writes ONLY (never blocks on reads!)
    mutable std::mutex lock_mutex_;
    mutable std::mutex info_mutex_;
    std::atomic<bool> connected_{false};
    std::atomic<bool> stop_listener_{false};
    std::atomic<bool> use_sendinput_{false};
    std::atomic<int> baud_{0};
    std::array<bool, 5> locked_buttons_{false, false, false, false, false};
    std::string port_name_;
    std::string last_error_;

    std::thread listener_thread_;
    std::array<std::atomic<bool>, 5> btn_states_{};
    std::array<std::atomic<uint64_t>, 5> btn_press_seq_{};
    uint8_t last_mask_ = 0;
};

} // namespace mousebot
