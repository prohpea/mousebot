#include "serial_mouse.hpp"

#include <windows.h>
#include <setupapi.h>
#include <devguid.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace mousebot {

namespace {

struct SupportedDev {
    const char* vid_pid;
    const char* name;
};

constexpr SupportedDev kSupportedDevices[] = {
    {"VID_1A86&PID_55D3", "MAKCU"},
    {"VID_1A86&PID_5523", "CH343"},
    {"VID_1A86&PID_7523", "CH340"},
    {"VID_1A86&PID_5740", "CH347"},
    {"VID_10C4&PID_EA60", "CP2102"},
};

constexpr int kBaudRates[] = {4000000, 2000000, 115200};
constexpr uint8_t kBaudChangeCmd[] = {0xDE, 0xAD, 0x05, 0x00, 0xA5, 0x00, 0x09, 0x3D, 0x00};

std::string to_upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

SerialMouse::SerialMouse() {
    for (auto& b : btn_states_) b.store(false);
    for (auto& s : btn_press_seq_) s.store(0);
}

SerialMouse::~SerialMouse() {
    disconnect();
}

std::vector<std::pair<std::string, std::string>> SerialMouse::find_com_ports() {
    std::vector<std::pair<std::string, std::string>> found;

    HDEVINFO hdev = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
    if (hdev == INVALID_HANDLE_VALUE) {
        return found;
    }

    SP_DEVINFO_DATA dev_info{};
    dev_info.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(hdev, i, &dev_info); ++i) {
        char friendly[256] = {};
        char hwid[512] = {};
        SetupDiGetDeviceRegistryPropertyA(hdev, &dev_info, SPDRP_FRIENDLYNAME, nullptr,
                                          reinterpret_cast<PBYTE>(friendly), sizeof(friendly) - 1, nullptr);
        SetupDiGetDeviceRegistryPropertyA(hdev, &dev_info, SPDRP_HARDWAREID, nullptr,
                                          reinterpret_cast<PBYTE>(hwid), sizeof(hwid) - 1, nullptr);

        std::string f_up = to_upper(friendly);
        std::string h_up = to_upper(hwid);

        // Extract "(COMx)" from friendly name
        size_t lp = f_up.find("(COM");
        if (lp == std::string::npos) continue;
        size_t rp = f_up.find(')', lp);
        if (rp == std::string::npos) continue;
        std::string com_name = f_up.substr(lp + 1, rp - lp - 1);

        for (const auto& sd : kSupportedDevices) {
            if (h_up.find(sd.vid_pid) != std::string::npos ||
                f_up.find(sd.name) != std::string::npos) {
                found.emplace_back(com_name, sd.name);
                break;
            }
        }
    }

    SetupDiDestroyDeviceInfoList(hdev);
    return found;
}

bool SerialMouse::is_valid_com_port(const std::string& port) {
    if (port.size() < 4 || port.size() > 6) return false;
    std::string up = to_upper(port);
    if (up.rfind("COM", 0) != 0) return false;
    for (size_t i = 3; i < up.size(); ++i) {
        if (up[i] < '0' || up[i] > '9') return false;
    }
    return true;
}

void* SerialMouse::open_com_handle(const std::string& port_name, int baud, int read_timeout_ms) {
    if (!is_valid_com_port(port_name)) {
        return nullptr;
    }
    std::string full = "\\\\.\\" + to_upper(port_name);
    // CRITICAL: FILE_FLAG_OVERLAPPED enables true full-duplex Win32 serial I/O so
    // background ReadFile() NEVER blocks 1 kHz WriteFile("km.move(...)") in the kernel!
    HANDLE h = CreateFileA(full.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return nullptr;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb)) {
        CloseHandle(h);
        return nullptr;
    }
    dcb.BaudRate = static_cast<DWORD>(baud);
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity = NOPARITY;
    dcb.fBinary = TRUE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(h, &dcb)) {
        CloseHandle(h);
        return nullptr;
    }

    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout = static_cast<DWORD>(read_timeout_ms);
    to.ReadTotalTimeoutConstant = static_cast<DWORD>(read_timeout_ms);
    to.ReadTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant = 50;
    to.WriteTotalTimeoutMultiplier = 0;
    SetCommTimeouts(h, &to);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return h;
}

