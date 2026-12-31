#include "ui_app.hpp"

#include <d3d11.h>
#include <shellapi.h>
#include <tchar.h>
#include <windows.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace mousebot {

namespace {

constexpr int kBaseWinW = 780;
constexpr int kBaseWinH = 540;
constexpr const char* kThemeStateFile = "ui_theme.txt";

ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
float g_dpiScale = 1.0f;
float g_pendingDpiScale = 0.0f;

struct UiFonts {
    ImFont* reg = nullptr;
    ImFont* bold = nullptr;
    ImFont* mono = nullptr;
};

struct UiPalette {
    ImU32 bg;
    ImU32 bg_elev;
    ImU32 sidebar;
    ImU32 card;
    ImU32 card_alt;
    ImU32 hover;
    ImU32 border;
    ImU32 border_hi;
    ImU32 text;
    ImU32 sub;
    ImU32 dim;
    ImU32 mint;
    ImU32 mint_bg;
    ImU32 mint_bd;
    ImU32 amber;
    ImU32 amber_bg;
    ImU32 amber_bd;
    ImU32 red;
    ImU32 red_bg;
    ImU32 red_bd;
    ImU32 cyan;
    ImU32 cyan_bg;
    ImU32 track;
    ImU32 preview_bg;
    float clear_rgba[4];
};

UiPalette make_palette(bool light) {
    if (!light) {
        return UiPalette{
            IM_COL32(11, 14, 20, 255),      // bg         #0B0E14
            IM_COL32(15, 19, 27, 255),      // bg_elev    #0F131B
            IM_COL32(12, 16, 23, 255),      // sidebar    #0C1017
            IM_COL32(18, 23, 34, 255),      // card       #121722
            IM_COL32(23, 30, 43, 255),      // card_alt   #171E2B
            IM_COL32(255, 255, 255, 14),    // hover
            IM_COL32(31, 41, 55, 255),      // border     #1F2937
            IM_COL32(46, 60, 81, 255),      // border_hi  #2E3C51
            IM_COL32(230, 237, 247, 255),   // text       #E6EDF7
            IM_COL32(148, 163, 184, 255),   // sub        #94A3B8
            IM_COL32(100, 116, 139, 255),   // dim        #64748B
            IM_COL32(16, 185, 129, 255),    // mint       #10B981
            IM_COL32(16, 185, 129, 32),     // mint_bg
            IM_COL32(16, 185, 129, 105),    // mint_bd
            IM_COL32(245, 158, 11, 255),    // amber      #F59E0B
            IM_COL32(245, 158, 11, 32),     // amber_bg
            IM_COL32(245, 158, 11, 105),    // amber_bd
            IM_COL32(239, 68, 68, 255),     // red        #EF4444
            IM_COL32(239, 68, 68, 30),      // red_bg
            IM_COL32(239, 68, 68, 98),      // red_bd
            IM_COL32(56, 189, 248, 255),    // cyan       #38BDF8
            IM_COL32(56, 189, 248, 30),     // cyan_bg
            IM_COL32(30, 41, 59, 255),      // track      #1E293B
            IM_COL32(8, 11, 16, 255),       // preview_bg #080B10
            {0.043f, 0.055f, 0.078f, 1.0f}
        };
    }
    return UiPalette{
        IM_COL32(241, 245, 249, 255),       // bg         #F1F5F9
        IM_COL32(232, 238, 245, 255),       // bg_elev    #E8EEF5
        IM_COL32(236, 241, 247, 255),       // sidebar    #ECF1F7
        IM_COL32(255, 255, 255, 255),       // card       #FFFFFF
        IM_COL32(245, 248, 252, 255),       // card_alt   #F5F8FC
        IM_COL32(15, 23, 42, 12),           // hover
        IM_COL32(213, 223, 236, 255),       // border     #D5DFEC
        IM_COL32(183, 198, 218, 255),       // border_hi  #B7C6DA
        IM_COL32(15, 23, 42, 255),          // text       #0F172A
        IM_COL32(71, 85, 105, 255),         // sub        #475569
        IM_COL32(100, 116, 139, 255),       // dim        #64748B
        IM_COL32(5, 150, 105, 255),         // mint       #059669
        IM_COL32(5, 150, 105, 26),          // mint_bg
        IM_COL32(5, 150, 105, 96),          // mint_bd
        IM_COL32(217, 119, 6, 255),         // amber      #D97706
        IM_COL32(217, 119, 6, 26),          // amber_bg
        IM_COL32(217, 119, 6, 96),          // amber_bd
        IM_COL32(220, 38, 38, 255),         // red        #DC2626
        IM_COL32(220, 38, 38, 24),          // red_bg
        IM_COL32(220, 38, 38, 92),          // red_bd
        IM_COL32(2, 132, 199, 255),         // cyan       #0284C7
        IM_COL32(2, 132, 199, 24),          // cyan_bg
        IM_COL32(203, 213, 225, 255),       // track      #CBD5E1
        IM_COL32(248, 250, 252, 255),       // preview_bg #F8FAFC
        {0.945f, 0.961f, 0.976f, 1.0f}
    };
}

bool load_saved_light_theme() {
    std::ifstream in(kThemeStateFile);
    if (!in.is_open()) return false;
    std::string val;
    in >> val;
    return val == "light";
}

void save_light_theme(bool light) {
    std::ofstream out(kThemeStateFile, std::ios::trunc);
    if (out.is_open()) {
        out << (light ? "light" : "dark");
    }
}

void copy_text_to_clipboard(HWND hwnd, const std::string& text) {
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (hMem) {
        void* ptr = GlobalLock(hMem);
        if (ptr) {
            std::memcpy(ptr, text.c_str(), text.size() + 1);
            GlobalUnlock(hMem);
            if (!SetClipboardData(CF_TEXT, hMem)) {
                GlobalFree(hMem);
            }
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

void try_enable_win11_rounded_corners(HWND hwnd) {
    // DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2 (harmless no-op on Win10)
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using FnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = reinterpret_cast<FnDwmSetAttr>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (fn) {
        const DWORD pref = 2; // DWMWCP_ROUND
        fn(hwnd, 33, &pref, sizeof(pref));
    }
    FreeLibrary(dwm);
}

bool file_exists_a(const char* path) {
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

UiFonts load_tactical_fonts(ImGuiIO& io, float scale) {
    io.Fonts->Clear();
    UiFonts out{};

    auto add_ttf = [&](const char* path, float px) -> ImFont* {
        if (!file_exists_a(path)) return nullptr;
        ImFontConfig fc;
        fc.OversampleH = 3;
        fc.OversampleV = 2;
        fc.PixelSnapH = true;
        return io.Fonts->AddFontFromFileTTF(path, std::round(px * scale), &fc);
    };

    out.reg = add_ttf("C:\\Windows\\Fonts\\segoeui.ttf", 14.5f);
    out.bold = add_ttf("C:\\Windows\\Fonts\\seguisb.ttf", 14.5f);
    out.mono = add_ttf("C:\\Windows\\Fonts\\CascadiaMono.ttf", 13.5f);
    if (!out.mono) {
        out.mono = add_ttf("C:\\Windows\\Fonts\\consola.ttf", 13.5f);
    }

    if (!out.reg && !out.bold) {
        out.reg = io.Fonts->AddFontDefault();
    }
    if (!out.reg) out.reg = out.bold;
    if (!out.bold) out.bold = out.reg;
    if (!out.mono) out.mono = out.reg;

    io.Fonts->Build();
    return out;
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
    case WM_DPICHANGED: {
        const UINT new_dpi = HIWORD(wParam);
        if (new_dpi > 0) {
            g_pendingDpiScale = std::clamp(static_cast<float>(new_dpi) / 96.0f, 1.0f, 2.5f);
        }
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested) {
            SetWindowPos(hWnd, nullptr,
                         suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void apply_tactical_imgui_style(bool light, float scale) {
    ImGuiStyle& st = ImGui::GetStyle();
    st = ImGuiStyle{};
    if (light) ImGui::StyleColorsLight(&st);
    else ImGui::StyleColorsDark(&st);

    st.WindowRounding = 0.0f;
    st.WindowBorderSize = 0.0f;
    st.FrameRounding = 6.0f * scale;
    st.ChildRounding = 8.0f * scale;
    st.PopupRounding = 8.0f * scale;
    st.GrabRounding = 6.0f * scale;
    st.WindowPadding = ImVec2(0, 0);
    st.FramePadding = ImVec2(8.0f * scale, 5.0f * scale);
    st.ItemSpacing = ImVec2(8.0f * scale, 8.0f * scale);

    if (!light) {
        st.Colors[ImGuiCol_WindowBg] = ImVec4(0.043f, 0.055f, 0.078f, 1.00f);
        st.Colors[ImGuiCol_PopupBg]  = ImVec4(0.071f, 0.090f, 0.133f, 0.98f);
        st.Colors[ImGuiCol_Border]   = ImVec4(0.180f, 0.235f, 0.318f, 1.00f);
        st.Colors[ImGuiCol_Text]     = ImVec4(0.902f, 0.929f, 0.969f, 1.00f);
    } else {
        st.Colors[ImGuiCol_WindowBg] = ImVec4(0.945f, 0.961f, 0.976f, 1.00f);
        st.Colors[ImGuiCol_PopupBg]  = ImVec4(1.000f, 1.000f, 1.000f, 0.98f);
        st.Colors[ImGuiCol_Border]   = ImVec4(0.718f, 0.776f, 0.855f, 1.00f);
        st.Colors[ImGuiCol_Text]     = ImVec4(0.059f, 0.090f, 0.165f, 1.00f);
    }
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

const char* short_mouse_key_label(int idx) {
    static constexpr const char* kKeys[5] = {"M1", "M2", "M3", "M4", "M5"};
    if (idx < 0 || idx >= 5) return "M5";
    return kKeys[idx];
}

std::string strip_http_scheme(const std::string& url) {
    if (url.rfind("http://", 0) == 0) return url.substr(7);
    if (url.rfind("https://", 0) == 0) return url.substr(8);
    return url;
}

void draw_font_text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 col, const char* text) {
    if (font) {
        dl->AddText(font, font->FontSize, pos, col, text);
    } else {
        dl->AddText(pos, col, text);
    }
}

ImVec2 calc_font_text_size(ImFont* font, const char* text) {
    if (font) {
        return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text);
    }
    return ImGui::CalcTextSize(text);
}

void draw_clipped_font_text(ImDrawList* dl, ImFont* font, ImVec2 pos, float max_w, ImU32 col, const char* text) {
    if (max_w <= 4.0f) return;
    const ImVec2 sz = calc_font_text_size(font, text);
    if (sz.x <= max_w) {
        draw_font_text(dl, font, pos, col, text);
        return;
    }
    ImVec4 clip(pos.x, pos.y, pos.x + max_w, pos.y + sz.y + 4.0f);
    if (font) {
        dl->AddText(font, font->FontSize, pos, col, text, nullptr, 0.0f, &clip);
    } else {
        dl->PushClipRect(ImVec2(clip.x, clip.y), ImVec2(clip.z, clip.w), true);
        dl->AddText(pos, col, text);
        dl->PopClipRect();
    }
}

} // namespace

int run_ui_app(ConfigStore& config_store, TrackerEngine& engine, LocalWebServer& web_server) {
    ImGui_ImplWin32_EnableDpiAwareness();

    HMONITOR primary_mon = MonitorFromPoint(POINT{180, 140}, MONITOR_DEFAULTTOPRIMARY);
    g_dpiScale = std::clamp(ImGui_ImplWin32_GetDpiScaleForMonitor(primary_mon), 1.0f, 2.5f);
    float S = g_dpiScale;

    WNDCLASSEXW wc{sizeof(wc), CS_CLASSDC, wnd_proc, 0L, 0L,
                   GetModuleHandle(nullptr), nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr,
                   L"MousebotCppWnd", nullptr};
    RegisterClassExW(&wc);

    const int init_w = static_cast<int>(std::round(kBaseWinW * S));
    const int init_h = static_cast<int>(std::round(kBaseWinH * S));

    HWND hwnd = CreateWindowW(wc.lpszClassName, L"MousebotCpp",
                              WS_POPUP | WS_VISIBLE, 160, 120, init_w, init_h,
                              nullptr, nullptr, wc.hInstance, nullptr);

    if (!create_device_d3d(hwnd)) {
        cleanup_device_d3d();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    try_enable_win11_rounded_corners(hwnd);
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    bool light_theme = load_saved_light_theme();
    apply_tactical_imgui_style(light_theme, S);
    UiFonts fonts = load_tactical_fonts(io, S);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    std::vector<std::string> profiles = config_store.list_profiles();
    if (profiles.empty()) profiles.push_back("Default");
    int profile_idx = 0;
    double profile_saved_at = -10.0;
    bool profile_save_ok = false;

    double status_flash_at = -10.0;
    std::string status_flash_msg;

    auto trigger_flash = [&](const std::string& msg) {
        status_flash_msg = msg;
        status_flash_at = ImGui::GetTime();
    };

    D3DPreviewTexture preview_tex;
    uint64_t preview_seq = 0;

    bool dragging = false;
    POINT drag_offset{};
    bool pinned = false;
    int active_tab = 0; // 0 = Overview, 1 = Live Preview

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_pendingDpiScale > 0.0f && std::abs(g_pendingDpiScale - S) > 0.01f) {
            g_dpiScale = g_pendingDpiScale;
            S = g_dpiScale;
            g_pendingDpiScale = 0.0f;
            ImGui_ImplDX11_InvalidateDeviceObjects();
            apply_tactical_imgui_style(light_theme, S);
            fonts = load_tactical_fonts(io, S);
            ImGui_ImplDX11_CreateDeviceObjects();
        } else {
            g_pendingDpiScale = 0.0f;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Profile/mode switching via Left/Right Arrow keys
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
                    trigger_flash("Profile: " + profiles[profile_idx]);
                }
            } else {
                static constexpr const char* kModes[5] = {"ABCurves", "Normal", "WindMouse", "PID", "Flick"};
                config_store.mutate([&](AppConfig& cur) {
                    int mi = 0;
                    for (int i = 0; i < 5; ++i) {
                        if (cur.mode == kModes[i]) mi = i;
                    }
                    cur.mode = kModes[(mi + step + 5) % 5];
                });
                config_store.save(config_store.loaded_path());
                web_server.notify_config_updated();
            }
        }

        const UiPalette P = make_palette(light_theme);

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        constexpr ImGuiWindowFlags kWinFlags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

        ImGui::Begin("##MainContent", nullptr, kWinFlags);

        const EngineTelemetry t = engine.telemetry();
        const AppConfig cur_cfg = config_store.snapshot();

        const bool is_toggle = (cur_cfg.aimbot_activation_type == "toggle");
        const bool toggle_on = engine.is_aim_toggle_active();
        const bool aim_armed = engine.is_aim_armed();

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = vp->WorkPos;
        const float W = vp->WorkSize.x;
        const float H = vp->WorkSize.y;
        const float R = 8.0f * S;

        // Subtle crisp outer 1px border (zero neon glow)
        dl->AddRectFilled(wp, ImVec2(wp.x + W, wp.y + H), P.bg);

        // Helper: Small interactive action button inside cards/titlebar
        auto draw_small_btn = [&](const char* id, float x, float y, float h, const char* label,
                                  ImU32 accent_tx = 0, ImU32 accent_bg = 0, ImU32 accent_bd = 0,
                                  ImFont* fnt = nullptr) -> bool {
            ImFont* use_f = fnt ? fnt : fonts.bold;
            const ImVec2 ts = calc_font_text_size(use_f, label);
            const float pad_x = 9.0f * S;
            const float w = ts.x + pad_x * 2.0f;

            ImGui::SetCursorPos(ImVec2(x - wp.x, y - wp.y));
            const bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
            const bool hov = ImGui::IsItemHovered();

            const ImU32 bg = accent_bg ? accent_bg : P.card_alt;
            const ImU32 bd = hov ? P.border_hi : (accent_bd ? accent_bd : P.border);
            const ImU32 tx = accent_tx ? accent_tx : (hov ? P.text : P.sub);

            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), bg, 5.0f * S);
            if (hov) {
                dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), P.hover, 5.0f * S);
            }
            dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), bd, 5.0f * S, 0, 1.0f);
            draw_font_text(dl, use_f, ImVec2(x + pad_x, y + (h - ts.y) * 0.5f), tx, label);
            return clicked;
        };

        // ==================== TITLE BAR (38px * S) ====================
        const float tb_h = std::round(38.0f * S);
        {
            dl->AddRectFilled(wp, ImVec2(wp.x + W, wp.y + tb_h), P.bg_elev);
            dl->AddLine(ImVec2(wp.x, wp.y + tb_h - 1.0f), ImVec2(wp.x + W, wp.y + tb_h - 1.0f), P.border);

            // Brand dot + MOUSEBOT + version badge
            const float cy_mid = wp.y + tb_h * 0.5f;
            dl->AddCircleFilled(ImVec2(wp.x + 16.0f * S, cy_mid), 4.5f * S, P.mint, 16);

            const char* brand_txt = "MOUSEBOT";
            const ImVec2 bsz = calc_font_text_size(fonts.bold, brand_txt);
            const float bx = wp.x + 28.0f * S;
            draw_font_text(dl, fonts.bold, ImVec2(bx, cy_mid - bsz.y * 0.5f), P.text, brand_txt);

            const char* ver_txt = "v2.0";
            const ImVec2 vsz = calc_font_text_size(fonts.mono, ver_txt);
            const float vx = bx + bsz.x + 8.0f * S;
            const float vw = vsz.x + 12.0f * S;
            const float vh = 18.0f * S;
            dl->AddRectFilled(ImVec2(vx, cy_mid - vh * 0.5f), ImVec2(vx + vw, cy_mid + vh * 0.5f), P.mint_bg, 4.0f * S);
            dl->AddRect(ImVec2(vx, cy_mid - vh * 0.5f), ImVec2(vx + vw, cy_mid + vh * 0.5f), P.mint_bd, 4.0f * S);
            draw_font_text(dl, fonts.mono, ImVec2(vx + 6.0f * S, cy_mid - vsz.y * 0.5f), P.mint, ver_txt);

            // Subtitle or temporary action feedback flash
            const double now_t = ImGui::GetTime();
            const float sub_x = vx + vw + 10.0f * S;
            if (now_t - status_flash_at < 2.0 && !status_flash_msg.empty()) {
                const ImVec2 fsz = calc_font_text_size(fonts.reg, status_flash_msg.c_str());
                draw_font_text(dl, fonts.reg, ImVec2(sub_x, cy_mid - fsz.y * 0.5f), P.mint, status_flash_msg.c_str());
            } else {
                const char* sub_txt = "Tactical Precision HUD";
                const ImVec2 ssz = calc_font_text_size(fonts.reg, sub_txt);
                draw_font_text(dl, fonts.reg, ImVec2(sub_x, cy_mid - ssz.y * 0.5f), P.dim, sub_txt);
            }

            // Right window controls: [Pin] [Light/Dark] | [Min] [Close]
            const float win_btns_w = 72.0f * S;
            const float ctrl_h = 24.0f * S;
            const float ctrl_y = cy_mid - ctrl_h * 0.5f;

            const char* theme_lbl = light_theme ? "Dark" : "Light";
            const float theme_w = calc_font_text_size(fonts.bold, theme_lbl).x + 18.0f * S;
            const float pin_lbl_w = calc_font_text_size(fonts.bold, pinned ? "Pinned" : "Pin").x + 18.0f * S;

            const float theme_x = wp.x + W - win_btns_w - 8.0f * S - theme_w;
            const float pin_x = theme_x - 6.0f * S - pin_lbl_w;

            // Drag region leaves right buttons clickable
            const float drag_w = std::max(120.0f, (pin_x - wp.x) - 6.0f * S);
            ImGui::SetCursorPos(ImVec2(0, 0));
            ImGui::InvisibleButton("##TitleDrag", ImVec2(drag_w, tb_h));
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

            // Pin Always-On-Top button
            if (draw_small_btn("##BtnPin", pin_x, ctrl_y, ctrl_h, pinned ? "Pinned" : "Pin",
                               pinned ? P.mint : 0, pinned ? P.mint_bg : 0, pinned ? P.mint_bd : 0)) {
                pinned = !pinned;
                SetWindowPos(hwnd, pinned ? HWND_TOPMOST : HWND_NOTOPMOST,
                             0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                trigger_flash(pinned ? "Pinned Always-On-Top" : "Unpinned window");
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Keep window Always-on-Top (Shortcut: P)");
            }

            // Light / Dark theme toggle button
            if (draw_small_btn("##BtnTheme", theme_x, ctrl_y, ctrl_h, theme_lbl)) {
                light_theme = !light_theme;
                save_light_theme(light_theme);
                apply_tactical_imgui_style(light_theme, S);
                trigger_flash(light_theme ? "Theme: Light" : "Theme: Dark");
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Switch between Tactical Dark and Clean Light themes");
            }

            // Divider before Minimize / Close
            const float div_x = wp.x + W - win_btns_w - 2.0f * S;
            dl->AddLine(ImVec2(div_x, cy_mid - 7.0f * S), ImVec2(div_x, cy_mid + 7.0f * S), P.border);

            // Minimize
            const float min_x_rel = W - win_btns_w;
            const float btn_each_w = 36.0f * S;
            ImGui::SetCursorPos(ImVec2(min_x_rel, 0));
            if (ImGui::InvisibleButton("##WinMin", ImVec2(btn_each_w, tb_h))) {
                ShowWindow(hwnd, SW_MINIMIZE);
            }
            if (ImGui::IsItemHovered()) {
                dl->AddRectFilled(ImVec2(wp.x + min_x_rel, wp.y),
                                  ImVec2(wp.x + min_x_rel + btn_each_w, wp.y + tb_h), P.hover);
            }
            const float mx = wp.x + min_x_rel + btn_each_w * 0.5f;
            dl->AddLine(ImVec2(mx - 5.5f * S, cy_mid), ImVec2(mx + 5.5f * S, cy_mid), P.sub, 1.5f * S);

            // Close
            const float cls_x_rel = min_x_rel + btn_each_w;
            ImGui::SetCursorPos(ImVec2(cls_x_rel, 0));
            if (ImGui::InvisibleButton("##WinClose", ImVec2(btn_each_w, tb_h))) {
                if (MessageBoxA(hwnd, "Quit MousebotCpp?", "Confirm", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
                    done = true;
            }
            const bool cls_hov = ImGui::IsItemHovered();
            if (cls_hov) {
                dl->AddRectFilled(ImVec2(wp.x + cls_x_rel, wp.y),
                                  ImVec2(wp.x + cls_x_rel + btn_each_w, wp.y + tb_h),
                                  IM_COL32(220, 38, 38, 210));
            }
            const ImU32 x_col = cls_hov ? IM_COL32(255, 255, 255, 255) : P.sub;
            const float cx_btn = wp.x + cls_x_rel + btn_each_w * 0.5f;
            const float r_x = 4.8f * S;
            dl->AddLine(ImVec2(cx_btn - r_x, cy_mid - r_x), ImVec2(cx_btn + r_x, cy_mid + r_x), x_col, 1.5f * S);
            dl->AddLine(ImVec2(cx_btn + r_x, cy_mid - r_x), ImVec2(cx_btn - r_x, cy_mid + r_x), x_col, 1.5f * S);
        }

        // ==================== SIDEBAR (154px * S) + MAIN BODY ====================
        const float sidebar_w = std::round(154.0f * S);
        const float body_y = wp.y + tb_h;
        const float body_h = H - tb_h;

        dl->AddRectFilled(ImVec2(wp.x, body_y), ImVec2(wp.x + sidebar_w, wp.y + H), P.sidebar);
        dl->AddLine(ImVec2(wp.x + sidebar_w, body_y), ImVec2(wp.x + sidebar_w, wp.y + H), P.border);

        // Sidebar navigation & quick summary card
        {
            const float sx = wp.x + 10.0f * S;
            const float sw = sidebar_w - 20.0f * S;
            float sy = body_y + 12.0f * S;
            const float tab_h = 34.0f * S;

            auto draw_nav_item = [&](const char* id, const char* label, int idx, bool show_dot, ImU32 dot_col) {
                const bool sel = (active_tab == idx);
                ImGui::SetCursorPos(ImVec2(sx - wp.x, sy - wp.y));
                if (ImGui::InvisibleButton(id, ImVec2(sw, tab_h))) {
                    active_tab = idx;
                }
                const bool hov = ImGui::IsItemHovered();

                if (sel) {
                    dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + sw, sy + tab_h), P.mint_bg, 7.0f * S);
                    dl->AddRect(ImVec2(sx, sy), ImVec2(sx + sw, sy + tab_h), P.mint_bd, 7.0f * S);
                    dl->AddRectFilled(ImVec2(sx, sy + 7.0f * S), ImVec2(sx + 3.0f * S, sy + tab_h - 7.0f * S), P.mint, 2.0f * S);
                } else if (hov) {
                    dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + sw, sy + tab_h), P.hover, 7.0f * S);
                }

                const ImVec2 lsz = calc_font_text_size(fonts.bold, label);
                draw_font_text(dl, fonts.bold, ImVec2(sx + 12.0f * S, sy + (tab_h - lsz.y) * 0.5f),
                               sel ? P.mint : (hov ? P.text : P.sub), label);

                if (show_dot) {
                    dl->AddCircleFilled(ImVec2(sx + sw - 12.0f * S, sy + tab_h * 0.5f), 3.5f * S, dot_col, 12);
                }
                sy += tab_h + 6.0f * S;
            };

            draw_nav_item("##NavOverview", "Overview", 0, false, 0);
            draw_nav_item("##NavPreview", "Live Preview", 1, true, cur_cfg.show_preview ? P.mint : P.dim);

            // Bottom sidebar block: Mode / eDPI mini-card + Open Web HUD button
            const float web_btn_h = 34.0f * S;
            const float web_btn_y = wp.y + H - 12.0f * S - web_btn_h;
            const float mini_h = 56.0f * S;
            const float mini_y = web_btn_y - 8.0f * S - mini_h;

            dl->AddLine(ImVec2(sx, mini_y - 8.0f * S), ImVec2(sx + sw, mini_y - 8.0f * S), P.border);

            // Mode & eDPI card
            dl->AddRectFilled(ImVec2(sx, mini_y), ImVec2(sx + sw, mini_y + mini_h), P.card, 7.0f * S);
            dl->AddRect(ImVec2(sx, mini_y), ImVec2(sx + sw, mini_y + mini_h), P.border, 7.0f * S);

            draw_font_text(dl, fonts.reg, ImVec2(sx + 9.0f * S, mini_y + 7.0f * S), P.dim, "Mode");
            const ImVec2 msz = calc_font_text_size(fonts.mono, cur_cfg.mode.c_str());
            draw_font_text(dl, fonts.mono, ImVec2(sx + sw - msz.x - 9.0f * S, mini_y + 7.0f * S), P.text, cur_cfg.mode.c_str());

            char edpi_buf[32];
            const int edpi = static_cast<int>(std::round(cur_cfg.in_game_sens * cur_cfg.mouse_dpi));
            std::snprintf(edpi_buf, sizeof(edpi_buf), "%d", edpi);
            draw_font_text(dl, fonts.reg, ImVec2(sx + 9.0f * S, mini_y + 29.0f * S), P.dim, "eDPI");
            const ImVec2 esz = calc_font_text_size(fonts.mono, edpi_buf);
            draw_font_text(dl, fonts.mono, ImVec2(sx + sw - esz.x - 9.0f * S, mini_y + 29.0f * S), P.sub, edpi_buf);

            // Open Web HUD button
            ImGui::SetCursorPos(ImVec2(sx - wp.x, web_btn_y - wp.y));
            if (ImGui::InvisibleButton("##OpenWebSide", ImVec2(sw, web_btn_h))) {
                const std::string target_url = web_server.url();
                ShellExecuteA(nullptr, "open", target_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            const bool web_hov = ImGui::IsItemHovered();
            dl->AddRectFilled(ImVec2(sx, web_btn_y), ImVec2(sx + sw, web_btn_y + web_btn_h), P.mint_bg, 7.0f * S);
            if (web_hov) {
                dl->AddRectFilled(ImVec2(sx, web_btn_y), ImVec2(sx + sw, web_btn_y + web_btn_h), P.hover, 7.0f * S);
            }
            dl->AddRect(ImVec2(sx, web_btn_y), ImVec2(sx + sw, web_btn_y + web_btn_h), P.mint_bd, 7.0f * S);
            const char* wlbl = "Open Web HUD";
            const ImVec2 wsz = calc_font_text_size(fonts.bold, wlbl);
            draw_font_text(dl, fonts.bold,
                           ImVec2(sx + (sw - wsz.x) * 0.5f, web_btn_y + (web_btn_h - wsz.y) * 0.5f),
                           P.mint, wlbl);
        }

        // ==================== MAIN CONTENT PANE ====================
        const float pad = std::round(14.0f * S);
        const float cx = wp.x + sidebar_w + pad;
        float cy = body_y + std::round(12.0f * S);
        const float cw = W - sidebar_w - pad * 2.0f;
        const float gap = std::round(10.0f * S);

        if (active_tab == 0) {
            // ===== 1. DUAL COMMAND STRIP (AIM + TRIGGER) =====
            {
                const float strip_h = std::round(42.0f * S);
                const float aim_w = std::round((cw - gap) * 0.58f);
                const float trig_w = cw - gap - aim_w;

                // Determine honest 4-state Aim status (!enableaim checked first)
                ImU32 aim_bg = P.card;
                ImU32 aim_bd = P.border;
                ImU32 aim_tx = P.dim;
                ImU32 aim_dot = P.dim;
                const char* aim_label = "AIM DISABLED";

                if (!cur_cfg.enableaim) {
                    aim_bg = P.card;
                    aim_bd = P.border;
                    aim_tx = P.dim;
                    aim_dot = P.dim;
                    aim_label = "AIM DISABLED";
                } else if (is_toggle) {
                    if (toggle_on) {
                        aim_bg = P.mint_bg;
                        aim_bd = P.mint_bd;
                        aim_tx = P.mint;
                        aim_dot = P.mint;
                        aim_label = "AIM TOGGLE: ON";
                    } else {
                        aim_bg = P.red_bg;
                        aim_bd = P.red_bd;
                        aim_tx = P.red;
                        aim_dot = P.red;
                        aim_label = "AIM TOGGLE: OFF";
                    }
                } else {
                    if (aim_armed) {
                        aim_bg = P.mint_bg;
                        aim_bd = P.mint_bd;
                        aim_tx = P.mint;
                        aim_dot = P.mint;
                        aim_label = "AIM HOLD: ACTIVE";
                    } else {
                        aim_bg = P.amber_bg;
                        aim_bd = P.amber_bd;
                        aim_tx = P.amber;
                        aim_dot = P.amber;
                        aim_label = "AIM HOLD: STANDBY";
                    }
                }

                ImGui::SetCursorPos(ImVec2(cx - wp.x, cy - wp.y));
                if (ImGui::InvisibleButton("##AimCmdBtn", ImVec2(aim_w, strip_h))) {
                    if (!cur_cfg.enableaim) {
                        config_store.mutate([](AppConfig& cfg) { cfg.enableaim = true; });
                        config_store.save(config_store.loaded_path());
                        web_server.notify_config_updated();
                        if (is_toggle) engine.set_aim_toggle_state(true);
                    } else if (is_toggle) {
                        engine.toggle_aim_state();
                    }
                }
                const bool aim_hov = ImGui::IsItemHovered();
                dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + aim_w, cy + strip_h), aim_bg, R);
                if (aim_hov && (is_toggle || !cur_cfg.enableaim)) {
                    dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + aim_w, cy + strip_h), P.hover, R);
                }
                dl->AddRect(ImVec2(cx, cy), ImVec2(cx + aim_w, cy + strip_h), aim_bd, R, 0, 1.2f);

                const float mid_y = cy + strip_h * 0.5f;
                dl->AddCircleFilled(ImVec2(cx + 15.0f * S, mid_y), 4.2f * S, aim_dot, 14);
                const ImVec2 at_sz = calc_font_text_size(fonts.bold, aim_label);
                draw_font_text(dl, fonts.bold, ImVec2(cx + 28.0f * S, mid_y - at_sz.y * 0.5f), aim_tx, aim_label);

                // Dynamic keycap badge (never hardcoded Mouse 5)
                const char* aim_key = short_mouse_key_label(cur_cfg.selected_mouse_button);
                const ImVec2 ak_sz = calc_font_text_size(fonts.mono, aim_key);
                const float ak_w = ak_sz.x + 14.0f * S;
                const float ak_h = 22.0f * S;
                const float ak_x = cx + aim_w - ak_w - 10.0f * S;
                dl->AddRectFilled(ImVec2(ak_x, mid_y - ak_h * 0.5f), ImVec2(ak_x + ak_w, mid_y + ak_h * 0.5f), P.card_alt, 5.0f * S);
                dl->AddRect(ImVec2(ak_x, mid_y - ak_h * 0.5f), ImVec2(ak_x + ak_w, mid_y + ak_h * 0.5f), P.border, 5.0f * S);
                draw_font_text(dl, fonts.mono, ImVec2(ak_x + 7.0f * S, mid_y - ak_sz.y * 0.5f), P.text, aim_key);

                // Right card: Live interactive TRIGGER status & quick toggle
                const float tx_card = cx + aim_w + gap;
                const bool trig_on = cur_cfg.trigger_enabled;
                const bool trig_pressed = trig_on && engine.is_mouse_button_pressed(cur_cfg.trigger_button);

                ImGui::SetCursorPos(ImVec2(tx_card - wp.x, cy - wp.y));
                if (ImGui::InvisibleButton("##TrigCmdBtn", ImVec2(trig_w, strip_h))) {
                    const bool next_trig = !trig_on;
                    config_store.mutate([next_trig](AppConfig& c) { c.trigger_enabled = next_trig; });
                    config_store.save(config_store.loaded_path());
                    web_server.notify_config_updated();
                    trigger_flash(next_trig ? "Triggerbot Enabled" : "Triggerbot Disabled");
                }
                const bool trig_hov = ImGui::IsItemHovered();
                if (trig_hov) {
                    ImGui::SetTooltip("Click to toggle Triggerbot");
                }

                const ImU32 tr_bg = trig_on ? (trig_pressed ? P.mint_bg : P.amber_bg) : P.card;
                const ImU32 tr_bd = trig_on ? (trig_pressed ? P.mint_bd : P.amber_bd) : (trig_hov ? P.border_hi : P.border);
                const ImU32 tr_tx = trig_on ? (trig_pressed ? P.mint : P.amber) : P.sub;
                const ImU32 tr_dot = trig_on ? (trig_pressed ? P.mint : P.amber) : P.dim;
                const char* tr_lbl = trig_on ? (trig_pressed ? "TRIGGER: ACTIVE" : "TRIGGER: STANDBY") : "TRIGGER: OFF";

                dl->AddRectFilled(ImVec2(tx_card, cy), ImVec2(tx_card + trig_w, cy + strip_h), tr_bg, R);
                if (trig_hov) {
                    dl->AddRectFilled(ImVec2(tx_card, cy), ImVec2(tx_card + trig_w, cy + strip_h), P.hover, R);
                }
                dl->AddRect(ImVec2(tx_card, cy), ImVec2(tx_card + trig_w, cy + strip_h), tr_bd, R, 0, 1.0f);

                dl->AddCircleFilled(ImVec2(tx_card + 14.0f * S, mid_y), 3.8f * S, tr_dot, 12);
                const ImVec2 tl_sz = calc_font_text_size(fonts.bold, tr_lbl);
                draw_font_text(dl, fonts.bold, ImVec2(tx_card + 26.0f * S, mid_y - tl_sz.y * 0.5f), tr_tx, tr_lbl);

                const char* trig_key = short_mouse_key_label(cur_cfg.trigger_button);
                const ImVec2 tk_sz = calc_font_text_size(fonts.mono, trig_key);
                const float tk_w = tk_sz.x + 14.0f * S;
                const float tk_h = 22.0f * S;
                const float tk_x = tx_card + trig_w - tk_w - 10.0f * S;
                dl->AddRectFilled(ImVec2(tk_x, mid_y - tk_h * 0.5f), ImVec2(tk_x + tk_w, mid_y + tk_h * 0.5f), P.card_alt, 5.0f * S);
                dl->AddRect(ImVec2(tk_x, mid_y - tk_h * 0.5f), ImVec2(tk_x + tk_w, mid_y + tk_h * 0.5f), P.border, 5.0f * S);
                draw_font_text(dl, fonts.mono, ImVec2(tk_x + 7.0f * S, mid_y - tk_sz.y * 0.5f), P.text, trig_key);

                cy += strip_h + gap;
            }

            // ===== 2. 2x2 ACTIONABLE METRIC CARDS =====
            {
                const float card_w = std::floor((cw - gap) * 0.5f);
                const float card_h = std::round(86.0f * S);
                const float c_pad = 11.0f * S;
                const float act_h = 21.0f * S;
                char buf[128];

                auto draw_card_shell = [&](float x, float y, const char* title, ImU32 dot_col) {
                    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + card_w, y + card_h), P.card, R);
                    dl->AddRect(ImVec2(x, y), ImVec2(x + card_w, y + card_h), P.border, R);
                    dl->AddCircleFilled(ImVec2(x + c_pad + 3.0f * S, y + c_pad + 7.0f * S), 3.5f * S, dot_col, 12);
                    draw_font_text(dl, fonts.bold, ImVec2(x + c_pad + 12.0f * S, y + c_pad - 1.0f * S), P.sub, title);
                };

                // --- Card (0,0): xUDP STREAM ---
                {
                    const float x = cx;
                    const float y = cy;
                    const bool streaming = t.udp_connected && (t.rx_fps > 0.5);
                    const ImU32 u_col = (!t.udp_connected || !t.decoder_ready)
                                            ? P.red
                                            : (streaming ? P.mint : P.amber);
                    draw_card_shell(x, y, "xUDP STREAM", u_col);

                    const float btn_w = calc_font_text_size(fonts.bold, "Reconnect").x + 18.0f * S;
                    if (draw_small_btn("##ReconnUdp", x + card_w - c_pad - btn_w, y + 8.0f * S, act_h, "Reconnect")) {
                        bool ok = engine.reconnect_udp();
                        trigger_flash(ok ? "xUDP socket rebound" : "xUDP bind failed");
                    }

                    if (!t.udp_connected) {
                        std::snprintf(buf, sizeof(buf), "OFFLINE");
                    } else if (!t.decoder_ready) {
                        // turbojpeg.dll is the only JPEG path, so without it no frame can
                        // ever decode. Say that, instead of sitting at "LISTENING (0 FPS)"
                        // and pointing the blame at the network.
                        std::snprintf(buf, sizeof(buf), "NO JPEG DECODER");
                    } else if (!streaming) {
                        std::snprintf(buf, sizeof(buf), "LISTENING (0 FPS)");
                    } else {
                        std::snprintf(buf, sizeof(buf), "%.0f / %d FPS", t.rx_fps, cur_cfg.target_fps);
                    }
                    draw_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 36.0f * S), u_col, buf);

                    std::snprintf(buf, sizeof(buf), "Age %.1f ms", t.frame_age_ms);
                    const ImVec2 asz = calc_font_text_size(fonts.mono, buf);
                    draw_font_text(dl, fonts.mono, ImVec2(x + card_w - c_pad - asz.x, y + 36.0f * S), P.sub, buf);

                    const std::string ep = t.udp_endpoint.empty()
                                               ? (cur_cfg.udp_ip + ":" + std::to_string(cur_cfg.udp_port))
                                               : t.udp_endpoint;
                    const uint64_t drops = t.drained_drops + t.reassembly_drops;
                    char drop_buf[48];
                    std::snprintf(drop_buf, sizeof(drop_buf), "Drops %llu", static_cast<unsigned long long>(drops));
                    const ImVec2 dsz = calc_font_text_size(fonts.mono, drop_buf);
                    draw_clipped_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 60.0f * S),
                                           card_w - c_pad * 2.0f - dsz.x - 8.0f * S, P.dim, ep.c_str());
                    draw_font_text(dl, fonts.mono, ImVec2(x + card_w - c_pad - dsz.x, y + 60.0f * S), P.dim, drop_buf);
                }

                // --- Card (1,0): ENGINE & 1kHz PLANNER ---
                {
                    const float x = cx + card_w + gap;
                    const float y = cy;
                    const ImU32 e_col = t.abcurves_ready ? P.mint : P.amber;
                    draw_card_shell(x, y, "ENGINE & PLANNER", e_col);

                    const char* badge_txt = t.abcurves_ready ? "READY" : "FALLBACK";
                    const ImVec2 bsz = calc_font_text_size(fonts.mono, badge_txt);
                    const float bw = bsz.x + 12.0f * S;
                    const float bx = x + card_w - c_pad - bw;
                    const float by = y + 9.0f * S;
                    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + 19.0f * S),
                                      t.abcurves_ready ? P.mint_bg : P.amber_bg, 4.0f * S);
                    dl->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + 19.0f * S),
                                t.abcurves_ready ? P.mint_bd : P.amber_bd, 4.0f * S);
                    draw_font_text(dl, fonts.mono, ImVec2(bx + 6.0f * S, by + (19.0f * S - bsz.y) * 0.5f), e_col, badge_txt);

                    std::snprintf(buf, sizeof(buf), "%.2f ms", t.avg_total_ms);
                    draw_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 36.0f * S), P.text, buf);

                    std::snprintf(buf, sizeof(buf), "1kHz %.2f ms", t.tick_1khz_ms);
                    const ImVec2 tsz = calc_font_text_size(fonts.mono, buf);
                    draw_font_text(dl, fonts.mono, ImVec2(x + card_w - c_pad - tsz.x, y + 36.0f * S), P.sub, buf);

                    // Clean frame budget progress bar
                    const float bar_x = x + c_pad;
                    const float bar_y = y + 65.0f * S;
                    const float bar_w = card_w - c_pad * 2.0f;
                    const float bar_h = 6.0f * S;
                    const double budget_ms = 1000.0 / std::max(30, cur_cfg.target_fps);
                    const float ratio = static_cast<float>(std::clamp(t.avg_total_ms / budget_ms, 0.03, 1.0));
                    dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w, bar_y + bar_h), P.track, 3.0f * S);
                    dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w * ratio, bar_y + bar_h),
                                      (t.avg_total_ms <= budget_ms) ? P.mint : P.amber, 3.0f * S);
                }

                cy += card_h + gap;

                // --- Card (0,1): MAKCU HARDWARE ---
                {
                    const float x = cx;
                    const float y = cy;
                    const ImU32 m_col = t.mouse_connected ? P.mint : P.red;
                    draw_card_shell(x, y, "MAKCU HARDWARE", m_col);

                    // Right-pinned [4M] [Reconn] buttons immune to long error strings
                    const float rec_w = calc_font_text_size(fonts.bold, "Reconn").x + 18.0f * S;
                    const float b4m_w = calc_font_text_size(fonts.mono, "4M").x + 18.0f * S;
                    const float rec_x = x + card_w - c_pad - rec_w;
                    const float b4m_x = rec_x - 5.0f * S - b4m_w;

                    if (draw_small_btn("##Btn4M", b4m_x, y + 8.0f * S, act_h, "4M", 0, 0, 0, fonts.mono)) {
                        bool ok = engine.switch_mouse_4m();
                        trigger_flash(ok ? "Switched MAKCU to 4M baud" : "4M switch failed");
                    }
                    if (draw_small_btn("##BtnReconnMouse", rec_x, y + 8.0f * S, act_h, "Reconn")) {
                        bool ok = engine.reconnect_mouse();
                        trigger_flash(ok ? "Serial mouse reconnected" : "Serial reconnect failed");
                    }

                    if (t.mouse_connected) {
                        std::snprintf(buf, sizeof(buf), "%s @ %d",
                                      t.mouse_port.empty() ? "Connected" : t.mouse_port.c_str(),
                                      t.mouse_baud);
                        draw_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 36.0f * S), P.text, buf);
                    } else {
                        draw_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 36.0f * S), P.red, "DISCONNECTED");
                    }

                    const std::string sub_line = (!t.mouse_connected && !t.mouse_error.empty())
                                                     ? t.mouse_error
                                                     : ("API: " + cur_cfg.mouse_api + " (" + cur_cfg.serial_port_mode + ")");
                    draw_clipped_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 60.0f * S),
                                           card_w - c_pad * 2.0f, P.dim, sub_line.c_str());
                    if (!t.mouse_error.empty() &&
                        ImGui::IsMouseHoveringRect(ImVec2(x, y + 34.0f * S), ImVec2(x + card_w, y + card_h))) {
                        ImGui::SetTooltip("%s", t.mouse_error.c_str());
                    }
                }

                // --- Card (1,1): REMOTE WEB HUD ---
                {
                    const float x = cx + card_w + gap;
                    const float y = cy;
                    const ImU32 w_col = web_server.is_running() ? P.cyan : P.dim;
                    draw_card_shell(x, y, "REMOTE WEB HUD", w_col);

                    const std::string lan_u = web_server.lan_url();
                    const std::string loc_u = web_server.url();

                    const float opn_w = calc_font_text_size(fonts.bold, "Open").x + 18.0f * S;
                    const float cpy_w = calc_font_text_size(fonts.bold, "Copy").x + 18.0f * S;
                    const float opn_x = x + card_w - c_pad - opn_w;
                    const float cpy_x = opn_x - 5.0f * S - cpy_w;

                    if (draw_small_btn("##BtnCopyUrl", cpy_x, y + 8.0f * S, act_h, "Copy")) {
                        copy_text_to_clipboard(hwnd, lan_u);
                        trigger_flash("Copied URL: " + lan_u);
                    }
                    if (draw_small_btn("##BtnOpenWeb", opn_x, y + 8.0f * S, act_h, "Open", P.mint, P.mint_bg, P.mint_bd)) {
                        ShellExecuteA(nullptr, "open", loc_u.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    }

                    const std::string clean_lan = strip_http_scheme(lan_u);
                    draw_clipped_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 36.0f * S),
                                           card_w - c_pad * 2.0f, P.text, clean_lan.c_str());

                    std::snprintf(buf, sizeof(buf), "Local %s  |  Targets %d",
                                  strip_http_scheme(loc_u).c_str(), t.target_count);
                    draw_clipped_font_text(dl, fonts.mono, ImVec2(x + c_pad, y + 60.0f * S),
                                           card_w - c_pad * 2.0f, P.dim, buf);
                }

                cy += card_h + gap;
            }

            // ===== 3. INPUT & HARDWARE SAFETY STRIP =====
            {
                const float sh = std::round(48.0f * S);
                dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + cw, cy + sh), P.card, R);
                dl->AddRect(ImVec2(cx, cy), ImVec2(cx + cw, cy + sh), P.border, R);

                const float mid_y = cy + sh * 0.5f;
                const char* sec_lbl = "INPUT & SAFETY";
                const ImVec2 sl_sz = calc_font_text_size(fonts.bold, sec_lbl);
                draw_font_text(dl, fonts.bold, ImVec2(cx + 12.0f * S, mid_y - sl_sz.y * 0.5f), P.sub, sec_lbl);

                const bool masked_flags[5] = {
                    cur_cfg.button_mask_enabled && cur_cfg.mask_left_button,
                    cur_cfg.button_mask_enabled && cur_cfg.mask_right_button,
                    cur_cfg.button_mask_enabled && cur_cfg.mask_middle_button,
                    cur_cfg.button_mask_enabled && cur_cfg.mask_side4_button,
                    cur_cfg.button_mask_enabled && cur_cfg.mask_side5_button,
                };
                bool any_lock = cur_cfg.mouse_lock_main_x || cur_cfg.mouse_lock_main_y;
                for (bool m : masked_flags) any_lock = any_lock || m;

                float kx = cx + sl_sz.x + 24.0f * S;
                const float kh = 26.0f * S;
                const float ky = mid_y - kh * 0.5f;
                static constexpr const char* kBtnCaps[5] = {"L", "R", "M", "M4", "M5"};
                for (int i = 0; i < 5; ++i) {
                    const float kw = ((i < 3) ? 28.0f : 35.0f) * S;
                    const bool pressed = engine.is_mouse_button_pressed(i);
                    const ImU32 kbg = pressed ? P.mint : P.card_alt;
                    const ImU32 kbd = pressed ? P.mint : (masked_flags[i] ? P.red_bd : P.border);
                    const ImU32 ktx = pressed ? IM_COL32(255, 255, 255, 255) : P.sub;

                    dl->AddRectFilled(ImVec2(kx, ky), ImVec2(kx + kw, ky + kh), kbg, 5.0f * S);
                    dl->AddRect(ImVec2(kx, ky), ImVec2(kx + kw, ky + kh), kbd, 5.0f * S);
                    const ImVec2 ksz = calc_font_text_size(fonts.mono, kBtnCaps[i]);
                    draw_font_text(dl, fonts.mono, ImVec2(kx + (kw - ksz.x) * 0.5f, ky + (kh - ksz.y) * 0.5f),
                                   ktx, kBtnCaps[i]);

                    if (masked_flags[i]) {
                        dl->AddCircleFilled(ImVec2(kx + kw - 3.0f * S, ky + 3.0f * S), 3.0f * S, P.red, 10);
                    }
                    kx += kw + 5.0f * S;
                }

                // Right-pinned Emergency Unlock button + lock status label
                const char* ul_lbl = "Emergency Unlock";
                const float ul_w = calc_font_text_size(fonts.bold, ul_lbl).x + 18.0f * S;
                const float ul_h = 26.0f * S;
                const float ul_x = cx + cw - 12.0f * S - ul_w;
                if (draw_small_btn("##BtnUnlock", ul_x, mid_y - ul_h * 0.5f, ul_h, ul_lbl,
                                   P.red, P.red_bg, P.red_bd)) {
                    engine.emergency_unlock_locks();
                    web_server.notify_config_updated();
                    trigger_flash("Cleared all button masks & axis locks");
                }

                const char* lk_txt = any_lock ? "Locks: ACTIVE" : "Locks: Clean";
                const ImVec2 lksz = calc_font_text_size(fonts.mono, lk_txt);
                if (ul_x - 12.0f * S - lksz.x > kx + 6.0f * S) {
                    draw_font_text(dl, fonts.mono,
                                   ImVec2(ul_x - 10.0f * S - lksz.x, mid_y - lksz.y * 0.5f),
                                   any_lock ? P.amber : P.dim, lk_txt);
                }

                cy += sh + gap;
            }

            // ===== 4. PROFILES CARD (WRAPPING PILLS + SAVE FEEDBACK) =====
            {
                const float avail_prof_h = std::max(std::round(82.0f * S), (wp.y + H) - cy - std::round(12.0f * S));
                dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + cw, cy + avail_prof_h), P.card, R);
                dl->AddRect(ImVec2(cx, cy), ImVec2(cx + cw, cy + avail_prof_h), P.border, R);

                draw_font_text(dl, fonts.bold, ImVec2(cx + 12.0f * S, cy + 9.0f * S), P.sub, "PROFILES");

                profiles = config_store.list_profiles();
                const std::string active_prof = config_store.active_profile();

                // Right-pinned SAVE chip in the card header
                const double now_t = ImGui::GetTime();
                const bool fresh = (profile_saved_at > 0.0) && (now_t - profile_saved_at < 1.5);
                const char* slabel = fresh ? (profile_save_ok ? "SAVED" : "FAILED") : "SAVE";
                const ImU32 stx = fresh ? (profile_save_ok ? P.mint : P.red) : P.amber;
                const ImU32 sbg = fresh ? (profile_save_ok ? P.mint_bg : P.red_bg) : P.amber_bg;
                const ImU32 sbd = fresh ? (profile_save_ok ? P.mint_bd : P.red_bd) : P.amber_bd;

                const float sv_w = calc_font_text_size(fonts.mono, slabel).x + 18.0f * S;
                const float sv_x = cx + cw - 12.0f * S - sv_w;
                if (draw_small_btn("##ProfSave", sv_x, cy + 7.0f * S, 22.0f * S, slabel, stx, sbg, sbd, fonts.mono)) {
                    profile_save_ok = config_store.save_profile(active_prof);
                    profile_saved_at = now_t;
                    if (profile_save_ok) {
                        web_server.notify_config_updated();
                        trigger_flash("Saved overlay to \"" + active_prof + "\"");
                    }
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Write pinned settings into profile \"%s\"", active_prof.c_str());
                }

                // Summary readout left of SAVE button
                char sum_info[128];
                std::snprintf(sum_info, sizeof(sum_info), "%s  |  %d Hz  |  FOV %.1f px",
                              cur_cfg.mode.c_str(), cur_cfg.target_fps, static_cast<double>(cur_cfg.fovsize));
                const ImVec2 isz = calc_font_text_size(fonts.mono, sum_info);
                draw_font_text(dl, fonts.mono, ImVec2(sv_x - 12.0f * S - isz.x, cy + 10.0f * S), P.dim, sum_info);

                // Wrapping profile chips
                float chip_x = cx + 12.0f * S;
                float chip_y = cy + 36.0f * S;
                const float chip_h = 26.0f * S;
                const float max_x = cx + cw - 12.0f * S;

                for (size_t i = 0; i < profiles.size(); ++i) {
                    const bool sel = (profiles[i] == active_prof);
                    const ImVec2 psz = calc_font_text_size(fonts.bold, profiles[i].c_str());
                    const float pw = psz.x + 20.0f * S;

                    if (chip_x + pw > max_x && chip_x > cx + 14.0f * S) {
                        chip_x = cx + 12.0f * S;
                        chip_y += chip_h + 6.0f * S;
                    }
                    if (chip_y + chip_h > cy + avail_prof_h - 6.0f * S) break;

                    char cid[32];
                    std::snprintf(cid, sizeof(cid), "##prof_%d", static_cast<int>(i));
                    ImGui::SetCursorPos(ImVec2(chip_x - wp.x, chip_y - wp.y));
                    if (ImGui::InvisibleButton(cid, ImVec2(pw, chip_h))) {
                        if (config_store.load_profile_overlay(profiles[i])) {
                            web_server.notify_config_updated();
                            trigger_flash("Loaded profile: " + profiles[i]);
                        }
                    }
                    const bool hov = ImGui::IsItemHovered();

                    const ImU32 pbg = sel ? P.mint_bg : P.card_alt;
                    const ImU32 pbd = sel ? P.mint_bd : (hov ? P.border_hi : P.border);
                    const ImU32 ptx = sel ? P.mint : (hov ? P.text : P.sub);

                    dl->AddRectFilled(ImVec2(chip_x, chip_y), ImVec2(chip_x + pw, chip_y + chip_h), pbg, 6.0f * S);
                    if (hov && !sel) {
                        dl->AddRectFilled(ImVec2(chip_x, chip_y), ImVec2(chip_x + pw, chip_y + chip_h), P.hover, 6.0f * S);
                    }
                    dl->AddRect(ImVec2(chip_x, chip_y), ImVec2(chip_x + pw, chip_y + chip_h), pbd, 6.0f * S);
                    draw_font_text(dl, fonts.bold, ImVec2(chip_x + 10.0f * S, chip_y + (chip_h - psz.y) * 0.5f),
                                   ptx, profiles[i].c_str());

                    chip_x += pw + 6.0f * S;
                }
            }

        } else {
            // ==================== LIVE PREVIEW TAB ====================
            const float hdr_h = std::round(34.0f * S);
            dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + cw, cy + hdr_h), P.card, R);
            dl->AddRect(ImVec2(cx, cy), ImVec2(cx + cw, cy + hdr_h), P.border, R);

            const std::string ap = config_store.active_profile();
            char info[256];
            std::snprintf(info, sizeof(info),
                          "[%s]   RX %.0f FPS  |  TRK %.0f FPS  |  Det %.2f ms  |  Targets %d",
                          ap.c_str(), t.rx_fps, t.track_fps, t.detect_ms, t.target_count);
            const ImVec2 isz = calc_font_text_size(fonts.mono, info);
            draw_clipped_font_text(dl, fonts.mono, ImVec2(cx + 12.0f * S, cy + (hdr_h - isz.y) * 0.5f),
                                   cw - 140.0f * S, P.sub, info);

            const bool preview_on = cur_cfg.show_preview;
            const char* tgl = preview_on ? "PREVIEW: ON" : "PREVIEW: OFF";
            const float tb_w = calc_font_text_size(fonts.mono, tgl).x + 18.0f * S;
            if (draw_small_btn("##PrevToggle", cx + cw - 8.0f * S - tb_w, cy + 5.0f * S, hdr_h - 10.0f * S,
                               tgl,
                               preview_on ? P.mint : P.red,
                               preview_on ? P.mint_bg : P.red_bg,
                               preview_on ? P.mint_bd : P.red_bd,
                               fonts.mono)) {
                const bool nv = !preview_on;
                config_store.mutate([nv](AppConfig& c) { c.show_preview = nv; });
                config_store.save(config_store.loaded_path());
                web_server.notify_config_updated();
                engine.set_show_preview(nv);
            }

            cy += hdr_h + gap;

            // Viewfinder container
            const float vf_h = std::max(120.0f, (wp.y + H) - cy - std::round(12.0f * S));
            dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + cw, cy + vf_h), P.preview_bg, R);
            dl->AddRect(ImVec2(cx, cy), ImVec2(cx + cw, cy + vf_h), P.border, R);

            if (!preview_on) {
                const char* msg_off = "Live preview is paused — click \"PREVIEW: OFF\" above to enable";
                const ImVec2 msz = calc_font_text_size(fonts.reg, msg_off);
                draw_font_text(dl, fonts.reg,
                               ImVec2(cx + (cw - msz.x) * 0.5f, cy + (vf_h - msz.y) * 0.5f),
                               P.dim, msg_off);
            } else if (t.udp_connected) {
                PreviewFrameRgba pf;
                if (engine.copy_preview_if_newer(preview_seq, pf)) {
                    preview_seq = pf.seq;
                    preview_tex.update(pf);
                }
                if (preview_tex.srv && preview_tex.width > 0 && preview_tex.height > 0) {
                    const float pad_in = 8.0f * S;
                    const float max_w = cw - pad_in * 2.0f;
                    const float max_h = vf_h - pad_in * 2.0f;
                    const float img_w = static_cast<float>(preview_tex.width);
                    const float img_h = static_cast<float>(preview_tex.height);
                    const float scale = std::min(max_w / img_w, max_h / img_h);
                    if (scale > 0.0f) {
                        const float dw = std::floor(img_w * scale);
                        const float dh = std::floor(img_h * scale);
                        const float ix = cx + (cw - dw) * 0.5f;
                        const float iy = cy + (vf_h - dh) * 0.5f;
                        ImGui::SetCursorPos(ImVec2(ix - wp.x, iy - wp.y));
                        ImGui::Image((ImTextureID)(uintptr_t)preview_tex.srv, ImVec2(dw, dh));
                        dl->AddRect(ImVec2(ix - 1.0f, iy - 1.0f), ImVec2(ix + dw + 1.0f, iy + dh + 1.0f), P.border_hi);
                    }
                } else {
                    const char* wait_frm = "Waiting for incoming xUDP video frames...";
                    const ImVec2 wsz = calc_font_text_size(fonts.reg, wait_frm);
                    draw_font_text(dl, fonts.reg,
                                   ImVec2(cx + (cw - wsz.x) * 0.5f, cy + (vf_h - wsz.y) * 0.5f),
                                   P.amber, wait_frm);
                }
            } else {
                std::string wait_ep = "xUDP stream offline";
                if (!t.udp_endpoint.empty()) wait_ep += "  (" + t.udp_endpoint + ")";
                const ImVec2 wsz = calc_font_text_size(fonts.mono, wait_ep.c_str());
                draw_font_text(dl, fonts.mono,
                               ImVec2(cx + (cw - wsz.x) * 0.5f, cy + (vf_h - wsz.y) * 0.5f),
                               P.amber, wait_ep.c_str());
            }
        }

        // Crisp 1px window frame outline on top
        dl->AddRect(wp, ImVec2(wp.x + W, wp.y + H), P.border_hi, 0.0f, 0, 1.0f);

        // --- Global Window Keyboard Shortcuts ---
        if (ImGui::IsKeyPressed(ImGuiKey_P)) {
            pinned = !pinned;
            SetWindowPos(hwnd, pinned ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            trigger_flash(pinned ? "Pinned Always-On-Top" : "Unpinned window");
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
            static constexpr const char* kAllModes[5] = {"ABCurves", "Normal", "WindMouse", "PID", "Flick"};
            const int step = ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? -1 : 1;
            std::string next_mode;
            config_store.mutate([&](AppConfig& c) {
                int mi = 0;
                for (int i = 0; i < 5; ++i) {
                    if (c.mode == kAllModes[i]) mi = i;
                }
                c.mode = kAllModes[(mi + step + 5) % 5];
                next_mode = c.mode;
            });
            config_store.save(config_store.loaded_path());
            web_server.notify_config_updated();
            trigger_flash("Mode: " + next_mode);
        }

        ImGui::End();

        ImGui::Render();
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, P.clear_rgba);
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
