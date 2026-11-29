#include "ui_app.hpp"

#include <d3d11.h>
#include <shellapi.h>
#include <tchar.h>
#include <windows.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <chrono>
#include <cstdio>
#include <cstring>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace mousebot {

namespace {

ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

double now_sec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

void create_render_target() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void cleanup_render_target() {
    if (g_mainRenderTargetView) {
        g_mainRenderTargetView->Release();
        g_mainRenderTargetView = nullptr;
    }
}

bool create_device_d3d(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel{};
    const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    HRESULT res = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
        &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED) {
        res = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
            &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    }
    if (FAILED(res)) return false;

    create_render_target();
    return true;
}

void cleanup_device_d3d() {
    cleanup_render_target();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

LRESULT WINAPI wnd_proc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
            cleanup_render_target();
            g_pSwapChain->ResizeBuffers(0, static_cast<UINT>(LOWORD(lParam)),
                                        static_cast<UINT>(HIWORD(lParam)),
                                        DXGI_FORMAT_UNKNOWN, 0);
            create_render_target();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void apply_capkfa_style() {
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 0.0f;
    st.WindowBorderSize = 1.0f;
    st.FrameRounding = 6.0f;
    st.ChildRounding = 0.0f;
    st.WindowPadding = ImVec2(0, 0);
    st.ItemSpacing = ImVec2(8, 8);
    st.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.055f, 0.063f, 1.00f); // #0E0E10
    st.Colors[ImGuiCol_Border] = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    st.Colors[ImGuiCol_Separator] = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    st.Colors[ImGuiCol_Text] = ImVec4(0.90f, 0.91f, 0.93f, 1.00f);
    st.Colors[ImGuiCol_TextDisabled] = ImVec4(0.48f, 0.50f, 0.54f, 1.00f);
}

void draw_status_dot(bool ok) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 center(p.x + 6.0f, p.y + 8.0f);
    ImU32 glow = ok ? IM_COL32(34, 197, 94, 55) : IM_COL32(239, 68, 68, 55);
    ImU32 core = ok ? IM_COL32(34, 197, 94, 255) : IM_COL32(239, 68, 68, 255);
    dl->AddCircleFilled(center, 6.0f, glow, 16);
    dl->AddCircleFilled(center, 3.2f, core, 16);
    ImGui::Dummy(ImVec2(16.0f, 16.0f));
}

void draw_keycap(const char* label, bool active, float width = 34.0f) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 sz(width, 26.0f);
    ImU32 bg = active ? IM_COL32(24, 78, 66, 255) : IM_COL32(18, 19, 22, 255);
    ImU32 border = active ? IM_COL32(45, 212, 191, 220) : IM_COL32(46, 48, 56, 255);
    ImU32 txt = active ? IM_COL32(240, 253, 250, 255) : IM_COL32(140, 144, 156, 255);

    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), bg, 6.0f);
    dl->AddRect(p, ImVec2(p.x + sz.x, p.y + sz.y), border, 6.0f, 0, 1.0f);
    ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(p.x + (sz.x - ts.x) * 0.5f, p.y + (sz.y - ts.y) * 0.5f), txt, label);
    ImGui::Dummy(sz);
}

void draw_badge(const char* text) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 ts = ImGui::CalcTextSize(text);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 sz(ts.x + 18.0f, 20.0f);
    dl->AddRectFilled(ImVec2(p.x, p.y - 2.0f), ImVec2(p.x + sz.x, p.y - 2.0f + sz.y),
                      IM_COL32(20, 58, 66, 255), 10.0f);
    dl->AddText(ImVec2(p.x + 9.0f, p.y + 1.0f), IM_COL32(56, 189, 208, 255), text);
    ImGui::Dummy(sz);
}

struct D3DPreviewTexture {
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    int width = 0;
    int height = 0;

    void release() {
        if (srv) { srv->Release(); srv = nullptr; }
        if (tex) { tex->Release(); tex = nullptr; }
        width = 0;
        height = 0;
    }