bool SerialMouse::probe_km_version(void* handle) {
    HANDLE h = static_cast<HANDLE>(handle);
    PurgeComm(h, PURGE_RXCLEAR);

    HANDLE ev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    if (!ev) return false;

    const char* cmd = "km.version()\r";
    OVERLAPPED ov{};
    ov.hEvent = ev;
    DWORD written = 0;
    if (!WriteFile(h, cmd, static_cast<DWORD>(std::strlen(cmd)), &written, &ov)) {
        if (GetLastError() != ERROR_IO_PENDING ||
            WaitForSingleObject(ev, 100) != WAIT_OBJECT_0 ||
            !GetOverlappedResult(h, &ov, &written, FALSE)) {
            CloseHandle(ev);
            return false;
        }
    }

    Sleep(80);
    char buf[256] = {};
    std::string resp;
    for (int attempt = 0; attempt < 6; ++attempt) {
        ResetEvent(ev);
        OVERLAPPED rov{};
        rov.hEvent = ev;
        DWORD nread = 0;
        BOOL ok = ReadFile(h, buf, sizeof(buf) - 1, &nread, &rov);
        if (!ok && GetLastError() == ERROR_IO_PENDING) {
            if (WaitForSingleObject(ev, 50) == WAIT_OBJECT_0) {
                ok = GetOverlappedResult(h, &rov, &nread, FALSE);
            } else {
                CancelIoEx(h, &rov);
                GetOverlappedResult(h, &rov, &nread, TRUE);
            }
        }
        if (ok && nread > 0) {
            resp.append(buf, nread);
            if (resp.find("MAKCU") != std::string::npos || resp.find("km.") != std::string::npos) {
                CloseHandle(ev);
                return true;
            }
        }
        Sleep(20);
    }
    CloseHandle(ev);
    return false;
}

bool SerialMouse::connect(const std::string& port_or_auto) {
    std::lock_guard<std::mutex> lk(lifecycle_mutex_);
    return connect_locked(port_or_auto);
}

bool SerialMouse::connect_locked(const std::string& port_or_auto) {
    disconnect_locked();

    std::vector<std::pair<std::string, std::string>> candidates;
    std::string sel = port_or_auto;
    if (!sel.empty() && to_upper(sel) != "AUTO") {
        if (!is_valid_com_port(sel)) {
            std::lock_guard<std::mutex> lk(info_mutex_);
            last_error_ = "Invalid COM port name (expected Auto or COMx).";
            return false;
        }
        candidates.emplace_back(to_upper(sel), "MANUAL");
    } else {
        candidates = find_com_ports();
        if (candidates.empty()) {
            std::lock_guard<std::mutex> lk(info_mutex_);
            last_error_ = "No supported serial devices (MAKCU/CH34x/CP2102) found.";
            return false;
        }
    }

    for (const auto& [port, dev_name] : candidates) {
        for (int baud : kBaudRates) {
            void* h = open_com_handle(port, baud, 20);
            if (!h) continue;

            if (dev_name == "MAKCU" || dev_name == "MANUAL") {
                if (!probe_km_version(h)) {
                    CloseHandle(static_cast<HANDLE>(h));
                    Sleep(50);
                    continue;
                }
            }

            HANDLE r_ev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
            HANDLE w_ev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
            if (!r_ev || !w_ev) {
                if (r_ev) CloseHandle(r_ev);
                if (w_ev) CloseHandle(w_ev);
                CloseHandle(static_cast<HANDLE>(h));
                continue;
            }

            {
                std::lock_guard<std::mutex> lk(write_mutex_);
                handle_ = h;
                read_event_ = r_ev;
                write_event_ = w_ev;
            }
            {
                std::lock_guard<std::mutex> lk(info_mutex_);
                port_name_ = port;
                last_error_.clear();
            }
            baud_.store(baud);
            connected_.store(true);
            stop_listener_.store(false);
            last_mask_ = 0;

            // Enable button stream reporting (via overlapped write_raw)
            const char* btn_cmd = "km.buttons(1)\r";
            write_raw(btn_cmd, std::strlen(btn_cmd));

            listener_thread_ = std::thread(&SerialMouse::listener_loop, this);
            return true;
        }
    }

    std::lock_guard<std::mutex> lk(info_mutex_);
    last_error_ = "Could not connect to serial mouse on any candidate port/baud.";
    return false;
}

