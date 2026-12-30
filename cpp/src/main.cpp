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
    if (fs::exists("config.json")) return "config.json";
    if (fs::exists("../config.json")) return "../config.json";
    if (fs::exists("../../config.json")) return "../../config.json";
    if (fs::exists("../../../config.json")) return "../../../config.json";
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
