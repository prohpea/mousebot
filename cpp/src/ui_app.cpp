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
    st.WindowBorderSize = 1.0f;
    st.FrameRounding = 6.0f;
    st.ChildRounding = 6.0f;
    st.PopupRounding = 6.0f;
    st.GrabRounding = 6.0f;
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
    ImFont* font_small = nullptr;
    {
        ImFontConfig fc;
        fc.SizePixels = 14.0f;
        ImFont* f14 = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 14.0f, &fc);
        font_small = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 11.0f);
        io.Fonts->Build();
        if (io.Fonts->Fonts.empty()) io.Fonts->AddFontDefault();
        (void)f14;
    }

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    std::vector<std::string> profiles = config_store.list_profiles();
    if (profiles.empty()) profiles.push_back("Default");
    int profile_idx = 0;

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
        const ImU32 col_bg        = IM_COL32(10, 10, 12, 255);
        const ImU32 col_panel     = IM_COL32(16, 185, 129, 10);
        const ImU32 col_border    = IM_COL32(16, 185, 129, 20);
        const ImU32 col_emerald   = IM_COL32(16, 185, 129, 255);
        const ImU32 col_emerald_dim = IM_COL32(16, 185, 129, 100);
        const ImU32 col_red       = IM_COL32(239, 68, 68, 255);
        const ImU32 col_amber     = IM_COL32(245, 158, 11, 255);
        const ImU32 col_text      = IM_COL32(228, 228, 231, 255);
        const ImU32 col_dim       = IM_COL32(228, 228, 231, 100);
        const ImU32 col_section_title = IM_COL32(16, 185, 129, 128);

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
        dl->AddRect(wp, ImVec2(wp.x + W, wp.y + H), IM_COL32(16, 185, 129, 22), 0.0f, 0, 1.2f);

        // --- Bar helper: read-only slider ---
        auto draw_bar = [&](float x, float y, float w, float h, float ratio, const char* label, const char* value_text) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(228, 228, 231, 15), 3.0f);
            float fw = w * std::min(1.0f, std::max(0.0f, ratio));
            if (fw > 0) dl->AddRectFilled(ImVec2(x, y), ImVec2(x + fw, y + h), IM_COL32(16, 185, 129, 60), 3.0f);
            if (fw > 2) dl->AddCircleFilled(ImVec2(x + fw, y + h * 0.5f), h * 0.7f, IM_COL32(16, 185, 129, 200), 12);
            dl->AddText(ImVec2(x - 55, y - 1), col_dim, label);
            dl->AddText(ImVec2(x + w + 4, y - 1), col_emerald_dim, value_text);
        };

        // --- Section card helper ---
        auto draw_section = [&](float x, float y, float w, float h, const char* title) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), col_panel, 6.0f);
            dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), col_border, 6.0f);
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + 3), col_emerald, 6.0f, ImDrawFlags_RoundCornersTop);
            dl->AddText(ImVec2(x + 10, y + 7), col_section_title, title);
        };

        // ===== TITLE BAR (28px) =====
        {
            float tb_h = 28.0f;
            dl->AddRectFilled(wp, ImVec2(wp.x + W, wp.y + tb_h), IM_COL32(14, 14, 16, 255));
            dl->AddLine(ImVec2(wp.x, wp.y + tb_h), ImVec2(wp.x + W, wp.y + tb_h), col_border);

            // Logo dot
            dl->AddCircleFilled(ImVec2(wp.x + 14, wp.y + 14), 4.0f, col_emerald, 12);
            dl->AddText(ImVec2(wp.x + 24, wp.y + 7), col_emerald, "MOUSEBOT");
            dl->AddText(ImVec2(wp.x + 100, wp.y + 7), col_dim, "CTRL PANEL");

            // "Web Configs" link
            {
                const char* web_lbl = "Web Configs";
                ImVec2 wts = ImGui::CalcTextSize(web_lbl);
                float wx = wp.x + 185;
                float wy = wp.y + 7;
                dl->AddText(ImVec2(wx, wy), col_emerald_dim, web_lbl);
                // Underline on hover drawn after invisible button below
            }

            // Connection status dots
            float dx = wp.x + W - 310;
            auto dot_status = [&](float x, float y, bool ok, const char* lbl) {
                if (ok) dl->AddCircleFilled(ImVec2(x, y), 6.0f, IM_COL32(16, 185, 129, 40), 12);
                dl->AddCircleFilled(ImVec2(x, y), 3.0f, ok ? col_emerald : col_red, 12);
                dl->AddText(ImVec2(x + 7, y - 6), col_dim, lbl);
            };
            dot_status(dx, wp.y + 14, t.udp_connected, "UDP");
            dot_status(dx + 44, wp.y + 14, t.mouse_connected, "SER");
            dot_status(dx + 88, wp.y + 14, t.abcurves_ready, "RCS");

            // AIM button (before window buttons)
            float aim_x = wp.x + W - 164;
            float aim_y = wp.y + 4;
            if (is_on) {
                float pulse = 0.5f + 0.5f * sinf(static_cast<float>(ImGui::GetTime()) * 3.0f);
                dl->AddRectFilled(ImVec2(aim_x - 4, aim_y - 2), ImVec2(aim_x + 72, aim_y + 24),
                                  IM_COL32(16, 185, 129, static_cast<int>(12 + 30 * pulse)), 6.0f);
            }
            ImU32 aim_bg = is_on ? IM_COL32(16, 100, 70, 255) : IM_COL32(100, 30, 30, 255);
            ImU32 aim_fg = is_on ? IM_COL32(16, 255, 160, 255) : IM_COL32(255, 100, 100, 255);
            dl->AddRectFilled(ImVec2(aim_x, aim_y), ImVec2(aim_x + 68, aim_y + 20), aim_bg, 4.0f);
            const char* aim_label = is_on ? "AIM ON" : "AIM OFF";
            ImVec2 ats = ImGui::CalcTextSize(aim_label);
            dl->AddText(ImVec2(aim_x + (68 - ats.x) * 0.5f, aim_y + (20 - ats.y) * 0.5f), aim_fg, aim_label);

            // Window buttons drawn with primitives (no Unicode font dependency)
            float wb_x = wp.x + W - 84; // 3 buttons * 28px = 84
            float wb_y = wp.y;
            ImU32 wb_col = IM_COL32(180, 180, 180, 180);
            // Minimize: horizontal line
            dl->AddLine(ImVec2(wb_x + 8, wb_y + 14), ImVec2(wb_x + 20, wb_y + 14), wb_col, 1.5f);
            // Maximize: square outline
            dl->AddRect(ImVec2(wb_x + 36, wb_y + 8), ImVec2(wb_x + 48, wb_y + 20), wb_col, 0.0f, 0, 1.5f);
            // Close: X cross
            dl->AddLine(ImVec2(wb_x + 64, wb_y + 8), ImVec2(wb_x + 76, wb_y + 20), wb_col, 1.5f);
            dl->AddLine(ImVec2(wb_x + 76, wb_y + 8), ImVec2(wb_x + 64, wb_y + 20), wb_col, 1.5f);
        }

        // Web Config click region (must be BEFORE drag regions)
        {
            ImGui::SetCursorPos(ImVec2(185, 4));
            if (ImGui::InvisibleButton("##WebConfig", ImVec2(78, 20))) {
                ShellExecuteW(nullptr, L"open", L"http://127.0.0.1:8080", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + 185, wp.y + 19);
                dl->AddLine(p, ImVec2(p.x + 78, p.y), col_emerald_dim);
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        // Draggable title bar: two regions with gap for Web button
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::InvisibleButton("##TitleDragL", ImVec2(183, 28));
        bool drag_l = ImGui::IsItemHovered();
        ImGui::SetCursorPos(ImVec2(265, 0));
        ImGui::InvisibleButton("##TitleDragR", ImVec2(W - 170 - 265, 28));
        bool drag_r = ImGui::IsItemHovered();
        if ((drag_l || drag_r) && ImGui::IsMouseClicked(0)) {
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

        // AIM button click region
        {
            ImGui::SetCursorPos(ImVec2(W - 164, 4));
            if (ImGui::InvisibleButton("##AimToggle", ImVec2(68, 20))) {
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
        }

        // Window button click regions: minimize, maximize(no-op), close
        {
            ImGui::SetCursorPos(ImVec2(W - 84, 0));
            if (ImGui::InvisibleButton("##WinMin", ImVec2(28, 28))) {
                ShowWindow(hwnd, SW_MINIMIZE);
            }
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + W - 84, wp.y);
                dl->AddRectFilled(p, ImVec2(p.x + 28, p.y + 28), IM_COL32(255, 255, 255, 20));
            }

            ImGui::SetCursorPos(ImVec2(W - 56, 0));
            ImGui::InvisibleButton("##WinMax", ImVec2(28, 28)); // no-op
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + W - 56, wp.y);
                dl->AddRectFilled(p, ImVec2(p.x + 28, p.y + 28), IM_COL32(255, 255, 255, 20));
            }

            ImGui::SetCursorPos(ImVec2(W - 28, 0));
            if (ImGui::InvisibleButton("##WinClose", ImVec2(28, 28))) {
                done = true;
            }
            if (ImGui::IsItemHovered()) {
                ImVec2 p(wp.x + W - 28, wp.y);
                dl->AddRectFilled(p, ImVec2(p.x + 28, p.y + 28), IM_COL32(200, 40, 40, 180));
            }
        }

        // ===== 3-COLUMN BODY (y=28 to y=456) =====
        float body_y = wp.y + 28;
        float body_h = H - 28 - 24; // title=28, bottom=24
        float col_left_w = 240.0f;
        float col_right_w = 200.0f;
        float col_center_w = W - col_left_w - col_right_w;

        // ===== LEFT COLUMN: CONTROLS (x=0..240) =====
        {
            float lx = wp.x + 6;
            float ly = body_y + 4;
            float lw = col_left_w - 12;

            // --- Section 1: AIM SETTINGS ---
            {
                float sh = 108;
                draw_section(lx, ly, lw, sh, "AIM SETTINGS");
                // Active/off badge
                const char* badge = cur_cfg.enableaim ? "ACTIVE" : "OFF";
                ImVec2 bts = ImGui::CalcTextSize(badge);
                ImU32 badge_bg = cur_cfg.enableaim ? IM_COL32(16, 185, 129, 40) : IM_COL32(239, 68, 68, 40);
                ImU32 badge_fg = cur_cfg.enableaim ? col_emerald : col_red;
                dl->AddRectFilled(ImVec2(lx + lw - bts.x - 18, ly + 4), ImVec2(lx + lw - 4, ly + 18), badge_bg, 8.0f);
                dl->AddText(ImVec2(lx + lw - bts.x - 11, ly + 5), badge_fg, badge);

                float bar_x = lx + 60;
                float bar_w = lw - 100;
                char vt[16];

                std::snprintf(vt, sizeof(vt), "%.1f", static_cast<double>(cur_cfg.fovsize));
                draw_bar(bar_x, ly + 22, bar_w, 8, cur_cfg.fovsize / 200.0f, "FOV", vt);

                std::snprintf(vt, sizeof(vt), "%.1f", static_cast<double>(cur_cfg.deadzone_fovsize));
                draw_bar(bar_x, ly + 38, bar_w, 8, cur_cfg.deadzone_fovsize / 30.0f, "DZ", vt);

                std::snprintf(vt, sizeof(vt), "%.0f", static_cast<double>(cur_cfg.abcurves_max_step));
                draw_bar(bar_x, ly + 54, bar_w, 8, cur_cfg.abcurves_max_step / 100.0f, "Step", vt);

                // Target type
                const char* tgt_label = cur_cfg.aim_type.c_str();
                dl->AddText(ImVec2(lx + 8, ly + 72), col_dim, "Target:");
                dl->AddText(ImVec2(lx + 60, ly + 72), col_text, tgt_label);

                ly += sh + 6;
            }

            // --- Section 2: MODE ---
            {
                float sh = 118;
                draw_section(lx, ly, lw, sh, "MODE");
                // Badge with current mode
                ImVec2 mts = ImGui::CalcTextSize(cur_cfg.mode.c_str());
                dl->AddRectFilled(ImVec2(lx + lw - mts.x - 18, ly + 4), ImVec2(lx + lw - 4, ly + 18),
                                  IM_COL32(16, 185, 129, 30), 8.0f);
                dl->AddText(ImVec2(lx + lw - mts.x - 11, ly + 5), col_emerald_dim, cur_cfg.mode.c_str());

                // 1x4 mode grid
                static const char* mode_names[4] = {"ABCurves", "Normal", "WindMouse", "Flick"};
                static const char* mode_short[4] = {"AB", "Nrm", "Wnd", "Flk"};
                float bw = (lw - 24) / 4.0f;
                float bh = 18.0f;
                for (int i = 0; i < 4; ++i) {
                    int col = i;
                    int row = 0;
                    float bx = lx + 6 + col * (bw + 2);
                    float by = ly + 22 + row * (bh + 3);
                    bool active = (cur_cfg.mode == mode_names[i]);

                    ImU32 btn_bg = active ? IM_COL32(16, 185, 129, 40) : IM_COL32(228, 228, 231, 8);
                    ImU32 btn_bd = active ? col_emerald_dim : IM_COL32(228, 228, 231, 20);
                    ImU32 btn_tx = active ? col_emerald : col_dim;

                    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), btn_bg, 5.0f);
                    dl->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), btn_bd, 5.0f);
                    ImVec2 ts = ImGui::CalcTextSize(mode_short[i]);
                    dl->AddText(ImVec2(bx + (bw - ts.x) * 0.5f, by + (bh - ts.y) * 0.5f), btn_tx, mode_short[i]);
                }

                // Speed X/Y bars
                char sx_txt[16], sy_txt[16];
                std::snprintf(sx_txt, sizeof(sx_txt), "%.2f", static_cast<double>(cur_cfg.abcurves_x_speed));
                std::snprintf(sy_txt, sizeof(sy_txt), "%.2f", static_cast<double>(cur_cfg.abcurves_y_speed));
                float bar_x = lx + 60;
                float bar_w = lw - 100;
                draw_bar(bar_x, ly + 72, bar_w, 8, cur_cfg.abcurves_x_speed / 5.0f, "SpX", sx_txt);
                draw_bar(bar_x, ly + 88, bar_w, 8, cur_cfg.abcurves_y_speed / 5.0f, "SpY", sy_txt);

                // Mode buttons are display-only here; mode clicks use mode grid invisible buttons below
                ly += sh + 6;
            }

            // --- Section 3: SUBSYSTEMS ---
            {
                float sh = 40;
                draw_section(lx, ly, lw, sh, "SUBSYSTEMS");

                auto sub_row = [&](float y, const char* label, bool on) {
                    dl->AddText(ImVec2(lx + 8, y), col_dim, label);
                    ImU32 sc = on ? col_emerald : col_red;
                    dl->AddText(ImVec2(lx + 70, y), sc, on ? "ON" : "OFF");
                };
                sub_row(ly + 22, "Trig:", cur_cfg.trigger_enabled);
            }

            // Mode grid click regions
            {
                static const char* mode_names[4] = {"ABCurves", "Normal", "WindMouse", "Flick"};
                float bw = (lw - 24) / 4.0f;
                float bh = 18.0f;
                // ly was advanced past aim settings; recalculate mode section y
                float mode_y = body_y + 4 + 108 + 4; // after aim section
                for (int i = 0; i < 4; ++i) {
                    int col = i;
                    int row = 0;
                    float bx = 6 + 6 + col * (bw + 2); // relative to window
                    float by = (mode_y - wp.y) + 22 + row * (bh + 3);
                    char btn_id[32];
                    std::snprintf(btn_id, sizeof(btn_id), "##mode_%d", i);
                    ImGui::SetCursorPos(ImVec2(bx, by));
                    if (ImGui::InvisibleButton(btn_id, ImVec2(bw, bh))) {
                        config_store.mutate([&](AppConfig& c) { c.mode = mode_names[i]; });
                        config_store.save(config_store.loaded_path());
                        web_server.notify_config_updated();
                    }
                }
            }
        }

        // ===== CENTER COLUMN: UDP PREVIEW + SPARKLINE (x=240..520) =====
        {
            float cx_start = wp.x + col_left_w;
            float cy_start = body_y + 4;
            float cw = col_center_w;
            float spark_total = 60.0f; // height reserved for sparkline
            float preview_h = body_h - spark_total - 8;

            // --- UDP PREVIEW panel ---
            bool preview_on = cur_cfg.show_preview;
            draw_section(cx_start, cy_start, cw, preview_h, "UDP PREVIEW");

            // Toggle button in section header (right side)
            {
                const float btn_w = 32.0f, btn_h = 14.0f;
                float bx = cx_start + cw - btn_w - 8;
                float by = cy_start + 4;
                ImGui::SetCursorPos(ImVec2(bx - wp.x, by - wp.y));
                if (ImGui::InvisibleButton("##PreviewToggle", ImVec2(btn_w, btn_h))) {
                    preview_on = !preview_on;
                    engine.set_show_preview(preview_on);
                    config_store.mutate([&](AppConfig& c) { c.show_preview = preview_on; });
                    config_store.save(config_store.loaded_path());
                    web_server.notify_config_updated();
                }
                ImU32 btn_bg = preview_on ? IM_COL32(16, 185, 129, 200) : IM_COL32(220, 38, 38, 160);
                bool hovered = ImGui::IsItemHovered();
                if (hovered) btn_bg = preview_on ? IM_COL32(16, 185, 129, 255) : IM_COL32(220, 38, 38, 220);
                dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + btn_w, by + btn_h), btn_bg, 3.0f);
                const char* lbl = preview_on ? "ON" : "OFF";
                ImVec2 ts = ImGui::CalcTextSize(lbl);
                dl->AddText(ImVec2(bx + (btn_w - ts.x) * 0.5f, by + (btn_h - ts.y) * 0.5f),
                            IM_COL32(255, 255, 255, 255), lbl);
            }

            {
                float py = cy_start + 24;
                float px = cx_start + 12;
                float avail_w = cw - 24;
                char buf[64];

                if (!preview_on) {
                    dl->AddText(ImVec2(px, py), col_dim, "Preview disabled");
                    py += 16;
                    dl->AddText(ImVec2(px, py), IM_COL32(228, 228, 231, 60), "Reduces UDP load");
                } else if (t.udp_connected) {
                    // Fetch latest preview frame from engine
                    PreviewFrameRgba pf;
                    if (engine.copy_preview_if_newer(preview_seq, pf)) {
                        preview_seq = pf.seq;
                        preview_tex.update(pf);
                    }

                    // Render preview image if available
                    if (preview_tex.srv && preview_tex.width > 0) {
                        float img_w = static_cast<float>(preview_tex.width);
                        float img_h = static_cast<float>(preview_tex.height);
                        float max_img_h = preview_h - 80;
                        float scale = std::min(avail_w / img_w, max_img_h / img_h);
                        if (scale > 0.0f) {
                            float draw_w = img_w * scale;
                            float draw_h = img_h * scale;
                            float img_x = cx_start + (cw - draw_w) * 0.5f;
                            ImGui::SetCursorPos(ImVec2(img_x - wp.x, py - wp.y));
                            ImGui::Image((ImTextureID)(uintptr_t)preview_tex.srv, ImVec2(draw_w, draw_h));
                            py += draw_h + 4;
                        }
                    }

                    // Compact info below image
                    dl->AddCircleFilled(ImVec2(px + 5, py + 6), 3.0f, col_emerald, 12);
                    std::snprintf(buf, sizeof(buf), "%dx%d  %.0ffps  %d tgt",
                                  t.frame_width, t.frame_height, t.rx_fps, t.target_count);
                    dl->AddText(ImVec2(px + 14, py), col_dim, buf);
                } else {
                    float pulse = 0.5f + 0.5f * sinf(static_cast<float>(ImGui::GetTime()) * 2.0f);
                    int alpha = static_cast<int>(80 + 175 * pulse);
                    dl->AddCircleFilled(ImVec2(px + 5, py + 6), 3.0f, IM_COL32(245, 158, 11, alpha), 12);
                    dl->AddText(ImVec2(px + 16, py), IM_COL32(245, 158, 11, alpha), "Waiting for connection...");
                    py += 20;
                    if (!t.udp_endpoint.empty()) {
                        dl->AddText(ImVec2(px, py), col_dim, "Endpoint:");
                        dl->AddText(ImVec2(px + 70, py), col_dim, t.udp_endpoint.c_str());
                    }
                }
            }

            // --- Sparkline: pipeline latency ---
            static float lag_history[50] = {};
            static int lag_idx = 0;
            lag_history[lag_idx] = static_cast<float>(t.effective_lag_ms);
            lag_idx = (lag_idx + 1) % 50;

            float spark_y = cy_start + preview_h + 4;
            float spark_h = spark_total - 4;

            dl->AddRectFilled(ImVec2(cx_start, spark_y), ImVec2(cx_start + cw, spark_y + spark_h),
                              IM_COL32(8, 10, 14, 255), 6.0f);
            dl->AddText(ImVec2(cx_start + 4, spark_y + 2), col_dim, "PIPELINE LATENCY");

            float max_lag = 1.0f;
            for (int i = 0; i < 50; ++i)
                if (lag_history[i] > max_lag) max_lag = lag_history[i];

            float bar_total_w = cw - 8;
            float bar_w = bar_total_w / 50.0f;
            float spark_draw_y = spark_y + 14;
            float spark_draw_h = spark_h - 18;
            for (int i = 0; i < 50; ++i) {
                int idx = (lag_idx + i) % 50;
                float ratio = lag_history[idx] / max_lag;
                float bh = spark_draw_h * ratio;
                float bx = cx_start + 4 + i * bar_w;
                int alpha = 100 + static_cast<int>(155 * ratio);
                dl->AddRectFilled(ImVec2(bx, spark_draw_y + spark_draw_h - bh),
                                  ImVec2(bx + bar_w - 1, spark_draw_y + spark_draw_h),
                                  IM_COL32(16, 185, 129, alpha), 2.0f, ImDrawFlags_RoundCornersTop);
            }
        }

        // ===== RIGHT COLUMN: METRICS (x=520..720) =====
        {
            float rx = wp.x + col_left_w + col_center_w + 4;
            float ry = body_y + 4;
            float rw = col_right_w - 10;
            char buf[64];

            // --- Card 1: Performance ---
            {
                float ch = 68;
                draw_section(rx, ry, rw, ch, "PERFORMANCE");

                std::snprintf(buf, sizeof(buf), "%.1f", t.rx_fps);
                dl->AddText(ImVec2(rx + 8, ry + 20), col_text, "FPS:");
                dl->AddText(ImVec2(rx + 50, ry + 20), col_emerald, buf);

                std::snprintf(buf, sizeof(buf), "%.1f", t.track_fps);
                dl->AddText(ImVec2(rx + 110, ry + 20), col_dim, "Trk:");
                dl->AddText(ImVec2(rx + 140, ry + 20), col_text, buf);

                std::snprintf(buf, sizeof(buf), "%llu", static_cast<unsigned long long>(t.drained_drops + t.reassembly_drops));
                dl->AddText(ImVec2(rx + 8, ry + 36), col_dim, "Drops:");
                dl->AddText(ImVec2(rx + 60, ry + 36), (t.drained_drops + t.reassembly_drops) > 0 ? col_amber : col_text, buf);

                std::snprintf(buf, sizeof(buf), "%d", t.target_count);
                dl->AddText(ImVec2(rx + 8, ry + 50), col_dim, "Targets:");
                dl->AddText(ImVec2(rx + 70, ry + 50), t.target_count > 0 ? col_emerald : col_dim, buf);

                ry += ch + 6;
            }

            // --- Card 2: Pipeline ---
            {
                float ch = t.profiling_enabled ? 136 : 108;
                draw_section(rx, ry, rw, ch, "PIPELINE");

                // "F" toggle badge
                {
                    const char* plbl = t.profiling_enabled ? "AVG" : "NOW";
                    ImVec2 pts = ImGui::CalcTextSize(plbl);
                    ImU32 pbg = t.profiling_enabled ? IM_COL32(16, 185, 129, 30) : IM_COL32(228, 228, 231, 15);
                    ImU32 pfg = t.profiling_enabled ? col_emerald_dim : col_dim;
                    dl->AddRectFilled(ImVec2(rx + rw - pts.x - 18, ry + 4), ImVec2(rx + rw - 4, ry + 18), pbg, 8.0f);
                    dl->AddText(ImVec2(rx + rw - pts.x - 11, ry + 5), pfg, plbl);
                }

                if (t.profiling_enabled) {
                    auto pipe_row = [&](float y, const char* label, double now_ms, double avg_ms) {
                        char v[32];
                        std::snprintf(v, sizeof(v), "%.2f  avg %.2f", now_ms, avg_ms);
                        dl->AddText(ImVec2(rx + 8, y), col_dim, label);
                        dl->AddText(ImVec2(rx + 60, y), col_text, v);
                    };
                    pipe_row(ry + 20, "Dec:", t.decode_ms, t.avg_decode_ms);
                    pipe_row(ry + 34, "Det:", t.detect_ms, t.avg_detect_ms);
                    pipe_row(ry + 48, "Aim:", t.aim_ms, t.avg_aim_ms);

                    char total_buf[48];
                    std::snprintf(total_buf, sizeof(total_buf), "avg %.2f  max %.1f",
                                  t.avg_total_ms, t.max_total_ms);
                    dl->AddText(ImVec2(rx + 8, ry + 64), col_emerald_dim, "Total:");
                    dl->AddText(ImVec2(rx + 60, ry + 64), col_emerald, total_buf);

                    auto pipe_row2 = [&](float y, const char* label, double val_ms) {
                        char v[16];
                        std::snprintf(v, sizeof(v), "%.2fms", val_ms);
                        dl->AddText(ImVec2(rx + 8, y), col_dim, label);
                        dl->AddText(ImVec2(rx + 60, y), col_text, v);
                    };
                    pipe_row2(ry + 82, "FrmAge:", t.frame_age_ms);
                    pipe_row2(ry + 96, "EffLag:", t.effective_lag_ms);
                    pipe_row2(ry + 110, "1kHz:", t.tick_1khz_ms);
                } else {
                    auto pipe_row = [&](float y, const char* label, double val_ms) {
                        char v[16];
                        std::snprintf(v, sizeof(v), "%.2fms", val_ms);
                        dl->AddText(ImVec2(rx + 8, y), col_dim, label);
                        dl->AddText(ImVec2(rx + 80, y), col_text, v);
                    };
                    pipe_row(ry + 20, "Decode:", t.decode_ms);
                    pipe_row(ry + 34, "Detect:", t.detect_ms);
                    pipe_row(ry + 48, "Aim:", t.aim_ms);
                    pipe_row(ry + 62, "FrmAge:", t.frame_age_ms);
                    pipe_row(ry + 76, "EffLag:", t.effective_lag_ms);
                    pipe_row(ry + 90, "1kHz:", t.tick_1khz_ms);
                }

                ry += ch + 6;
            }

            // --- Card 3: Connection ---
            {
                float ch = 72;
                draw_section(rx, ry, rw, ch, "CONNECTION");

                dl->AddText(ImVec2(rx + 8, ry + 20), col_dim, "UDP:");
                dl->AddText(ImVec2(rx + 50, ry + 20), t.udp_connected ? col_text : col_red,
                            t.udp_endpoint.empty() ? "---" : t.udp_endpoint.c_str());

                dl->AddText(ImVec2(rx + 8, ry + 34), col_dim, "Serial:");
                dl->AddText(ImVec2(rx + 60, ry + 34), t.mouse_connected ? col_text : col_red,
                            t.mouse_port.empty() ? "---" : t.mouse_port.c_str());

                dl->AddText(ImVec2(rx + 8, ry + 48), col_dim, "ABCurves:");
                dl->AddText(ImVec2(rx + 75, ry + 48), t.abcurves_ready ? col_emerald : col_dim,
                            t.abcurves_status.empty() ? "---" : t.abcurves_status.c_str());

                ry += ch + 6;
            }

            // --- Card 4: MAKCU Mouse Buttons ---
            {
                float ch = 56;
                draw_section(rx, ry, rw, ch, "MAKCU BUTTONS");

                static const char* btn_labels[5] = {"L", "R", "M", "S4", "S5"};
                float btn_w = 32.0f;
                float btn_h = 28.0f;
                float gap = 2.0f;
                float total_w = 5 * btn_w + 4 * gap;
                float start_x = rx + (rw - total_w) * 0.5f;
                float by = ry + 22;
                for (int i = 0; i < 5; ++i) {
                    float bx = start_x + i * (btn_w + gap);
                    bool pressed = engine.is_mouse_button_pressed(i);
                    ImU32 bg = pressed ? IM_COL32(16, 185, 129, 200) : IM_COL32(18, 19, 22, 255);
                    ImU32 bd = pressed ? col_emerald : IM_COL32(46, 48, 56, 255);
                    ImU32 tx = pressed ? IM_COL32(240, 253, 250, 255) : IM_COL32(140, 144, 156, 255);
                    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + btn_w, by + btn_h), bg, 6.0f);
                    dl->AddRect(ImVec2(bx, by), ImVec2(bx + btn_w, by + btn_h), bd, 6.0f);
                    ImVec2 ts = ImGui::CalcTextSize(btn_labels[i]);
                    dl->AddText(ImVec2(bx + (btn_w - ts.x) * 0.5f, by + (btn_h - ts.y) * 0.5f), tx, btn_labels[i]);
                }
            }
        }

        // ===== BOTTOM BAR (y=456..480) =====
        {
            float bar_y = wp.y + H - 24;
            dl->AddLine(ImVec2(wp.x, bar_y), ImVec2(wp.x + W, bar_y), col_border);
            dl->AddRectFilled(ImVec2(wp.x, bar_y), ImVec2(wp.x + W, wp.y + H), IM_COL32(14, 14, 16, 255));

            // Profile chips
            profiles = config_store.list_profiles();
            std::string active_prof = config_store.active_profile();
            float chip_x = wp.x + 8;
            for (size_t i = 0; i < profiles.size() && i < 6; ++i) {
                bool sel = (profiles[i] == active_prof);
                ImVec2 ts = ImGui::CalcTextSize(profiles[i].c_str());
                float cw = ts.x + 14;
                float cy = bar_y + 3;

                ImU32 chip_bg = sel ? IM_COL32(16, 185, 129, 40) : IM_COL32(228, 228, 231, 8);
                ImU32 chip_bd = sel ? col_emerald_dim : IM_COL32(228, 228, 231, 20);
                ImU32 chip_tx = sel ? col_emerald : col_dim;
                dl->AddRectFilled(ImVec2(chip_x, cy), ImVec2(chip_x + cw, cy + 18), chip_bg, 9.0f);
                dl->AddRect(ImVec2(chip_x, cy), ImVec2(chip_x + cw, cy + 18), chip_bd, 9.0f);
                dl->AddText(ImVec2(chip_x + 7, cy + 2), chip_tx, profiles[i].c_str());

                // Click region for chip
                char chip_id[32];
                std::snprintf(chip_id, sizeof(chip_id), "##chip_%d", static_cast<int>(i));
                ImGui::SetCursorPos(ImVec2(chip_x - wp.x, cy - wp.y));
                if (ImGui::InvisibleButton(chip_id, ImVec2(cw, 18))) {
                    if (config_store.load_profile_overlay(profiles[i])) {
                        web_server.notify_config_updated();
                    }
                }

                chip_x += cw + 4;
            }

            // Hotkey hints on right
            const char* hints = "L/R Profile  U/D Mode  P Pin";
            ImVec2 hts = ImGui::CalcTextSize(hints);
            dl->AddText(ImVec2(wp.x + W - hts.x - 8, bar_y + 5), IM_COL32(228, 228, 231, 50), hints);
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
