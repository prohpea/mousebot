#include "ui_app.hpp"

#include <d3d11.h>
#include <shellapi.h>
#include <tchar.h>
#include <windows.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <chrono>
#include <cmath>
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
    st.WindowBorderSize = 0.0f;
    st.FrameRounding = 6.0f;
    st.ChildRounding = 8.0f;
    st.PopupRounding = 8.0f;
    st.GrabRounding = 6.0f;
    st.WindowPadding = ImVec2(0, 0);
    st.ItemSpacing = ImVec2(8, 8);
    st.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.063f, 0.078f, 1.00f);
    st.Colors[ImGuiCol_Border] = ImVec4(0.16f, 0.19f, 0.25f, 1.00f);
    st.Colors[ImGuiCol_Separator] = ImVec4(0.16f, 0.19f, 0.25f, 1.00f);
    st.Colors[ImGuiCol_Text] = ImVec4(0.93f, 0.94f, 0.96f, 1.00f);
    st.Colors[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.48f, 0.55f, 1.00f);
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

    HWND hwnd = CreateWindowW(wc.lpszClassName, L"MousebotCpp",
                              WS_POPUP | WS_VISIBLE, 180, 140, 720, 480,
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

    // Load Segoe UI font (available on all Windows)
    {
        ImFontConfig fc;
        fc.SizePixels = 14.0f;
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", 14.0f, &fc);
        io.Fonts->Build();
        if (io.Fonts->Fonts.empty()) io.Fonts->AddFontDefault();
    }

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    std::vector<std::string> profiles = config_store.list_profiles();
    if (profiles.empty()) profiles.push_back("Default");
    int profile_idx = 0;
    // Save-chip feedback: the button is useless if a click looks like nothing happened.
    double profile_saved_at = -1.0;
    bool profile_save_ok = false;

    D3DPreviewTexture preview_tex;
    uint64_t preview_seq = 0;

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

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Profile/mode switching via Arrow keys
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
                static constexpr const char* kModes[4] = {"ABCurves", "Normal", "WindMouse", "Flick"};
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

        // --- Color palette ---
        const ImU32 col_bg        = IM_COL32(14, 16, 20, 255);
        const ImU32 col_panel     = IM_COL32(22, 27, 36, 255);
        const ImU32 col_border    = IM_COL32(38, 48, 64, 255);
        const ImU32 col_emerald   = IM_COL32(52, 211, 153, 255);
        const ImU32 col_emerald_dim = IM_COL32(52, 211, 153, 140);
        const ImU32 col_red       = IM_COL32(248, 113, 113, 255);
        const ImU32 col_amber     = IM_COL32(251, 191, 36, 255);
        const ImU32 col_text      = IM_COL32(237, 237, 242, 255);
        const ImU32 col_dim       = IM_COL32(148, 155, 170, 255);
        const ImU32 col_section_title = IM_COL32(52, 211, 153, 210);

        EngineTelemetry t = engine.telemetry();
        AppConfig cur_cfg = config_store.snapshot();

        const bool is_toggle = (cur_cfg.aimbot_activation_type == "toggle");
        const bool toggle_on = engine.is_aim_toggle_active();
        const bool is_on = is_toggle ? (cur_cfg.enableaim && toggle_on) : engine.is_aim_armed();

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = vp->WorkPos;
        float W = vp->WorkSize.x;
        float H = vp->WorkSize.y;

        // --- Window border glow ---
        dl->AddRect(wp, ImVec2(wp.x + W, wp.y + H), IM_COL32(52, 211, 153, 40), 0.0f, 0, 1.5f);

        // --- Section card helper ---
        auto draw_section = [&](float x, float y, float w, float h, const char* title) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), col_panel, 8.0f);
            dl->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + 20),
                IM_COL32(52, 211, 153, 18), IM_COL32(52, 211, 153, 18),
                IM_COL32(52, 211, 153, 0), IM_COL32(52, 211, 153, 0));
            dl->AddRectFilled(ImVec2(x + 1, y), ImVec2(x + w - 1, y + 2),
                IM_COL32(52, 211, 153, 160), 8.0f, ImDrawFlags_RoundCornersTop);
            dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), col_border, 8.0f, 0, 0.7f);
            dl->AddText(ImVec2(x + 10, y + 5), col_section_title, title);
        };

        // ===== TITLE BAR (32px) =====
        static int active_tab = 0; // 0=Dashboard, 1=Preview
        {
            float tb_h = 32.0f;
            dl->AddRectFilled(wp, ImVec2(wp.x + W, wp.y + tb_h), IM_COL32(13, 17, 23, 255));
            dl->AddRectFilled(ImVec2(wp.x, wp.y + tb_h - 1), ImVec2(wp.x + W, wp.y + tb_h),
                IM_COL32(52, 211, 153, 40));

            // Logo dot + title
            dl->AddCircleFilled(ImVec2(wp.x + 16, wp.y + 16), 5.0f, col_emerald, 14);
            dl->AddText(ImVec2(wp.x + 28, wp.y + 10), col_text, "MousebotCpp");

            // Version badge
            float vx = wp.x + 112;
            dl->AddRectFilled(ImVec2(vx, wp.y + 8), ImVec2(vx + 36, wp.y + 24),
                IM_COL32(52, 211, 153, 35), 4.0f);
            dl->AddText(ImVec2(vx + 5, wp.y + 9), col_emerald, "v1.5");

            // Subtitle
            dl->AddText(ImVec2(vx + 44, wp.y + 10), col_dim, "// Obsidian Tactical HUD");

            // Right side: "Light" label + window buttons
            float wb_x = wp.x + W - 68;
            ImU32 wb_col = IM_COL32(160, 165, 175, 180);
            dl->AddText(ImVec2(wb_x - 36, wp.y + 10), IM_COL32(100, 105, 115, 160), "Light");

            // Minimize line
            dl->AddLine(ImVec2(wb_x + 4, wp.y + 16), ImVec2(wb_x + 16, wp.y + 16), wb_col, 1.5f);
            // Close X
            dl->AddLine(ImVec2(wb_x + 30, wp.y + 10), ImVec2(wb_x + 42, wp.y + 22), wb_col, 1.5f);
            dl->AddLine(ImVec2(wb_x + 42, wp.y + 10), ImVec2(wb_x + 30, wp.y + 22), wb_col, 1.5f);
        }

        // Title bar drag region
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::InvisibleButton("##TitleDrag", ImVec2(W - 72, 32));
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(0)) {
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

        // Window button click regions
        {
            float wb_x_rel = W - 68;
            ImGui::SetCursorPos(ImVec2(wb_x_rel, 0));
            if (ImGui::InvisibleButton("##WinMin", ImVec2(26, 32))) {
                ShowWindow(hwnd, SW_MINIMIZE);
            }
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + wb_x_rel, wp.y);
                dl->AddRectFilled(p, ImVec2(p.x + 26, p.y + 32), IM_COL32(255, 255, 255, 20));
            }

            ImGui::SetCursorPos(ImVec2(wb_x_rel + 26, 0));
            if (ImGui::InvisibleButton("##WinClose", ImVec2(42, 32))) {
                if (MessageBoxA(hwnd, "Quit MousebotCpp?", "Confirm", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
                    done = true;
            }
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + wb_x_rel + 26, wp.y);
                dl->AddRectFilled(p, ImVec2(p.x + 42, p.y + 32), IM_COL32(200, 40, 40, 180));
            }
        }

        // ===== SIDEBAR (130px) + CONTENT BODY =====
        float sidebar_w = 130.0f;
        float body_y = wp.y + 32;
        float body_h = H - 32;

        // Sidebar background
        dl->AddRectFilled(ImVec2(wp.x, body_y), ImVec2(wp.x + sidebar_w, wp.y + H),
            IM_COL32(11, 14, 19, 255));
        dl->AddLine(ImVec2(wp.x + sidebar_w, body_y), ImVec2(wp.x + sidebar_w, wp.y + H),
            IM_COL32(30, 38, 52, 255));

        // Sidebar tabs
        {
            float tx = wp.x + 10;
            float ty = body_y + 14;
            float tw = sidebar_w - 20;
            float th = 30.0f;

            auto draw_tab = [&](float y, const char* label, int idx, const char* btn_id) {
                bool sel = (active_tab == idx);
                ImU32 tbg = sel ? col_emerald : IM_COL32(0, 0, 0, 0);
                ImU32 ttx = sel ? IM_COL32(255, 255, 255, 255) : col_dim;
                dl->AddRectFilled(ImVec2(tx, y), ImVec2(tx + tw, y + th), tbg, 8.0f);
                if (!sel && ImGui::IsMouseHoveringRect(ImVec2(tx, y), ImVec2(tx + tw, y + th)))
                    dl->AddRectFilled(ImVec2(tx, y), ImVec2(tx + tw, y + th), IM_COL32(255, 255, 255, 8), 8.0f);
                ImVec2 ts = ImGui::CalcTextSize(label);
                dl->AddText(ImVec2(tx + (tw - ts.x) * 0.5f, y + (th - ts.y) * 0.5f), ttx, label);
                ImGui::SetCursorPos(ImVec2(tx - wp.x, y - wp.y));
                if (ImGui::InvisibleButton(btn_id, ImVec2(tw, th))) active_tab = idx;
            };

            draw_tab(ty, "Dashboard", 0, "##TabDash");
            draw_tab(ty + th + 6, "Preview", 1, "##TabPrev");

            // Web Config button at bottom of sidebar
            float by_btn = wp.y + H - 46;
            dl->AddRectFilled(ImVec2(tx, by_btn), ImVec2(tx + tw, by_btn + 32),
                IM_COL32(52, 211, 153, 12), 8.0f);
            dl->AddRect(ImVec2(tx, by_btn), ImVec2(tx + tw, by_btn + 32),
                IM_COL32(52, 211, 153, 100), 8.0f);
            ImVec2 wts = ImGui::CalcTextSize("Web Config");
            dl->AddText(ImVec2(tx + (tw - wts.x) * 0.5f, by_btn + (32 - wts.y) * 0.5f),
                col_emerald, "Web Config");
            ImGui::SetCursorPos(ImVec2(tx - wp.x, by_btn - wp.y));
            if (ImGui::InvisibleButton("##WebCfgSide", ImVec2(tw, 32))) {
                ShellExecuteW(nullptr, L"open", L"http://127.0.0.1:8080", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered()) {
                dl->AddRectFilled(ImVec2(tx, by_btn), ImVec2(tx + tw, by_btn + 32),
                    IM_COL32(52, 211, 153, 25), 8.0f);
            }
        }

        // ===== CONTENT AREA =====
        float cx = wp.x + sidebar_w + 12;
        float cy = body_y + 10;
        float cw = W - sidebar_w - 24;

        if (active_tab == 0) {
            // ===== DASHBOARD TAB =====

            // --- AIM TOGGLE + MAGNET row ---
            {
                float aim_w = cw * 0.64f;
                float aim_h = 36.0f;
                ImU32 aim_bg = is_on ? IM_COL32(16, 80, 64, 255) : IM_COL32(0, 0, 0, 0);
                ImU32 aim_bd = is_on ? col_emerald : col_emerald_dim;
                ImU32 aim_tx = is_on ? IM_COL32(52, 255, 170, 255) : col_emerald_dim;
                if (is_on) {
                    float pulse = 0.5f + 0.5f * sinf(static_cast<float>(ImGui::GetTime()) * 3.0f);
                    dl->AddRectFilled(ImVec2(cx - 2, cy - 2), ImVec2(cx + aim_w + 2, cy + aim_h + 2),
                        IM_COL32(52, 211, 153, static_cast<int>(10 + 25 * pulse)), 10.0f);
                }
                dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + aim_w, cy + aim_h), aim_bg, 8.0f);
                dl->AddRect(ImVec2(cx, cy), ImVec2(cx + aim_w, cy + aim_h), aim_bd, 8.0f, 0, 1.5f);

                char aim_txt[64];
                const char* act = is_toggle ? "TOGGLE" : "HOLD";
                std::snprintf(aim_txt, sizeof(aim_txt), "AIM %s: %s   [Mouse 5]", act, is_on ? "ON" : "OFF");
                ImVec2 ats = ImGui::CalcTextSize(aim_txt);
                dl->AddText(ImVec2(cx + (aim_w - ats.x) * 0.5f, cy + (aim_h - ats.y) * 0.5f), aim_tx, aim_txt);

                ImGui::SetCursorPos(ImVec2(cx - wp.x, cy - wp.y));
                if (ImGui::InvisibleButton("##AimBtn", ImVec2(aim_w, aim_h))) {
                    if (is_toggle) {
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

                // MAGNET placeholder
                float mag_x = cx + aim_w + 8;
                float mag_w = cw - aim_w - 8;
                dl->AddRectFilled(ImVec2(mag_x, cy), ImVec2(mag_x + mag_w, cy + aim_h), col_panel, 8.0f);
                dl->AddRect(ImVec2(mag_x, cy), ImVec2(mag_x + mag_w, cy + aim_h), col_border, 8.0f);
                dl->AddText(ImVec2(mag_x + 10, cy + 6), col_dim, "MAGNET:");
                dl->AddText(ImVec2(mag_x + mag_w - 32, cy + 6), col_dim, "OFF");

                cy += aim_h + 12;
            }

            // --- Status rows ---
            {
                float row_h = 24.0f;
                float dot_x = cx + 6;
                float lbl_x = cx + 22;
                float val_x = cx + 106;
                char buf[128];

                // Hz Pipe
                dl->AddCircleFilled(ImVec2(dot_x, cy + 10), 4.0f,
                    t.udp_connected ? col_emerald : col_red, 12);
                std::snprintf(buf, sizeof(buf), "%d Hz Pipe", cur_cfg.target_fps);
                dl->AddText(ImVec2(lbl_x, cy + 3), col_dim, buf);
                std::snprintf(buf, sizeof(buf), "RX %.0f / TRK %.0f FPS  |  AGE %.1f ms  |  DROP %llu",
                    t.rx_fps, t.track_fps, t.frame_age_ms,
                    static_cast<unsigned long long>(t.drained_drops + t.reassembly_drops));
                dl->AddText(ImVec2(val_x, cy + 3),
                    t.udp_connected ? col_emerald : col_red, buf);
                cy += row_h + 2;

                // Engine
                dl->AddCircleFilled(ImVec2(dot_x, cy + 10), 4.0f,
                    t.abcurves_ready ? col_emerald : col_amber, 12);
                dl->AddText(ImVec2(lbl_x, cy + 3), col_dim, "Engine");
                float bx = val_x;
                if (t.abcurves_ready) {
                    dl->AddRectFilled(ImVec2(bx, cy + 1), ImVec2(bx + 50, cy + 17),
                        IM_COL32(52, 211, 153, 35), 4.0f);
                    dl->AddText(ImVec2(bx + 6, cy + 2), col_emerald, "READY");
                    bx += 56;
                }
                std::snprintf(buf, sizeof(buf), "%.2f ms | 1kHz %.2f ms",
                    t.avg_total_ms, t.tick_1khz_ms);
                dl->AddText(ImVec2(bx, cy + 3), col_text, buf);
                cy += row_h + 2;

                // MAKCU
                dl->AddCircleFilled(ImVec2(dot_x, cy + 10), 4.0f,
                    t.mouse_connected ? col_emerald : col_red, 12);
                dl->AddText(ImVec2(lbl_x, cy + 3), col_dim, "MAKCU");
                dl->AddText(ImVec2(val_x, cy + 3), col_text,
                    t.mouse_port.empty() ? "---" : t.mouse_port.c_str());
                cy += row_h + 2;

                // Web HUD
                dl->AddCircleFilled(ImVec2(dot_x, cy + 10), 4.0f, col_emerald, 12);
                dl->AddText(ImVec2(lbl_x, cy + 3), col_dim, "Web HUD");
                dl->AddText(ImVec2(val_x, cy + 3), col_text, "http://localhost:8080");
                cy += row_h + 10;
            }

            // --- INPUT & HARDWARE SAFETY ---
            {
                float sh = 54;
                draw_section(cx, cy, cw, sh, "INPUT & HARDWARE SAFETY");

                float by = cy + 24;
                dl->AddText(ImVec2(cx + 10, by + 3), col_dim, "Mouse");
                float btn_x = cx + 60;
                static const char* btn_labels[5] = {"L", "R", "M", "M4", "M5"};
                for (int i = 0; i < 5; ++i) {
                    float bw = (i < 3) ? 30.0f : 36.0f;
                    bool pressed = engine.is_mouse_button_pressed(i);
                    ImU32 bg = pressed ? IM_COL32(52, 211, 153, 200) : col_panel;
                    ImU32 bd = pressed ? col_emerald : col_border;
                    ImU32 tx = pressed ? IM_COL32(255, 255, 255, 255) : col_dim;
                    dl->AddRectFilled(ImVec2(btn_x, by), ImVec2(btn_x + bw, by + 24), bg, 6.0f);
                    dl->AddRect(ImVec2(btn_x, by), ImVec2(btn_x + bw, by + 24), bd, 6.0f);
                    ImVec2 ts = ImGui::CalcTextSize(btn_labels[i]);
                    dl->AddText(ImVec2(btn_x + (bw - ts.x) * 0.5f, by + (24 - ts.y) * 0.5f), tx, btn_labels[i]);
                    btn_x += bw + 4;
                }
                cy += sh + 10;
            }

            // --- PROFILES ---
            {
                float sh = 70;
                draw_section(cx, cy, cw, sh, "PROFILES");

                // Mode / Hz / FOV info line
                char info[128];
                std::snprintf(info, sizeof(info), "%s  |  %d Hz  |  FOV %.1f px  [Arrows]",
                    cur_cfg.mode.c_str(), cur_cfg.target_fps, static_cast<double>(cur_cfg.fovsize));
                ImVec2 its = ImGui::CalcTextSize(info);
                dl->AddText(ImVec2(cx + cw - its.x - 10, cy + 5), col_dim, info);

                // Profile chips
                float chip_x = cx + 10;
                float chip_y = cy + 28;
                profiles = config_store.list_profiles();
                std::string active_prof = config_store.active_profile();
                for (size_t i = 0; i < profiles.size() && i < 6; ++i) {
                    bool sel = (profiles[i] == active_prof);
                    ImVec2 ts = ImGui::CalcTextSize(profiles[i].c_str());
                    float pw = ts.x + 20;

                    ImU32 pbg = sel ? col_emerald : IM_COL32(0, 0, 0, 0);
                    ImU32 pbd = sel ? col_emerald : col_border;
                    ImU32 ptx = sel ? IM_COL32(255, 255, 255, 255) : col_dim;
                    dl->AddRectFilled(ImVec2(chip_x, chip_y), ImVec2(chip_x + pw, chip_y + 26), pbg, 6.0f);
                    dl->AddRect(ImVec2(chip_x, chip_y), ImVec2(chip_x + pw, chip_y + 26), pbd, 6.0f);
                    dl->AddText(ImVec2(chip_x + 10, chip_y + 6), ptx, profiles[i].c_str());

                    char cid[32];
                    std::snprintf(cid, sizeof(cid), "##prof_%d", static_cast<int>(i));
                    ImGui::SetCursorPos(ImVec2(chip_x - wp.x, chip_y - wp.y));
                    if (ImGui::InvisibleButton(cid, ImVec2(pw, 26))) {
                        if (config_store.load_profile_overlay(profiles[i])) {
                            web_server.notify_config_updated();
                        }
                    }
                    chip_x += pw + 6;
                }

                // Save chip. Switching profiles re-reads config.json and lays the overlay
                // back over it, so a tuned value that the active profile pins is thrown
                // away on the next switch unless it is written into the profile itself.
                // That is what this does: ConfigStore::save_profile keeps the file to the
                // keys it already pins, so the overlay stays an overlay. A key the profile
                // does not pin needs nothing here -- it is inherited from config.json,
                // which the controls above already save.
                {
                    const double now_t = ImGui::GetTime();
                    const bool fresh = (profile_saved_at > 0.0) && (now_t - profile_saved_at < 1.4);
                    const char* slabel = fresh ? (profile_save_ok ? "SAVED" : "SAVE FAILED") : "SAVE";
                    ImU32 scol = fresh ? (profile_save_ok ? col_emerald : col_red) : col_amber;

                    ImVec2 sts = ImGui::CalcTextSize(slabel);
                    float spw = sts.x + 20;
                    dl->AddRect(ImVec2(chip_x, chip_y), ImVec2(chip_x + spw, chip_y + 26), scol, 6.0f);
                    dl->AddText(ImVec2(chip_x + 10, chip_y + 6), scol, slabel);

                    ImGui::SetCursorPos(ImVec2(chip_x - wp.x, chip_y - wp.y));
                    if (ImGui::InvisibleButton("##prof_save", ImVec2(spw, 26))) {
                        profile_save_ok = config_store.save_profile(active_prof);
                        profile_saved_at = now_t;
                        if (profile_save_ok) web_server.notify_config_updated();
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("Write the current settings into profile \"%s\",\n"
                                          "so switching profiles stops discarding them.",
                                          active_prof.c_str());
                    }
                    chip_x += spw + 6;
                }
            }

        } else {
            // ===== PREVIEW TAB =====

            // Info bar
            {
                std::string ap = config_store.active_profile();
                char info[256];
                std::snprintf(info, sizeof(info),
                    "[%s]  UDP %.0f FPS  |  TRK %.0f FPS  |  Det %.2f ms  |  Age %.1f ms  |  Drop %llu",
                    ap.c_str(), t.rx_fps, t.track_fps, t.detect_ms, t.frame_age_ms,
                    static_cast<unsigned long long>(t.drained_drops + t.reassembly_drops));
                dl->AddText(ImVec2(cx, cy), col_dim, info);
                cy += 18;
            }

            // PREVIEW toggle badge (clickable)
            {
                bool preview_on = cur_cfg.show_preview;
                const char* tgl = preview_on ? "PREVIEW: ON" : "PREVIEW: OFF";
                ImVec2 ts = ImGui::CalcTextSize(tgl);
                float bw = ts.x + 16;
                ImU32 bg = preview_on ? IM_COL32(52, 211, 153, 50) : IM_COL32(248, 113, 113, 50);
                ImU32 tx = preview_on ? col_emerald : col_red;
                dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + bw, cy + 20), bg, 4.0f);
                dl->AddText(ImVec2(cx + 8, cy + 3), tx, tgl);
                ImGui::SetCursorPos(ImVec2(cx - wp.x, cy - wp.y));
                if (ImGui::InvisibleButton("##PrevToggle", ImVec2(bw, 20))) {
                    bool nv = !preview_on;
                    config_store.mutate([nv](AppConfig& c) { c.show_preview = nv; });
                    config_store.save(config_store.loaded_path());
                    web_server.notify_config_updated();
                    engine.set_show_preview(nv);
                }
                if (ImGui::IsItemHovered())
                    dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + bw, cy + 20),
                        IM_COL32(255, 255, 255, 15), 4.0f);
                cy += 28;
            }

            // Preview image
            {
                bool preview_on = cur_cfg.show_preview;
                float avail_h = body_h - (cy - body_y) - 10;

                if (!preview_on) {
                    dl->AddText(ImVec2(cx, cy), col_dim, "Preview disabled (enable in Web Config)");
                } else if (t.udp_connected) {
                    PreviewFrameRgba pf;
                    if (engine.copy_preview_if_newer(preview_seq, pf)) {
                        preview_seq = pf.seq;
                        preview_tex.update(pf);
                    }
                    if (preview_tex.srv && preview_tex.width > 0) {
                        float img_w = static_cast<float>(preview_tex.width);
                        float img_h = static_cast<float>(preview_tex.height);
                        float scale = std::min(cw / img_w, avail_h / img_h);
                        if (scale > 0.0f) {
                            float dw = img_w * scale;
                            float dh = img_h * scale;
                            float img_x = cx + (cw - dw) * 0.5f;
                            ImGui::SetCursorPos(ImVec2(img_x - wp.x, cy - wp.y));
                            ImGui::Image((ImTextureID)(uintptr_t)preview_tex.srv, ImVec2(dw, dh));
                        }
                    }
                } else {
                    float pulse = 0.5f + 0.5f * sinf(static_cast<float>(ImGui::GetTime()) * 2.0f);
                    int alpha = static_cast<int>(80 + 175 * pulse);
                    dl->AddCircleFilled(ImVec2(cx + 5, cy + 6), 3.0f, IM_COL32(245, 158, 11, alpha), 12);
                    dl->AddText(ImVec2(cx + 16, cy), IM_COL32(245, 158, 11, alpha),
                        "Waiting for connection...");
                    cy += 20;
                    if (!t.udp_endpoint.empty()) {
                        dl->AddText(ImVec2(cx, cy), col_dim, "Endpoint:");
                        dl->AddText(ImVec2(cx + 70, cy), col_dim, t.udp_endpoint.c_str());
                    }
                }
            }
        }

        // --- Keyboard handlers ---
        static bool pinned = false;
        if (ImGui::IsKeyPressed(ImGuiKey_P)) {
            pinned = !pinned;
            SetWindowPos(hwnd, pinned ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_M)) {
            ShowWindow(hwnd, SW_MINIMIZE);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            if (MessageBoxA(hwnd, "Quit MousebotCpp?", "Confirm", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
                done = true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F)) {
            config_store.mutate([](AppConfig& c) { c.profiling_enabled = !c.profiling_enabled; });
        }

        // Up/Down arrow for mode cycling
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
            static constexpr const char* kAllModes[4] = {"ABCurves", "Normal", "WindMouse", "Flick"};
            const int step = ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? -1 : 1;
            config_store.mutate([&](AppConfig& c) {
                int mi = 0;
                for (int i = 0; i < 4; ++i) {
                    if (c.mode == kAllModes[i]) mi = i;
                }
                c.mode = kAllModes[(mi + step + 4) % 4];
            });
            config_store.save(config_store.loaded_path());
            web_server.notify_config_updated();
        }

        ImGui::End();

        ImGui::Render();
        const float clear_color[4] = {0.055f, 0.063f, 0.078f, 1.0f};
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