void SerialMouse::disconnect() {
    std::lock_guard<std::mutex> lk(lifecycle_mutex_);
    disconnect_locked();
}

void SerialMouse::disconnect_locked() {
    stop_listener_.store(true);
    connected_.store(false);

    HANDLE h_cancel = nullptr;
    {
        std::lock_guard<std::mutex> lk(write_mutex_);
        h_cancel = static_cast<HANDLE>(handle_);
        if (h_cancel) {
            CancelIoEx(h_cancel, nullptr);
        }
    }

    if (listener_thread_.joinable()) {
        listener_thread_.join();
    }

    {
        std::lock_guard<std::mutex> lk(write_mutex_);
        if (handle_) {
            CloseHandle(static_cast<HANDLE>(handle_));
            handle_ = nullptr;
        }
        if (read_event_) {
            CloseHandle(static_cast<HANDLE>(read_event_));
            read_event_ = nullptr;
        }
        if (write_event_) {
            CloseHandle(static_cast<HANDLE>(write_event_));
            write_event_ = nullptr;
        }
    }
    {
        std::lock_guard<std::mutex> lk(lock_mutex_);
        locked_buttons_.fill(false);
    }

    for (auto& b : btn_states_) b.store(false);
    baud_.store(0);
}

void SerialMouse::listener_loop() {
    HANDLE h = static_cast<HANDLE>(handle_);
    HANDLE r_ev = static_cast<HANDLE>(read_event_);
    if (!h || !r_ev) return;

    uint8_t buf[32] = {};
    while (!stop_listener_.load(std::memory_order_relaxed) &&
           connected_.load(std::memory_order_relaxed)) {
        ResetEvent(r_ev);
        OVERLAPPED ov{};
        ov.hEvent = r_ev;
        DWORD nread = 0;

        BOOL ok = ReadFile(h, buf, sizeof(buf), &nread, &ov);
        if (!ok) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                DWORD w = WaitForSingleObject(r_ev, 50);
                if (w == WAIT_OBJECT_0) {
                    ok = GetOverlappedResult(h, &ov, &nread, FALSE);
                } else {
                    CancelIoEx(h, &ov);
                    GetOverlappedResult(h, &ov, &nread, TRUE);
                    continue;
                }
            } else {
                Sleep(5);
                continue;
            }
        }
        if (!ok || nread == 0) continue;

        for (DWORD idx = 0; idx < nread; ++idx) {
            uint8_t byte = buf[idx];
            if (byte == 0x0A || byte == 0x0D || byte > 31) continue;

            uint8_t changed = last_mask_ ^ byte;
            if (changed) {
                for (int i = 0; i < 5; ++i) {
                    uint8_t m = static_cast<uint8_t>(1u << i);
                    if (changed & m) {
                        bool now_pressed = (byte & m) != 0;
                        bool was_pressed = btn_states_[i].exchange(now_pressed, std::memory_order_relaxed);
                        if (now_pressed && !was_pressed) {
                            btn_press_seq_[i].fetch_add(1, std::memory_order_relaxed);
                        }
                    }
                }
                last_mask_ = byte;
            }
        }
    }
}

bool SerialMouse::write_raw(const void* data, size_t len) {
    if (!connected_.load(std::memory_order_relaxed)) return false;
    std::lock_guard<std::mutex> lk(write_mutex_);
    if (!handle_ || !write_event_) return false;

    HANDLE h = static_cast<HANDLE>(handle_);
    HANDLE w_ev = static_cast<HANDLE>(write_event_);
    ResetEvent(w_ev);

    OVERLAPPED ov{};
    ov.hEvent = w_ev;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data, static_cast<DWORD>(len), &written, &ov);
    if (!ok) {
        if (GetLastError() == ERROR_IO_PENDING) {
            if (WaitForSingleObject(w_ev, 10) == WAIT_OBJECT_0) {
                ok = GetOverlappedResult(h, &ov, &written, FALSE);
            } else {
                CancelIoEx(h, &ov);
                GetOverlappedResult(h, &ov, &written, TRUE);
                return false;
            }
        }
    }
    return ok != 0;
}

