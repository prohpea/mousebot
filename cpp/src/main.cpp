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
    // Windows 10 2004+ bo qua timeBeginPeriod khi cua so bi thu nho, keo
    // vong aim 1 kHz ve ~64 Hz ma khong bao loi; xin mien tru throttle do.
    PROCESS_POWER_THROTTLING_STATE pt{};
    pt.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    pt.ControlMask = PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    pt.StateMask = 0; // 0 = luon ton trong yeu cau timer
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof(pt));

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