    void update(const PreviewFrameRgba& frame) {
        if (frame.width <= 0 || frame.height <= 0 || frame.rgba.empty()) return;
        if (!tex || width != frame.width || height != frame.height) {
            release();
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = static_cast<UINT>(frame.width);
            desc.Height = static_cast<UINT>(frame.height);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DYNAMIC;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

            if (FAILED(g_pd3dDevice->CreateTexture2D(&desc, nullptr, &tex))) return;
            if (FAILED(g_pd3dDevice->CreateShaderResourceView(tex, nullptr, &srv))) {
                release();
                return;
            }
            width = frame.width;
            height = frame.height;
        }

        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(g_pd3dDeviceContext->Map(tex, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            const size_t row_bytes = static_cast<size_t>(width) * 4;
            for (int y = 0; y < height; ++y) {
                std::memcpy(static_cast<uint8_t*>(mapped.pData) + y * mapped.RowPitch,
                            frame.rgba.data() + y * row_bytes, row_bytes);
            }
            g_pd3dDeviceContext->Unmap(tex, 0);
        }
    }
};

} // namespace

int run_ui_app(ConfigStore& config_store, TrackerEngine& engine, LocalWebServer& web_server) {
    WNDCLASSEXW wc{sizeof(wc), CS_CLASSDC, wnd_proc, 0L, 0L,
                   GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
                   L"MousebotCppWnd", nullptr};
    RegisterClassExW(&wc);

    // Exact CapkfaPlus borderless dark window dimensions (632x481)
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"MousebotCpp",
                              WS_POPUP | WS_VISIBLE, 180, 140, 632, 481,
                              nullptr, nullptr, wc.hInstance, nullptr);

    if (!create_device_d3d(hwnd)) {
        cleanup_device_d3d();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    apply_capkfa_style();

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    int active_tab = 0; // 0 = Dashboard, 1 = Preview
    std::vector<std::string> profiles = config_store.list_profiles();
    if (profiles.empty()) profiles.push_back("Default");
    int profile_idx = 0;

    D3DPreviewTexture preview_tex;
    PreviewFrameRgba preview_frame;
    uint64_t last_preview_seq = 0;

    bool dragging = false;
    POINT drag_offset{};

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        // Enable preview generation only while Preview tab is active (lock-free atomic, zero ConfigStore race)
        engine.set_show_preview(active_tab == 1);

        if (active_tab == 1 && engine.copy_preview_if_newer(last_preview_seq, preview_frame)) {
            last_preview_seq = preview_frame.seq;
            preview_tex.update(preview_frame);
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // 5A: Profile/mode switching via Arrow keys (Middle-click scoped to PROFILE section below)
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
            const int step = ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ? -1 : 1;
            profiles = config_store.list_profiles();
            if (profiles.size() > 1) {
                const std::string active_name = config_store.active_profile();
                for (size_t i = 0; i < profiles.size(); ++i) {
                    if (profiles[i] == active_name) {
                        profile_idx = static_cast<int>(i);
                        break;
                    }
                }
                profile_idx = (profile_idx + step + static_cast<int>(profiles.size())) %
                              static_cast<int>(profiles.size());
                if (config_store.load_profile_overlay(profiles[profile_idx])) {
                    web_server.notify_config_updated();
                }
            } else {
                static constexpr const char* kModes[4] = {"ABCurves", "WindMouse", "PID", "Normal"};
                config_store.mutate([&](AppConfig& cur) {
                    int mi = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (cur.mode == kModes[i]) mi = i;
                    }
                    cur.mode = kModes[(mi + step + 4) % 4];
                });
                config_store.save(config_store.loaded_path());
                web_server.notify_config_updated();
            }
        }

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;

        ImGui::Begin("##MainContent", nullptr, flags);

        // --- Custom Top Titlebar (31px height, matching CapkfaPlus) ---
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.075f, 0.075f, 0.085f, 1.00f));
        ImGui::BeginChild("##TitleBar", ImVec2(0, 31), false, ImGuiWindowFlags_NoScrollbar);
        ImGui::SetCursorPos(ImVec2(14, 8));
        ImGui::TextColored(ImVec4(0.65f, 0.67f, 0.72f, 1.00f), "MousebotCpp");

        // Minimize & Close buttons on right
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.19f, 0.22f, 1.0f));
        ImGui::SetCursorPos(ImVec2(vp->WorkSize.x - 64, 2));
        if (ImGui::Button("-", ImVec2(28, 26))) {
            ShowWindow(hwnd, SW_MINIMIZE);
        }
        ImGui::SameLine(0, 2);
        if (ImGui::Button("X", ImVec2(28, 26))) {
            done = true;
        }
        ImGui::PopStyleColor(2);

        // Window drag on titlebar
        if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(0)) {
            dragging = true;
            POINT cursor{};
            GetCursorPos(&cursor);
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            drag_offset.x = cursor.x - wr.left;
            drag_offset.y = cursor.y - wr.top;
        }
        if (dragging) {
            if (ImGui::IsMouseDown(0)) {
                POINT cursor{};
                GetCursorPos(&cursor);
                SetWindowPos(hwnd, nullptr, cursor.x - drag_offset.x, cursor.y - drag_offset.y,
                             0, 0, SWP_NOSIZE | SWP_NOZORDER);
            } else {
                dragging = false;
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::Separator();

        // --- Body: Left Sidebar (136px) + Right Content ---
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.082f, 0.084f, 0.094f, 1.00f));
        ImGui::BeginChild("##Sidebar", ImVec2(136, 0), false);
        ImGui::SetCursorPos(ImVec2(8, 10));

        auto nav_btn = [&](const char* label, int tab_id) {
            bool sel = (active_tab == tab_id);
            ImGui::SetCursorPosX(8);
            ImGui::PushStyleColor(ImGuiCol_Button,
                                  sel ? ImVec4(0.145f, 0.150f, 0.168f, 1.0f) : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.13f, 0.135f, 0.15f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text,
                                  sel ? ImVec4(0.95f, 0.96f, 0.98f, 1.0f) : ImVec4(0.55f, 0.57f, 0.62f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.08f, 0.5f));
            if (ImGui::Button(label, ImVec2(120, 32))) {
                active_tab = tab_id;
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
        };

        nav_btn("Dashboard", 0);
        nav_btn("Preview", 1);

        // Open Local Web UI button at bottom of sidebar
        ImGui::SetCursorPos(ImVec2(8, vp->WorkSize.y - 76));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.11f, 0.24f, 0.22f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.14f, 0.32f, 0.29f, 1.0f));
        if (ImGui::Button("Web Config", ImVec2(120, 30))) {
            ShellExecuteA(nullptr, "open", web_server.url().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        ImGui::PopStyleColor(2);
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::SameLine(0, 0);

        // --- Right Main Panel ---
        ImGui::BeginChild("##RightPanel", ImVec2(0, 0), false);
        EngineTelemetry t = engine.telemetry();
        AppConfig cur_cfg = config_store.snapshot();

        // Always-visible top Aim Activation Status Banner (all tabs, readable from afar)
        {
            static constexpr const char* kBtnNames[5] = {"Mouse 1", "Mouse 2", "Mouse 3", "Mouse 4", "Mouse 5"};
            const int btn_idx = (cur_cfg.selected_mouse_button >= 0 && cur_cfg.selected_mouse_button <= 4)
                                    ? cur_cfg.selected_mouse_button
                                    : 0;
            const bool is_toggle_mode = (cur_cfg.aimbot_activation_type == "toggle");
            const bool toggle_on = engine.is_aim_toggle_active();
            const bool armed = engine.is_aim_armed();
            const bool is_green = is_toggle_mode ? (cur_cfg.enableaim && toggle_on) : armed;

            char status_lbl[96];
            if (is_toggle_mode) {
                if (!cur_cfg.enableaim) {
                    std::snprintf(status_lbl, sizeof(status_lbl),
                                  "AIM DISABLED (Click ON)   [%s]", kBtnNames[btn_idx]);
                } else {
                    std::snprintf(status_lbl, sizeof(status_lbl),
                                  "AIM TOGGLE: %s   [%s]",
                                  toggle_on ? "ON" : "OFF",
                                  kBtnNames[btn_idx]);
                }
            } else {
                std::snprintf(status_lbl, sizeof(status_lbl),
                              "AIM HOLD: %s   [%s]",
                              armed ? "ACTIVE" : "IDLE",
                              kBtnNames[btn_idx]);
            }

            const float pad_x = 16.0f;
            const float banner_w = ImGui::GetContentRegionAvail().x - pad_x * 2.0f;
            const ImVec4 col_bg = is_green ? ImVec4(0.063f, 0.725f, 0.506f, 1.00f)  // #10B981
                                           : ImVec4(0.957f, 0.247f, 0.369f, 1.00f); // #F43F5E
            const ImVec4 col_hov = is_green ? ImVec4(0.090f, 0.800f, 0.565f, 1.00f)
                                            : ImVec4(0.980f, 0.320f, 0.435f, 1.00f);
            const ImVec4 col_act = is_green ? ImVec4(0.045f, 0.620f, 0.430f, 1.00f)
                                            : ImVec4(0.840f, 0.190f, 0.300f, 1.00f);
            const ImVec4 col_txt = is_green ? ImVec4(0.020f, 0.165f, 0.105f, 1.00f)
                                            : ImVec4(1.000f, 1.000f, 1.000f, 1.00f);

            ImGui::SetCursorPos(ImVec2(pad_x, 12.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 7.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, col_bg);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col_hov);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, col_act);
            ImGui::PushStyleColor(ImGuiCol_Text, col_txt);
            if (ImGui::Button(status_lbl, ImVec2(banner_w > 120.0f ? banner_w : 120.0f, 34.0f))) {
                if (is_toggle_mode) {
                    if (!cur_cfg.enableaim) {
                        config_store.mutate([](AppConfig& cfg) { cfg.enableaim = true; });
                        config_store.save(config_store.loaded_path());
                        web_server.notify_config_updated();
                        engine.set_aim_toggle_state(true);
                    } else {
                        engine.toggle_aim_state();
                    }
                }
            }
            if (is_toggle_mode && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Click to toggle AIM ON / OFF");
            }
            ImGui::PopStyleColor(4);
            ImGui::PopStyleVar();
        }

        if (active_tab == 0) {
            // DASHBOARD (exact CapkfaPlus layout)
            const float pad_x = 22.0f;
            const float col_val = 112.0f;
            ImGui::SetCursorPos(ImVec2(pad_x, 58.0f));

            // Row 1: Connection
            draw_status_dot(t.udp_connected);
            ImGui::SameLine(pad_x + 22.0f);
            ImGui::TextDisabled("Connection");
            ImGui::SameLine(pad_x + col_val);
            ImGui::Text("%s", t.udp_connected ? "Connected" : "Offline");
            if (t.udp_connected) {
                ImGui::SameLine(0, 12.0f);
                char badge[32];
                std::snprintf(badge, sizeof(badge), "%.0f FPS", t.rx_fps);
                draw_badge(t.rx_fps > 1.0 ? badge : "xUDP");
            }

            // Row 2: Device
            ImGui::SetCursorPosX(pad_x);
            draw_status_dot(t.mouse_connected);
            ImGui::SameLine(pad_x + 22.0f);
            ImGui::TextDisabled("Device");
            ImGui::SameLine(pad_x + col_val);
            if (t.mouse_connected) {
                ImGui::Text("%s @ %d", t.mouse_port.c_str(), t.mouse_baud);
            } else {
                ImGui::Text("Error");
            }

            // Row 3: Config age
            ImGui::SetCursorPosX(pad_x);
            draw_status_dot(true);
            ImGui::SameLine(pad_x + 22.0f);
            ImGui::TextDisabled("Config");
            ImGui::SameLine(pad_x + col_val);
            int age_s = static_cast<int>(now_sec() - web_server.last_config_update_sec());
            if (age_s < 0) age_s = 0;
            if (age_s < 60) {
                ImGui::Text("%ds ago", age_s);
            } else {
                ImGui::Text("%dm %ds ago", age_s / 60, age_s % 60);
            }

            // Row 4: Web UI status (shows LAN IPv4 for PC1 + localhost)
            ImGui::SetCursorPosX(pad_x);
            draw_status_dot(web_server.is_running());
            ImGui::SameLine(pad_x + 22.0f);
            ImGui::TextDisabled("Web UI");
            ImGui::SameLine(pad_x + col_val);
            ImGui::Text("%s", web_server.lan_url().c_str());

            ImGui::Dummy(ImVec2(0, 10));
            ImGui::SetCursorPosX(pad_x);
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 8));

            // INPUT section
            ImGui::SetCursorPosX(pad_x);
            ImGui::TextDisabled("INPUT");
            ImGui::Dummy(ImVec2(0, 4));

            // Mouse keycaps: L, R, M, M4, M5
            ImGui::SetCursorPosX(pad_x);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Mouse");
            const char* m_labels[5] = {"L", "R", "M", "M4", "M5"};
            const int m_vk[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
            for (int i = 0; i < 5; ++i) {
                ImGui::SameLine(i == 0 ? (pad_x + 56.0f) : 0.0f, 6.0f);
                bool down = engine.is_mouse_button_pressed(i) || ((GetAsyncKeyState(m_vk[i]) & 0x8000) != 0);
                draw_keycap(m_labels[i], down, i >= 3 ? 38.0f : 32.0f);
            }

            ImGui::Dummy(ImVec2(0, 4));

            // Keys keycaps: W, A, S, D, SP
            ImGui::SetCursorPosX(pad_x);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Keys");
            const char* k_labels[5] = {"W", "A", "S", "D", "SP"};
            const int k_vk[5] = {'W', 'A', 'S', 'D', VK_SPACE};
            for (int i = 0; i < 5; ++i) {
                ImGui::SameLine(i == 0 ? (pad_x + 56.0f) : 0.0f, 6.0f);
                bool down = (GetAsyncKeyState(k_vk[i]) & 0x8000) != 0;
                draw_keycap(k_labels[i], down, i == 4 ? 38.0f : 32.0f);
            }

            ImGui::Dummy(ImVec2(0, 12));
            ImGui::SetCursorPosX(pad_x);
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 8));

            // PROFILE section (5A: shows active profile + aim mode)
            ImGui::SetCursorPosX(pad_x);
            ImGui::TextDisabled("PROFILE");
            ImGui::Dummy(ImVec2(0, 4));
            ImGui::SetCursorPosX(pad_x);
            std::string active_prof = config_store.active_profile();
            ImGui::Text("%s  (%s)", active_prof.c_str(), cur_cfg.mode.c_str());
            ImGui::Dummy(ImVec2(0, 4));
            ImGui::SetCursorPosX(pad_x);
            ImGui::TextDisabled("Left / Right Arrow keys to switch");
        } else {
            // PREVIEW TAB
            ImGui::SetCursorPos(ImVec2(16, 54));
            ImGui::TextDisabled("Track: %.1f FPS | Det: %.2f ms | Age: %.1f ms | Drop: %llu | Tgt: %d",
                                t.track_fps, t.detect_ms, t.frame_age_ms,
                                static_cast<unsigned long long>(t.drained_drops + t.reassembly_drops),
                                t.target_count);
            ImGui::SetCursorPos(ImVec2(16, 76));
            if (preview_tex.srv) {
                float avail_w = ImGui::GetContentRegionAvail().x - 16.0f;
                float avail_h = ImGui::GetContentRegionAvail().y - 12.0f;
                float scale = 1.0f;
                if (preview_tex.width > 0 && preview_tex.height > 0) {
                    scale = (avail_w / preview_tex.width < avail_h / preview_tex.height)
                                ? (avail_w / preview_tex.width)
                                : (avail_h / preview_tex.height);
                    if (scale > 1.5f) scale = 1.5f;
                }
                const ImVec2 img_pos = ImGui::GetCursorScreenPos();
                const ImVec2 img_sz(preview_tex.width * scale, preview_tex.height * scale);
                ImGui::Image(reinterpret_cast<ImTextureID>(preview_tex.srv), img_sz);

                // Corner live status badge overlay directly on preview feed
                const bool is_toggle_mode = (cur_cfg.aimbot_activation_type == "toggle");
                const bool is_green = is_toggle_mode
                                          ? (cur_cfg.enableaim && engine.is_aim_toggle_active())
                                          : engine.is_aim_armed();
                const char* overlay_txt = is_toggle_mode
                                              ? (is_green ? "TOGGLE: ON" : "TOGGLE: OFF")
                                              : (is_green ? "HOLD: ACTIVE" : "HOLD: IDLE");
                ImVec2 txt_sz = ImGui::CalcTextSize(overlay_txt);
                ImVec2 bmin(img_pos.x + 8.0f, img_pos.y + 8.0f);
                ImVec2 bmax(bmin.x + txt_sz.x + 16.0f, bmin.y + txt_sz.y + 8.0f);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImU32 fill_u32 = is_green ? IM_COL32(16, 185, 129, 230) : IM_COL32(244, 63, 94, 230);
                ImU32 txt_u32 = is_green ? IM_COL32(5, 42, 27, 255) : IM_COL32(255, 255, 255, 255);
                dl->AddRectFilled(bmin, bmax, fill_u32, 5.0f);
                dl->AddText(ImVec2(bmin.x + 8.0f, bmin.y + 4.0f), txt_u32, overlay_txt);
                if (is_toggle_mode && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                    ImGui::IsMouseHoveringRect(bmin, bmax)) {
                    engine.toggle_aim_state();
                }
            } else {
                ImGui::TextDisabled("Waiting for xUDP frames (%s)...", t.udp_endpoint.c_str());
            }
        }

        ImGui::EndChild();
        ImGui::End();

        ImGui::Render();
        const float clear_color[4] = {0.055f, 0.055f, 0.063f, 1.0f};
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    preview_tex.release();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    cleanup_device_d3d();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

} // namespace mousebot