void SerialMouse::move(int dx, int dy) {
    if (dx == 0 && dy == 0) return;
    if (!connected_.load(std::memory_order_relaxed)) {
        if (use_sendinput_.load(std::memory_order_relaxed)) {
            INPUT inp{};
            inp.type = INPUT_MOUSE;
            inp.mi.dx = dx;
            inp.mi.dy = dy;
            inp.mi.dwFlags = MOUSEEVENTF_MOVE;
            SendInput(1, &inp, sizeof(INPUT));
        }
        return;
    }
    char buf[48];
    int n = std::snprintf(buf, sizeof(buf), "km.move(%d,%d)\r", dx, dy);
    if (n > 0) write_raw(buf, static_cast<size_t>(n));
}

void SerialMouse::move_bezier(int dx, int dy, int segments, int ctrl_x, int ctrl_y) {
    if (dx == 0 && dy == 0) return;
    if (!connected_.load(std::memory_order_relaxed)) {
        move(dx, dy);
        return;
    }
    char buf[80];
    int n = std::snprintf(buf, sizeof(buf), "km.move(%d,%d,%d,%d,%d)\r", dx, dy, segments, ctrl_x, ctrl_y);
    if (n > 0) write_raw(buf, static_cast<size_t>(n));
}

void SerialMouse::left(bool down) {
    if (!connected_.load(std::memory_order_relaxed)) {
        if (use_sendinput_.load(std::memory_order_relaxed)) {
            INPUT inp{};
            inp.type = INPUT_MOUSE;
            inp.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
            SendInput(1, &inp, sizeof(INPUT));
        }
        return;
    }
    const char* cmd = down ? "km.left(1)\r" : "km.left(0)\r";
    write_raw(cmd, std::strlen(cmd));
}

void SerialMouse::right(bool down) {
    if (!connected_.load(std::memory_order_relaxed)) {
        if (use_sendinput_.load(std::memory_order_relaxed)) {
            INPUT inp{};
            inp.type = INPUT_MOUSE;
            inp.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
            SendInput(1, &inp, sizeof(INPUT));
        }
        return;
    }
    const char* cmd = down ? "km.right(1)\r" : "km.right(0)\r";
    write_raw(cmd, std::strlen(cmd));
}

void SerialMouse::lock_button(int idx, bool locked) {
    if (idx < 0 || idx >= 5) return;
    {
        std::lock_guard<std::mutex> lk(lock_mutex_);
        if (locked_buttons_[idx] == locked) return;
        locked_buttons_[idx] = locked;
    }
    static constexpr const char* kLockCmds[5] = {
        "lock_ml", "lock_mr", "lock_mm", "lock_ms1", "lock_ms2"
    };
    char buf[32];
    int n = std::snprintf(buf, sizeof(buf), "km.%s(%d)\r", kLockCmds[idx], locked ? 1 : 0);
    if (n > 0) write_raw(buf, static_cast<size_t>(n));
}

void SerialMouse::unlock_all_buttons() {
    for (int i = 0; i < 5; ++i) {
        lock_button(i, false);
    }
}

bool SerialMouse::switch_to_4m() {
    std::lock_guard<std::mutex> lk(lifecycle_mutex_);
    if (!connected_.load()) return false;
    if (baud_.load() == 4000000) return true;
    if (baud_.load() != 115200) return false;

    std::string port = connected_port();
    write_raw(kBaudChangeCmd, sizeof(kBaudChangeCmd));
    disconnect_locked();
    Sleep(150);
    return connect_locked(port);
}

bool SerialMouse::is_button_pressed(int idx) const {
    if (idx < 0 || idx >= 5) return false;
    return btn_states_[idx].load(std::memory_order_relaxed);
}

uint64_t SerialMouse::button_press_seq(int idx) const {
    if (idx < 0 || idx >= 5) return 0;
    return btn_press_seq_[idx].load(std::memory_order_relaxed);
}

std::string SerialMouse::connected_port() const {
    std::lock_guard<std::mutex> lk(info_mutex_);
    return port_name_;
}

std::string SerialMouse::last_error() const {
    std::lock_guard<std::mutex> lk(info_mutex_);
    return last_error_;
}

} // namespace mousebot
