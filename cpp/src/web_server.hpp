#pragma once

#include "config.hpp"
#include "tracker_engine.hpp"

#include <nlohmann/json_fwd.hpp>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

namespace mousebot {

struct ApiResponse {
    int status_code = 200;
    std::string status_text = "200 OK";
    std::string content_type = "application/json";
    std::string body;
};

// Lightweight embedded HTTP server (WinSock2) serving the Obsidian Tactical HUD
// and REST JSON API on 127.0.0.1:8080. The API is unauthenticated, so binding it
// anywhere but loopback hands every setting to the whole LAN.
class LocalWebServer {
public:
    LocalWebServer(ConfigStore& config_store, TrackerEngine& engine);
    ~LocalWebServer();

    bool start(const std::string& host = "127.0.0.1", int port = 8080);
    void stop();

    bool is_running() const { return running_.load(std::memory_order_relaxed); }
    std::string url() const { return url_; }
    std::string lan_url() const { return lan_url_; }
    double last_config_update_sec() const { return last_config_update_sec_.load(std::memory_order_relaxed); }
    void notify_config_updated();

    // Public testable JSON builders & API dispatcher
    std::string build_state_json() const;
    std::string build_status_json() const { return build_state_json(); }
    ApiResponse dispatch_api(const std::string& method, const std::string& path, const std::string& body);

private:
    void accept_loop();
    void handle_client(uintptr_t client_sock);
    std::string build_config_json() const;
    nlohmann::json build_config_json_obj() const;
    bool apply_config_json(const std::string& body);

    ConfigStore& config_store_;
    TrackerEngine& engine_;

    std::atomic<bool> running_{false};
    std::atomic<double> last_config_update_sec_{0.0};
    std::atomic<int> active_clients_{0};
    uintptr_t listen_sock_ = ~static_cast<uintptr_t>(0);
    std::thread server_thread_;
    std::string url_ = "http://127.0.0.1:8080";
    std::string lan_url_ = "http://127.0.0.1:8080";
};

} // namespace mousebot
