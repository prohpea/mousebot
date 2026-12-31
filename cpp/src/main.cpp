#include "config.hpp"
#include "tracker_engine.hpp"
#include "ui_app.hpp"
#include "web_server.hpp"

#include <windows.h>

#include <filesystem>
#include <string>

namespace {

std::string resolve_config_path() {
    namespace fs = std::filesystem;
    const char* rel[] = {"config.json", "../config.json", "../../config.json",
                         "../../../config.json"};
    // Working directory first, so run.bat and any existing shortcut keep resolving exactly
    // as before.
    for (const char* r : rel) {
        if (fs::exists(r)) return r;
    }
    // Then beside the exe, which is where a copied-out build keeps its config. Both DLL
    // loaders already look there first (abcurves_engine.cpp:154, xudp_receiver.cpp:162);
    // config.json did not, so launching from a shortcut whose "start in" points elsewhere
    // found nothing and fell through to the built-in defaults without saying so.
    char exe_buf[MAX_PATH] = {};
    const DWORD exe_len = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
    if (exe_len > 0 && exe_len < MAX_PATH) {
        const fs::path exe_dir = fs::path(std::string(exe_buf, exe_len)).parent_path();
        std::error_code ec;
        for (const char* r : rel) {
            const fs::path p = exe_dir / r;
            if (fs::exists(p, ec)) return p.string();
        }
    }
    return "config.json";
}

} // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    mousebot::ConfigStore config_store;
    config_store.load(resolve_config_path());

    mousebot::TrackerEngine engine(config_store);
    engine.start();

    mousebot::LocalWebServer web_server(config_store, engine);
    // Loopback only: the HUD has no authentication, so anything on the LAN could
    // otherwise read /api/state and POST ~120 settings, enableaim included.
    web_server.start("127.0.0.1", 8080);

    int rc = mousebot::run_ui_app(config_store, engine, web_server);

    web_server.stop();
    engine.stop();
    return rc;
}
