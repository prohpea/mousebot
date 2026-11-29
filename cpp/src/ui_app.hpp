#pragma once

#include "config.hpp"
#include "tracker_engine.hpp"
#include "web_server.hpp"

namespace mousebot {

// Runs the CapkfaPlus-style borderless Win32 + DirectX 11 + Dear ImGui Dashboard/Preview UI.
int run_ui_app(ConfigStore& config_store, TrackerEngine& engine, LocalWebServer& web_server);

} // namespace mousebot
