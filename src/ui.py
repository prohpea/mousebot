"""
UI 模組 - Ultra Minimalist 風格
處理主視窗、分頁內容與設定互動 (GUI layer)
"""
import customtkinter as ctk
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog
import ctypes
from ctypes import wintypes
import os
import json
import math
import cv2
import threading
import time
import webbrowser
from PIL import Image, ImageTk
from functools import partial

from src.utils.app_paths import detect_local_ipv4, get_bundle_dir, get_configs_dir
from src.utils.config import config
from src.capture.capture_service import CaptureService
from src.utils.mouse_input import MouseInputMonitor
from src.utils.debug_logger import get_recent_logs, clear_logs, get_log_count, log_print
from src.utils.mouse.keycodes import to_vk_code
from src.utils.updater import get_update_checker
from src.ui_hsv_preview import HsvPreviewWindow
from src.ui_components import StatusPill, apply_theme as apply_component_theme
from src.utils.i18n import heading, i18n, t

# --- Theme constants (Cyberpunk Telemetry HUD + Esports Bento + Classic + Neon) ---
UI_STYLE_ORDER = ("hud", "bento", "classic", "neon")

THEME_PRESETS = {
    "hud": {
        "COLOR_BG": "#06080B",
        "COLOR_SIDEBAR": "#080B10",
        "COLOR_SURFACE": "#090D13",
        "COLOR_ACCENT": "#00F0FF",
        "COLOR_ACCENT_HOVER": "#5CF6FF",
        "COLOR_TEXT": "#E2F1F8",
        "COLOR_TEXT_DIM": "#64748B",
        "COLOR_BORDER": "#15232D",
        "COLOR_DANGER": "#FF3B5C",
        "COLOR_SUCCESS": "#10B981",
        "COLOR_WARNING": "#FFB800",
        "COLOR_NAV_ACTIVE_BG": "#0A1D26",
        "COLOR_NAV_HOVER_BG": "#0D161F",
        "COLOR_MENU_GHOST": "#3B5060",
        "FONT_MAIN": ("Consolas", 11),
        "FONT_BOLD": ("Consolas", 11, "bold"),
        "FONT_TITLE": ("Consolas", 16, "bold"),
        "COLOR_HARDWARE_PANEL": "#0A0F16",
        "COLOR_HARDWARE_PANEL_BORDER": "#162630",
        "COLOR_HARDWARE_INPUT_BG": "#06090D",
        "COLOR_HARDWARE_INPUT_BORDER": "#1C3444",
        "COLOR_HARDWARE_INPUT_HOVER": "#00F0FF",
        "COLOR_HARDWARE_BUTTON_BG": "#0E1A24",
        "COLOR_HARDWARE_BUTTON_HOVER": "#142736",
        "COLOR_HARDWARE_BUTTON_TEXT": "#E2F1F8",
        "COLOR_HARDWARE_DROPDOWN_BG": "#080C12",
    },
    "bento": {
        "COLOR_BG": "#0F131C",
        "COLOR_SIDEBAR": "#111622",
        "COLOR_SURFACE": "#151B28",
        "COLOR_ACCENT": "#3B82F6",
        "COLOR_ACCENT_HOVER": "#60A5FA",
        "COLOR_TEXT": "#E2E8F0",
        "COLOR_TEXT_DIM": "#94A3B8",
        "COLOR_BORDER": "#232D42",
        "COLOR_DANGER": "#F43F5E",
        "COLOR_SUCCESS": "#10B981",
        "COLOR_WARNING": "#F59E0B",
        "COLOR_NAV_ACTIVE_BG": "#19263D",
        "COLOR_NAV_HOVER_BG": "#162033",
        "COLOR_MENU_GHOST": "#64748B",
        "FONT_MAIN": ("Segoe UI", 11),
        "FONT_BOLD": ("Segoe UI", 11, "bold"),
        "FONT_TITLE": ("Segoe UI", 18, "bold"),
        "COLOR_HARDWARE_PANEL": "#182030",
        "COLOR_HARDWARE_PANEL_BORDER": "#28344D",
        "COLOR_HARDWARE_INPUT_BG": "#121826",
        "COLOR_HARDWARE_INPUT_BORDER": "#2B3954",
        "COLOR_HARDWARE_INPUT_HOVER": "#36486B",
        "COLOR_HARDWARE_BUTTON_BG": "#1D273B",
        "COLOR_HARDWARE_BUTTON_HOVER": "#26344E",
        "COLOR_HARDWARE_BUTTON_TEXT": "#E2E8F0",
        "COLOR_HARDWARE_DROPDOWN_BG": "#151C2B",
    },
    "neon": {
        "COLOR_BG": "#040B16",
        "COLOR_SIDEBAR": "#030A14",
        "COLOR_SURFACE": "#061325",
        "COLOR_ACCENT": "#00FF41",
        "COLOR_ACCENT_HOVER": "#45FF7A",
        "COLOR_TEXT": "#B9D8FF",
        "COLOR_TEXT_DIM": "#5F7FA8",
        "COLOR_BORDER": "#0B7A2B",
        "COLOR_DANGER": "#FF4D6D",
        "COLOR_SUCCESS": "#00FF7F",
        "COLOR_WARNING": "#FFD166",
        "COLOR_NAV_ACTIVE_BG": "#0A2315",
        "COLOR_NAV_HOVER_BG": "#0A1A30",
        "COLOR_MENU_GHOST": "#3A506E",
        "FONT_MAIN": ("Consolas", 11),
        "FONT_BOLD": ("Consolas", 11, "bold"),
        "FONT_TITLE": ("Consolas", 18, "bold"),
        "COLOR_HARDWARE_PANEL": "#08172B",
        "COLOR_HARDWARE_PANEL_BORDER": "#0E2D4C",
        "COLOR_HARDWARE_INPUT_BG": "#051020",
        "COLOR_HARDWARE_INPUT_BORDER": "#143A5E",
        "COLOR_HARDWARE_INPUT_HOVER": "#1C4F7E",
        "COLOR_HARDWARE_BUTTON_BG": "#0B203B",
        "COLOR_HARDWARE_BUTTON_HOVER": "#123158",
        "COLOR_HARDWARE_BUTTON_TEXT": "#B9D8FF",
        "COLOR_HARDWARE_DROPDOWN_BG": "#061325",
    },
    "classic": {
        "COLOR_BG": "#121212",
        "COLOR_SIDEBAR": "#121212",
        "COLOR_SURFACE": "#1E1E1E",
        "COLOR_ACCENT": "#FFFFFF",
        "COLOR_ACCENT_HOVER": "#E0E0E0",
        "COLOR_TEXT": "#E0E0E0",
        "COLOR_TEXT_DIM": "#757575",
        "COLOR_BORDER": "#2C2C2C",
        "COLOR_DANGER": "#CF6679",
        "COLOR_SUCCESS": "#4CAF50",
        "COLOR_WARNING": "#FFB74D",
        "COLOR_NAV_ACTIVE_BG": "#2A2A2A",
        "COLOR_NAV_HOVER_BG": "#262626",
        "COLOR_MENU_GHOST": "#8A8A8A",
        "FONT_MAIN": ("Roboto", 11),
        "FONT_BOLD": ("Roboto", 11, "bold"),
        "FONT_TITLE": ("Roboto", 18, "bold"),
        "COLOR_HARDWARE_PANEL": "#202020",
        "COLOR_HARDWARE_PANEL_BORDER": "#2E2E2E",
        "COLOR_HARDWARE_INPUT_BG": "#2A2A2A",
        "COLOR_HARDWARE_INPUT_BORDER": "#3A3A3A",
        "COLOR_HARDWARE_INPUT_HOVER": "#454545",
        "COLOR_HARDWARE_BUTTON_BG": "#262626",
        "COLOR_HARDWARE_BUTTON_HOVER": "#343434",
        "COLOR_HARDWARE_BUTTON_TEXT": "#F2F2F2",
        "COLOR_HARDWARE_DROPDOWN_BG": "#242424",
    },
}


def _apply_theme_preset(theme_name):
    theme = THEME_PRESETS.get(theme_name, THEME_PRESETS["hud"])
    for key, value in theme.items():
        globals()[key] = value
    apply_component_theme({
        "COLOR_CARD": theme["COLOR_SURFACE"],
        "COLOR_CARD_BORDER": theme["COLOR_BORDER"],
        "COLOR_CARD_HEADER": theme["COLOR_HARDWARE_PANEL"],
        "COLOR_INPUT": theme["COLOR_HARDWARE_INPUT_BG"],
        "COLOR_ACCENT": theme["COLOR_ACCENT"],
        "COLOR_ACCENT_HOVER": theme["COLOR_ACCENT_HOVER"],
        "COLOR_BADGE_BG": theme["COLOR_HARDWARE_PANEL"],
        "COLOR_TEXT": theme["COLOR_TEXT"],
        "COLOR_TEXT_DIM": theme["COLOR_TEXT_DIM"],
    })


_apply_theme_preset("hud")

CVM_CONFIG_COMMENT_KEY = "_comment"
CVM_CONFIG_COMMENT_VALUE = "This is CVM colorBot config."
CF_HDROP = 15
DRAG_QUERY_FILE_COUNT = 0xFFFFFFFF
GMEM_MOVEABLE = 0x0002
GMEM_ZEROINIT = 0x0040
GHND = GMEM_MOVEABLE | GMEM_ZEROINIT


class DROPFILES(ctypes.Structure):
    _fields_ = [
        ("pFiles", wintypes.DWORD),
        ("pt_x", wintypes.LONG),
        ("pt_y", wintypes.LONG),
        ("fNC", wintypes.BOOL),
        ("fWide", wintypes.BOOL),
    ]


if os.name == "nt":
    KERNEL32 = ctypes.WinDLL("kernel32", use_last_error=True)
    USER32 = ctypes.WinDLL("user32", use_last_error=True)
    SHELL32 = ctypes.WinDLL("shell32", use_last_error=True)

    KERNEL32.GlobalAlloc.argtypes = [wintypes.UINT, ctypes.c_size_t]
    KERNEL32.GlobalAlloc.restype = wintypes.HANDLE
    KERNEL32.GlobalLock.argtypes = [wintypes.HANDLE]
    KERNEL32.GlobalLock.restype = wintypes.LPVOID
    KERNEL32.GlobalUnlock.argtypes = [wintypes.HANDLE]
    KERNEL32.GlobalUnlock.restype = wintypes.BOOL
    KERNEL32.GlobalFree.argtypes = [wintypes.HANDLE]
    KERNEL32.GlobalFree.restype = wintypes.HANDLE

    USER32.OpenClipboard.argtypes = [wintypes.HWND]
    USER32.OpenClipboard.restype = wintypes.BOOL
    USER32.EmptyClipboard.argtypes = []
    USER32.EmptyClipboard.restype = wintypes.BOOL
    USER32.SetClipboardData.argtypes = [wintypes.UINT, wintypes.HANDLE]
    USER32.SetClipboardData.restype = wintypes.HANDLE
    USER32.GetClipboardData.argtypes = [wintypes.UINT]
    USER32.GetClipboardData.restype = wintypes.HANDLE
    USER32.IsClipboardFormatAvailable.argtypes = [wintypes.UINT]
    USER32.IsClipboardFormatAvailable.restype = wintypes.BOOL
    USER32.CloseClipboard.argtypes = []
    USER32.CloseClipboard.restype = wintypes.BOOL

    SHELL32.DragQueryFileW.argtypes = [wintypes.HANDLE, wintypes.UINT, wintypes.LPWSTR, wintypes.UINT]
    SHELL32.DragQueryFileW.restype = wintypes.UINT
else:
    KERNEL32 = None
    USER32 = None
    SHELL32 = None

BUTTONS = {
    0: 'Left Mouse Button',
    1: 'Right Mouse Button',
    2: 'Middle Mouse Button',
    3: 'Side Mouse 4 Button',
    4: 'Side Mouse 5 Button'
}
BUTTON_NAME_TO_IDX = {name: idx for idx, name in BUTTONS.items()}
BUTTON_IDX_TO_VK = {
    0: 0x01,
    1: 0x02,
    2: 0x04,
    3: 0x05,
    4: 0x06,
}

ADS_KEY_DISPLAY_TO_BINDING = {
    "Right Mouse Button": "Right Mouse Button",
    "Left Mouse Button": "Left Mouse Button",
    "Middle Mouse Button": "Middle Mouse Button",
    "Side Mouse 4 Button": "Side Mouse 4 Button",
    "Side Mouse 5 Button": "Side Mouse 5 Button",
    "Left Shift": "LSHIFT",
    "Right Shift": "RSHIFT",
    "Left Ctrl": "LCONTROL",
    "Right Ctrl": "RCONTROL",
    "Left Alt": "LMENU",
    "Right Alt": "RMENU",
    "Space": "SPACE",
    "E": "E",
    "Q": "Q",
    "F": "F",
    "R": "R",
    "C": "C",
    "V": "V",
    "X": "X",
    "Z": "Z",
    "W": "W",
    "A": "A",
    "S": "S",
    "D": "D",
}

ADS_KEY_BINDING_TO_DISPLAY = {
    str(binding).upper(): display for display, binding in ADS_KEY_DISPLAY_TO_BINDING.items()
}

BIND_CAPTURE_KEY_TOKENS = (
    ["SPACE", "TAB", "ENTER", "ESCAPE", "LSHIFT", "RSHIFT", "LCONTROL", "RCONTROL", "LMENU", "RMENU", "UP", "DOWN", "LEFT", "RIGHT"]
    + [chr(code) for code in range(ord("A"), ord("Z") + 1)]
    + [str(num) for num in range(10)]
    + [f"F{i}" for i in range(1, 13)]
)

ADS_KEY_TYPE_DISPLAY_TO_VALUE = {
    "Hold": "hold",
    "Toggle": "toggle",
}

ADS_KEY_TYPE_VALUE_TO_DISPLAY = {
    str(value).lower(): display for display, value in ADS_KEY_TYPE_DISPLAY_TO_VALUE.items()
}

TRIGGER_TYPE_DISPLAY = {
    "current": "Classic Trigger",
    "rgb": "RGB Trigger",
}

RGB_TRIGGER_PROFILE_DISPLAY = {
    "red": "Red",
    "yellow": "Yellow",
    "purple": "Purple",
    "custom": "Custom",
}

TRIGGER_STRAFE_MODE_DISPLAY = {
    "off": "Off",
    "auto": "Auto Strafe",
    "manual_wait": "Manual Wait",
}

AIM_MODE_DISPLAY_TO_VALUE = {
    "ABCurves": "ABCurves",
    "Normal": "Normal",
    "WindMouse": "WindMouse",
}

AIM_MODE_VALUE_TO_DISPLAY = {value: key for key, value in AIM_MODE_DISPLAY_TO_VALUE.items()}
AIM_MODE_OPTIONS = list(AIM_MODE_DISPLAY_TO_VALUE.keys())

# Quick Profile whitelist: switches ONLY Main Aim parameters, preserving Hardware/Capture, arm state & OBS-synced HSV.
QUICK_PROFILE_AIM_KEYS = frozenset({
    "mode",
    "fovsize",
    "ads_fov_enabled",
    "ads_fovsize",
    "deadzone_fov_enabled",
    "deadzone_fovsize",
    "deadzone_stop_delay_min_ms",
    "deadzone_stop_delay_max_ms",
    "aim_type",
    "aim_offsetX",
    "aim_offsetY",
    "aim_offset_distance_scaling",
    "aim_offset_ref_height",
    "selected_mouse_button",
    "aimbot_activation_type",
    "ads_key",
    "ads_key_type",
    "in_game_sens",
    "mouse_dpi",
    "normal_x_speed",
    "normal_y_speed",
    "normalsmooth",
    "normalsmoothfov",
    "abcurves_x_speed",
    "abcurves_y_speed",
    "abcurves_max_step",
    "abcurves_seed",
    "abcurves_commitment_ms",
    "wm_gravity",
    "wm_wind",
    "wm_max_step",
    "wm_min_step",
    "wm_min_delay",
    "wm_max_delay",
    "wm_distance_threshold",
    "aim_latest_frame_priority",
    "move_queue_merge_batch",
})

class ViewerApp(ctk.CTk):
    """主應用程式 UI (Ultra Minimalist)。"""
    
    def __init__(self, tracker, capture_service):
        super().__init__()
        
        # --- Window setup ---
        self.title("CVM colorBot")
        self.geometry("1280x950")
        self._window_icon_photo = None
        self._hicon_big = None
        self._hicon_small = None
        self._apply_window_icon()
        raw_ui_style = str(getattr(config, "ui_style", "") or "").strip().lower()
        if raw_ui_style in THEME_PRESETS:
            self._ui_style = raw_ui_style
        else:
            self._ui_style = "hud"
        # RCS, Trigger, Magnet Trigger, Sec Aimbot & Anti-Smoke disabled for PC2 minimal aim setup
        config.enabletb = False
        config.enable_magnet_trigger = False
        config.enablercs = False
        config.enableaim_sec = False
        config.anti_smoke_enabled = False
        config.anti_smoke_enabled_sec = False
        if str(getattr(config, "mode", "ABCurves")) not in AIM_MODE_VALUE_TO_DISPLAY:
            config.mode = "ABCurves"
        if not hasattr(config, "gpu_opencl_enabled"):
            config.gpu_opencl_enabled = True
        self._legacy_ui_mode = self._ui_style == "classic"
        self._ui_simple_mode = bool(getattr(config, "ui_simple_mode", False))
        self._active_quick_profile = None
        self._quick_profile_buttons = {}
        self._profile_cycle_was_down = False
        self._profile_cycle_last_ts = 0.0
        self._status_toast_after_id = None
        self._mouse_path_replay_slot_main = "Live"
        self._hud_fps_history = [0.0] * 40
        self.hud_nav_bar = None
        self.hud_quick_bar = None
        self.hud_quick_bar_host = None
        self.hud_stream_metric = None
        self.hud_decode_metric = None
        self.hud_hw_metric = None
        self.hud_toggle_metric = None
        self.hud_status_box = None
        self.hud_status_title = None
        self.hud_status_sub = None
        self.hud_status_dot = None
        self.hud_fps_canvas = None
        self.hud_fps_graph_val = None
        self.hud_hsv_summary_labels = {}
        self.header_fps_pill = None
        self.header_hw_pill = None
        self.header_toggle_pill = None
        self.mode_lite_btn = None
        self.mode_pro_btn = None
        config.language = i18n.set_language(getattr(config, "language", "en"))
        _apply_theme_preset(self._ui_style)
        
        # 注意: 若啟用 overrideredirect(True)，系統框線與 taskbar 行為可能不同
        # If you need normal window decorations, keep it commented out.
        self.overrideredirect(True)
        self._is_maximized = False
        self._restore_geometry = self.geometry()
        self._taskbar_style_applied = False
        
        self.configure(fg_color=COLOR_BG)
        
        # 預設不置頂，避免影響其他 app/focus
        self.attributes('-topmost', False)
        self.bind("<Map>", self._on_window_map)
        self.after(60, self._poll_profile_cycle_hotkey)
        self.after(50, self._ensure_taskbar_icon)
        
        # --- Core services ---
        self.tracker = tracker
        self.capture = capture_service
        
        # --- Mouse input monitor ---
        self.mouse_input_monitor = MouseInputMonitor()
        
        # --- Update Checker ---
        self.update_checker = get_update_checker()
        self._update_check_in_progress = False
        
        # --- Debug tab state (init once to preserve tab-switch state) ---
        self.debug_mouse_input_var = tk.BooleanVar(value=False)
        
        # --- UI runtime state ---
        self._slider_widgets = {}
        self._checkbox_vars = {}
        self._option_widgets = {}
        self._active_tab_name = "General"
        self._clipboard_import_poll_interval_ms = 1200
        self._clipboard_import_last_declined_signature = None
        self._clipboard_import_last_declined_config_fingerprint = None
        self._clipboard_import_imported_signatures = set()
        self._clipboard_import_prompt_open = False
        raw_section_states = getattr(config, "ui_collapsible_states", {})
        self._collapsible_section_states = (
            dict(raw_section_states) if isinstance(raw_section_states, dict) else {}
        )
        self.current_frame = None
        
        # 啟動時使用 config.capture_mode
        init_mode = getattr(config, "capture_mode", "UDP")
        self.capture.set_mode(init_mode)
        self.capture_method_var = tk.StringVar(value=init_mode)
        
        # --- Capture control cache (restore from config) ---
        raw_udp_ip = str(getattr(config, "udp_ip", "")).strip()
        if not raw_udp_ip or raw_udp_ip.lower() == "auto":
            raw_udp_ip = detect_local_ipv4()
            config.udp_ip = raw_udp_ip
        self.saved_udp_ip = raw_udp_ip
        self.saved_udp_port = getattr(config, "udp_port", "1234")
        self.saved_teleport_host = str(getattr(config, "teleport_host", ""))
        self.saved_teleport_port = str(getattr(config, "teleport_port", "0"))
        self.saved_teleport_stream_key = str(getattr(config, "teleport_stream_key", ""))
        self._teleport_stream_display_to_key = {}
        self._capture_card_display_to_index = {}
        self._capture_card_display_to_name = {}
        self.saved_ndi_source = getattr(config, "last_ndi_source", None)
        self.saved_mouse_api = getattr(config, "mouse_api", "Medius")
        self.saved_keyboard_api_enabled = bool(getattr(config, "keyboard_api_enabled", False))
        self.saved_keyboard_api = getattr(config, "keyboard_api", "Follow Mouse API")
        self.saved_net_ip = getattr(config, "net_ip", "192.168.2.188")
        self.saved_net_port = getattr(config, "net_port", "6234")
        self.saved_net_uuid = getattr(config, "net_uuid", getattr(config, "net_mac", ""))
        self.saved_kmboxa_vid_pid = str(
            getattr(config, "kmboxa_vid_pid", f"{getattr(config, 'kmboxa_vid', 0)}/{getattr(config, 'kmboxa_pid', 0)}")
        )
        self.saved_serial_port_mode = str(getattr(config, "serial_port_mode", "Auto"))
        self.saved_serial_port = str(getattr(config, "serial_port", ""))
        self.saved_serial_auto_switch_4m = bool(getattr(config, "serial_auto_switch_4m", False))
        self.saved_arduino_port = str(getattr(config, "arduino_port", ""))
        self.saved_arduino_baud = str(getattr(config, "arduino_baud", 115200))
        self.saved_makv2_port = getattr(config, "makv2_port", "")
        self.saved_makv2_baud = str(getattr(config, "makv2_baud", 4000000))
        self.saved_makcu_controller_port = str(getattr(config, "makcu_controller_port", ""))
        self.saved_makcu_controller_baud = str(getattr(config, "makcu_controller_baud", 115200))
        self.saved_makxd_mak_port = str(getattr(config, "makxd_mak_port", ""))
        self.saved_makxd_mak_baud = str(getattr(config, "makxd_mak_baud", 115200))
        self.saved_mak_api_port = str(getattr(config, "mak_api_port", ""))
        self.saved_mak_api_baud = str(getattr(config, "mak_api_baud", 0))
        self.saved_dhz_ip = getattr(config, "dhz_ip", "192.168.2.188")
        self.saved_dhz_port = str(getattr(config, "dhz_port", "5000"))
        self.saved_dhz_random = str(getattr(config, "dhz_random", 0))
        self.saved_ferrum_device_path = str(getattr(config, "ferrum_device_path", ""))
        self.saved_ferrum_connection_type = str(getattr(config, "ferrum_connection_type", "auto"))
        self.saved_ferrum_mode = str(getattr(config, "ferrum_mode", "KmAPI"))
        self.saved_ferrum_net_ip = str(getattr(config, "ferrum_net_ip", "192.168.2.188"))
        self.saved_ferrum_net_port = str(getattr(config, "ferrum_net_port", "6234"))
        self.saved_ferrum_net_uuid = str(getattr(config, "ferrum_net_uuid", ""))
        self.saved_ferrum_dhz_ip = str(getattr(config, "ferrum_dhz_ip", "192.168.8.88"))
        self.saved_ferrum_dhz_port = str(getattr(config, "ferrum_dhz_port", "5000"))
        self.saved_ferrum_dhz_random = str(getattr(config, "ferrum_dhz_random", 0))
        self.saved_medius_port_mode = str(getattr(config, "medius_port_mode", "Auto"))
        self.saved_medius_port = str(getattr(config, "medius_port", ""))
        self.saved_keyboard_ferrum_device_path = str(getattr(config, "keyboard_ferrum_device_path", ""))
        self.saved_keyboard_ferrum_connection_type = str(
            getattr(config, "keyboard_ferrum_connection_type", "auto")
        )
        self.saved_keyboard_ferrum_mode = str(getattr(config, "keyboard_ferrum_mode", "KmAPI"))
        self.saved_keyboard_ferrum_net_ip = str(getattr(config, "keyboard_ferrum_net_ip", "192.168.2.188"))
        self.saved_keyboard_ferrum_net_port = str(getattr(config, "keyboard_ferrum_net_port", "6234"))
        self.saved_keyboard_ferrum_net_uuid = str(getattr(config, "keyboard_ferrum_net_uuid", ""))
        self.saved_keyboard_ferrum_dhz_ip = str(getattr(config, "keyboard_ferrum_dhz_ip", "192.168.8.88"))
        self.saved_keyboard_ferrum_dhz_port = str(getattr(config, "keyboard_ferrum_dhz_port", "5000"))
        self.saved_keyboard_ferrum_dhz_random = str(getattr(config, "keyboard_ferrum_dhz_random", 0))
        self.saved_auto_connect_mouse_api = bool(getattr(config, "auto_connect_mouse_api", False))
        self._mouse_api_connecting = False
        self._mouse_api_connect_job_id = 0
        self._mouse_api_connect_timeout_ms = 12000
        self._keyboard_api_connecting = False
        self._serial_baud_switching = False
        self._capture_switching = False
        self._cached_capture_card_devices = []
        self._capture_connect_job_id = 0
        self._runtime_active = False
        self._runtime_busy = False
        self._runtime_job_id = 0
        self._ignore_settings_events = False
        
        # --- Build layout ---
        self._build_layout()
        
        # --- Periodic jobs ---
        self.after(100, self._process_source_updates)
        self.after(500, self._update_connection_status_loop)
        self.after(200, self._load_initial_config)
        self.after(800, self._maybe_auto_start_runtime)
        self.after(self._clipboard_import_poll_interval_ms, self._poll_clipboard_config_import)
        self.after(300, self._update_performance_stats)  # 更新效能統計 Performance stats
        self.after(50, self._update_mouse_input_debug)  # 更新滑鼠輸入監控 Mouse input debug
        self.after(100, self._update_debug_log)  # 更新 Debug log

    def _is_hud_mode(self):
        return getattr(self, "_ui_style", "hud") == "hud"

    def _is_bento_mode(self):
        return getattr(self, "_ui_style", "hud") == "bento"

    def _uses_two_col_grid(self):
        return self._is_hud_mode() or self._is_bento_mode()

    def _build_layout(self):
        """建立主版面：title bar + (HUD nav/quick bars) + sidebar + content area。"""
        self._hud_ui_cache = {}
        self._hud_spark_items = None
        self._hud_spark_last_points = None
        self._hud_spark_last_draw = 0.0
        self._last_hw_ui_sig = None
        self._last_toggle_indicator_sig = None
        self.grid_columnconfigure(1, weight=1)
        if self._is_hud_mode():
            self.grid_rowconfigure(0, weight=0)
            self.grid_rowconfigure(1, weight=0)
            self.grid_rowconfigure(2, weight=0)
            self.grid_rowconfigure(3, weight=1)
        else:
            self.grid_rowconfigure(0, weight=0)
            self.grid_rowconfigure(1, weight=1)
            self.grid_rowconfigure(2, weight=0)
            self.grid_rowconfigure(3, weight=0)

        # 標題列 Title bar
        self._build_title_bar()

        if self._is_hud_mode():
            self._build_hud_nav_bar()
            self._build_hud_quick_profile_bar()

        # 側欄導覽 / HUD Telemetry Cockpit
        self._build_sidebar()

        # 內容區 Content frame
        content_row = 3 if self._is_hud_mode() else 1
        content_padx = 16 if self._is_hud_mode() else (20 if self._is_bento_mode() else 24)
        content_pady = 14 if self._is_hud_mode() else (16 if self._is_bento_mode() else 20)
        self.content_frame = ctk.CTkScrollableFrame(
            self, fg_color="transparent",
            scrollbar_button_color=COLOR_BORDER,
            scrollbar_button_hover_color=COLOR_ACCENT
        )
        self.content_frame.grid(row=content_row, column=1, sticky="nsew", padx=content_padx, pady=content_pady)

        self._show_general_tab()
        self._update_header_status_pills()

    def _build_title_bar(self):
        """建立標題列 (title bar)。"""
        self.header_fps_pill = None
        self.header_hw_pill = None
        self.header_toggle_pill = None
        self.mode_lite_btn = None
        self.mode_pro_btn = None
        self.hud_stream_metric = None
        self.hud_decode_metric = None
        self.hud_hw_metric = None
        self.hud_toggle_metric = None

        if self._is_hud_mode():
            self.title_bar = ctk.CTkFrame(self, height=40, fg_color="#090D12", corner_radius=0)
            self.title_bar.grid(row=0, column=0, columnspan=2, sticky="ew")
            self.title_bar.pack_propagate(False)

            ctk.CTkFrame(self.title_bar, height=1, fg_color="#162630", corner_radius=0).pack(side="bottom", fill="x")

            bar_inner = ctk.CTkFrame(self.title_bar, fg_color="transparent")
            bar_inner.pack(fill="both", expand=True, padx=12, pady=4)

            # Left: Brand HUD Tag
            title_container = ctk.CTkFrame(bar_inner, fg_color="transparent")
            title_container.pack(side="left", fill="y")

            logo_path = str(get_bundle_dir() / "cvm.jpg")
            self.logo_lbl = None
            if os.path.exists(logo_path):
                try:
                    logo_image = Image.open(logo_path)
                    logo_image = logo_image.resize((20, 20), Image.Resampling.LANCZOS)
                    logo_ctk = ctk.CTkImage(light_image=logo_image, dark_image=logo_image, size=(20, 20))
                    self.logo_lbl = ctk.CTkLabel(title_container, image=logo_ctk, text="")
                    self.logo_lbl.pack(side="left", padx=(0, 8))
                except Exception as e:
                    log_print(f"[UI] Failed to load logo: {e}")

            title_lbl = ctk.CTkLabel(
                title_container,
                text="CVM // TELEMETRY_HUD",
                font=("Consolas", 12, "bold"),
                text_color="#00F0FF",
            )
            title_lbl.pack(side="left")

            current_version = self.update_checker.get_current_version()
            self.version_lbl = ctk.CTkLabel(
                title_container,
                text=f"[v{current_version}]",
                font=("Consolas", 10, "bold"),
                text_color="#64748B",
            )
            self.version_lbl.pack(side="left", padx=(8, 0))
            self.update_btn = None

            # Far right: Window controls
            close_btn = ctk.CTkButton(
                bar_inner,
                text="X",
                width=28,
                height=26,
                fg_color="transparent",
                hover_color="#FF3B5C",
                text_color="#94A3B8",
                font=("Consolas", 11, "bold"),
                command=self._on_close,
                corner_radius=3,
            )
            close_btn.pack(side="right", padx=(2, 0))

            self.maximize_btn = ctk.CTkButton(
                bar_inner,
                text="[]",
                width=28,
                height=26,
                fg_color="transparent",
                hover_color="#0D1D29",
                text_color="#94A3B8",
                font=("Consolas", 10),
                command=self._toggle_maximize,
                corner_radius=3,
            )
            self.maximize_btn.pack(side="right", padx=(2, 0))

            self.minimize_btn = ctk.CTkButton(
                bar_inner,
                text="_",
                width=28,
                height=26,
                fg_color="transparent",
                hover_color="#0D1D29",
                text_color="#94A3B8",
                font=("Consolas", 11, "bold"),
                command=self._on_minimize,
                corner_radius=3,
            )
            self.minimize_btn.pack(side="right", padx=(2, 0))

            ctk.CTkFrame(bar_inner, width=1, height=18, fg_color="#162630").pack(side="right", padx=8)

            # Utility buttons in HUD top bar: Settings & Style cycle
            self.settings_btn = ctk.CTkButton(
                bar_inner,
                text=t("Settings"),
                command=self._open_settings_window,
                fg_color="#0E1822",
                hover_color="#152736",
                border_width=1,
                border_color="#1B3140",
                text_color="#E2F1F8",
                font=("Consolas", 10, "bold"),
                width=78,
                height=24,
                corner_radius=3,
            )
            self.settings_btn.pack(side="right", padx=(4, 0))

            self.ui_style_btn = ctk.CTkButton(
                bar_inner,
                text=t("Style: {style}", style=self._get_ui_style_display_name()),
                command=self._toggle_ui_style,
                fg_color="#0A1A24",
                hover_color="#122B3B",
                border_width=1,
                border_color="#00F0FF",
                text_color="#00F0FF",
                font=("Consolas", 10, "bold"),
                width=92,
                height=24,
                corner_radius=3,
            )
            self.ui_style_btn.pack(side="right", padx=(4, 0))

            ctk.CTkFrame(bar_inner, width=1, height=18, fg_color="#162630").pack(side="right", padx=8)

            # Live Inline HUD Metrics Strip (144Hz Budget Pills)
            metrics_frame = ctk.CTkFrame(bar_inner, fg_color="transparent")
            metrics_frame.pack(side="right", fill="y")

            def _make_metric_pill(text, text_color):
                pill = ctk.CTkFrame(
                    metrics_frame,
                    fg_color="#0A141D",
                    border_width=1,
                    border_color="#162630",
                    corner_radius=4,
                )
                pill.pack(side="right", padx=(6, 0), pady=4)
                lbl = ctk.CTkLabel(
                    pill,
                    text=text,
                    font=("Consolas", 10, "bold"),
                    text_color=text_color,
                )
                lbl.pack(padx=6, pady=1)
                return pill, lbl

            _, self.hud_toggle_metric = _make_metric_pill("AIM: HOLD", "#00F0FF")
            _, self.hud_hw_metric = _make_metric_pill("● HW: OFFLINE", "#FF3B5C")
            self.hud_decode_pill, self.hud_decode_metric = _make_metric_pill("DECODE: --/6.94ms", "#94A3B8")
            _, self.hud_stream_metric = _make_metric_pill("STREAM: -- FPS", "#00F0FF")

            for drag_widget in (self.title_bar, bar_inner, title_container, title_lbl, self.logo_lbl, self.version_lbl):
                if drag_widget is not None:
                    drag_widget.bind("<Button-1>", self.start_move)
                    drag_widget.bind("<B1-Motion>", self.do_move)
            return

        if self._is_bento_mode():
            self.title_bar = ctk.CTkFrame(self, height=48, fg_color="#131824", corner_radius=0)
            self.title_bar.grid(row=0, column=0, columnspan=2, sticky="ew")
            self.title_bar.pack_propagate(False)

            bottom_line = ctk.CTkFrame(self.title_bar, height=1, fg_color="#20293A", corner_radius=0)
            bottom_line.pack(side="bottom", fill="x")

            bar_inner = ctk.CTkFrame(self.title_bar, fg_color="transparent")
            bar_inner.pack(fill="both", expand=True, padx=14, pady=6)

            # Left: Brand + Bento Version Badge
            title_container = ctk.CTkFrame(bar_inner, fg_color="transparent")
            title_container.pack(side="left", fill="y")

            logo_path = str(get_bundle_dir() / "cvm.jpg")
            self.logo_lbl = None
            if os.path.exists(logo_path):
                try:
                    logo_image = Image.open(logo_path)
                    logo_image = logo_image.resize((22, 22), Image.Resampling.LANCZOS)
                    logo_ctk = ctk.CTkImage(light_image=logo_image, dark_image=logo_image, size=(22, 22))
                    self.logo_lbl = ctk.CTkLabel(title_container, image=logo_ctk, text="")
                    self.logo_lbl.pack(side="left", padx=(0, 8))
                except Exception as e:
                    log_print(f"[UI] Failed to load logo: {e}")

            title_lbl = ctk.CTkLabel(
                title_container,
                text="CVM COLORBOT",
                font=("Segoe UI", 13, "bold"),
                text_color="#F8FAFC",
            )
            title_lbl.pack(side="left")

            current_version = self.update_checker.get_current_version()
            badge_wrap = ctk.CTkFrame(
                title_container,
                fg_color="#172554",
                border_color="#1E40AF",
                border_width=1,
                corner_radius=10,
            )
            badge_wrap.pack(side="left", padx=(8, 0), pady=4)
            self.version_lbl = ctk.CTkLabel(
                badge_wrap,
                text=f"v{current_version} BENTO",
                font=("Consolas", 9, "bold"),
                text_color="#60A5FA",
                padx=8,
                pady=1,
            )
            self.version_lbl.pack()
            self.update_btn = None

            # Right: Window controls
            close_btn = ctk.CTkButton(
                bar_inner,
                text="X",
                width=30,
                height=28,
                fg_color="transparent",
                hover_color="#E11D48",
                text_color=COLOR_TEXT_DIM,
                font=("Segoe UI", 11, "bold"),
                command=self._on_close,
                corner_radius=6,
            )
            close_btn.pack(side="right", padx=(2, 0))

            self.maximize_btn = ctk.CTkButton(
                bar_inner,
                text="[]",
                width=30,
                height=28,
                fg_color="transparent",
                hover_color=COLOR_NAV_HOVER_BG,
                text_color=COLOR_TEXT_DIM,
                font=("Consolas", 10),
                command=self._toggle_maximize,
                corner_radius=6,
            )
            self.maximize_btn.pack(side="right", padx=(2, 0))

            self.minimize_btn = ctk.CTkButton(
                bar_inner,
                text="_",
                width=30,
                height=28,
                fg_color="transparent",
                hover_color=COLOR_NAV_HOVER_BG,
                text_color=COLOR_TEXT_DIM,
                font=("Segoe UI", 11, "bold"),
                command=self._on_minimize,
                corner_radius=6,
            )
            self.minimize_btn.pack(side="right", padx=(2, 0))

            ctk.CTkFrame(bar_inner, width=1, height=20, fg_color="#232D42").pack(side="right", padx=10)

            # Segmented Simple (Lite) / Pro Mode Switcher
            mode_seg = ctk.CTkFrame(
                bar_inner,
                fg_color="#0D121B",
                border_color="#232D42",
                border_width=1,
                corner_radius=8,
            )
            mode_seg.pack(side="right", padx=(0, 8), pady=2)

            self.mode_lite_btn = ctk.CTkButton(
                mode_seg,
                text=t("Lite"),
                width=52,
                height=24,
                font=("Segoe UI", 10, "bold"),
                corner_radius=6,
                command=lambda: self._set_ui_simple_mode(True),
            )
            self.mode_lite_btn.pack(side="left", padx=(3, 1), pady=2)

            self.mode_pro_btn = ctk.CTkButton(
                mode_seg,
                text=t("Pro"),
                width=52,
                height=24,
                font=("Segoe UI", 10, "bold"),
                corner_radius=6,
                command=lambda: self._set_ui_simple_mode(False),
            )
            self.mode_pro_btn.pack(side="left", padx=(1, 3), pady=2)
            self._refresh_simple_mode_buttons()

            # Live Telemetry & Status Pills
            pills_frame = ctk.CTkFrame(bar_inner, fg_color="transparent")
            pills_frame.pack(side="right", padx=(0, 8), pady=3)

            self.header_toggle_pill = StatusPill(
                pills_frame,
                label=t("Aim"),
                value=t("Hold"),
                dot_color=COLOR_ACCENT,
            )
            self.header_toggle_pill.pack(side="right", padx=(6, 0))

            self.header_hw_pill = StatusPill(
                pills_frame,
                label=t("HW"),
                value=t("Offline"),
                dot_color=COLOR_DANGER,
            )
            self.header_hw_pill.pack(side="right", padx=(6, 0))

            self.header_fps_pill = StatusPill(
                pills_frame,
                label=str(getattr(self.capture, "mode", "UDP")),
                value="-- FPS",
                dot_color="#64748B",
            )
            self.header_fps_pill.pack(side="right", padx=(0, 0))

            # Window drag bindings
            for drag_widget in (self.title_bar, bar_inner, title_container, title_lbl, self.logo_lbl):
                if drag_widget is not None:
                    drag_widget.bind("<Button-1>", self.start_move)
                    drag_widget.bind("<B1-Motion>", self.do_move)
            return

        self.title_bar = ctk.CTkFrame(self, height=30, fg_color=COLOR_BG, corner_radius=10)
        self.title_bar.grid(row=0, column=0, columnspan=2, sticky="ew")
        
        # Title and version
        title_container = ctk.CTkFrame(self.title_bar, fg_color="transparent")
        title_container.pack(side="left", padx=20)
        
        # Logo icon
        logo_path = str(get_bundle_dir() / "cvm.jpg")
        self.logo_lbl = None
        if os.path.exists(logo_path):
            try:
                logo_image = Image.open(logo_path)
                # 調整 logo 尺寸為 20x20
                logo_image = logo_image.resize((20, 20), Image.Resampling.LANCZOS)
                logo_ctk = ctk.CTkImage(light_image=logo_image, dark_image=logo_image, size=(20, 20))
                self.logo_lbl = ctk.CTkLabel(
                    title_container,
                    image=logo_ctk,
                    text=""
                )
                self.logo_lbl.pack(side="left", padx=(0, 10))
            except Exception as e:
                log_print(f"[UI] Failed to load logo: {e}")
        
        title_lbl = ctk.CTkLabel(
            title_container, 
            text="CVM colorBot", 
            font=("Consolas", 11, "bold"),
            text_color=COLOR_ACCENT
        )
        title_lbl.pack(side="left")
        
        # Version label
        current_version = self.update_checker.get_current_version()
        self.version_lbl = ctk.CTkLabel(
            title_container,
            text=f"v{current_version}",
            font=("Consolas", 9),
            text_color=COLOR_TEXT_DIM
        )
        self.version_lbl.pack(side="left", padx=(10, 0))
        
        # Update button (only show if update available)
        self.update_btn = None
        
        # 關閉按鈕 Close button
        close_btn = ctk.CTkButton(
            self.title_bar, 
            text="X",
            width=30, 
            height=30,
            fg_color="transparent", 
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            font=("Arial", 12),
            command=self._on_close,
            corner_radius=8
        )
        close_btn.pack(side="right", padx=5)

        self.maximize_btn = ctk.CTkButton(
            self.title_bar,
            text="[]",
            width=30,
            height=30,
            fg_color="transparent",
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            font=("Arial", 10),
            command=self._toggle_maximize,
            corner_radius=8
        )
        self.maximize_btn.pack(side="right", padx=(0, 2))

        self.minimize_btn = ctk.CTkButton(
            self.title_bar,
            text="_",
            width=30,
            height=30,
            fg_color="transparent",
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            font=("Arial", 12),
            command=self._on_minimize,
            corner_radius=8
        )
        self.minimize_btn.pack(side="right", padx=(0, 2))
        
        # 視窗拖曳事件 Drag behavior
        self.title_bar.bind("<Button-1>", self.start_move)
        self.title_bar.bind("<B1-Motion>", self.do_move)
        title_lbl.bind("<Button-1>", self.start_move)
        title_lbl.bind("<B1-Motion>", self.do_move)
        if self.logo_lbl:
            self.logo_lbl.bind("<Button-1>", self.start_move)
            self.logo_lbl.bind("<B1-Motion>", self.do_move)

    def _build_hud_nav_bar(self):
        """Demo 3 horizontal monospace command tab bar + START/STOP + Lite/Pro."""
        self.hud_nav_bar = ctk.CTkFrame(self, height=38, fg_color="#080B10", corner_radius=0)
        self.hud_nav_bar.grid(row=1, column=0, columnspan=2, sticky="ew")
        self.hud_nav_bar.pack_propagate(False)

        ctk.CTkFrame(self.hud_nav_bar, height=1, fg_color="#162630", corner_radius=0).pack(side="bottom", fill="x")

        inner = ctk.CTkFrame(self.hud_nav_bar, fg_color="transparent")
        inner.pack(fill="both", expand=True, padx=10, pady=0)

        self.nav_buttons = {}
        self.nav_indicators = {}

        tabs = [
            ("General", "01", self._show_general_tab),
            ("Main Aimbot", "02", self._show_aimbot_tab),
            ("Config", "03", self._show_config_tab),
            ("Debug", "04", self._show_debug_tab),
        ]

        tabs_left = ctk.CTkFrame(inner, fg_color="transparent")
        tabs_left.pack(side="left", fill="y")

        for tab_name, code, cmd in tabs:
            slot = ctk.CTkFrame(tabs_left, fg_color="transparent", corner_radius=0)
            slot.pack(side="left", fill="y", padx=(0, 2))

            btn = ctk.CTkButton(
                slot,
                text=f"[{code}] {t(tab_name).upper()}",
                height=34,
                width=0,
                fg_color="transparent",
                hover_color="#0D1924",
                text_color="#64748B",
                font=("Consolas", 10, "bold"),
                corner_radius=0,
                border_width=0,
                command=lambda name=tab_name, fn=cmd: self._handle_nav_click(name, fn),
            )
            btn.pack(side="top", fill="x", padx=4, pady=(1, 0))

            underline = ctk.CTkFrame(slot, height=2, fg_color="transparent", corner_radius=0)
            underline.pack(side="bottom", fill="x")

            self.nav_buttons[tab_name] = btn
            self.nav_indicators[tab_name] = underline

        # Right side of command bar: START/STOP Engine + Lite/Pro toggle
        controls_right = ctk.CTkFrame(inner, fg_color="transparent")
        controls_right.pack(side="right", fill="y", pady=4)

        self.runtime_btn = ctk.CTkButton(
            controls_right,
            text=f"▶ {t('START ENGINE')}",
            command=self._toggle_runtime,
            fg_color="#00B8D4",
            hover_color="#00F0FF",
            text_color="#041016",
            font=("Consolas", 10, "bold"),
            width=136,
            height=28,
            corner_radius=3,
        )
        self.runtime_btn.pack(side="right", padx=(6, 0))
        self._refresh_runtime_button()

        mode_seg = ctk.CTkFrame(
            controls_right,
            fg_color="#05070A",
            border_color="#162630",
            border_width=1,
            corner_radius=3,
        )
        mode_seg.pack(side="right", padx=(6, 0))

        self.mode_lite_btn = ctk.CTkButton(
            mode_seg,
            text=t("Lite"),
            width=50,
            height=22,
            font=("Consolas", 10, "bold"),
            corner_radius=2,
            command=lambda: self._set_ui_simple_mode(True),
        )
        self.mode_lite_btn.pack(side="left", padx=(2, 1), pady=2)

        self.mode_pro_btn = ctk.CTkButton(
            mode_seg,
            text=t("Pro"),
            width=50,
            height=22,
            font=("Consolas", 10, "bold"),
            corner_radius=2,
            command=lambda: self._set_ui_simple_mode(False),
        )
        self.mode_pro_btn.pack(side="left", padx=(1, 2), pady=2)
        self._refresh_simple_mode_buttons()
        self._set_nav_active(self._active_tab_name)

    def _build_hud_quick_profile_bar(self):
        """Dedicated 1-click Quick Profile Switcher strip for Demo 3 HUD."""
        self.hud_quick_bar = ctk.CTkFrame(self, height=36, fg_color="#070A0F", corner_radius=0)
        self.hud_quick_bar.grid(row=2, column=0, columnspan=2, sticky="ew")
        self.hud_quick_bar.pack_propagate(False)

        ctk.CTkFrame(self.hud_quick_bar, height=1, fg_color="#15232D", corner_radius=0).pack(side="bottom", fill="x")

        inner = ctk.CTkFrame(self.hud_quick_bar, fg_color="transparent")
        inner.pack(fill="both", expand=True, padx=12, pady=4)

        ctk.CTkLabel(
            inner,
            text=f"// {heading('Quick Profiles')}:",
            font=("Consolas", 10, "bold"),
            text_color="#00F0FF",
        ).pack(side="left", padx=(0, 8))

        self.hud_quick_bar_host = ctk.CTkFrame(inner, fg_color="transparent")
        self.hud_quick_bar_host.pack(side="left", fill="y")

        refresh_btn = ctk.CTkButton(
            inner,
            text="↻",
            width=26,
            height=24,
            fg_color="#0A131C",
            hover_color="#132536",
            border_width=1,
            border_color="#1B3140",
            text_color="#94A3B8",
            font=("Consolas", 11, "bold"),
            corner_radius=3,
            command=self._populate_hud_quick_profile_buttons,
        )
        refresh_btn.pack(side="left", padx=(6, 0))

        self.status_indicator = ctk.CTkLabel(
            inner,
            text=t("Status: Offline"),
            text_color=COLOR_TEXT_DIM,
            font=("Consolas", 10),
            anchor="e",
        )
        self.status_indicator.pack(side="right", padx=(8, 0))

        self._populate_hud_quick_profile_buttons()

    def _populate_hud_quick_profile_buttons(self):
        host = getattr(self, "hud_quick_bar_host", None)
        if host is None:
            return
        try:
            if not host.winfo_exists():
                return
        except Exception:
            return
        for child in host.winfo_children():
            child.destroy()
        self._quick_profile_buttons = {}
        names = self._list_quick_profile_names(limit=6)
        if not names:
            ctk.CTkLabel(
                host,
                text=t("No saved profiles"),
                font=("Consolas", 10),
                text_color=COLOR_TEXT_DIM,
            ).pack(side="left")
            return
        for idx, profile_name in enumerate(names, 1):
            label = f"[{idx}] {self._format_quick_profile_label(profile_name)}"
            btn = ctk.CTkButton(
                host,
                text=label,
                height=24,
                width=0,
                fg_color="#0B121A",
                hover_color="#102533",
                border_width=1,
                border_color="#1B3040",
                text_color="#CBD5E1",
                font=("Consolas", 10, "bold"),
                corner_radius=3,
                command=lambda n=profile_name: self._quick_load_profile(n),
            )
            btn.pack(side="left", padx=(0, 5))
            self._quick_profile_buttons[profile_name] = btn
        self._refresh_quick_profile_highlights()

    def _build_sidebar(self):
        """建立側邊欄：HUD Telemetry Cockpit / Bento / Classic / Neon。"""
        if self._is_hud_mode():
            self.sidebar = ctk.CTkFrame(self, width=258, fg_color="#070A0E", corner_radius=0)
            self.sidebar.grid(row=3, column=0, sticky="ns")
            self.sidebar.grid_propagate(False)

            ctk.CTkFrame(self.sidebar, width=1, fg_color="#162630", corner_radius=0).pack(side="right", fill="y")

            cockpit = ctk.CTkFrame(self.sidebar, fg_color="transparent")
            cockpit.pack(fill="both", expand=True, padx=10, pady=10)

            # 1. Runtime / Aim Activation Status Banner (Read-Only Telemetry)
            self.hud_status_box = ctk.CTkFrame(
                cockpit,
                fg_color="#081E26",
                border_color="#00F0FF",
                border_width=1,
                corner_radius=4,
            )
            self.hud_status_box.pack(fill="x", pady=(0, 10))

            box_inner = ctk.CTkFrame(self.hud_status_box, fg_color="transparent")
            box_inner.pack(fill="x", padx=10, pady=9)

            top_row = ctk.CTkFrame(box_inner, fg_color="transparent")
            top_row.pack(fill="x")
            ctk.CTkLabel(
                top_row,
                text=t("RUNTIME STATE // AIM ACTIVATION"),
                font=("Consolas", 8, "bold"),
                text_color="#64748B",
                anchor="w",
            ).pack(side="left")
            self.hud_status_dot = ctk.CTkLabel(
                top_row,
                text="●",
                font=("Arial", 11, "bold"),
                text_color="#00F0FF",
            )
            self.hud_status_dot.pack(side="right")

            self.hud_status_title = ctk.CTkLabel(
                box_inner,
                text="[ AIMBOT: HOLD MODE ]",
                font=("Consolas", 11, "bold"),
                text_color="#00F0FF",
                anchor="w",
            )
            self.hud_status_title.pack(fill="x", pady=(2, 0))

            self.hud_status_sub = ctk.CTkLabel(
                box_inner,
                text="",
                font=("Consolas", 9),
                text_color="#94A3B8",
                anchor="w",
            )
            self.hud_status_sub.pack(fill="x", pady=(2, 0))

            # Minimal HUD: zero Canvas sparkline overhead — pure zero-stall telemetry matrix
            self.hud_fps_canvas = None
            self.hud_fps_graph_val = None

            # 2. Live Profile, HSV & GPU/CPU Compute Matrix (Read-only summary)
            spec_panel = ctk.CTkFrame(
                cockpit,
                fg_color="#090D13",
                border_color="#15232D",
                border_width=1,
                corner_radius=4,
            )
            spec_panel.pack(fill="x", pady=(0, 10))

            ctk.CTkLabel(
                spec_panel,
                text="// ACTIVE_PROFILE_MATRIX",
                font=("Consolas", 9, "bold"),
                text_color="#00F0FF",
                anchor="w",
            ).pack(fill="x", padx=10, pady=(7, 4))
            ctk.CTkFrame(spec_panel, height=1, fg_color="#132029").pack(fill="x", padx=10, pady=(0, 5))

            self.hud_hsv_summary_labels = {}
            for key, label_txt in (
                ("profile", "PROFILE"),
                ("mode", "AIM_MODE"),
                ("fov", "FOV_RADIUS"),
                ("color", "TARGET_COLOR"),
                ("hsv", "HSV_RANGE"),
                ("compute", "COMPUTE"),
            ):
                row = ctk.CTkFrame(spec_panel, fg_color="transparent")
                row.pack(fill="x", padx=10, pady=2)
                ctk.CTkLabel(
                    row,
                    text=label_txt,
                    font=("Consolas", 9),
                    text_color="#64748B",
                    anchor="w",
                ).pack(side="left")
                val_lbl = ctk.CTkLabel(
                    row,
                    text="--",
                    font=("Consolas", 9, "bold"),
                    text_color="#10B981" if key == "compute" else ("#00F0FF" if key in ("color", "profile") else "#E2F1F8"),
                    anchor="e",
                )
                val_lbl.pack(side="right")
                self.hud_hsv_summary_labels[key] = val_lbl
            ctk.CTkFrame(spec_panel, height=6, fg_color="transparent").pack(fill="x")

            # 4. Hardware & Performance Counters (keeps all legacy attributes alive)
            hw_panel = ctk.CTkFrame(
                cockpit,
                fg_color="#090D13",
                border_color="#15232D",
                border_width=1,
                corner_radius=4,
            )
            hw_panel.pack(fill="x", pady=(0, 8))

            ctk.CTkLabel(
                hw_panel,
                text="// HARDWARE_&_TIMING",
                font=("Consolas", 9, "bold"),
                text_color="#00F0FF",
                anchor="w",
            ).pack(fill="x", padx=10, pady=(7, 4))
            ctk.CTkFrame(hw_panel, height=1, fg_color="#132029").pack(fill="x", padx=10, pady=(0, 5))

            fps_row = ctk.CTkFrame(hw_panel, fg_color="transparent")
            fps_row.pack(fill="x", padx=10, pady=1)
            self.fps_label = ctk.CTkLabel(
                fps_row, text=t("FPS: --"), text_color="#E2F1F8", font=("Consolas", 9, "bold"), anchor="w"
            )
            self.fps_label.pack(side="left")
            self.total_delay_label = ctk.CTkLabel(
                fps_row, text=t("Delay: -- ms"), text_color="#94A3B8", font=("Consolas", 9), anchor="e"
            )
            self.total_delay_label.pack(side="right")

            self.decode_delay_label = ctk.CTkLabel(
                hw_panel, text=t("Decode: -- ms"), text_color="#94A3B8", font=("Consolas", 9), anchor="w"
            )
            self.decode_delay_label.pack(fill="x", padx=10, pady=(1, 2))

            self.hardware_type_label = ctk.CTkLabel(
                hw_panel,
                text=t("Hardware: {mode}", mode=getattr(config, "mouse_api", "Medius")),
                text_color="#CBD5E1",
                font=("Consolas", 9),
                anchor="w",
            )
            self.hardware_type_label.pack(fill="x", padx=10)

            self.hardware_conn_label = ctk.CTkLabel(
                hw_panel,
                text=t("Hardware Status: Disconnected"),
                text_color=COLOR_DANGER,
                font=("Consolas", 9, "bold"),
                anchor="w",
            )
            self.hardware_conn_label.pack(fill="x", padx=10, pady=(1, 4))

            self._hardware_info_expanded = False
            self.hardware_details_toggle = ctk.CTkButton(
                hw_panel,
                text=t("Hardware Info"),
                command=self._toggle_hardware_info_details,
                fg_color="#0E1822",
                hover_color="#152736",
                border_width=1,
                border_color="#1B3140",
                text_color="#94A3B8",
                font=("Consolas", 9),
                anchor="w",
                height=22,
                corner_radius=3,
            )
            self.hardware_details_toggle.pack(fill="x", padx=10, pady=(0, 8))

            self.hardware_details_label = ctk.CTkLabel(
                hw_panel,
                text="",
                text_color="#94A3B8",
                font=("Consolas", 9),
                anchor="w",
                justify="left",
            )
            self._update_hardware_status_ui()

            # Theme button at bottom of telemetry panel
            self.theme_btn = ctk.CTkButton(
                cockpit,
                text=t("Dark Mode") if ctk.get_appearance_mode() == "Dark" else t("Light Mode"),
                fg_color="#090D13",
                hover_color="#111C28",
                border_width=1,
                border_color="#15232D",
                text_color="#64748B",
                height=24,
                font=("Consolas", 9),
                command=self._toggle_theme,
                corner_radius=3,
            )
            self.theme_btn.pack(side="bottom", fill="x")
            self._draw_hud_fps_sparkline()
            return

        if self._is_bento_mode():
            self.sidebar = ctk.CTkFrame(self, width=228, fg_color=COLOR_SIDEBAR, corner_radius=0)
            self.sidebar.grid(row=1, column=0, sticky="ns")
            self.sidebar.grid_propagate(False)

            sep = ctk.CTkFrame(self.sidebar, width=1, fg_color="#1F2839")
            sep.pack(side="right", fill="y")

            # Top primary START/STOP action card
            action_wrap = ctk.CTkFrame(self.sidebar, fg_color="transparent")
            action_wrap.pack(fill="x", padx=14, pady=(14, 8))

            self.runtime_btn = ctk.CTkButton(
                action_wrap,
                text=t("START ENGINE"),
                command=self._toggle_runtime,
                fg_color="#2563EB",
                hover_color="#3B82F6",
                text_color="#FFFFFF",
                font=("Segoe UI", 12, "bold"),
                anchor="center",
                height=40,
                corner_radius=10,
            )
            self.runtime_btn.pack(fill="x")
            self._refresh_runtime_button()

            self.status_indicator = ctk.CTkLabel(
                action_wrap,
                text=t("Status: Offline"),
                text_color=COLOR_TEXT_DIM,
                font=("Segoe UI", 10),
                anchor="w",
                height=18,
            )
            self.status_indicator.pack(fill="x", pady=(6, 0))

            ctk.CTkFrame(self.sidebar, height=1, fg_color="#1F2839").pack(fill="x", padx=14, pady=(4, 4))

            # Navigation links
            nav_container = ctk.CTkFrame(self.sidebar, fg_color="transparent")
            nav_container.pack(fill="x", padx=12, pady=(2, 4))

            self.nav_buttons = {}
            self.nav_indicators = {}

            self._add_sidebar_group_label(nav_container, "Core")
            self._add_nav_item(nav_container, "General", self._show_general_tab, icon="◆")

            self._add_sidebar_group_label(nav_container, "Combat")
            self._add_nav_item(nav_container, "Main Aimbot", self._show_aimbot_tab, icon="◎")

            self._add_sidebar_group_label(nav_container, "System")
            self._add_nav_item(nav_container, "Config", self._show_config_tab, icon="▤")
            self._add_nav_item(nav_container, "Debug", self._show_debug_tab, icon="⚙")

            self._set_nav_active(self._active_tab_name)

            # Bottom dock: Quick Profiles + Compact Telemetry + Utility buttons
            bottom_frame = ctk.CTkFrame(self.sidebar, fg_color="transparent")
            bottom_frame.pack(side="bottom", fill="x", padx=12, pady=(4, 12))

            self._build_quick_profiles_card(bottom_frame)

            # Compact Telemetry & Hardware mini-card (preserves all legacy widget attributes)
            tele_card = ctk.CTkFrame(
                bottom_frame,
                fg_color="#141A27",
                border_color="#20293A",
                border_width=1,
                corner_radius=10,
            )
            tele_card.pack(fill="x", pady=(8, 8))

            tele_row = ctk.CTkFrame(tele_card, fg_color="transparent")
            tele_row.pack(fill="x", padx=10, pady=(7, 2))
            self.fps_label = ctk.CTkLabel(
                tele_row,
                text=t("FPS: --"),
                text_color=COLOR_TEXT,
                font=("Consolas", 9, "bold"),
                anchor="w",
            )
            self.fps_label.pack(side="left")
            self.total_delay_label = ctk.CTkLabel(
                tele_row,
                text=t("Delay: -- ms"),
                text_color=COLOR_TEXT_DIM,
                font=("Consolas", 9),
                anchor="e",
            )
            self.total_delay_label.pack(side="right")

            self.decode_delay_label = ctk.CTkLabel(
                tele_card,
                text=t("Decode: -- ms"),
                text_color=COLOR_TEXT_DIM,
                font=("Consolas", 9),
                anchor="w",
            )
            self.decode_delay_label.pack(fill="x", padx=10, pady=(0, 2))

            self.hardware_type_label = ctk.CTkLabel(
                tele_card,
                text=t("Hardware: {mode}", mode=getattr(config, "mouse_api", "Medius")),
                text_color=COLOR_TEXT_DIM,
                font=("Segoe UI", 9),
                anchor="w",
            )
            self.hardware_type_label.pack(fill="x", padx=10)

            self.hardware_conn_label = ctk.CTkLabel(
                tele_card,
                text=t("Hardware Status: Disconnected"),
                text_color=COLOR_DANGER,
                font=("Segoe UI", 9, "bold"),
                anchor="w",
            )
            self.hardware_conn_label.pack(fill="x", padx=10)

            self._hardware_info_expanded = False
            self.hardware_details_toggle = ctk.CTkButton(
                tele_card,
                text=t("Hardware Info"),
                command=self._toggle_hardware_info_details,
                fg_color="#1A2233",
                hover_color="#232E45",
                text_color=COLOR_TEXT_DIM,
                font=("Segoe UI", 9),
                anchor="w",
                height=22,
                corner_radius=6,
            )
            self.hardware_details_toggle.pack(fill="x", padx=8, pady=(4, 7))

            self.hardware_details_label = ctk.CTkLabel(
                tele_card,
                text="",
                text_color=COLOR_TEXT_DIM,
                font=("Consolas", 9),
                anchor="w",
                justify="left",
            )
            self._update_hardware_status_ui()

            # Settings button
            self.settings_btn = ctk.CTkButton(
                bottom_frame,
                text=t("Settings"),
                command=self._open_settings_window,
                fg_color=COLOR_SURFACE,
                hover_color=COLOR_NAV_HOVER_BG,
                border_width=1,
                border_color=COLOR_BORDER,
                text_color=COLOR_TEXT,
                font=("Segoe UI", 11, "bold"),
                anchor="w",
                height=30,
                corner_radius=8,
            )
            self.settings_btn.pack(fill="x", pady=(0, 6))

            # Compact UI Style + Theme row
            util_row = ctk.CTkFrame(bottom_frame, fg_color="transparent")
            util_row.pack(fill="x")
            util_row.grid_columnconfigure((0, 1), weight=1, uniform="util")

            self.ui_style_btn = ctk.CTkButton(
                util_row,
                text=t("Style: {style}", style=self._get_ui_style_display_name()),
                fg_color=COLOR_SURFACE,
                text_color=COLOR_TEXT_DIM,
                hover_color=COLOR_NAV_HOVER_BG,
                border_width=1,
                border_color=COLOR_BORDER,
                height=26,
                font=("Segoe UI", 9),
                command=self._toggle_ui_style,
                corner_radius=7,
            )
            self.ui_style_btn.grid(row=0, column=0, sticky="ew", padx=(0, 3))

            self.theme_btn = ctk.CTkButton(
                util_row,
                text=t("Dark Mode") if ctk.get_appearance_mode() == "Dark" else t("Light Mode"),
                fg_color=COLOR_SURFACE,
                text_color=COLOR_TEXT_DIM,
                hover_color=COLOR_NAV_HOVER_BG,
                border_width=1,
                border_color=COLOR_BORDER,
                height=26,
                font=("Segoe UI", 9),
                command=self._toggle_theme,
                corner_radius=7,
            )
            self.theme_btn.grid(row=0, column=1, sticky="ew", padx=(3, 0))
            return

        sidebar_width = 165 if self._legacy_ui_mode else 250
        self.sidebar = ctk.CTkFrame(self, width=sidebar_width, fg_color=COLOR_SIDEBAR, corner_radius=0)
        self.sidebar.grid(row=1, column=0, sticky="ns")
        self.sidebar.grid_propagate(False)
        
        # 分隔線 Separator
        sep_color = COLOR_BORDER if self._legacy_ui_mode else "#10263F"
        sep = ctk.CTkFrame(self.sidebar, width=1, fg_color=sep_color)
        sep.pack(side="right", fill="y")

        if not self._legacy_ui_mode:
            brand = ctk.CTkFrame(self.sidebar, fg_color="transparent")
            brand.pack(fill="x", padx=16, pady=(14, 10))
            ctk.CTkLabel(
                brand,
                text="CVM",
                font=("Consolas", 30, "bold"),
                text_color=COLOR_ACCENT,
                anchor="w",
            ).pack(anchor="w")
            ctk.CTkLabel(
                brand,
                text="colorBot",
                font=("Consolas", 11),
                text_color=COLOR_TEXT_DIM,
                anchor="w",
            ).pack(anchor="w", pady=(0, 0))
            ctk.CTkFrame(self.sidebar, height=1, fg_color="#10263F").pack(fill="x", padx=0, pady=(0, 10))

        # 導覽容器 Navigation container
        nav_container = ctk.CTkFrame(self.sidebar, fg_color="transparent")
        nav_padx = 20 if self._legacy_ui_mode else 12
        nav_pady = 20 if self._legacy_ui_mode else (0, 10)
        nav_container.pack(fill="x", padx=nav_padx, pady=nav_pady)
        
        self.nav_buttons = {}
        self.nav_indicators = {}

        if self._legacy_ui_mode:
            tabs = [
                ("General", self._show_general_tab),
                ("Main Aimbot", self._show_aimbot_tab),
                ("Config", self._show_config_tab),
                ("Debug", self._show_debug_tab),
            ]
            for text, cmd in tabs:
                btn = self._create_nav_btn_legacy(nav_container, text, cmd)
                self.nav_buttons[text] = btn
                btn.pack(pady=2, fill="x")
        else:
            # 頂層項目 Top-level item
            self._add_nav_item(nav_container, "General", self._show_general_tab, icon=">")

            self._add_sidebar_group_label(nav_container, "Aimbot")
            self._add_nav_item(nav_container, "Main Aimbot", self._show_aimbot_tab, icon=">")

            self._add_sidebar_group_label(nav_container, "Miscellaneous")
            self._add_nav_item(nav_container, "Config", self._show_config_tab, icon=">")
            self._add_nav_item(nav_container, "Debug", self._show_debug_tab, icon=">")

        self._set_nav_active(self._active_tab_name)
            
        # 側欄底部區塊 Bottom section
        bottom_frame = ctk.CTkFrame(self.sidebar, fg_color="transparent")
        bottom_frame.pack(side="bottom", fill="x", padx=20, pady=20)
        
        # 主題切換 Theme toggle
        self.theme_btn = ctk.CTkButton(
            bottom_frame,
            text=t("Dark Mode") if ctk.get_appearance_mode() == "Dark" else t("Light Mode"),
            fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            hover_color=COLOR_SURFACE,
            anchor="w",
            height=25,
            font=("Roboto", 10),
            command=self._toggle_theme,
            corner_radius=8
        )
        self.theme_btn.pack(fill="x", pady=5)

        self.ui_style_btn = ctk.CTkButton(
            bottom_frame,
            text=t("UI Style: {style}", style=self._get_ui_style_display_name()),
            fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            hover_color=COLOR_SURFACE,
            anchor="w",
            height=25,
            font=("Roboto", 10),
            command=self._toggle_ui_style,
            corner_radius=8,
        )
        self.ui_style_btn.pack(fill="x", pady=(0, 5))
        
        # 效能資訊 Performance labels
        self.fps_label = ctk.CTkLabel(
            bottom_frame, 
            text=t("FPS: --"), 
            text_color=COLOR_TEXT_DIM, 
            font=("Roboto", 9), 
            anchor="w"
        )
        self.fps_label.pack(fill="x", pady=2)
        
        self.decode_delay_label = ctk.CTkLabel(
            bottom_frame, 
            text=t("Decode: -- ms"), 
            text_color=COLOR_TEXT_DIM, 
            font=("Roboto", 9), 
            anchor="w"
        )
        self.decode_delay_label.pack(fill="x", pady=2)
        
        self.total_delay_label = ctk.CTkLabel(
            bottom_frame, 
            text=t("Delay: -- ms"), 
            text_color=COLOR_TEXT_DIM, 
            font=("Roboto", 9), 
            anchor="w"
        )
        self.total_delay_label.pack(fill="x", pady=2)
        
        # 狀態指示器 Status indicator
        self.status_indicator = ctk.CTkLabel(
            bottom_frame,
            text=t("Status: Offline"),
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 10),
            anchor="w",
            height=18,
        )
        self.status_indicator.pack(fill="x")

        self.hardware_type_label = ctk.CTkLabel(
            bottom_frame,
            text=t("Hardware: {mode}", mode=getattr(config, "mouse_api", "Medius")),
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 10),
            anchor="w",
        )
        self.hardware_type_label.pack(fill="x", pady=(4, 0))

        self.hardware_conn_label = ctk.CTkLabel(
            bottom_frame,
            text=t("Hardware Status: Disconnected"),
            text_color=COLOR_DANGER,
            font=("Roboto", 10),
            anchor="w",
        )
        self.hardware_conn_label.pack(fill="x")

        self._hardware_info_expanded = False
        self.hardware_details_toggle = ctk.CTkButton(
            bottom_frame,
            text=t("Hardware Info"),
            command=self._toggle_hardware_info_details,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 9),
            anchor="w",
            height=22,
            corner_radius=8,
        )
        self.hardware_details_toggle.pack(fill="x", pady=(2, 0))

        self.hardware_details_label = ctk.CTkLabel(
            bottom_frame,
            text="",
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 9),
            anchor="w",
            justify="left",
        )
        self._update_hardware_status_ui()

        self.runtime_btn = ctk.CTkButton(
            bottom_frame,
            text=t("START"),
            command=self._toggle_runtime,
            fg_color=COLOR_ACCENT,
            hover_color=COLOR_ACCENT_HOVER,
            text_color="#04140A",
            font=("Consolas", 14, "bold"),
            anchor="center",
            height=36,
            corner_radius=8,
        )
        self.runtime_btn.pack(fill="x", pady=(10, 0))
        self._refresh_runtime_button()
        
        # 設定按鈕 Settings button
        self.settings_btn = ctk.CTkButton(
            bottom_frame,
            text=t("Settings"),
            command=self._open_settings_window,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=("Roboto", 11),
            anchor="w",
            height=30,
            corner_radius=8
        )
        self.settings_btn.pack(fill="x", pady=(8, 0))

    def _set_status_indicator(self, text, text_color=COLOR_TEXT_DIM):
        if not hasattr(self, "status_indicator") or not self.status_indicator.winfo_exists():
            return
        msg = t(str(text).replace("\n", " ").strip())
        max_chars = 90 if self._is_hud_mode() else 36
        if len(msg) > max_chars:
            msg = msg[: max_chars - 3] + "..."
        self.status_indicator.configure(text=msg, text_color=text_color)

    def _refresh_runtime_button(self):
        if not hasattr(self, "runtime_btn") or not self.runtime_btn.winfo_exists():
            return
        is_hud = self._is_hud_mode()
        is_bento = self._is_bento_mode()
        if getattr(self, "_runtime_busy", False):
            label = t("STOPPING...") if getattr(self, "_runtime_active", False) else t("STARTING...")
            self.runtime_btn.configure(
                text=label,
                state="disabled",
                fg_color=COLOR_SURFACE,
                hover_color=COLOR_SURFACE,
                text_color=COLOR_TEXT_DIM,
            )
            return
        if getattr(self, "_runtime_active", False):
            self.runtime_btn.configure(
                text=f"■ {t('STOP ENGINE')}" if (is_hud or is_bento) else t("STOP"),
                state="normal",
                fg_color="#FF3B5C" if is_hud else ("#E11D48" if is_bento else COLOR_DANGER),
                hover_color="#FF5C77" if is_hud else ("#F43F5E" if is_bento else "#FF6B86"),
                text_color="#FFFFFF" if (is_hud or is_bento) else "#140408",
            )
            return
        self.runtime_btn.configure(
            text=f"▶ {t('START ENGINE')}" if (is_hud or is_bento) else t("START"),
            state="normal",
            fg_color="#00B8D4" if is_hud else ("#2563EB" if is_bento else COLOR_ACCENT),
            hover_color="#00F0FF" if is_hud else ("#3B82F6" if is_bento else COLOR_ACCENT_HOVER),
            text_color="#041016" if is_hud else ("#FFFFFF" if is_bento else "#04140A"),
        )

    def _runtime_settings_locked(self):
        return bool(getattr(self, "_runtime_active", False) or getattr(self, "_runtime_busy", False))

    def _set_widget_tree_enabled(self, widget, enabled):
        if widget is None:
            return
        try:
            if not widget.winfo_exists():
                return
        except Exception:
            return
        if getattr(widget, "_allow_during_runtime", False):
            state = "disabled" if getattr(self, "_runtime_busy", False) else "normal"
        else:
            state = "normal" if enabled else "disabled"
        try:
            widget.configure(state=state)
        except Exception:
            pass
        try:
            children = widget.winfo_children()
        except Exception:
            children = []
        for child in children:
            self._set_widget_tree_enabled(child, enabled)

    def _apply_runtime_settings_lock(self):
        enabled = not self._runtime_settings_locked()
        for attr in ("mouse_hardware_frame", "keyboard_hardware_frame", "capture_settings_frame"):
            self._set_widget_tree_enabled(getattr(self, attr, None), enabled)
        if enabled:
            try:
                if hasattr(self, "keyboard_api_option") and self.keyboard_api_option.winfo_exists():
                    keyboard_enabled = bool(getattr(config, "keyboard_api_enabled", False))
                    self.keyboard_api_option.configure(state="normal" if keyboard_enabled else "disabled")
            except Exception:
                pass

    def _restore_locked_mouse_api_option(self):
        if not hasattr(self, "mouse_api_option"):
            return
        try:
            if not self.mouse_api_option.winfo_exists():
                return
        except Exception:
            return
        raw = str(getattr(self, "saved_mouse_api", getattr(config, "mouse_api", "Medius")))
        mapping = {
            "Serial": "Serial (Makcu)",
            "MakAPI": "MAK API",
        }
        display = mapping.get(raw, raw)
        self._ignore_settings_events = True
        try:
            self.mouse_api_option.set(display)
        except Exception:
            pass
        self._ignore_settings_events = False

    def _restore_locked_capture_method_option(self):
        if not hasattr(self, "capture_method_option"):
            return
        try:
            if not self.capture_method_option.winfo_exists():
                return
        except Exception:
            return
        self._ignore_settings_events = True
        try:
            self.capture_method_option.set(self._capture_display_mode(self.capture.mode))
        except Exception:
            pass
        self._ignore_settings_events = False

    def _restore_locked_keyboard_api_option(self):
        if not hasattr(self, "keyboard_api_option"):
            return
        try:
            if not self.keyboard_api_option.winfo_exists():
                return
        except Exception:
            return
        self._ignore_settings_events = True
        try:
            self.keyboard_api_option.set(
                self._normalize_keyboard_api_name(getattr(config, "keyboard_api", "Follow Mouse API"))
            )
        except Exception:
            pass
        self._ignore_settings_events = False

    def _warn_runtime_settings_locked(self, kind="hardware"):
        key = (
            "Status: Stop first to change capture"
            if kind == "capture"
            else "Status: Stop first to change hardware"
        )
        self._set_status_indicator(t(key), COLOR_WARNING)

    def _invalidate_runtime(self):
        self._runtime_job_id = getattr(self, "_runtime_job_id", 0) + 1
        self._runtime_active = False
        self._runtime_busy = False
        self._mouse_api_connecting = False
        self._refresh_runtime_button()

    def _disconnect_runtime_backends(self):
        try:
            from src.utils import mouse as mouse_backend

            mouse_backend.disconnect_all()
        except Exception:
            pass
        try:
            self.capture.disconnect()
        except Exception:
            pass

    def _maybe_auto_start_runtime(self):
        if not bool(getattr(config, "auto_connect_mouse_api", False)):
            return
        if getattr(self, "_runtime_active", False) or getattr(self, "_runtime_busy", False):
            return
        self._start_runtime()

    def _toggle_runtime(self):
        if getattr(self, "_runtime_busy", False):
            return
        if getattr(self, "_runtime_active", False):
            self._stop_runtime()
            return
        self._start_runtime()

    def _start_runtime(self):
        if getattr(self, "_runtime_busy", False) or getattr(self, "_runtime_active", False):
            return
        if getattr(self, "_serial_baud_switching", False):
            self._set_status_indicator("Status: Serial baud switching...", COLOR_TEXT_DIM)
            return
        mouse_payload = self._connect_mouse_api(start_async=False)
        if not mouse_payload:
            return
        capture_payload = self._snapshot_capture_connect_payload()
        self._runtime_busy = True
        self._runtime_job_id = getattr(self, "_runtime_job_id", 0) + 1
        job_id = self._runtime_job_id
        self._refresh_runtime_button()
        self._apply_runtime_settings_lock()
        self._set_status_indicator(t("Status: Starting hardware + capture..."), COLOR_TEXT_DIM)
        threading.Thread(
            target=self._start_runtime_worker,
            args=(job_id, mouse_payload, capture_payload),
            daemon=True,
            name="RuntimeStart",
        ).start()

    def _start_runtime_worker(self, job_id, mouse_payload, capture_payload):
        hw_ok, hw_err = self._execute_mouse_api_connect(mouse_payload)
        cap_ok, cap_err = False, "capture not attempted"
        if job_id != getattr(self, "_runtime_job_id", 0):
            self._disconnect_runtime_backends()
            return
        if hw_ok:
            cap_ok, cap_err = self._connect_capture_backend_sync(capture_payload)
        if job_id != getattr(self, "_runtime_job_id", 0) or not (hw_ok and cap_ok):
            self._disconnect_runtime_backends()
            if job_id != getattr(self, "_runtime_job_id", 0):
                return
        self.after(
            0,
            lambda: self._on_runtime_start_done(job_id, hw_ok, hw_err, cap_ok, cap_err, mouse_payload, capture_payload),
        )

    def _on_runtime_start_done(self, job_id, hw_ok, hw_err, cap_ok, cap_err, mouse_payload, capture_payload):
        if job_id != getattr(self, "_runtime_job_id", 0):
            return
        self._runtime_busy = False
        self._mouse_api_connecting = False
        if hw_ok and cap_ok:
            self._runtime_active = True
            hw_name = mouse_payload.get("mode", "Hardware")
            cap_name = capture_payload.get("mode", "Capture")
            self._set_status_indicator(t("Status: Running ({hw} + {cap})", hw=hw_name, cap=cap_name), COLOR_SUCCESS)
            if cap_name == "NDI":
                self.after(500, self._update_ndi_fov_sliders_after_connect)
            elif cap_name == "UDP":
                self.after(500, self._update_udp_fov_sliders_after_connect)
        else:
            self._runtime_active = False
            if not hw_ok:
                self._set_status_indicator(t("Status: Hardware failed: {error}", error=hw_err), COLOR_DANGER)
            else:
                self._set_status_indicator(t("Status: Capture failed: {error}", error=cap_err), COLOR_DANGER)
        self._refresh_runtime_button()
        self._update_hardware_status_ui()
        self._apply_runtime_settings_lock()
        self._refresh_capture_entry_card()

    def _stop_runtime(self):
        if getattr(self, "_runtime_busy", False) and getattr(self, "_runtime_active", False):
            return
        self._runtime_busy = True
        self._runtime_job_id = getattr(self, "_runtime_job_id", 0) + 1
        job_id = self._runtime_job_id
        self._refresh_runtime_button()
        self._apply_runtime_settings_lock()
        self._set_status_indicator(t("Status: Stopping..."), COLOR_TEXT_DIM)
        threading.Thread(
            target=self._stop_runtime_worker,
            args=(job_id,),
            daemon=True,
            name="RuntimeStop",
        ).start()

    def _stop_runtime_worker(self, job_id):
        self._disconnect_runtime_backends()
        self.after(0, lambda: self._on_runtime_stop_done(job_id))

    def _on_runtime_stop_done(self, job_id=None):
        if job_id is not None and job_id != getattr(self, "_runtime_job_id", 0):
            return
        self._runtime_busy = False
        self._runtime_active = False
        self._mouse_api_connecting = False
        self._set_status_indicator(t("Status: Stopped"), COLOR_TEXT_DIM)
        self._refresh_runtime_button()
        self._update_hardware_status_ui()
        self._apply_runtime_settings_lock()
        self._refresh_capture_entry_card()

    def _snapshot_capture_connect_payload(self):
        mode = str(getattr(self.capture, "mode", getattr(config, "capture_mode", "UDP")))
        payload = {"mode": mode}
        if mode == "NDI":
            selected = str(self.saved_ndi_source or getattr(config, "last_ndi_source", "") or "").strip()
            if hasattr(self, "source_option") and self.source_option.winfo_exists():
                current = str(self.source_option.get() or "").strip()
                if current not in ("(Scanning...)", "(no sources)", ""):
                    selected = current
            payload["ndi_source"] = selected
        elif mode == "UDP":
            ip = str(getattr(self, "saved_udp_ip", getattr(config, "udp_ip", "127.0.0.1")))
            port = str(getattr(self, "saved_udp_port", getattr(config, "udp_port", "1234")))
            if hasattr(self, "udp_ip_entry") and self.udp_ip_entry.winfo_exists():
                ip = self.udp_ip_entry.get().strip()
            if hasattr(self, "udp_port_entry") and self.udp_port_entry.winfo_exists():
                port = self.udp_port_entry.get().strip()
            payload.update({"udp_ip": ip, "udp_port": port})
        elif mode == "Teleport":
            host = str(getattr(config, "teleport_host", getattr(self, "saved_teleport_host", ""))).strip()
            port_value = str(getattr(config, "teleport_port", getattr(self, "saved_teleport_port", "0"))).strip()
            stream_key = str(getattr(config, "teleport_stream_key", getattr(self, "saved_teleport_stream_key", ""))).strip()
            if hasattr(self, "teleport_host_entry") and self.teleport_host_entry.winfo_exists():
                host = self.teleport_host_entry.get().strip()
            if hasattr(self, "teleport_port_entry") and self.teleport_port_entry.winfo_exists():
                port_value = self.teleport_port_entry.get().strip()
            if hasattr(self, "teleport_stream_option") and self.teleport_stream_option.winfo_exists():
                selected_display = self.teleport_stream_option.get()
                stream_key = str(self._teleport_stream_display_to_key.get(str(selected_display), "")).strip()
            payload.update({"teleport_host": host, "teleport_port": port_value, "teleport_stream_key": stream_key})
        elif mode in ("CaptureCard", "CaptureCardGStreamer"):
            if hasattr(self, "capture_card_device_option") and self.capture_card_device_option.winfo_exists():
                self._on_capture_card_device_selected(self.capture_card_device_option.get())
            if hasattr(self, "capture_card_width_entry") and hasattr(self, "capture_card_height_entry"):
                try:
                    config.capture_width = int(self.capture_card_width_entry.get())
                    config.capture_height = int(self.capture_card_height_entry.get())
                except ValueError:
                    pass
            payload.update({
                "device_index": int(getattr(config, "capture_device_index", 0)),
                "device_name": str(getattr(config, "capture_device_name", "")),
            })
        elif mode == "MSS":
            monitor_index = int(getattr(config, "mss_monitor_index", 1))
            if hasattr(self, "mss_monitor_entry") and self.mss_monitor_entry.winfo_exists():
                try:
                    monitor_index = int(self.mss_monitor_entry.get())
                    config.mss_monitor_index = monitor_index
                except ValueError:
                    pass
            payload.update({
                "mss_monitor_index": monitor_index,
                "mss_fov_x": int(getattr(config, "mss_fov_x", 320)),
                "mss_fov_y": int(getattr(config, "mss_fov_y", 320)),
            })
        return payload

    def _connect_capture_backend_sync(self, payload):
        mode = str((payload or {}).get("mode") or getattr(self.capture, "mode", "NDI"))
        try:
            if mode == "NDI":
                selected = str(payload.get("ndi_source") or "").strip()
                if not selected:
                    return False, "No NDI source selected"
                self.capture.ndi.set_selected_source(selected)
                self.saved_ndi_source = selected
                config.last_ndi_source = selected
                return self.capture.connect_ndi(selected)
            if mode == "UDP":
                ip = str(payload.get("udp_ip") or getattr(config, "udp_ip", "127.0.0.1"))
                port = str(payload.get("udp_port") or getattr(config, "udp_port", "1234"))
                self.saved_udp_ip = ip
                self.saved_udp_port = port
                config.udp_ip = ip
                config.udp_port = port
                return self.capture.connect_udp(ip, port)
            if mode == "Teleport":
                host = str(payload.get("teleport_host") or "")
                port_value = str(payload.get("teleport_port") or "0")
                stream_key = str(payload.get("teleport_stream_key") or "")
                self.saved_teleport_host = host
                self.saved_teleport_port = port_value
                self.saved_teleport_stream_key = stream_key
                config.teleport_host = host
                config.teleport_port = port_value
                config.teleport_stream_key = stream_key
                return self.capture.connect_teleport(host=host, port=port_value, stream_key=stream_key)
            if mode in ("CaptureCard", "CaptureCardGStreamer"):
                return self.capture.connect_capture_card(config)
            if mode == "MSS":
                return self.capture.connect_mss(
                    int(payload.get("mss_monitor_index", getattr(config, "mss_monitor_index", 1))),
                    int(payload.get("mss_fov_x", getattr(config, "mss_fov_x", 320))),
                    int(payload.get("mss_fov_y", getattr(config, "mss_fov_y", 320))),
                )
            return False, f"Unknown capture mode {mode}"
        except Exception as e:
            return False, str(e)

    def _create_nav_btn(self, parent, text, command, icon=">"):
        if self._is_bento_mode():
            return ctk.CTkButton(
                parent,
                text=f"{icon}  {t(text)}",
                height=34,
                fg_color="transparent",
                text_color=COLOR_TEXT_DIM,
                hover_color=COLOR_NAV_HOVER_BG,
                anchor="w",
                font=("Segoe UI", 12, "bold"),
                command=lambda: self._handle_nav_click(text, command),
                corner_radius=8,
                border_width=1,
                border_color=COLOR_SIDEBAR,
            )
        return ctk.CTkButton(
            parent,
            text=f"{icon}  {t(text)}",
            height=38,
            fg_color="#081425",
            text_color=COLOR_TEXT,
            hover_color=COLOR_NAV_HOVER_BG,
            anchor="w",
            font=("Consolas", 14),
            command=lambda: self._handle_nav_click(text, command),
            corner_radius=5,
            border_width=1,
            border_color="#0E223A"
        )

    def _create_nav_btn_legacy(self, parent, text, command):
        return ctk.CTkButton(
            parent,
            text=t(text),
            height=32,
            fg_color="transparent",
            text_color=COLOR_TEXT,
            hover_color=COLOR_SURFACE,
            anchor="w",
            font=FONT_MAIN,
            command=lambda: self._handle_nav_click(text, command),
            corner_radius=6,
            border_width=1,
            border_color=COLOR_BORDER,
        )

    def _add_sidebar_group_label(self, parent, text):
        ctk.CTkLabel(
            parent,
            text=heading(text),
            font=("Segoe UI", 9, "bold") if self._is_bento_mode() else ("Consolas", 11, "bold"),
            text_color="#64748B" if self._is_bento_mode() else COLOR_TEXT_DIM,
            anchor="w",
        ).pack(fill="x", padx=(6, 0) if self._is_bento_mode() else 0, pady=(8, 3) if self._is_bento_mode() else (10, 5))

    def _add_sidebar_hint_item(self, parent, text):
        ctk.CTkLabel(
            parent,
            text=f"    {text}",
            font=("Consolas", 13),
            text_color=COLOR_MENU_GHOST,
            anchor="w",
        ).pack(fill="x", pady=(0, 3))

    def _add_nav_item(self, parent, text, command, icon=">"):
        row = ctk.CTkFrame(parent, fg_color="transparent")
        row.pack(fill="x", pady=2 if self._is_bento_mode() else 3)

        indicator = ctk.CTkFrame(
            row,
            width=3,
            height=24 if self._is_bento_mode() else 30,
            fg_color="transparent",
            corner_radius=2,
        )
        indicator.pack(side="left", fill="y", padx=(0, 6), pady=4 if self._is_bento_mode() else 0)

        btn = self._create_nav_btn(row, text, command, icon=icon)
        btn.pack(side="left", fill="x", expand=True)

        self.nav_buttons[text] = btn
        self.nav_indicators[text] = indicator
        return btn

    def _set_nav_active(self, active_text):
        is_hud = self._is_hud_mode()
        is_bento = self._is_bento_mode()
        for btn_text, btn in self.nav_buttons.items():
            indicator = self.nav_indicators.get(btn_text)
            if btn_text == active_text:
                if is_hud:
                    btn.configure(text_color="#00F0FF", fg_color="#0A1D26")
                else:
                    btn.configure(
                        text_color="#F8FAFC" if is_bento else COLOR_ACCENT,
                        fg_color=COLOR_NAV_ACTIVE_BG,
                        border_color=COLOR_ACCENT if is_bento else COLOR_BORDER,
                    )
                if indicator is not None:
                    indicator.configure(fg_color=COLOR_ACCENT)
            else:
                if is_hud:
                    btn.configure(text_color="#64748B", fg_color="transparent")
                elif is_bento:
                    btn.configure(text_color=COLOR_TEXT_DIM, fg_color="transparent", border_color=COLOR_SIDEBAR)
                else:
                    inactive_bg = "transparent" if self._legacy_ui_mode else "#081425"
                    inactive_border = COLOR_BORDER if self._legacy_ui_mode else "#0E223A"
                    btn.configure(text_color=COLOR_TEXT, fg_color=inactive_bg, border_color=inactive_border)
                if indicator is not None:
                    indicator.configure(fg_color="transparent")

    def _get_ui_style_display_name(self):
        style = getattr(self, "_ui_style", "hud")
        if style == "hud":
            return t("HUD")
        if style == "bento":
            return t("Bento")
        if style == "classic":
            return t("Classic")
        return t("Neon")

    def _refresh_simple_mode_buttons(self):
        lite_btn = getattr(self, "mode_lite_btn", None)
        pro_btn = getattr(self, "mode_pro_btn", None)
        if lite_btn is None or pro_btn is None:
            return
        try:
            if not lite_btn.winfo_exists() or not pro_btn.winfo_exists():
                return
        except Exception:
            return
        is_simple = bool(getattr(self, "_ui_simple_mode", False))
        active_txt = "#041016" if self._is_hud_mode() else "#FFFFFF"
        if is_simple:
            lite_btn.configure(fg_color=COLOR_ACCENT, hover_color=COLOR_ACCENT_HOVER, text_color=active_txt)
            pro_btn.configure(fg_color="transparent", hover_color=COLOR_NAV_HOVER_BG, text_color=COLOR_TEXT_DIM)
        else:
            lite_btn.configure(fg_color="transparent", hover_color=COLOR_NAV_HOVER_BG, text_color=COLOR_TEXT_DIM)
            pro_btn.configure(fg_color=COLOR_ACCENT, hover_color=COLOR_ACCENT_HOVER, text_color=active_txt)

    def _set_ui_simple_mode(self, simple: bool):
        simple_val = bool(simple)
        if getattr(self, "_ui_simple_mode", False) == simple_val:
            self._refresh_simple_mode_buttons()
            return
        self._ui_simple_mode = simple_val
        config.ui_simple_mode = simple_val
        self._refresh_simple_mode_buttons()
        self._refresh_active_tab()

    def _refresh_active_tab(self):
        tab_name = str(getattr(self, "_active_tab_name", "General"))
        tab_map = {
            "General": self._show_general_tab,
            "Main Aimbot": self._show_aimbot_tab,
            "Config": self._show_config_tab,
            "Debug": self._show_debug_tab,
        }
        tab_fn = tab_map.get(tab_name, self._show_general_tab)
        self._set_nav_active(tab_name)
        tab_fn()

    def _list_quick_profile_names(self, limit=4):
        try:
            configs_dir = str(get_configs_dir())
            os.makedirs(configs_dir, exist_ok=True)
            raw_files = [f for f in os.listdir(configs_dir) if str(f).lower().endswith(".json")]
        except Exception:
            raw_files = []
        file_map = {}
        for filename in sorted(raw_files, key=lambda item: str(item).lower()):
            display_name = self._config_display_name_from_filename(filename)
            existing = file_map.get(display_name)
            if existing:
                existing_is_new = str(existing).lower().endswith("_cvm.json")
                current_is_new = str(filename).lower().endswith("_cvm.json")
                if existing_is_new and not current_is_new:
                    continue
                if current_is_new and not existing_is_new:
                    file_map[display_name] = filename
                continue
            file_map[display_name] = filename
        if not file_map:
            return []
        self._config_file_map = file_map
        all_names = sorted(file_map.keys(), key=lambda item: str(item).lower())
        from src.utils.profile_manager import normalize_pinned_profiles
        pinned = normalize_pinned_profiles(getattr(config, "pinned_profiles", []), all_names, max_slots=limit)
        ordered = list(pinned)
        for nm in all_names:
            if nm not in ordered:
                ordered.append(nm)
            if len(ordered) >= limit:
                break
        return ordered[:limit]

    @staticmethod
    def _format_quick_profile_label(name):
        short = str(name or "").strip()
        for prefix in ("rank_", "preset_", "cvm_"):
            if short.lower().startswith(prefix) and len(short) > len(prefix):
                short = short[len(prefix):]
        short = short.replace("_", " ").strip()
        if len(short) > 12:
            short = short[:11] + "…"
        return short.title() if short else str(name)

    def _build_quick_profiles_card(self, parent):
        self._quick_profile_buttons = {}
        names = self._list_quick_profile_names(limit=4)
        if not names:
            return
        card = ctk.CTkFrame(
            parent,
            fg_color="#141A27",
            border_color="#20293A",
            border_width=1,
            corner_radius=10,
        )
        card.pack(fill="x", pady=(0, 0))

        ctk.CTkLabel(
            card,
            text=heading("Quick Profiles"),
            font=("Segoe UI", 9, "bold"),
            text_color="#64748B",
            anchor="w",
        ).pack(fill="x", padx=10, pady=(7, 4))

        grid = ctk.CTkFrame(card, fg_color="transparent")
        grid.pack(fill="x", padx=8, pady=(0, 8))
        grid.grid_columnconfigure((0, 1), weight=1, uniform="qp")

        for idx, profile_name in enumerate(names):
            row = idx // 2
            col = idx % 2
            btn = ctk.CTkButton(
                grid,
                text=self._format_quick_profile_label(profile_name),
                height=26,
                fg_color="#1A2233",
                hover_color="#24314A",
                border_width=1,
                border_color="#26334D",
                text_color=COLOR_TEXT,
                font=("Segoe UI", 9, "bold"),
                corner_radius=6,
                command=lambda n=profile_name: self._quick_load_profile(n),
            )
            btn.grid(row=row, column=col, sticky="ew", padx=2, pady=2)
            self._quick_profile_buttons[profile_name] = btn
        self._refresh_quick_profile_highlights()

    def _refresh_quick_profile_highlights(self):
        active = getattr(self, "_active_quick_profile", None)
        is_hud = self._is_hud_mode()
        for name, btn in list(getattr(self, "_quick_profile_buttons", {}).items()):
            try:
                if not btn.winfo_exists():
                    continue
                short = self._format_quick_profile_label(name)
                if active and str(name).lower() == str(active).lower():
                    if is_hud:
                        btn.configure(
                            text=f"▸ {short}",
                            border_width=2,
                            fg_color="#0A2430",
                            border_color="#00F0FF",
                            text_color="#00F0FF",
                        )
                    else:
                        btn.configure(
                            text=f"▸ {short}",
                            border_width=2,
                            fg_color="#1E3A8A",
                            border_color=COLOR_ACCENT,
                            text_color="#FFFFFF",
                        )
                else:
                    if is_hud:
                        btn.configure(
                            text=short,
                            border_width=1,
                            fg_color="#0B121A",
                            border_color="#1B3040",
                            text_color="#CBD5E1",
                        )
                    else:
                        btn.configure(
                            text=short,
                            border_width=1,
                            fg_color="#1A2233",
                            border_color="#26334D",
                            text_color=COLOR_TEXT,
                        )
            except Exception:
                pass

    def _show_status_toast(self, message, color="#00F0FF", duration_ms=2200):
        pending = getattr(self, "_status_toast_after_id", None)
        if pending is not None:
            try:
                self.after_cancel(pending)
            except Exception:
                pass
            self._status_toast_after_id = None
        self._set_status_indicator(message, color)

        def _revert():
            self._status_toast_after_id = None
            if getattr(self, "_runtime_active", False):
                self._set_status_indicator(t("Status: Running"), COLOR_SUCCESS)
            else:
                self._set_status_indicator(t("Status: Stopped"), COLOR_TEXT_DIM)

        try:
            self._status_toast_after_id = self.after(int(duration_ms), _revert)
        except Exception:
            pass

    def _poll_profile_cycle_hotkey(self):
        try:
            hk_name = str(getattr(config, "profile_cycle_hotkey", "F8") or "Off").strip()
            vk_map = {"F5": 0x74, "F6": 0x75, "F7": 0x76, "F8": 0x77, "F9": 0x78}
            vk = vk_map.get(hk_name.upper())
            if (
                os.name == "nt"
                and USER32 is not None
                and vk is not None
                and getattr(self, "_binding_capture_ctx", None) is None
            ):
                pressed = bool(USER32.GetAsyncKeyState(vk) & 0x8000)
                now = time.monotonic()
                if pressed and not getattr(self, "_profile_cycle_was_down", False):
                    if (now - float(getattr(self, "_profile_cycle_last_ts", 0.0))) >= 0.25:
                        self._profile_cycle_last_ts = now
                        self._cycle_pinned_profile()
                self._profile_cycle_was_down = pressed
        except Exception:
            pass
        try:
            if self.winfo_exists():
                self.after(60, self._poll_profile_cycle_hotkey)
        except Exception:
            pass

    def _cycle_pinned_profile(self):
        all_names = self._list_quick_profile_names(limit=24)
        from src.utils.profile_manager import normalize_pinned_profiles
        pinned = normalize_pinned_profiles(getattr(config, "pinned_profiles", []), all_names, max_slots=6)
        pool = pinned if len(pinned) >= 2 else self._list_quick_profile_names(limit=6)
        if len(pool) < 2:
            self._show_status_toast("Pin 2+ profiles to cycle", "#F59E0B")
            return
        active = str(getattr(self, "_active_quick_profile", "") or "").lower()
        idx = next((i for i, n in enumerate(pool) if n.lower() == active), -1)
        next_idx = (idx + 1) % len(pool)
        self._quick_load_profile(pool[next_idx], cycle_label=f"[{next_idx + 1}/{len(pool)}]")

    def _quick_load_profile(self, display_name, cycle_label=""):
        """Load ONLY Main Aim parameters from the selected profile; keep Hardware/Capture & OBS-synced HSV untouched."""
        try:
            path, normalized_name = self._resolve_config_path(display_name)
            with open(path, "r", encoding="utf-8") as f:
                data = json.load(f)
            if not isinstance(data, dict):
                raise ValueError("Config file must contain a JSON object.")
            raw_settings = self._strip_config_metadata(data)
            aim_only = {k: v for k, v in raw_settings.items() if k in QUICK_PROFILE_AIM_KEYS}
            if "mode" in aim_only:
                norm_mode = self._aim_mode_display_to_value(aim_only["mode"])
                aim_only["mode"] = norm_mode if norm_mode in AIM_MODE_VALUE_TO_DISPLAY else "ABCurves"
            self._active_quick_profile = normalized_name
            self._apply_settings(aim_only, config_name=normalized_name)
            self._sync_config_to_tracker()
            config.save_to_file()
            btn = getattr(self, "_quick_profile_buttons", {}).get(normalized_name)
            if btn is not None:
                try:
                    if btn.winfo_exists():
                        btn.configure(fg_color="#0F3A47", border_color="#10B981", text_color="#10B981")
                        self.after(140, self._refresh_quick_profile_highlights)
                except Exception:
                    self._refresh_quick_profile_highlights()
            else:
                self._refresh_quick_profile_highlights()
            if hasattr(self, "config_option") and self.config_option.winfo_exists():
                try:
                    self.config_option.set(normalized_name)
                except Exception:
                    pass
            suffix = f" {cycle_label}" if cycle_label else " (AIM ONLY)"
            self._show_status_toast(f"[OK] PROFILE -> {normalized_name}{suffix}", "#00F0FF")
            self._update_header_status_pills()
        except Exception as e:
            log_print(f"[UI] Quick profile load error ({display_name}): {e}")

    def _draw_hud_fps_sparkline(self, force=False):
        canvas = getattr(self, "hud_fps_canvas", None)
        if canvas is None:
            return
        try:
            if not canvas.winfo_exists():
                return
            now = time.perf_counter()
            if not force and (now - float(getattr(self, "_hud_spark_last_draw", 0.0))) < 1.0:
                return
            w = max(120, int(canvas.winfo_width()))
            h = max(60, int(canvas.winfo_height()))

            items = getattr(self, "_hud_spark_items", None)
            if items is None or items.get("size") != (w, h):
                canvas.delete("all")
                for frac in (0.25, 0.5, 0.75):
                    y = int(h * frac)
                    canvas.create_line(0, y, w, y, fill="#0E1A24")
                line_id = canvas.create_line(0, h - 6, w, h - 6, fill="#00F0FF", width=1.8, smooth=False)
                dot_id = canvas.create_oval(-10, -10, -5, -5, fill="#00F0FF", outline="")
                items = {"size": (w, h), "line": line_id, "dot": dot_id}
                self._hud_spark_items = items
                self._hud_spark_last_points = None

            hist = getattr(self, "_hud_fps_history", None)
            if not hist:
                return
            max_fps = max(144.0, max(hist) * 1.15)
            pad_x = 4
            pad_y = 6
            usable_w = max(1, w - pad_x * 2)
            usable_h = max(1, h - pad_y * 2)
            step_x = usable_w / max(1, len(hist) - 1)

            points = []
            for idx, fps_val in enumerate(hist):
                clamped = max(0.0, min(max_fps, float(fps_val)))
                x = round(pad_x + idx * step_x, 1)
                y = round(h - pad_y - (clamped / max_fps) * usable_h, 1)
                points.append(x)
                points.append(y)

            pts_tuple = tuple(points)
            if force or pts_tuple != getattr(self, "_hud_spark_last_points", None):
                if len(points) >= 4:
                    canvas.coords(items["line"], *points)
                    lx, ly = points[-2], points[-1]
                    canvas.coords(items["dot"], lx - 2.5, ly - 2.5, lx + 2.5, ly + 2.5)
                self._hud_spark_last_points = pts_tuple
            self._hud_spark_last_draw = now
        except Exception:
            pass

    def _update_hud_telemetry_ui(self, fps_text=None, delay_text=None):
        """Update Demo 3 HUD telemetry with strict dirty-checking (zero redundant CTk redraws / GIL stalls)."""
        cache = getattr(self, "_hud_ui_cache", None)
        if cache is None:
            cache = {}
            self._hud_ui_cache = cache

        mode = str(getattr(self.capture, "mode", "UDP"))
        connected = bool(self.capture.is_connected())

        if fps_text is None:
            raw_fps = self.fps_label.cget("text") if hasattr(self, "fps_label") and self.fps_label.winfo_exists() else "--"
            fps_val = str(raw_fps).replace("FPS:", "").strip() or "--"
        else:
            fps_val = str(fps_text)

        raw_decode = self.decode_delay_label.cget("text") if hasattr(self, "decode_delay_label") and self.decode_delay_label.winfo_exists() else "-- ms"
        decode_val = str(raw_decode).replace("Decode:", "").replace("Grab:", "").strip() or "-- ms"

        # Update rolling FPS sparkline (throttled to <=1Hz with coords() reuse, zero delete("all"))
        try:
            numeric_fps = float(fps_val.replace("~", "").strip())
        except Exception:
            numeric_fps = 0.0
        hist = getattr(self, "_hud_fps_history", None)
        if isinstance(hist, list):
            next_sample = round(numeric_fps if connected else 0.0, 1)
            hist.append(next_sample)
            if len(hist) > 40:
                del hist[:-40]

        drop_delta = int(getattr(self, "_udp_recent_drop_delta", 0))
        if not connected:
            stream_color = "#64748B"
            stream_txt = f"{mode}: {fps_val} FPS"
        elif drop_delta > 0:
            stream_color = "#FF3B5C"
            stream_txt = f"NET DROP (+{drop_delta})"
        elif numeric_fps >= 120.0:
            stream_color = "#00F0FF"
            stream_txt = f"{mode}: {fps_val} FPS"
        elif numeric_fps >= 60.0:
            stream_color = "#F59E0B"
            stream_txt = f"{mode}: {fps_val} FPS"
        else:
            stream_color = "#FF3B5C"
            stream_txt = f"{mode}: {fps_val} FPS"

        stream_state = (stream_txt, stream_color)
        if cache.get("stream") != stream_state and getattr(self, "hud_stream_metric", None) is not None:
            try:
                if self.hud_stream_metric.winfo_exists():
                    self.hud_stream_metric.configure(text=stream_state[0], text_color=stream_state[1])
                    cache["stream"] = stream_state
            except Exception:
                pass

        dec_num = None
        try:
            dec_num = float(str(decode_val).replace("ms", "").strip())
        except Exception:
            dec_num = None
        if dec_num is None:
            dec_color, dec_border, dec_txt = "#94A3B8", "#162630", f"DECODE: {decode_val}"
        elif dec_num <= 4.5:
            dec_color, dec_border, dec_txt = "#5EE173", "#162630", f"DECODE: {dec_num:.1f}/6.9ms"
        elif dec_num <= 6.94:
            dec_color, dec_border, dec_txt = "#F59E0B", "#78350F", f"DECODE: {dec_num:.1f}/6.9ms"
        else:
            dec_color, dec_border, dec_txt = "#FF3B5C", "#FF3B5C", f"DECODE: {dec_num:.1f}/6.9ms"

        decode_state = (dec_txt, dec_color, dec_border)
        if cache.get("decode") != decode_state and getattr(self, "hud_decode_metric", None) is not None:
            try:
                if self.hud_decode_metric.winfo_exists():
                    self.hud_decode_metric.configure(text=dec_txt, text_color=dec_color)
                    if getattr(self, "hud_decode_pill", None) is not None and self.hud_decode_pill.winfo_exists():
                        self.hud_decode_pill.configure(border_color=dec_border)
                    cache["decode"] = decode_state
            except Exception:
                pass

        graph_val_state = (f"{fps_val} FPS" if connected else t("Offline"), "#00F0FF" if connected else "#64748B")
        if cache.get("graph_val") != graph_val_state and getattr(self, "hud_fps_graph_val", None) is not None:
            try:
                if self.hud_fps_graph_val.winfo_exists():
                    self.hud_fps_graph_val.configure(text=graph_val_state[0], text_color=graph_val_state[1])
                    cache["graph_val"] = graph_val_state
            except Exception:
                pass
        self._draw_hud_fps_sparkline(force=False)

        # Hardware status
        hw_mode = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
        hw_connected = False
        try:
            from src.utils import mouse as mouse_backend
            hw_connected = bool(getattr(mouse_backend, "is_connected", False))
            if hw_connected:
                active_backend = mouse_backend.get_active_backend()
                if active_backend:
                    hw_mode = self._normalize_mouse_api_name(active_backend) or hw_mode
        except Exception:
            hw_connected = False

        hw_state = (
            f"HW: {hw_mode} ({t('OK') if hw_connected else t('Off')})",
            "#10B981" if hw_connected else "#FF3B5C",
        )
        if cache.get("hw") != hw_state and getattr(self, "hud_hw_metric", None) is not None:
            try:
                if self.hud_hw_metric.winfo_exists():
                    self.hud_hw_metric.configure(text=hw_state[0], text_color=hw_state[1])
                    cache["hw"] = hw_state
            except Exception:
                pass

        # Aim Activation / Toggle State (strictly read-only + dirty-checked so CTkFrame never redraws redundantly)
        act_type = str(getattr(config, "aimbot_activation_type", "hold_enable")).strip().lower()
        aim_enabled = bool(getattr(config, "enableaim", False))
        key_display = self._ads_binding_to_display(getattr(config, "selected_mouse_button", 3))

        if not aim_enabled:
            metric_txt = f"AIM: {t('Disabled').upper()}"
            metric_col = "#64748B"
            banner_txt = f"[ AIMBOT: {t('Disabled').upper()} ]"
            banner_sub = t("Enable Main Aimbot to arm targeting")
            box_bg, box_border, title_col = "#0D1117", "#1F2937", "#64748B"
        elif act_type == "toggle":
            toggle_on = False
            try:
                from src.utils.activation import get_aimbot_toggle_state
                toggle_on = bool(get_aimbot_toggle_state())
            except Exception:
                toggle_on = False
            if toggle_on:
                metric_txt = f"TOGGLE: {t('ON')}"
                metric_col = "#00F0FF"
                banner_txt = f"[ AIMBOT: ACTIVE // TOGGLE {t('ON')} ]"
                banner_sub = f"{t('Keybind')}: {key_display}"
                box_bg, box_border, title_col = "#081E26", "#00F0FF", "#00F0FF"
            else:
                metric_txt = f"TOGGLE: {t('OFF')}"
                metric_col = "#FFB800"
                banner_txt = f"[ AIMBOT: STANDBY // TOGGLE {t('OFF')} ]"
                banner_sub = f"{t('Keybind')}: {key_display}"
                box_bg, box_border, title_col = "#1D1607", "#FFB800", "#FFB800"
        else:
            mode_label = t("Press").upper() if act_type == "use_enable" else t("Hold").upper()
            metric_txt = f"AIM: {mode_label}"
            metric_col = "#00F0FF"
            banner_txt = f"[ AIMBOT: {mode_label} MODE ]"
            banner_sub = f"{t('Keybind')}: {key_display}"
            box_bg, box_border, title_col = "#081A24", "#00B8D4", "#00F0FF"

        toggle_metric_state = (metric_txt, metric_col)
        if cache.get("toggle_metric") != toggle_metric_state and getattr(self, "hud_toggle_metric", None) is not None:
            try:
                if self.hud_toggle_metric.winfo_exists():
                    self.hud_toggle_metric.configure(text=metric_txt, text_color=metric_col)
                    cache["toggle_metric"] = toggle_metric_state
            except Exception:
                pass

        banner_state = (box_bg, box_border, banner_txt, banner_sub, title_col)
        if cache.get("banner") != banner_state and getattr(self, "hud_status_box", None) is not None:
            try:
                if self.hud_status_box.winfo_exists():
                    prev_banner = cache.get("banner")
                    if prev_banner is None or prev_banner[:2] != (box_bg, box_border):
                        self.hud_status_box.configure(fg_color=box_bg, border_color=box_border)
                    self.hud_status_title.configure(text=banner_txt, text_color=title_col)
                    self.hud_status_sub.configure(text=banner_sub)
                    self.hud_status_dot.configure(text_color=title_col)
                    cache["banner"] = banner_state
            except Exception:
                pass

        # Active Profile Matrix Summary (read-only + dirty-checked)
        summary = getattr(self, "hud_hsv_summary_labels", None) or {}
        if summary:
            try:
                color_name = str(getattr(config, "color", "purple")).lower()
                if color_name == "purple":
                    hsv_txt = "H:120-160 S:95-255"
                elif color_name == "yellow":
                    hsv_txt = "H:20-30 S:100-255"
                elif color_name == "red":
                    hsv_txt = "H:0-10/160-180"
                else:
                    h0 = int(getattr(config, "custom_hsv_min_h", 0))
                    h1 = int(getattr(config, "custom_hsv_max_h", 179))
                    s0 = int(getattr(config, "custom_hsv_min_s", 0))
                    s1 = int(getattr(config, "custom_hsv_max_s", 255))
                    hsv_txt = f"H:{h0}-{h1} S:{s0}-{s1}"

                active_prof = self._active_quick_profile or "active"
                compute_txt = "CPU"
                try:
                    from src.utils.detection import get_compute_backend_info
                    cinfo = get_compute_backend_info()
                    if cinfo.get("active_backend") == "GPU":
                        if str(getattr(config, "capture_mode", "UDP")).upper() == "UDP":
                            compute_txt = "CPU (Auto <=400px)"
                        else:
                            compute_txt = f"GPU · {cinfo['short_name']}"
                    else:
                        compute_txt = "CPU (SIMD)"
                except Exception:
                    compute_txt = "CPU"
                vals = {
                    "profile": self._format_quick_profile_label(active_prof),
                    "mode": str(getattr(config, "mode", "ABCurves")),
                    "fov": f"{int(float(getattr(config, 'fovsize', 150)))} px",
                    "color": color_name.upper(),
                    "hsv": hsv_txt,
                    "compute": compute_txt,
                }
                summary_sig = tuple(vals.items())
                if cache.get("summary") != summary_sig:
                    for key, val in vals.items():
                        lbl = summary.get(key)
                        if lbl is not None and lbl.winfo_exists():
                            if key == "compute":
                                lbl.configure(
                                    text=val,
                                    text_color="#10B981" if val.startswith("GPU") else "#94A3B8",
                                )
                            else:
                                lbl.configure(text=val)
                    cache["summary"] = summary_sig
            except Exception:
                pass

    def _update_header_status_pills(self, fps_text=None, delay_text=None):
        if self._is_hud_mode():
            self._update_hud_telemetry_ui(fps_text=fps_text, delay_text=delay_text)
            return
        if not self._is_bento_mode():
            return

        # 1. Stream / FPS Pill
        fps_pill = getattr(self, "header_fps_pill", None)
        if fps_pill is not None:
            try:
                if fps_pill.winfo_exists():
                    mode = str(getattr(self.capture, "mode", "UDP"))
                    connected = bool(self.capture.is_connected())
                    if fps_text is None:
                        raw_fps = self.fps_label.cget("text") if hasattr(self, "fps_label") and self.fps_label.winfo_exists() else "--"
                        fps_val = str(raw_fps).replace("FPS:", "").strip() or "--"
                    else:
                        fps_val = str(fps_text)
                    if delay_text is None and hasattr(self, "total_delay_label") and self.total_delay_label.winfo_exists():
                        raw_delay = str(self.total_delay_label.cget("text")).replace("Delay:", "").strip()
                        delay_val = raw_delay if raw_delay and raw_delay not in ("-- ms", "N/A") else ""
                    else:
                        delay_val = str(delay_text or "")
                    val_str = f"{fps_val} FPS" if fps_val != "--" else "-- FPS"
                    if delay_val:
                        val_str = f"{val_str} · {delay_val}"
                    fps_pill.update_value(
                        val_str,
                        dot_color=COLOR_SUCCESS if connected else "#64748B",
                        label=mode,
                        fg_color="#102826" if connected else "#151B28",
                        border_color="#10B981" if connected else "#232D42",
                        text_color="#E2E8F0" if connected else COLOR_TEXT_DIM,
                    )
            except Exception:
                pass

        # 2. Hardware Pill
        hw_pill = getattr(self, "header_hw_pill", None)
        if hw_pill is not None:
            try:
                if hw_pill.winfo_exists():
                    hw_mode = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
                    hw_connected = False
                    try:
                        from src.utils import mouse as mouse_backend
                        hw_connected = bool(getattr(mouse_backend, "is_connected", False))
                        if hw_connected:
                            active_backend = mouse_backend.get_active_backend()
                            if active_backend:
                                hw_mode = self._normalize_mouse_api_name(active_backend) or hw_mode
                    except Exception:
                        hw_connected = False
                    hw_pill.update_value(
                        f"{hw_mode} ({t('OK')})" if hw_connected else f"{hw_mode} ({t('Off')})",
                        dot_color=COLOR_SUCCESS if hw_connected else COLOR_DANGER,
                        label=t("HW"),
                        fg_color="#102826" if hw_connected else "#24141D",
                        border_color="#10B981" if hw_connected else "#4C1D2D",
                        text_color="#A7F3D0" if hw_connected else "#FDA4AF",
                    )
            except Exception:
                pass

        # 3. Live Aim Toggle / Activation Pill (strictly read-only!)
        toggle_pill = getattr(self, "header_toggle_pill", None)
        if toggle_pill is not None:
            try:
                if toggle_pill.winfo_exists():
                    act_type = str(getattr(config, "aimbot_activation_type", "hold_enable")).strip().lower()
                    aim_enabled = bool(getattr(config, "enableaim", False))
                    if not aim_enabled:
                        toggle_pill.update_value(
                            t("Disabled"),
                            dot_color="#64748B",
                            label=t("Aim"),
                            fg_color="#151B28",
                            border_color="#232D42",
                            text_color=COLOR_TEXT_DIM,
                        )
                    elif act_type == "toggle":
                        toggle_on = False
                        try:
                            from src.utils.activation import get_aimbot_toggle_state
                            toggle_on = bool(get_aimbot_toggle_state())
                        except Exception:
                            toggle_on = False
                        toggle_pill.update_value(
                            t("ON") if toggle_on else t("OFF"),
                            dot_color=COLOR_SUCCESS if toggle_on else COLOR_DANGER,
                            label=t("Toggle"),
                            fg_color="#102826" if toggle_on else "#2A1420",
                            border_color="#10B981" if toggle_on else "#F43F5E",
                            text_color="#6EE7B7" if toggle_on else "#FDA4AF",
                        )
                    else:
                        mode_label = t("Press") if act_type == "use_enable" else t("Hold")
                        toggle_pill.update_value(
                            mode_label,
                            dot_color=COLOR_ACCENT,
                            label=t("Aim"),
                            fg_color="#152238",
                            border_color="#2563EB",
                            text_color="#93C5FD",
                        )
            except Exception:
                pass

    def _create_bento_grid(self, parent):
        """Create a balanced 2-column Bento grid returning (grid_frame, left_col, right_col)."""
        grid = ctk.CTkFrame(parent, fg_color="transparent")
        grid.pack(fill="x", expand=True, pady=(4, 0))
        grid.grid_columnconfigure(0, weight=1, uniform="bento_col")
        grid.grid_columnconfigure(1, weight=1, uniform="bento_col")

        left_col = ctk.CTkFrame(grid, fg_color="transparent")
        left_col.grid(row=0, column=0, sticky="new", padx=(0, 8))

        right_col = ctk.CTkFrame(grid, fg_color="transparent")
        right_col.grid(row=0, column=1, sticky="new", padx=(8, 0))
        return grid, left_col, right_col

    def _add_lite_mode_hint_card(self, parent, summary_text):
        """Show a compact hint in Simple (Lite) mode with a 1-click switch to Pro Mode."""
        is_hud = self._is_hud_mode()
        card = ctk.CTkFrame(
            parent,
            fg_color="#090D13" if is_hud else "#131B2B",
            border_color="#162630" if is_hud else "#243454",
            border_width=1,
            corner_radius=4 if is_hud else 12,
        )
        card.pack(fill="x", pady=(8, 0))

        inner = ctk.CTkFrame(card, fg_color="transparent")
        inner.pack(fill="x", padx=14, pady=12)

        ctk.CTkLabel(
            inner,
            text=f"// {t('Simple (Lite) Mode Active')}" if is_hud else t("Simple (Lite) Mode Active"),
            font=("Consolas", 10, "bold") if is_hud else ("Segoe UI", 11, "bold"),
            text_color="#00F0FF" if is_hud else "#93C5FD",
            anchor="w",
        ).pack(fill="x")

        ctk.CTkLabel(
            inner,
            text=t(summary_text),
            font=("Consolas", 9) if is_hud else ("Segoe UI", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
            justify="left",
            wraplength=420,
        ).pack(fill="x", pady=(3, 8))

        ctk.CTkButton(
            inner,
            text=t("Switch to Pro Mode"),
            height=28,
            fg_color="#0A2430" if is_hud else "#1E3A8A",
            hover_color="#00B8D4" if is_hud else "#2563EB",
            border_width=1 if is_hud else 0,
            border_color="#00F0FF" if is_hud else COLOR_BORDER,
            text_color="#00F0FF" if is_hud else "#FFFFFF",
            font=("Consolas", 10, "bold") if is_hud else ("Segoe UI", 10, "bold"),
            corner_radius=3 if is_hud else 7,
            command=lambda: self._set_ui_simple_mode(False),
        ).pack(anchor="w")

    def _handle_nav_click(self, text, command):
        self._active_tab_name = str(text)
        self._set_nav_active(self._active_tab_name)
        command()

    def _clear_content(self):
        self._cancel_binding_capture()
        for widget in self.content_frame.winfo_children():
            widget.destroy()
        # Clear widget maps to avoid stale destroyed references during config apply.
        self._option_widgets = {}
        self._slider_widgets = {}
        if hasattr(self, "_range_slider_widgets"):
            self._range_slider_widgets = {}
        self._pid_preview_canvas_main = None
        self._pid_preview_canvas_sec = None
        self._pid_preview_info_main = None
        self._pid_preview_info_sec = None
        self._mouse_path_preview_canvas_main = None
        self._mouse_path_preview_canvas_sec = None
        self._mouse_path_preview_info_main = None
        self._mouse_path_preview_info_sec = None
        self._mouse_path_live_last_seq_main = -1
        self._mouse_path_live_last_seq_sec = -1

    def _toggle_theme(self):
        if ctk.get_appearance_mode() == "Dark":
            ctk.set_appearance_mode("Light")
            self.theme_btn.configure(text=t("Light Mode"))
        else:
            ctk.set_appearance_mode("Dark")
            self.theme_btn.configure(text=t("Dark Mode"))

    def _toggle_ui_style(self):
        current = getattr(self, "_ui_style", "hud")
        try:
            idx = UI_STYLE_ORDER.index(current)
        except ValueError:
            idx = 0
        next_style = UI_STYLE_ORDER[(idx + 1) % len(UI_STYLE_ORDER)]
        self._ui_style = next_style
        self._legacy_ui_mode = next_style == "classic"
        config.ui_style = next_style
        config.legacy_ui_mode = bool(self._legacy_ui_mode)
        self._rebuild_layout_for_ui_style()

    def _rebuild_layout_for_ui_style(self):
        tab_name = str(getattr(self, "_active_tab_name", "General"))
        self._cancel_binding_capture()

        for attr in ("title_bar", "hud_nav_bar", "hud_quick_bar", "sidebar", "content_frame"):
            widget = getattr(self, attr, None)
            if widget is not None:
                try:
                    widget.destroy()
                except Exception:
                    pass
                setattr(self, attr, None)

        _apply_theme_preset(getattr(self, "_ui_style", "hud"))
        self.configure(fg_color=COLOR_BG)
        self._build_layout()

        tab_map = {
            "General": self._show_general_tab,
            "Main Aimbot": self._show_aimbot_tab,
            "Config": self._show_config_tab,
            "Debug": self._show_debug_tab,
        }
        tab_fn = tab_map.get(tab_name)
        if tab_fn is not None and tab_name != "General":
            self._handle_nav_click(tab_name, tab_fn)

    def _apply_language(self):
        self._rebuild_layout_for_ui_style()

    # --- 各分頁內容 Tabs ---

    def _show_general_tab(self):
        self._active_tab_name = "General"
        self._clear_content()
        self._add_title("General")
        self._ignore_settings_events = True

        is_bento = self._uses_two_col_grid()
        is_simple = is_bento and bool(getattr(self, "_ui_simple_mode", False))
        if is_bento:
            _, left_col, right_col = self._create_bento_grid(self.content_frame)
            capture_parent = left_col
            settings_parent = left_col
            hardware_parent = right_col
            advanced_parent = right_col
        else:
            capture_parent = self.content_frame
            settings_parent = self.content_frame
            hardware_parent = self.content_frame
            advanced_parent = self.content_frame

        # -- HARDWARE API (collapsible) --
        sec_hardware = self._create_collapsible_section(hardware_parent, "Hardware API", initially_open=True)
        self.var_auto_connect_mouse_api = tk.BooleanVar(value=bool(getattr(config, "auto_connect_mouse_api", False)))
        current_mouse_api = getattr(config, "mouse_api", "Medius")
        current_mouse_api_norm = str(current_mouse_api).strip().lower()
        if current_mouse_api_norm == "net":
            current_mouse_api = "Net"
        elif current_mouse_api_norm in ("kmboxa", "kmboxa_api", "kmboxaapi", "kma", "kmboxa-api"):
            current_mouse_api = "KmboxA"
        elif current_mouse_api_norm == "dhz":
            current_mouse_api = "DHZ"
        elif current_mouse_api_norm in ("makv2binary", "makv2_binary", "makv2-binary", "binary"):
            current_mouse_api = "MakV2Binary"
        elif current_mouse_api_norm in ("makxdmakapi", "makxd_makapi", "makxd-makapi", "makxd makapi", "makxd_mak", "makxd-mak"):
            current_mouse_api = "MakxdMakAPI"
        elif current_mouse_api_norm in ("makapi", "mak_api", "mak-api", "mak api"):
            current_mouse_api = "MAK API"
        elif current_mouse_api_norm in ("makv2", "mak_v2", "mak-v2"):
            current_mouse_api = "MakV2"
        elif current_mouse_api_norm in ("makcucontroller", "makcu_controller", "makcu-controller", "makcu controller"):
            current_mouse_api = "MakcuController"
        elif current_mouse_api_norm == "arduino":
            current_mouse_api = "Arduino"
        elif current_mouse_api_norm in ("sendinput", "win32", "win32api", "win32_sendinput", "win32-sendinput"):
            current_mouse_api = "SendInput"
        elif current_mouse_api_norm == "ferrum":
            current_mouse_api = "Ferrum"
        elif current_mouse_api_norm in ("medius", "k4tech", "k4"):
            current_mouse_api = "Medius"
        else:
            current_mouse_api = "Serial (Makcu)"
        self.saved_mouse_api = current_mouse_api

        keyboard_options = [
            "Follow Mouse API",
            "SendInput",
            "Serial (Makcu)",
            "Net",
            "KmboxA",
            "MakV2",
            "MakcuController",
            "MakxdMakAPI",
            "MAK API",
            "MakV2Binary",
            "DHZ",
            "Ferrum",
            "Medius",
        ]
        current_keyboard_api = str(getattr(config, "keyboard_api", "Follow Mouse API")).strip()
        normalized_keyboard_api = self._normalize_keyboard_api_name(current_keyboard_api)
        self.saved_keyboard_api_enabled = bool(
            getattr(config, "keyboard_api_enabled", self.saved_keyboard_api_enabled)
        )
        self.saved_keyboard_api = normalized_keyboard_api

        serial_mode = str(getattr(config, "serial_port_mode", self.saved_serial_port_mode)).strip().lower()
        self.saved_serial_port_mode = "Manual" if serial_mode == "manual" else "Auto"
        self.saved_serial_port = str(getattr(config, "serial_port", self.saved_serial_port))
        self.saved_serial_auto_switch_4m = bool(
            getattr(config, "serial_auto_switch_4m", self.saved_serial_auto_switch_4m)
        )
        self.saved_net_ip = getattr(config, "net_ip", self.saved_net_ip)
        self.saved_net_port = getattr(config, "net_port", self.saved_net_port)
        self.saved_net_uuid = getattr(config, "net_uuid", getattr(config, "net_mac", self.saved_net_uuid))
        self.saved_teleport_host = str(getattr(config, "teleport_host", self.saved_teleport_host))
        self.saved_teleport_port = str(getattr(config, "teleport_port", self.saved_teleport_port))
        self.saved_teleport_stream_key = str(
            getattr(config, "teleport_stream_key", self.saved_teleport_stream_key)
        )
        self.saved_kmboxa_vid_pid = str(
            getattr(
                config,
                "kmboxa_vid_pid",
                f"{getattr(config, 'kmboxa_vid', 0)}/{getattr(config, 'kmboxa_pid', 0)}",
            )
        )
        self.saved_arduino_port = str(getattr(config, "arduino_port", self.saved_arduino_port))
        self.saved_arduino_baud = str(getattr(config, "arduino_baud", self.saved_arduino_baud))
        self.saved_makv2_port = getattr(config, "makv2_port", self.saved_makv2_port)
        self.saved_makv2_baud = str(getattr(config, "makv2_baud", self.saved_makv2_baud))
        self.saved_makcu_controller_port = str(
            getattr(config, "makcu_controller_port", self.saved_makcu_controller_port)
        )
        self.saved_makcu_controller_baud = str(
            getattr(config, "makcu_controller_baud", self.saved_makcu_controller_baud)
        )
        self.saved_makxd_mak_port = str(getattr(config, "makxd_mak_port", self.saved_makxd_mak_port))
        self.saved_makxd_mak_baud = str(getattr(config, "makxd_mak_baud", self.saved_makxd_mak_baud))
        self.saved_mak_api_port = str(getattr(config, "mak_api_port", self.saved_mak_api_port))
        self.saved_mak_api_baud = str(getattr(config, "mak_api_baud", self.saved_mak_api_baud))
        self.saved_dhz_ip = getattr(config, "dhz_ip", self.saved_dhz_ip)
        self.saved_dhz_port = str(getattr(config, "dhz_port", self.saved_dhz_port))
        self.saved_dhz_random = str(getattr(config, "dhz_random", self.saved_dhz_random))
        self.saved_ferrum_device_path = str(getattr(config, "ferrum_device_path", self.saved_ferrum_device_path))
        self.saved_ferrum_connection_type = str(getattr(config, "ferrum_connection_type", self.saved_ferrum_connection_type))
        self.saved_ferrum_mode = str(getattr(config, "ferrum_mode", self.saved_ferrum_mode))
        self.saved_ferrum_net_ip = str(getattr(config, "ferrum_net_ip", self.saved_ferrum_net_ip))
        self.saved_ferrum_net_port = str(getattr(config, "ferrum_net_port", self.saved_ferrum_net_port))
        self.saved_ferrum_net_uuid = str(getattr(config, "ferrum_net_uuid", self.saved_ferrum_net_uuid))
        self.saved_ferrum_dhz_ip = str(getattr(config, "ferrum_dhz_ip", self.saved_ferrum_dhz_ip))
        self.saved_ferrum_dhz_port = str(getattr(config, "ferrum_dhz_port", self.saved_ferrum_dhz_port))
        self.saved_ferrum_dhz_random = str(getattr(config, "ferrum_dhz_random", self.saved_ferrum_dhz_random))
        medius_mode = str(getattr(config, "medius_port_mode", self.saved_medius_port_mode)).strip().lower()
        self.saved_medius_port_mode = "Manual" if medius_mode == "manual" else "Auto"
        self.saved_medius_port = str(getattr(config, "medius_port", self.saved_medius_port))
        self.saved_keyboard_ferrum_device_path = str(
            getattr(config, "keyboard_ferrum_device_path", self.saved_keyboard_ferrum_device_path)
        )
        self.saved_keyboard_ferrum_connection_type = str(
            getattr(config, "keyboard_ferrum_connection_type", self.saved_keyboard_ferrum_connection_type)
        )
        self.saved_keyboard_ferrum_mode = str(
            getattr(config, "keyboard_ferrum_mode", self.saved_keyboard_ferrum_mode)
        )
        self.saved_keyboard_ferrum_net_ip = str(
            getattr(config, "keyboard_ferrum_net_ip", self.saved_keyboard_ferrum_net_ip)
        )
        self.saved_keyboard_ferrum_net_port = str(
            getattr(config, "keyboard_ferrum_net_port", self.saved_keyboard_ferrum_net_port)
        )
        self.saved_keyboard_ferrum_net_uuid = str(
            getattr(config, "keyboard_ferrum_net_uuid", self.saved_keyboard_ferrum_net_uuid)
        )
        self.saved_keyboard_ferrum_dhz_ip = str(
            getattr(config, "keyboard_ferrum_dhz_ip", self.saved_keyboard_ferrum_dhz_ip)
        )
        self.saved_keyboard_ferrum_dhz_port = str(
            getattr(config, "keyboard_ferrum_dhz_port", self.saved_keyboard_ferrum_dhz_port)
        )
        self.saved_keyboard_ferrum_dhz_random = str(
            getattr(config, "keyboard_ferrum_dhz_random", self.saved_keyboard_ferrum_dhz_random)
        )
        self.saved_auto_connect_mouse_api = bool(getattr(config, "auto_connect_mouse_api", self.saved_auto_connect_mouse_api))

        self.mouse_hardware_frame = ctk.CTkFrame(
            sec_hardware,
            fg_color=COLOR_HARDWARE_PANEL,
            corner_radius=12,
            border_width=1,
            border_color=COLOR_HARDWARE_PANEL_BORDER,
        )
        self.mouse_hardware_frame.pack(fill="x", pady=(2, 8))
        ctk.CTkLabel(
            self.mouse_hardware_frame,
            text=t("Mouse Connection"),
            font=("Roboto", 12, "bold"),
            text_color=COLOR_TEXT,
            anchor="w",
        ).pack(fill="x", padx=12, pady=(10, 2))
        self.mouse_api_option = self._add_hardware_option_row_in_frame(
            self.mouse_hardware_frame,
            "Input API",
            ["Serial (Makcu)", "Arduino", "SendInput", "Net", "KmboxA", "MakV2", "MakcuController", "MakxdMakAPI", "MAK API", "MakV2Binary", "DHZ", "Ferrum", "Medius"],
            self._on_mouse_api_changed,
        )
        self.mouse_api_option.set(current_mouse_api)
        self._add_switch_in_frame(
            self.mouse_hardware_frame,
            "Auto Start On Startup",
            self.var_auto_connect_mouse_api,
            self._on_auto_connect_mouse_api_changed,
        )
        self.mouse_content_frame = ctk.CTkFrame(self.mouse_hardware_frame, fg_color="transparent")
        self.mouse_content_frame.pack(fill="x", padx=12, pady=(0, 10))

        self.keyboard_hardware_frame = ctk.CTkFrame(
            sec_hardware,
            fg_color=COLOR_HARDWARE_PANEL,
            corner_radius=12,
            border_width=1,
            border_color=COLOR_HARDWARE_PANEL_BORDER,
        )
        self.keyboard_hardware_frame.pack(fill="x", pady=(0, 4))
        ctk.CTkLabel(
            self.keyboard_hardware_frame,
            text=t("Keyboard Connection"),
            font=("Roboto", 12, "bold"),
            text_color=COLOR_TEXT,
            anchor="w",
        ).pack(fill="x", padx=12, pady=(10, 2))
        self.var_keyboard_api_enabled = tk.BooleanVar(value=self.saved_keyboard_api_enabled)
        self.keyboard_enable_checkbox = ctk.CTkCheckBox(
            self.keyboard_hardware_frame,
            text=t("Enable Keyboard API"),
            variable=self.var_keyboard_api_enabled,
            command=self._on_keyboard_api_enabled_changed,
            font=FONT_MAIN,
            text_color=COLOR_TEXT,
            fg_color=COLOR_ACCENT,
            hover_color=COLOR_ACCENT_HOVER,
            border_color=COLOR_HARDWARE_PANEL_BORDER,
            checkmark_color=COLOR_TEXT,
        )
        self.keyboard_enable_checkbox.pack(anchor="w", padx=12, pady=(0, 8))
        self.keyboard_api_option = self._add_hardware_option_row_in_frame(
            self.keyboard_hardware_frame,
            "Input API",
            keyboard_options,
            self._on_keyboard_api_changed,
        )
        self.keyboard_api_option.set(normalized_keyboard_api)
        ctk.CTkLabel(
            self.keyboard_hardware_frame,
            text="Keyboard API is independent for keybind state and keyboard output. SendInput works without changing the active mouse backend.",
            font=("Roboto", 9),
            text_color=COLOR_TEXT_DIM,
            justify="left",
            wraplength=720,
            anchor="w",
        ).pack(fill="x", padx=12, pady=(2, 8))
        self.keyboard_content_frame = ctk.CTkFrame(self.keyboard_hardware_frame, fg_color="transparent")
        self.keyboard_content_frame.pack(fill="x", padx=12, pady=(0, 10))

        self._update_mouse_api_ui()
        self._update_keyboard_api_ui()

        sec_capture = self._create_collapsible_section(capture_parent, "Capture", initially_open=True)
        self.capture_settings_frame = sec_capture
        self.capture_method_var.set(self._capture_display_mode(self.capture.mode))
        self.capture_method_option = self._add_option_row_in_frame(
            sec_capture,
            "Method",
            ["NDI", "UDP", "Teleport", "Capture Card (OpenCV)", "Capture Card (GStreamer)", "MSS"],
            self._on_capture_method_changed,
        )
        self.capture_method_option.set(self._capture_display_mode(self.capture.mode))
        self._add_spacer_in_frame(sec_capture)
        self.capture_content_frame = ctk.CTkFrame(sec_capture, fg_color="transparent")
        self.capture_content_frame.pack(fill="x", pady=5)
        self._update_capture_ui()
        self._ignore_settings_events = False
        self._apply_runtime_settings_lock()

        # -- SETTINGS (collapsible) --
        sec_settings = self._create_collapsible_section(settings_parent, "Settings", initially_open=True)
        
        # In-Game Sensitivity (闋愯ō 0.235, 绡勫湇 0.1-20)
        self._add_slider_in_frame(sec_settings, "In-Game Sensitivity", "in_game_sens", 0.1, 20, 
                        float(getattr(config, "in_game_sens", 0.23)), 
                        self._on_config_in_game_sens_changed, is_float=True)
        self._add_slider_in_frame(sec_settings, "Mouse DPI", "mouse_dpi", 200, 6400,
                        int(getattr(config, "mouse_dpi", 1100)),
                        self._on_config_mouse_dpi_changed)
        
        self._add_spacer_in_frame(sec_settings)
        
        self.color_option = self._add_option_row_in_frame(
            sec_settings,
            "Target Color",
            ["yellow", "purple", "red", "custom"],
            self._on_color_selected,
        )
        self._option_widgets["color"] = self.color_option
        # 設置當前值
        current_color = getattr(config, "color", "yellow")
        self.color_option.set(current_color)

        # GPU + CPU Hybrid OpenCL Offload Toggle
        gpu_label = t("GPU Offload (OpenCL)")
        try:
            from src.utils.detection import get_compute_backend_info
            cinfo = get_compute_backend_info()
            if cinfo.get("gpu_available"):
                gpu_label = f"{t('GPU Offload (OpenCL)')} [{cinfo.get('short_name', 'GPU')}]"
        except Exception:
            pass
        self.var_gpu_opencl = tk.BooleanVar(value=bool(getattr(config, "gpu_opencl_enabled", True)))
        self._add_switch_in_frame(sec_settings, gpu_label, self.var_gpu_opencl, self._on_gpu_opencl_changed)
        self._checkbox_vars["gpu_opencl_enabled"] = self.var_gpu_opencl

        self.var_hsv_lighting_guard = tk.BooleanVar(value=bool(getattr(config, "hsv_lighting_guard_enabled", False)))
        self._add_switch_in_frame(
            sec_settings,
            "Lighting-Drift Guard (2Hz)",
            self.var_hsv_lighting_guard,
            self._on_hsv_lighting_guard_changed,
        )
        self._checkbox_vars["hsv_lighting_guard_enabled"] = self.var_hsv_lighting_guard

        self.var_hybrid_ai_enabled = tk.BooleanVar(value=bool(getattr(config, "hybrid_ai_enabled", False)))
        self._add_switch_in_frame(
            sec_settings,
            "Hybrid AI Head Refiner (ONNX)",
            self.var_hybrid_ai_enabled,
            self._on_hybrid_ai_enabled_changed,
        )
        self._checkbox_vars["hybrid_ai_enabled"] = self.var_hybrid_ai_enabled

        hybrid_model_row = ctk.CTkFrame(sec_settings, fg_color="transparent")
        hybrid_model_row.pack(fill="x", pady=(4, 2))
        cur_model_name = os.path.basename(str(getattr(config, "hybrid_ai_model_path", "v11_192_Valorant_180.onnx") or ""))
        self.hybrid_ai_model_btn = ctk.CTkButton(
            hybrid_model_row,
            text=f"AI Model: {cur_model_name or 'Select .onnx'}",
            height=28,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_BORDER,
            text_color=COLOR_ACCENT,
            font=FONT_BOLD,
            corner_radius=4,
            border_width=1,
            border_color=COLOR_BORDER,
            command=self._on_select_hybrid_ai_model,
        )
        self.hybrid_ai_model_btn.pack(fill="x", padx=14)

        hsv_lab_btn_row = ctk.CTkFrame(sec_settings, fg_color="transparent")
        hsv_lab_btn_row.pack(fill="x", pady=(6, 4))
        ctk.CTkButton(
            hsv_lab_btn_row,
            text=t("HSV Calibration Lab"),
            height=30,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_BORDER,
            text_color=COLOR_ACCENT,
            font=FONT_BOLD,
            corner_radius=4,
            border_width=1,
            border_color=COLOR_BORDER,
            command=self._open_hsv_preview,
        ).pack(fill="x", padx=14)
        
        # 鈹€鈹€ Custom HSV Settings (collapsible, only show when custom is selected) 鈹€鈹€
        # 鍓靛缓 container 浠ヤ究鎺у埗椤ず/闅辫棌锛堜笉鑷嫊 pack锛?
        self.custom_hsv_section, self.custom_hsv_container = self._create_collapsible_section(
            settings_parent, "Custom HSV", initially_open=True, auto_pack=False
        )
        if current_color == "custom":
            self.custom_hsv_container.pack(fill="x", pady=(0, 10) if is_bento else (5, 0))
        self._hsv_preview_btn_frame = ctk.CTkFrame(self.custom_hsv_section, fg_color="transparent")
        self._hsv_preview_btn_frame.pack(fill="x", pady=(0, 8))
        ctk.CTkButton(
            self._hsv_preview_btn_frame,
            text="HSV Filter Preview",
            height=30,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_BORDER,
            text_color=COLOR_ACCENT,
            font=FONT_BOLD,
            corner_radius=4,
            border_width=1,
            border_color=COLOR_BORDER,
            command=self._open_hsv_preview,
        ).pack(fill="x", padx=14)
        
        # HSV Min Values
        self._add_subtitle_in_frame(self.custom_hsv_section, "HSV MIN")
        self._add_slider_in_frame(self.custom_hsv_section, "H Min", "custom_hsv_min_h", 0, 179,
                                  int(getattr(config, "custom_hsv_min_h", 0)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_min_h", v))
        self._add_slider_in_frame(self.custom_hsv_section, "S Min", "custom_hsv_min_s", 0, 255,
                                  int(getattr(config, "custom_hsv_min_s", 0)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_min_s", v))
        self._add_slider_in_frame(self.custom_hsv_section, "V Min", "custom_hsv_min_v", 0, 255,
                                  int(getattr(config, "custom_hsv_min_v", 0)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_min_v", v))
        
        self._add_spacer_in_frame(self.custom_hsv_section)
        
        # HSV Max Values
        self._add_subtitle_in_frame(self.custom_hsv_section, "HSV MAX")
        self._add_slider_in_frame(self.custom_hsv_section, "H Max", "custom_hsv_max_h", 0, 179,
                                  int(getattr(config, "custom_hsv_max_h", 179)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_max_h", v))
        self._add_slider_in_frame(self.custom_hsv_section, "S Max", "custom_hsv_max_s", 0, 255,
                                  int(getattr(config, "custom_hsv_max_s", 255)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_max_s", v))
        self._add_slider_in_frame(self.custom_hsv_section, "V Max", "custom_hsv_max_v", 0, 255,
                                  int(getattr(config, "custom_hsv_max_v", 255)),
                                  lambda v: self._on_custom_hsv_changed("custom_hsv_max_v", v))
        
        # 鏍规摎鐣跺墠閬告搰椤ず/闅辫棌 Custom HSV 鍗€濉?

        self._update_custom_hsv_visibility()

        if is_simple:
            self._add_lite_mode_hint_card(
                advanced_parent,
                "Advanced Detection Filters, Mouse Lock & Button Mask are hidden in Lite mode.",
            )
            return
        
        # 鈹€鈹€ DETECTION PARAMETERS (collapsible) 鈹€鈹€
        detection_tooltip_text = (
            "- Merge Distance: Controls the distance threshold for merging detection rectangles. "
            "Higher values merge more (may cause false merges), lower values merge less (may create multiple targets). "
            "Recommended: 200-300 (default 250)\n\n"
            "- Min Contour Points: Filters contours with too few points (usually noise). "
            "Higher values filter more strictly (may miss small targets), lower values filter more loosely (may include more noise). "
            "Recommended: 3-10 (default 5)\n\n"
            "- Hollow Outline Filter: Rejects solid purple blobs (smoke/orbs/walls) on medium & close targets while automatically skipping small far-away enemies.\n\n"
            "- Reject Wide Flat Shapes: Filters horizontal bars, HUD glows, and floor reflections wider than an upright player.\n\n"
            "- Strict Noise Rejection: Stops grabbing tiny 20px purple sparks when no real target is detected."
        )
        sec_detection = self._create_collapsible_section(
            advanced_parent, 
            "Detection Parameters", 
            initially_open=False,
            tooltip_text=detection_tooltip_text
        )
        
        # Merge Distance (aligned with merge_close_rects 0..28px clamp)
        self._add_slider_in_frame(sec_detection, "Merge Distance", "detection_merge_distance", 0, 28,
                                  min(28, max(0, int(getattr(config, "detection_merge_distance", 28)))),
                                  self._on_detection_merge_distance_changed)
        
        self._add_spacer_in_frame(sec_detection)
        
        # Min Contour Points
        self._add_slider_in_frame(sec_detection, "Min Contour Points", "detection_min_contour_points", 3, 100,
                                  int(getattr(config, "detection_min_contour_points", 5)),
                                  self._on_detection_min_contour_points_changed)

        self._add_spacer_in_frame(sec_detection)
        self._add_subtitle_in_frame(sec_detection, "FALSE DETECTION FILTERS")

        if not hasattr(self, "var_detection_hollow_filter"):
            self.var_detection_hollow_filter = tk.BooleanVar(
                value=bool(getattr(config, "detection_hollow_filter_enabled", True))
            )
        self._add_switch_in_frame(
            sec_detection,
            "Hollow Outline Filter (Skip Far Targets)",
            self.var_detection_hollow_filter,
            self._on_detection_hollow_filter_changed,
        )
        self._checkbox_vars["detection_hollow_filter_enabled"] = self.var_detection_hollow_filter

        if not hasattr(self, "var_detection_upright_filter"):
            self.var_detection_upright_filter = tk.BooleanVar(
                value=bool(getattr(config, "detection_upright_filter_enabled", True))
            )
        self._add_switch_in_frame(
            sec_detection,
            "Reject Wide Flat Shapes",
            self.var_detection_upright_filter,
            self._on_detection_upright_filter_changed,
        )
        self._checkbox_vars["detection_upright_filter_enabled"] = self.var_detection_upright_filter

        if not hasattr(self, "var_detection_disable_fallback"):
            self.var_detection_disable_fallback = tk.BooleanVar(
                value=bool(getattr(config, "detection_disable_empty_fallback", True))
            )
        self._add_switch_in_frame(
            sec_detection,
            "Strict Noise Rejection",
            self.var_detection_disable_fallback,
            self._on_detection_disable_fallback_changed,
        )
        self._checkbox_vars["detection_disable_empty_fallback"] = self.var_detection_disable_fallback
        
        # MOUSE LOCK (collapsible, Main Aimbot only)
        mouse_lock_tooltip_text = (
            "- Lock Main Aimbot X-Axis: Blocks physical mouse movement on X-axis when Main Aimbot is active. "
            "Only aimbot-controlled movements will be applied.\n\n"
            "- Lock Main Aimbot Y-Axis: Blocks physical mouse movement on Y-axis when Main Aimbot is active. "
            "Only aimbot-controlled movements will be applied.\n\n"
            "Note: The lock will automatically release when the aimbot button is released or aimbot stops moving."
        )
        sec_mouse_lock = self._create_collapsible_section(
            advanced_parent,
            "Mouse Lock",
            initially_open=False,
            tooltip_text=mouse_lock_tooltip_text
        )
        
        # Lock Main Aimbot X-Axis
        if not hasattr(self, 'var_mouse_lock_main_x'):
            self.var_mouse_lock_main_x = tk.BooleanVar(value=getattr(config, "mouse_lock_main_x", False))
        self._add_switch_in_frame(sec_mouse_lock, "Lock Main Aimbot X-Axis", self.var_mouse_lock_main_x, self._on_mouse_lock_main_x_changed)
        self._checkbox_vars["mouse_lock_main_x"] = self.var_mouse_lock_main_x
        
        # Lock Main Aimbot Y-Axis
        if not hasattr(self, 'var_mouse_lock_main_y'):
            self.var_mouse_lock_main_y = tk.BooleanVar(value=getattr(config, "mouse_lock_main_y", False))
        self._add_switch_in_frame(sec_mouse_lock, "Lock Main Aimbot Y-Axis", self.var_mouse_lock_main_y, self._on_mouse_lock_main_y_changed)
        self._checkbox_vars["mouse_lock_main_y"] = self.var_mouse_lock_main_y
        
        # 鈹€鈹€ BUTTON MASK (collapsible) 鈹€鈹€
        sec_button_mask = self._create_collapsible_section(advanced_parent, "Button Mask", initially_open=False)
        
        # Button Mask 绺介枊闂?
        if not hasattr(self, 'var_button_mask_enabled'):
            self.var_button_mask_enabled = tk.BooleanVar(value=getattr(config, "button_mask_enabled", False))
        
        master_switch = ctk.CTkSwitch(
            sec_button_mask,
            text="Enable Button Mask",
            variable=self.var_button_mask_enabled,
            command=self._on_button_mask_enabled_changed,
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 11),
            width=80,
            height=20
        )
        master_switch.pack(fill="x", pady=(5, 10))
        self._checkbox_vars["button_mask_enabled"] = self.var_button_mask_enabled
        
        # Grid for individual buttons
        grid_frame = ctk.CTkFrame(sec_button_mask, fg_color="transparent")
        grid_frame.pack(fill="x", pady=(0, 5))
        
        # Configure grid columns
        grid_frame.grid_columnconfigure(0, weight=1)
        grid_frame.grid_columnconfigure(1, weight=1)
        grid_frame.grid_columnconfigure(2, weight=1)
        
        button_masks = [
            ("L-Click", "mask_left_button", 0, 0),
            ("R-Click", "mask_right_button", 0, 1),
            ("M-Click", "mask_middle_button", 0, 2),
            ("Side 4", "mask_side4_button", 1, 0),
            ("Side 5", "mask_side5_button", 1, 1),
        ]
        
        for label, key, row, col in button_masks:
            var_name = f"var_{key}"
            if not hasattr(self, var_name):
                var = tk.BooleanVar(value=getattr(config, key, False))
                setattr(self, var_name, var)
            else:
                var = getattr(self, var_name)
            
            # 浣跨敤鏇寸啊绱勭殑 Switch 棰ㄦ牸
            btn_switch = ctk.CTkSwitch(
                grid_frame,
                text=label,
                variable=var,
                command=lambda k=key, v=var: self._on_button_mask_changed(k, v),
                fg_color=COLOR_SURFACE,
                progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT,
                button_hover_color=COLOR_ACCENT_HOVER,
                text_color=COLOR_TEXT_DIM,
                font=("Roboto", 10),
                height=18,
                width=30, # Smaller switch width
                switch_width=30,
                switch_height=16
            )
            btn_switch.grid(row=row, column=col, sticky="w", padx=5, pady=6)
            self._checkbox_vars[key] = var

    def _update_mouse_api_ui(self):
        """鏍规摎閬告搰鐨勬粦榧?API 鏇存柊 Hardware API 鍗€濉娿€?"""
        if not hasattr(self, "mouse_content_frame") or not self.mouse_content_frame.winfo_exists():
            return

        for widget in self.mouse_content_frame.winfo_children():
            widget.destroy()

        mode = "Serial"
        if hasattr(self, "mouse_api_option") and self.mouse_api_option.winfo_exists():
            mode = self.mouse_api_option.get()
        mode_norm = str(mode).strip().lower()
        if mode_norm == "net":
            mode = "Net"
        elif mode_norm in ("kmboxa", "kmboxa_api", "kmboxaapi", "kma", "kmboxa-api"):
            mode = "KmboxA"
        elif mode_norm == "dhz":
            mode = "DHZ"
        elif mode_norm in ("makxdmakapi", "makxd_makapi", "makxd-makapi", "makxd makapi", "makxd_mak", "makxd-mak"):
            mode = "MakxdMakAPI"
        elif mode_norm in ("makapi", "mak_api", "mak-api", "mak api"):
            mode = "MakAPI"
        elif mode_norm in ("makv2binary", "makv2_binary", "makv2-binary", "binary"):
            mode = "MakV2Binary"
        elif mode_norm in ("makv2", "mak_v2", "mak-v2"):
            mode = "MakV2"
        elif mode_norm in ("makcucontroller", "makcu_controller", "makcu-controller", "makcu controller"):
            mode = "MakcuController"
        elif mode_norm == "arduino":
            mode = "Arduino"
        elif mode_norm in ("sendinput", "win32", "win32api", "win32_sendinput", "win32-sendinput"):
            mode = "SendInput"
        elif mode_norm == "ferrum":
            mode = "Ferrum"
        elif mode_norm in ("medius", "k4tech", "k4"):
            mode = "Medius"
        elif mode_norm in ("serial (makcu)", "serial", "makcu"):
            mode = "Serial"
        else:
            mode = "Serial"
        self.saved_mouse_api = mode
        config.mouse_api = mode

        if mode == "Serial":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Serial API (MAKCU/CH34x)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            mode_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            mode_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(mode_frame, text="COM Mode", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.serial_mode_option = self._add_hardware_option_menu(
                ["Auto", "Manual"],
                self._on_serial_mode_selected,
                parent=mode_frame,
            )
            self.serial_mode_option.pack(side="right")
            current_serial_mode = "Manual" if str(self.saved_serial_port_mode).strip().lower() == "manual" else "Auto"
            self.saved_serial_port_mode = current_serial_mode
            self.serial_mode_option.set(current_serial_mode)

            if current_serial_mode == "Manual":
                port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                port_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(port_frame, text="COM Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.serial_port_entry = self._create_hardware_entry(port_frame)
                self.serial_port_entry.pack(side="right")
                self.serial_port_entry.insert(0, self.saved_serial_port)
                self.serial_port_entry.bind("<KeyRelease>", self._on_serial_port_changed)
                self.serial_port_entry.bind("<FocusOut>", self._on_serial_port_changed)

            self.var_serial_auto_switch_4m = tk.BooleanVar(value=bool(self.saved_serial_auto_switch_4m))
            self._add_switch_in_frame(
                self.mouse_content_frame,
                "Auto Switch Serial to 4M On Startup",
                self.var_serial_auto_switch_4m,
                self._on_serial_auto_switch_4m_changed,
            )

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=5)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            self._add_hardware_action_button(btn_frame, "SWITCH TO 4M", self._switch_serial_to_4m).pack(side="left", padx=12)
            return

        if mode == "Arduino":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Arduino API (serial c/p/r/mX,Y newline protocol)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="COM Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.arduino_port_entry = self._create_hardware_entry(port_frame)
            self.arduino_port_entry.pack(side="right")
            self.arduino_port_entry.insert(0, self.saved_arduino_port)
            self.arduino_port_entry.bind("<KeyRelease>", self._on_arduino_port_changed)
            self.arduino_port_entry.bind("<FocusOut>", self._on_arduino_port_changed)

            baud_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            baud_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(baud_frame, text="Baud", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.arduino_baud_entry = self._create_hardware_entry(baud_frame)
            self.arduino_baud_entry.pack(side="right")
            self.arduino_baud_entry.insert(0, self.saved_arduino_baud)
            self.arduino_baud_entry.bind("<KeyRelease>", self._on_arduino_baud_changed)
            self.arduino_baud_entry.bind("<FocusOut>", self._on_arduino_baud_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "SendInput":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Win32 SendInput API (software injection, no COM needed)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            sendinput_notice = ctk.CTkLabel(
                self.mouse_content_frame,
                text="For dual-PC streaming setups (e.g., Moonlight).",
                font=("Roboto", 10, "bold"),
                text_color=COLOR_DANGER,
            )
            sendinput_notice.pack(anchor="w", pady=(0, 8))

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "MakV2Binary":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="MakV2 Binary API",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))
            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "MakV2":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="MakV2 API (ASCII km.* commands over serial)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makv2_port_entry = self._create_hardware_entry(port_frame)
            self.makv2_port_entry.pack(side="right")
            self.makv2_port_entry.insert(0, self.saved_makv2_port)
            self.makv2_port_entry.bind("<KeyRelease>", self._on_makv2_port_changed)
            self.makv2_port_entry.bind("<FocusOut>", self._on_makv2_port_changed)

            baud_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            baud_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(baud_frame, text="Baud", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makv2_baud_entry = self._create_hardware_entry(baud_frame)
            self.makv2_baud_entry.pack(side="right")
            self.makv2_baud_entry.insert(0, self.saved_makv2_baud)
            self.makv2_baud_entry.bind("<KeyRelease>", self._on_makv2_baud_changed)
            self.makv2_baud_entry.bind("<FocusOut>", self._on_makv2_baud_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "MakcuController":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="MakcuController API (serial ctl.stick / ctl.clear / ctl.state)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            notice = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Movement uses controller stick output; click and keyboard output use local SendInput fallback.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
            )
            notice.pack(anchor="w", pady=(0, 8))

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makcu_controller_port_entry = self._create_hardware_entry(port_frame)
            self.makcu_controller_port_entry.pack(side="right")
            self.makcu_controller_port_entry.insert(0, self.saved_makcu_controller_port)
            self.makcu_controller_port_entry.bind("<KeyRelease>", self._on_makcu_controller_port_changed)
            self.makcu_controller_port_entry.bind("<FocusOut>", self._on_makcu_controller_port_changed)

            baud_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            baud_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(baud_frame, text="Baud", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makcu_controller_baud_entry = self._create_hardware_entry(baud_frame)
            self.makcu_controller_baud_entry.pack(side="right")
            self.makcu_controller_baud_entry.insert(0, self.saved_makcu_controller_baud)
            self.makcu_controller_baud_entry.bind("<KeyRelease>", self._on_makcu_controller_baud_changed)
            self.makcu_controller_baud_entry.bind("<FocusOut>", self._on_makcu_controller_baud_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "MakxdMakAPI":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Makxd_Mak API (serial binary opcode protocol)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            notice = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Implements the MAKXD binary surface documented in Makxd_MakAPI.md.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
            )
            notice.pack(anchor="w", pady=(0, 8))

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makxd_mak_port_entry = self._create_hardware_entry(port_frame)
            self.makxd_mak_port_entry.pack(side="right")
            self.makxd_mak_port_entry.insert(0, self.saved_makxd_mak_port)
            self.makxd_mak_port_entry.bind("<KeyRelease>", self._on_makxd_mak_port_changed)
            self.makxd_mak_port_entry.bind("<FocusOut>", self._on_makxd_mak_port_changed)

            baud_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            baud_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(baud_frame, text="Baud", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.makxd_mak_baud_entry = self._create_hardware_entry(baud_frame)
            self.makxd_mak_baud_entry.pack(side="right")
            self.makxd_mak_baud_entry.insert(0, self.saved_makxd_mak_baud)
            self.makxd_mak_baud_entry.bind("<KeyRelease>", self._on_makxd_mak_baud_changed)
            self.makxd_mak_baud_entry.bind("<FocusOut>", self._on_makxd_mak_baud_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "DHZ":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="DHZ API (UDP + Caesar-shift command protocol)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            ip_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            ip_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.dhz_ip_entry = self._create_hardware_entry(ip_frame)
            self.dhz_ip_entry.pack(side="right")
            self.dhz_ip_entry.insert(0, self.saved_dhz_ip)
            self.dhz_ip_entry.bind("<KeyRelease>", self._on_dhz_ip_changed)
            self.dhz_ip_entry.bind("<FocusOut>", self._on_dhz_ip_changed)

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.dhz_port_entry = self._create_hardware_entry(port_frame)
            self.dhz_port_entry.pack(side="right")
            self.dhz_port_entry.insert(0, self.saved_dhz_port)
            self.dhz_port_entry.bind("<KeyRelease>", self._on_dhz_port_changed)
            self.dhz_port_entry.bind("<FocusOut>", self._on_dhz_port_changed)

            random_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            random_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(random_frame, text="Random Shift", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.dhz_random_entry = self._create_hardware_entry(random_frame)
            self.dhz_random_entry.pack(side="right")
            self.dhz_random_entry.insert(0, self.saved_dhz_random)
            self.dhz_random_entry.bind("<KeyRelease>", self._on_dhz_random_changed)
            self.dhz_random_entry.bind("<FocusOut>", self._on_dhz_random_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "Ferrum":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Ferrum multi-mode backend",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            mode_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            mode_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(mode_frame, text="Ferrum Mode", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.ferrum_mode_option = self._add_hardware_option_menu(
                ["KmAPI", "NetAPI", "DhzAPI"],
                self._on_ferrum_mode_selected,
                parent=mode_frame,
            )
            self.ferrum_mode_option.pack(side="right")
            if self.saved_ferrum_mode not in ("KmAPI", "NetAPI", "DhzAPI"):
                self.saved_ferrum_mode = "KmAPI"
            self.ferrum_mode_option.set(self.saved_ferrum_mode)

            ferrum_mode = self.saved_ferrum_mode
            if ferrum_mode == "NetAPI":
                ip_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                ip_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_net_ip_entry = self._create_hardware_entry(ip_frame)
                self.ferrum_net_ip_entry.pack(side="right")
                self.ferrum_net_ip_entry.insert(0, self.saved_ferrum_net_ip)
                self.ferrum_net_ip_entry.bind("<KeyRelease>", self._on_ferrum_net_ip_changed)
                self.ferrum_net_ip_entry.bind("<FocusOut>", self._on_ferrum_net_ip_changed)

                port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                port_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_net_port_entry = self._create_hardware_entry(port_frame)
                self.ferrum_net_port_entry.pack(side="right")
                self.ferrum_net_port_entry.insert(0, self.saved_ferrum_net_port)
                self.ferrum_net_port_entry.bind("<KeyRelease>", self._on_ferrum_net_port_changed)
                self.ferrum_net_port_entry.bind("<FocusOut>", self._on_ferrum_net_port_changed)

                uuid_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                uuid_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(uuid_frame, text="UUID", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_net_uuid_entry = self._create_hardware_entry(uuid_frame)
                self.ferrum_net_uuid_entry.pack(side="right")
                self.ferrum_net_uuid_entry.insert(0, self.saved_ferrum_net_uuid)
                self.ferrum_net_uuid_entry.bind("<KeyRelease>", self._on_ferrum_net_uuid_changed)
                self.ferrum_net_uuid_entry.bind("<FocusOut>", self._on_ferrum_net_uuid_changed)
            elif ferrum_mode == "DhzAPI":
                ip_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                ip_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_dhz_ip_entry = self._create_hardware_entry(ip_frame)
                self.ferrum_dhz_ip_entry.pack(side="right")
                self.ferrum_dhz_ip_entry.insert(0, self.saved_ferrum_dhz_ip)
                self.ferrum_dhz_ip_entry.bind("<KeyRelease>", self._on_ferrum_dhz_ip_changed)
                self.ferrum_dhz_ip_entry.bind("<FocusOut>", self._on_ferrum_dhz_ip_changed)

                port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                port_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_dhz_port_entry = self._create_hardware_entry(port_frame)
                self.ferrum_dhz_port_entry.pack(side="right")
                self.ferrum_dhz_port_entry.insert(0, self.saved_ferrum_dhz_port)
                self.ferrum_dhz_port_entry.bind("<KeyRelease>", self._on_ferrum_dhz_port_changed)
                self.ferrum_dhz_port_entry.bind("<FocusOut>", self._on_ferrum_dhz_port_changed)

                random_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                random_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(random_frame, text="Random Shift", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_dhz_random_entry = self._create_hardware_entry(random_frame)
                self.ferrum_dhz_random_entry.pack(side="right")
                self.ferrum_dhz_random_entry.insert(0, self.saved_ferrum_dhz_random)
                self.ferrum_dhz_random_entry.bind("<KeyRelease>", self._on_ferrum_dhz_random_changed)
                self.ferrum_dhz_random_entry.bind("<FocusOut>", self._on_ferrum_dhz_random_changed)
            else:
                port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                port_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(port_frame, text="COM Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.ferrum_device_path_entry = self._create_hardware_entry(port_frame)
                self.ferrum_device_path_entry.pack(side="right")
                self.ferrum_device_path_entry.insert(0, self.saved_ferrum_device_path)
                self.ferrum_device_path_entry.bind("<KeyRelease>", self._on_ferrum_device_path_changed)
                self.ferrum_device_path_entry.bind("<FocusOut>", self._on_ferrum_device_path_changed)

                notice = ctk.CTkLabel(
                    self.mouse_content_frame,
                    text="KmAPI over serial. Leave port empty for auto-detection. Tries baud rates: 115200, 9600, 38400, 57600",
                    font=("Roboto", 9),
                    text_color=COLOR_TEXT_DIM,
                )
                notice.pack(anchor="w", pady=(0, 8))

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        if mode == "Medius":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Medius box (6 Mbaud binary protocol) — control-port injection to the clone/game PC",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            mode_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            mode_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(mode_frame, text="COM Mode", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.medius_mode_option = self._add_hardware_option_menu(
                ["Auto", "Manual"],
                self._on_medius_mode_selected,
                parent=mode_frame,
            )
            self.medius_mode_option.pack(side="right")
            current_medius_mode = "Manual" if str(self.saved_medius_port_mode).strip().lower() == "manual" else "Auto"
            self.saved_medius_port_mode = current_medius_mode
            self.medius_mode_option.set(current_medius_mode)

            if current_medius_mode == "Manual":
                port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
                port_frame.pack(fill="x", pady=3)
                ctk.CTkLabel(port_frame, text="COM Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.medius_port_entry = self._create_hardware_entry(port_frame)
                self.medius_port_entry.pack(side="right")
                self.medius_port_entry.insert(0, self.saved_medius_port)
                self.medius_port_entry.bind("<KeyRelease>", self._on_medius_port_changed)
                self.medius_port_entry.bind("<FocusOut>", self._on_medius_port_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            self._add_hardware_action_button(btn_frame, "REFRESH PORTS", self._refresh_medius_ports).pack(side="left", padx=12)
            return

        if mode == "MakAPI":
            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text="MAK API (official DE AD binary frames over serial, not km.* ASCII)",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="COM Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.mak_api_port_entry = self._create_hardware_entry(port_frame)
            self.mak_api_port_entry.pack(side="right")
            self.mak_api_port_entry.insert(0, self.saved_mak_api_port)
            self.mak_api_port_entry.bind("<KeyRelease>", self._on_mak_api_port_changed)
            self.mak_api_port_entry.bind("<FocusOut>", self._on_mak_api_port_changed)

            baud_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            baud_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(baud_frame, text="Baud (0 = auto)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.mak_api_baud_entry = self._create_hardware_entry(baud_frame)
            self.mak_api_baud_entry.pack(side="right")
            self.mak_api_baud_entry.insert(0, self.saved_mak_api_baud)
            self.mak_api_baud_entry.bind("<KeyRelease>", self._on_mak_api_baud_changed)
            self.mak_api_baud_entry.bind("<FocusOut>", self._on_mak_api_baud_changed)

            notice = ctk.CTkLabel(
                self.mouse_content_frame,
                text="Leave port empty to auto-find CH343/CH340 (VID 1A86). Baud 0 tries 115200, 1M, then 4M.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
            )
            notice.pack(anchor="w", pady=(0, 8))

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            self._add_hardware_action_button(btn_frame, "REFRESH PORTS", self._refresh_mak_api_ports).pack(side="left", padx=12)
            return

        if mode == "KmboxA":
            dll_name = "kmA.pyd"
            try:
                from src.utils.mouse import get_expected_kmboxa_dll_name

                dll_name = get_expected_kmboxa_dll_name()
            except Exception:
                pass

            tip = ctk.CTkLabel(
                self.mouse_content_frame,
                text=f"KmboxA API auto DLL by Python version: {dll_name}",
                font=("Roboto", 10),
                text_color=COLOR_TEXT_DIM,
            )
            tip.pack(anchor="w", pady=(0, 8))

            vid_pid_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            vid_pid_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(vid_pid_frame, text="VID/PID", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.kmboxa_vid_pid_entry = self._create_hardware_entry(vid_pid_frame)
            self.kmboxa_vid_pid_entry.pack(side="right")
            self.kmboxa_vid_pid_entry.insert(0, self.saved_kmboxa_vid_pid)
            self.kmboxa_vid_pid_entry.bind("<KeyRelease>", self._on_kmboxa_vid_pid_changed)
            self.kmboxa_vid_pid_entry.bind("<FocusOut>", self._on_kmboxa_vid_pid_changed)

            btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=8)
            self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
            return

        # Net API controls
        dll_name = "kmNet.pyd"
        try:
            from src.utils.mouse import get_expected_kmnet_dll_name

            dll_name = get_expected_kmnet_dll_name()
        except Exception:
            pass

        tip = ctk.CTkLabel(
            self.mouse_content_frame,
            text=f"Net API auto DLL by Python version: {dll_name}",
            font=("Roboto", 10),
            text_color=COLOR_TEXT_DIM,
        )
        tip.pack(anchor="w", pady=(0, 8))

        ip_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
        ip_frame.pack(fill="x", pady=3)
        ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        self.net_ip_entry = self._create_hardware_entry(ip_frame)
        self.net_ip_entry.pack(side="right")
        self.net_ip_entry.insert(0, self.saved_net_ip)
        self.net_ip_entry.bind("<KeyRelease>", self._on_net_ip_changed)
        self.net_ip_entry.bind("<FocusOut>", self._on_net_ip_changed)

        port_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
        port_frame.pack(fill="x", pady=3)
        ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        self.net_port_entry = self._create_hardware_entry(port_frame)
        self.net_port_entry.pack(side="right")
        self.net_port_entry.insert(0, self.saved_net_port)
        self.net_port_entry.bind("<KeyRelease>", self._on_net_port_changed)
        self.net_port_entry.bind("<FocusOut>", self._on_net_port_changed)

        uuid_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
        uuid_frame.pack(fill="x", pady=3)
        ctk.CTkLabel(uuid_frame, text="UUID", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        self.net_uuid_entry = self._create_hardware_entry(uuid_frame)
        self.net_uuid_entry.pack(side="right")
        self.net_uuid_entry.insert(0, self.saved_net_uuid)
        self.net_uuid_entry.bind("<KeyRelease>", self._on_net_uuid_changed)
        self.net_uuid_entry.bind("<FocusOut>", self._on_net_uuid_changed)

        btn_frame = ctk.CTkFrame(self.mouse_content_frame, fg_color="transparent")
        btn_frame.pack(fill="x", pady=8)
        self._add_hardware_action_button(btn_frame, "TEST MOVE", self._test_mouse_move).pack(side="left")
        self._apply_runtime_settings_lock()

    def _on_mouse_api_changed(self, val):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._restore_locked_mouse_api_option()
            self._warn_runtime_settings_locked("hardware")
            return
        mode_norm = str(val).strip().lower()
        if mode_norm == "net":
            self.saved_mouse_api = "Net"
        elif mode_norm in ("kmboxa", "kmboxa_api", "kmboxaapi", "kma", "kmboxa-api"):
            self.saved_mouse_api = "KmboxA"
        elif mode_norm == "dhz":
            self.saved_mouse_api = "DHZ"
        elif mode_norm in ("makxdmakapi", "makxd_makapi", "makxd-makapi", "makxd makapi", "makxd_mak", "makxd-mak"):
            self.saved_mouse_api = "MakxdMakAPI"
        elif mode_norm in ("makapi", "mak_api", "mak-api", "mak api"):
            self.saved_mouse_api = "MakAPI"
        elif mode_norm in ("makv2binary", "makv2_binary", "makv2-binary", "binary"):
            self.saved_mouse_api = "MakV2Binary"
        elif mode_norm in ("makv2", "mak_v2", "mak-v2"):
            self.saved_mouse_api = "MakV2"
        elif mode_norm in ("makcucontroller", "makcu_controller", "makcu-controller", "makcu controller"):
            self.saved_mouse_api = "MakcuController"
        elif mode_norm == "arduino":
            self.saved_mouse_api = "Arduino"
        elif mode_norm in ("sendinput", "win32", "win32api", "win32_sendinput", "win32-sendinput"):
            self.saved_mouse_api = "SendInput"
        elif mode_norm == "ferrum":
            self.saved_mouse_api = "Ferrum"
        elif mode_norm in ("medius", "k4tech", "k4"):
            self.saved_mouse_api = "Medius"
        else:
            self.saved_mouse_api = "Serial"
        config.mouse_api = self.saved_mouse_api
        if not self._supports_trigger_strafe_ui(self.saved_mouse_api):
            config.trigger_strafe_mode = "off"
        self.saved_auto_connect_mouse_api = bool(getattr(config, "auto_connect_mouse_api", self.saved_auto_connect_mouse_api))
        self.saved_serial_auto_switch_4m = bool(
            getattr(config, "serial_auto_switch_4m", self.saved_serial_auto_switch_4m)
        )
        # Cancel any in-flight connect request to avoid stale success callback after mode switch.
        self._mouse_api_connect_job_id += 1
        self._invalidate_runtime()
        try:
            from src.utils import mouse as mouse_backend

            mouse_backend.disconnect_all(selected_mode=self.saved_mouse_api)
        except Exception:
            pass
        try:
            self.capture.disconnect()
        except Exception:
            pass
        self._update_mouse_api_ui()
        self._update_keyboard_api_ui()
        self._apply_runtime_settings_lock()
        self._set_status_indicator(f"Status: Mouse API {self.saved_mouse_api} selected", COLOR_TEXT_DIM)
        self._update_hardware_status_ui()

    def _on_keyboard_api_changed(self, val):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._restore_locked_keyboard_api_option()
            self._warn_runtime_settings_locked("hardware")
            self._apply_runtime_settings_lock()
            return
        normalized = self._normalize_keyboard_api_name(val)
        self.saved_keyboard_api = normalized
        config.keyboard_api = normalized
        self._set_status_indicator(f"Status: Keyboard API {normalized} selected", COLOR_TEXT_DIM)
        self._update_keyboard_api_ui()
        self._update_hardware_status_ui()

        if str(getattr(self, "_active_tab_name", "")) == "Trigger":
            self._show_tb_tab()

    def _on_keyboard_api_enabled_changed(self):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._ignore_settings_events = True
            try:
                self.var_keyboard_api_enabled.set(bool(getattr(config, "keyboard_api_enabled", False)))
            except Exception:
                pass
            self._ignore_settings_events = False
            self._warn_runtime_settings_locked("hardware")
            self._apply_runtime_settings_lock()
            return
        enabled = bool(self.var_keyboard_api_enabled.get())
        self.saved_keyboard_api_enabled = enabled
        config.keyboard_api_enabled = enabled
        if enabled:
            self._set_status_indicator("Status: Keyboard API enabled", COLOR_TEXT_DIM)
        else:
            self._set_status_indicator("Status: Keyboard API disabled; mouse-only input active", COLOR_TEXT_DIM)
        self._update_keyboard_api_ui()
        self._update_hardware_status_ui()

        if str(getattr(self, "_active_tab_name", "")) == "Trigger":
            self._show_tb_tab()

    def _update_keyboard_api_ui(self):
        if not hasattr(self, "keyboard_content_frame") or not self.keyboard_content_frame.winfo_exists():
            return

        for widget in self.keyboard_content_frame.winfo_children():
            widget.destroy()

        keyboard_enabled = bool(getattr(config, "keyboard_api_enabled", False))

        if hasattr(self, "keyboard_api_option") and self.keyboard_api_option.winfo_exists():
            self.keyboard_api_option.configure(state="normal" if keyboard_enabled else "disabled")

        if not keyboard_enabled:
            ctk.CTkLabel(
                self.keyboard_content_frame,
                text="Keyboard API is disabled. Keybind capture and hardware keyboard output use mouse-only mode until this checkbox is enabled.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
                justify="left",
                wraplength=720,
                anchor="w",
            ).pack(fill="x", pady=(0, 2))
            self._apply_runtime_settings_lock()
            return

        selected_keyboard_api = self._normalize_keyboard_api_name(
            getattr(self, "saved_keyboard_api", getattr(config, "keyboard_api", "Follow Mouse API"))
        )
        mouse_api = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
        resolved_keyboard_api = mouse_api if selected_keyboard_api == "Follow Mouse API" else selected_keyboard_api

        ctk.CTkLabel(
            self.keyboard_content_frame,
            text=f"Selected: {selected_keyboard_api}",
            font=("Roboto", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
        ).pack(fill="x", pady=(0, 4))
        ctk.CTkLabel(
            self.keyboard_content_frame,
            text=f"Resolved backend: {resolved_keyboard_api}",
            font=("Roboto", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
        ).pack(fill="x", pady=(0, 8))

        if selected_keyboard_api == "Follow Mouse API":
            message = "Keyboard follows the active mouse backend connection. Connect the mouse API above."
            action_text = "USE MOUSE CONNECTION"
        elif resolved_keyboard_api == "SendInput":
            message = "SendInput keyboard output is local only and does not require a hardware mouse connection."
            action_text = "ENABLE KEYBOARD SENDINPUT"
        elif resolved_keyboard_api == "Ferrum":
            message = "Keyboard Ferrum uses its own connection settings. KmAPI supports an independent keyboard session; NetAPI and DhzAPI are UI-configurable but still share the mouse session today."
            action_text = "CONNECT KEYBOARD FERRUM"
        else:
            message = (
                "Keyboard output is routed through the selected backend. "
                "This build still shares the underlying hardware session with the mouse backend."
            )
            action_text = f"CONNECT KEYBOARD {resolved_keyboard_api.upper()}"

        if resolved_keyboard_api == "Ferrum":
            mode_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            mode_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(mode_frame, text="Ferrum Mode", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_mode_option = self._add_hardware_option_menu(
                ["KmAPI", "NetAPI", "DhzAPI"],
                self._on_keyboard_ferrum_mode_selected,
                parent=mode_frame,
            )
            self.keyboard_ferrum_mode_option.pack(side="right")
            if self.saved_keyboard_ferrum_mode not in ("KmAPI", "NetAPI", "DhzAPI"):
                self.saved_keyboard_ferrum_mode = "KmAPI"
            self.keyboard_ferrum_mode_option.set(self.saved_keyboard_ferrum_mode)

        if resolved_keyboard_api == "Ferrum" and self.saved_keyboard_ferrum_mode == "NetAPI":
            ip_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            ip_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_net_ip_entry = self._create_hardware_entry(ip_frame)
            self.keyboard_ferrum_net_ip_entry.pack(side="right")
            self.keyboard_ferrum_net_ip_entry.insert(0, self.saved_keyboard_ferrum_net_ip)
            self.keyboard_ferrum_net_ip_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_net_ip_changed)
            self.keyboard_ferrum_net_ip_entry.bind("<FocusOut>", self._on_keyboard_ferrum_net_ip_changed)

            port_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_net_port_entry = self._create_hardware_entry(port_frame)
            self.keyboard_ferrum_net_port_entry.pack(side="right")
            self.keyboard_ferrum_net_port_entry.insert(0, self.saved_keyboard_ferrum_net_port)
            self.keyboard_ferrum_net_port_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_net_port_changed)
            self.keyboard_ferrum_net_port_entry.bind("<FocusOut>", self._on_keyboard_ferrum_net_port_changed)

            uuid_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            uuid_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(uuid_frame, text="UUID", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_net_uuid_entry = self._create_hardware_entry(uuid_frame)
            self.keyboard_ferrum_net_uuid_entry.pack(side="right")
            self.keyboard_ferrum_net_uuid_entry.insert(0, self.saved_keyboard_ferrum_net_uuid)
            self.keyboard_ferrum_net_uuid_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_net_uuid_changed)
            self.keyboard_ferrum_net_uuid_entry.bind("<FocusOut>", self._on_keyboard_ferrum_net_uuid_changed)
        elif resolved_keyboard_api == "Ferrum" and self.saved_keyboard_ferrum_mode == "DhzAPI":
            ip_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            ip_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_dhz_ip_entry = self._create_hardware_entry(ip_frame)
            self.keyboard_ferrum_dhz_ip_entry.pack(side="right")
            self.keyboard_ferrum_dhz_ip_entry.insert(0, self.saved_keyboard_ferrum_dhz_ip)
            self.keyboard_ferrum_dhz_ip_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_dhz_ip_changed)
            self.keyboard_ferrum_dhz_ip_entry.bind("<FocusOut>", self._on_keyboard_ferrum_dhz_ip_changed)

            port_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_dhz_port_entry = self._create_hardware_entry(port_frame)
            self.keyboard_ferrum_dhz_port_entry.pack(side="right")
            self.keyboard_ferrum_dhz_port_entry.insert(0, self.saved_keyboard_ferrum_dhz_port)
            self.keyboard_ferrum_dhz_port_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_dhz_port_changed)
            self.keyboard_ferrum_dhz_port_entry.bind("<FocusOut>", self._on_keyboard_ferrum_dhz_port_changed)

            random_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            random_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(random_frame, text="Random Shift", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_dhz_random_entry = self._create_hardware_entry(random_frame)
            self.keyboard_ferrum_dhz_random_entry.pack(side="right")
            self.keyboard_ferrum_dhz_random_entry.insert(0, self.saved_keyboard_ferrum_dhz_random)
            self.keyboard_ferrum_dhz_random_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_dhz_random_changed)
            self.keyboard_ferrum_dhz_random_entry.bind("<FocusOut>", self._on_keyboard_ferrum_dhz_random_changed)
        elif resolved_keyboard_api == "Ferrum":
            port_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=3)
            ctk.CTkLabel(port_frame, text="COM Port (optional)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.keyboard_ferrum_device_path_entry = self._create_hardware_entry(port_frame)
            self.keyboard_ferrum_device_path_entry.pack(side="right")
            self.keyboard_ferrum_device_path_entry.insert(0, self.saved_keyboard_ferrum_device_path)
            self.keyboard_ferrum_device_path_entry.bind("<KeyRelease>", self._on_keyboard_ferrum_device_path_changed)
            self.keyboard_ferrum_device_path_entry.bind("<FocusOut>", self._on_keyboard_ferrum_device_path_changed)

        ctk.CTkLabel(
            self.keyboard_content_frame,
            text=message,
            font=("Roboto", 9),
            text_color=COLOR_TEXT_DIM,
            justify="left",
            wraplength=720,
            anchor="w",
        ).pack(fill="x", pady=(0, 8))

        btn_frame = ctk.CTkFrame(self.keyboard_content_frame, fg_color="transparent")
        btn_frame.pack(fill="x", pady=(0, 2))
        self._add_hardware_action_button(btn_frame, action_text, self._connect_keyboard_api).pack(side="left")
        self._apply_runtime_settings_lock()

    def _connect_keyboard_api(self):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("hardware")
            return
        if getattr(self, "_keyboard_api_connecting", False):
            self._set_status_indicator("Status: Keyboard API connecting...", COLOR_TEXT_DIM)
            return

        if not bool(getattr(config, "keyboard_api_enabled", False)):
            self._set_status_indicator("Status: Enable Keyboard API first", COLOR_WARNING)
            return

        selected_keyboard_api = self._normalize_keyboard_api_name(
            getattr(config, "keyboard_api", getattr(self, "saved_keyboard_api", "Follow Mouse API"))
        )
        mouse_api = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
        resolved_keyboard_api = mouse_api if selected_keyboard_api == "Follow Mouse API" else selected_keyboard_api

        if selected_keyboard_api == "Follow Mouse API":
            self._set_status_indicator(
                f"Status: Keyboard follows mouse connection ({resolved_keyboard_api})",
                COLOR_TEXT_DIM,
            )
            return

        if resolved_keyboard_api == "SendInput":
            self._set_status_indicator("Status: Keyboard SendInput ready", COLOR_TEXT)
            self._update_hardware_status_ui()
            return
        if resolved_keyboard_api == "Ferrum":
            config.keyboard_ferrum_mode = self.saved_keyboard_ferrum_mode
            if self.saved_keyboard_ferrum_mode == "NetAPI":
                if hasattr(self, "keyboard_ferrum_net_ip_entry") and self.keyboard_ferrum_net_ip_entry.winfo_exists():
                    self.saved_keyboard_ferrum_net_ip = self.keyboard_ferrum_net_ip_entry.get().strip()
                if hasattr(self, "keyboard_ferrum_net_port_entry") and self.keyboard_ferrum_net_port_entry.winfo_exists():
                    self.saved_keyboard_ferrum_net_port = self.keyboard_ferrum_net_port_entry.get().strip()
                if hasattr(self, "keyboard_ferrum_net_uuid_entry") and self.keyboard_ferrum_net_uuid_entry.winfo_exists():
                    self.saved_keyboard_ferrum_net_uuid = self.keyboard_ferrum_net_uuid_entry.get().strip()
                config.keyboard_ferrum_net_ip = self.saved_keyboard_ferrum_net_ip
                config.keyboard_ferrum_net_port = self.saved_keyboard_ferrum_net_port
                config.keyboard_ferrum_net_uuid = self.saved_keyboard_ferrum_net_uuid
            elif self.saved_keyboard_ferrum_mode == "DhzAPI":
                if hasattr(self, "keyboard_ferrum_dhz_ip_entry") and self.keyboard_ferrum_dhz_ip_entry.winfo_exists():
                    self.saved_keyboard_ferrum_dhz_ip = self.keyboard_ferrum_dhz_ip_entry.get().strip()
                if hasattr(self, "keyboard_ferrum_dhz_port_entry") and self.keyboard_ferrum_dhz_port_entry.winfo_exists():
                    self.saved_keyboard_ferrum_dhz_port = self.keyboard_ferrum_dhz_port_entry.get().strip()
                if hasattr(self, "keyboard_ferrum_dhz_random_entry") and self.keyboard_ferrum_dhz_random_entry.winfo_exists():
                    self.saved_keyboard_ferrum_dhz_random = self.keyboard_ferrum_dhz_random_entry.get().strip()
                config.keyboard_ferrum_dhz_ip = self.saved_keyboard_ferrum_dhz_ip
                config.keyboard_ferrum_dhz_port = self.saved_keyboard_ferrum_dhz_port
                try:
                    config.keyboard_ferrum_dhz_random = int(self.saved_keyboard_ferrum_dhz_random)
                except ValueError:
                    config.keyboard_ferrum_dhz_random = 0
            else:
                if hasattr(self, "keyboard_ferrum_device_path_entry") and self.keyboard_ferrum_device_path_entry.winfo_exists():
                    self.saved_keyboard_ferrum_device_path = self.keyboard_ferrum_device_path_entry.get().strip()
                config.keyboard_ferrum_device_path = self.saved_keyboard_ferrum_device_path

            if self.saved_keyboard_ferrum_mode != "KmAPI":
                self._set_status_indicator(
                    f"Status: Keyboard Ferrum {self.saved_keyboard_ferrum_mode} UI is available, but independent connect is not implemented yet.",
                    COLOR_WARNING,
                )
                self._update_hardware_status_ui()
                return
            config.keyboard_ferrum_connection_type = self.saved_keyboard_ferrum_connection_type

            self._keyboard_api_connecting = True
            self._set_status_indicator("Status: Keyboard Ferrum connecting", COLOR_TEXT_DIM)
            threading.Thread(target=self._connect_keyboard_api_worker, args=("Ferrum",), daemon=True).start()
            return

        self._set_status_indicator(
            f"Status: Keyboard API {resolved_keyboard_api} still uses the shared hardware session. Connect it from Mouse Connection.",
            COLOR_TEXT_DIM,
        )

    def _connect_keyboard_api_worker(self, mode):
        success, error = False, "unknown error"
        try:
            from src.utils import mouse as mouse_backend

            success, error = mouse_backend.connect_keyboard_backend(
                mode,
                ferrum_device_path=self.saved_keyboard_ferrum_device_path,
                ferrum_connection_type=self.saved_keyboard_ferrum_connection_type,
            )
        except Exception as e:
            success = False
            error = str(e)

        self.after(0, lambda: self._on_connect_keyboard_api_done(mode, success, error))

    def _on_connect_keyboard_api_done(self, mode, success, error):
        self._keyboard_api_connecting = False
        if success:
            self._set_status_indicator(f"Status: Keyboard {mode} connected", COLOR_TEXT)
        else:
            suffix = f": {error}" if error else ""
            self._set_status_indicator(f"Status: Keyboard {mode} connect failed{suffix}", COLOR_DANGER)
        self._update_hardware_status_ui()

    def _on_keyboard_ferrum_device_path_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_device_path_entry") and self.keyboard_ferrum_device_path_entry.winfo_exists():
            val = self.keyboard_ferrum_device_path_entry.get().strip()
            self.saved_keyboard_ferrum_device_path = val
            config.keyboard_ferrum_device_path = val

    def _on_keyboard_ferrum_mode_selected(self, val):
        mode = str(val).strip() or "KmAPI"
        if mode not in ("KmAPI", "NetAPI", "DhzAPI"):
            mode = "KmAPI"
        self.saved_keyboard_ferrum_mode = mode
        config.keyboard_ferrum_mode = mode
        self._update_keyboard_api_ui()

    def _on_keyboard_ferrum_net_ip_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_net_ip_entry") and self.keyboard_ferrum_net_ip_entry.winfo_exists():
            self.saved_keyboard_ferrum_net_ip = self.keyboard_ferrum_net_ip_entry.get().strip()
            config.keyboard_ferrum_net_ip = self.saved_keyboard_ferrum_net_ip

    def _on_keyboard_ferrum_net_port_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_net_port_entry") and self.keyboard_ferrum_net_port_entry.winfo_exists():
            self.saved_keyboard_ferrum_net_port = self.keyboard_ferrum_net_port_entry.get().strip()
            config.keyboard_ferrum_net_port = self.saved_keyboard_ferrum_net_port

    def _on_keyboard_ferrum_net_uuid_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_net_uuid_entry") and self.keyboard_ferrum_net_uuid_entry.winfo_exists():
            self.saved_keyboard_ferrum_net_uuid = self.keyboard_ferrum_net_uuid_entry.get().strip()
            config.keyboard_ferrum_net_uuid = self.saved_keyboard_ferrum_net_uuid

    def _on_keyboard_ferrum_dhz_ip_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_dhz_ip_entry") and self.keyboard_ferrum_dhz_ip_entry.winfo_exists():
            self.saved_keyboard_ferrum_dhz_ip = self.keyboard_ferrum_dhz_ip_entry.get().strip()
            config.keyboard_ferrum_dhz_ip = self.saved_keyboard_ferrum_dhz_ip

    def _on_keyboard_ferrum_dhz_port_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_dhz_port_entry") and self.keyboard_ferrum_dhz_port_entry.winfo_exists():
            self.saved_keyboard_ferrum_dhz_port = self.keyboard_ferrum_dhz_port_entry.get().strip()
            config.keyboard_ferrum_dhz_port = self.saved_keyboard_ferrum_dhz_port

    def _on_keyboard_ferrum_dhz_random_changed(self, event=None):
        if hasattr(self, "keyboard_ferrum_dhz_random_entry") and self.keyboard_ferrum_dhz_random_entry.winfo_exists():
            self.saved_keyboard_ferrum_dhz_random = self.keyboard_ferrum_dhz_random_entry.get().strip()
            try:
                config.keyboard_ferrum_dhz_random = int(self.saved_keyboard_ferrum_dhz_random)
            except ValueError:
                config.keyboard_ferrum_dhz_random = 0

    def _on_auto_connect_mouse_api_changed(self):
        if self._runtime_settings_locked():
            self._ignore_settings_events = True
            try:
                self.var_auto_connect_mouse_api.set(bool(getattr(config, "auto_connect_mouse_api", False)))
            except Exception:
                pass
            self._ignore_settings_events = False
            self._warn_runtime_settings_locked("hardware")
            return
        val = bool(self.var_auto_connect_mouse_api.get())
        self.saved_auto_connect_mouse_api = val
        config.auto_connect_mouse_api = val
        try:
            config.save_to_file()
        except Exception:
            pass

    def _on_serial_auto_switch_4m_changed(self):
        if self._runtime_settings_locked():
            self._ignore_settings_events = True
            try:
                self.var_serial_auto_switch_4m.set(bool(getattr(config, "serial_auto_switch_4m", False)))
            except Exception:
                pass
            self._ignore_settings_events = False
            self._warn_runtime_settings_locked("hardware")
            return
        val = bool(self.var_serial_auto_switch_4m.get())
        self.saved_serial_auto_switch_4m = val
        config.serial_auto_switch_4m = val
        try:
            config.save_to_file()
        except Exception:
            pass

    def _on_serial_mode_selected(self, val):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("hardware")
            return
        mode_norm = str(val).strip().lower()
        self.saved_serial_port_mode = "Manual" if mode_norm == "manual" else "Auto"
        config.serial_port_mode = self.saved_serial_port_mode
        self._update_mouse_api_ui()

    def _on_serial_port_changed(self, event=None):
        if hasattr(self, "serial_port_entry") and self.serial_port_entry.winfo_exists():
            val = self.serial_port_entry.get().strip()
            self.saved_serial_port = val
            config.serial_port = val

    def _on_arduino_port_changed(self, event=None):
        if hasattr(self, "arduino_port_entry") and self.arduino_port_entry.winfo_exists():
            val = self.arduino_port_entry.get().strip()
            self.saved_arduino_port = val
            config.arduino_port = val

    def _on_arduino_baud_changed(self, event=None):
        if hasattr(self, "arduino_baud_entry") and self.arduino_baud_entry.winfo_exists():
            val = self.arduino_baud_entry.get().strip()
            self.saved_arduino_baud = val
            try:
                config.arduino_baud = int(val)
            except ValueError:
                config.arduino_baud = 115200

    def _on_net_ip_changed(self, event=None):
        if hasattr(self, "net_ip_entry") and self.net_ip_entry.winfo_exists():
            val = self.net_ip_entry.get().strip()
            self.saved_net_ip = val
            config.net_ip = val

    def _on_net_port_changed(self, event=None):
        if hasattr(self, "net_port_entry") and self.net_port_entry.winfo_exists():
            val = self.net_port_entry.get().strip()
            self.saved_net_port = val
            config.net_port = val

    def _on_net_uuid_changed(self, event=None):
        if hasattr(self, "net_uuid_entry") and self.net_uuid_entry.winfo_exists():
            val = self.net_uuid_entry.get().strip()
            self.saved_net_uuid = val
            config.net_uuid = val
            config.net_mac = val

    def _on_kmboxa_vid_pid_changed(self, event=None):
        if hasattr(self, "kmboxa_vid_pid_entry") and self.kmboxa_vid_pid_entry.winfo_exists():
            val = self.kmboxa_vid_pid_entry.get().strip()
            self.saved_kmboxa_vid_pid = val
            config.kmboxa_vid_pid = val

    def _on_makv2_port_changed(self, event=None):
        if hasattr(self, "makv2_port_entry") and self.makv2_port_entry.winfo_exists():
            val = self.makv2_port_entry.get().strip()
            self.saved_makv2_port = val
            config.makv2_port = val

    def _on_makv2_baud_changed(self, event=None):
        if hasattr(self, "makv2_baud_entry") and self.makv2_baud_entry.winfo_exists():
            val = self.makv2_baud_entry.get().strip()
            self.saved_makv2_baud = val
            try:
                config.makv2_baud = int(val)
            except ValueError:
                pass

    def _on_makcu_controller_port_changed(self, event=None):
        if hasattr(self, "makcu_controller_port_entry") and self.makcu_controller_port_entry.winfo_exists():
            val = self.makcu_controller_port_entry.get().strip()
            self.saved_makcu_controller_port = val
            config.makcu_controller_port = val

    def _on_makcu_controller_baud_changed(self, event=None):
        if hasattr(self, "makcu_controller_baud_entry") and self.makcu_controller_baud_entry.winfo_exists():
            val = self.makcu_controller_baud_entry.get().strip()
            self.saved_makcu_controller_baud = val
            try:
                config.makcu_controller_baud = int(val)
            except ValueError:
                pass

    def _on_makxd_mak_port_changed(self, event=None):
        if hasattr(self, "makxd_mak_port_entry") and self.makxd_mak_port_entry.winfo_exists():
            val = self.makxd_mak_port_entry.get().strip()
            self.saved_makxd_mak_port = val
            config.makxd_mak_port = val

    def _on_makxd_mak_baud_changed(self, event=None):
        if hasattr(self, "makxd_mak_baud_entry") and self.makxd_mak_baud_entry.winfo_exists():
            val = self.makxd_mak_baud_entry.get().strip()
            self.saved_makxd_mak_baud = val
            try:
                config.makxd_mak_baud = int(val)
            except ValueError:
                pass

    def _on_dhz_ip_changed(self, event=None):
        if hasattr(self, "dhz_ip_entry") and self.dhz_ip_entry.winfo_exists():
            val = self.dhz_ip_entry.get().strip()
            self.saved_dhz_ip = val
            config.dhz_ip = val

    def _on_dhz_port_changed(self, event=None):
        if hasattr(self, "dhz_port_entry") and self.dhz_port_entry.winfo_exists():
            val = self.dhz_port_entry.get().strip()
            self.saved_dhz_port = val
            config.dhz_port = val

    def _on_dhz_random_changed(self, event=None):
        if hasattr(self, "dhz_random_entry") and self.dhz_random_entry.winfo_exists():
            val = self.dhz_random_entry.get().strip()
            self.saved_dhz_random = val
            try:
                config.dhz_random = int(val)
            except ValueError:
                pass

    def _on_ferrum_device_path_changed(self, event=None):
        if hasattr(self, "ferrum_device_path_entry") and self.ferrum_device_path_entry.winfo_exists():
            val = self.ferrum_device_path_entry.get().strip()
            self.saved_ferrum_device_path = val
            config.ferrum_device_path = val

    def _on_medius_mode_selected(self, val):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("hardware")
            return
        mode_norm = str(val).strip().lower()
        self.saved_medius_port_mode = "Manual" if mode_norm == "manual" else "Auto"
        config.medius_port_mode = self.saved_medius_port_mode
        self._update_mouse_api_ui()

    def _on_medius_port_changed(self, event=None):
        if hasattr(self, "medius_port_entry") and self.medius_port_entry.winfo_exists():
            val = self.medius_port_entry.get().strip()
            self.saved_medius_port = val
            config.medius_port = val

    def _refresh_medius_ports(self):
        try:
            from src.utils.mouse.MediusAPI import list_ports

            ports = list_ports()
        except Exception as e:
            self._set_status_indicator(f"Status: Medius ports failed: {e}", COLOR_DANGER)
            return
        if not ports:
            self._set_status_indicator("Status: No Medius ports found", COLOR_WARNING)
            return
        first = ports[0]
        path = str(first.get("path", "")).strip()
        if path:
            self.saved_medius_port = path
            config.medius_port = path
            if hasattr(self, "medius_port_entry") and self.medius_port_entry.winfo_exists():
                self.medius_port_entry.delete(0, "end")
                self.medius_port_entry.insert(0, path)
        names = ", ".join(str(item.get("path") or "?") for item in ports)
        self._set_status_indicator(f"Status: Medius ports: {names}", COLOR_TEXT)

    def _on_mak_api_port_changed(self, event=None):
        if hasattr(self, "mak_api_port_entry") and self.mak_api_port_entry.winfo_exists():
            val = self.mak_api_port_entry.get().strip()
            self.saved_mak_api_port = val
            config.mak_api_port = val

    def _on_mak_api_baud_changed(self, event=None):
        if hasattr(self, "mak_api_baud_entry") and self.mak_api_baud_entry.winfo_exists():
            val = self.mak_api_baud_entry.get().strip()
            self.saved_mak_api_baud = val
            try:
                config.mak_api_baud = int(val) if val else 0
            except ValueError:
                pass

    def _refresh_mak_api_ports(self):
        try:
            from src.utils.mouse.MakAPI import find_mak_ports

            ports = find_mak_ports()
        except Exception as e:
            self._set_status_indicator(f"Status: MAK API ports failed: {e}", COLOR_DANGER)
            return
        if not ports:
            self._set_status_indicator("Status: No MAK CH343/CH340 ports found", COLOR_WARNING)
            return
        path = str(ports[0]).strip()
        if path:
            self.saved_mak_api_port = path
            config.mak_api_port = path
            if hasattr(self, "mak_api_port_entry") and self.mak_api_port_entry.winfo_exists():
                self.mak_api_port_entry.delete(0, "end")
                self.mak_api_port_entry.insert(0, path)
        self._set_status_indicator(f"Status: MAK API ports: {', '.join(ports)}", COLOR_TEXT)

    def _on_ferrum_connection_type_selected(self, val):
        connection_type_norm = str(val).strip().lower()
        if connection_type_norm not in ("auto", "serial", "network", "usb_hid"):
            connection_type_norm = "auto"
        self.saved_ferrum_connection_type = connection_type_norm
        config.ferrum_connection_type = connection_type_norm

    def _on_ferrum_mode_selected(self, val):
        mode = str(val).strip() or "KmAPI"
        if mode not in ("KmAPI", "NetAPI", "DhzAPI"):
            mode = "KmAPI"
        self.saved_ferrum_mode = mode
        config.ferrum_mode = mode
        self._update_mouse_api_ui()

    def _on_ferrum_net_ip_changed(self, event=None):
        if hasattr(self, "ferrum_net_ip_entry") and self.ferrum_net_ip_entry.winfo_exists():
            self.saved_ferrum_net_ip = self.ferrum_net_ip_entry.get().strip()
            config.ferrum_net_ip = self.saved_ferrum_net_ip

    def _on_ferrum_net_port_changed(self, event=None):
        if hasattr(self, "ferrum_net_port_entry") and self.ferrum_net_port_entry.winfo_exists():
            self.saved_ferrum_net_port = self.ferrum_net_port_entry.get().strip()
            config.ferrum_net_port = self.saved_ferrum_net_port

    def _on_ferrum_net_uuid_changed(self, event=None):
        if hasattr(self, "ferrum_net_uuid_entry") and self.ferrum_net_uuid_entry.winfo_exists():
            self.saved_ferrum_net_uuid = self.ferrum_net_uuid_entry.get().strip()
            config.ferrum_net_uuid = self.saved_ferrum_net_uuid

    def _on_ferrum_dhz_ip_changed(self, event=None):
        if hasattr(self, "ferrum_dhz_ip_entry") and self.ferrum_dhz_ip_entry.winfo_exists():
            self.saved_ferrum_dhz_ip = self.ferrum_dhz_ip_entry.get().strip()
            config.ferrum_dhz_ip = self.saved_ferrum_dhz_ip

    def _on_ferrum_dhz_port_changed(self, event=None):
        if hasattr(self, "ferrum_dhz_port_entry") and self.ferrum_dhz_port_entry.winfo_exists():
            self.saved_ferrum_dhz_port = self.ferrum_dhz_port_entry.get().strip()
            config.ferrum_dhz_port = self.saved_ferrum_dhz_port

    def _on_ferrum_dhz_random_changed(self, event=None):
        if hasattr(self, "ferrum_dhz_random_entry") and self.ferrum_dhz_random_entry.winfo_exists():
            self.saved_ferrum_dhz_random = self.ferrum_dhz_random_entry.get().strip()
            try:
                config.ferrum_dhz_random = int(self.saved_ferrum_dhz_random)
            except ValueError:
                config.ferrum_dhz_random = 0

    def _test_mouse_move(self):
        try:
            from src.utils import mouse as mouse_backend

            if getattr(mouse_backend, "is_connected", False):
                mouse_backend.test_move()
                backend = mouse_backend.get_active_backend()
                self._set_status_indicator(f"Status: Test move sent via {backend}", COLOR_TEXT)
                return

            if getattr(self, "_mouse_api_connecting", False) or getattr(self, "_runtime_busy", False):
                self._set_status_indicator("Status: HW connecting...", COLOR_TEXT_DIM)
                return

            payload = self._connect_mouse_api(start_async=False)
            if not payload:
                self._set_status_indicator("Status: Mouse API not connected", COLOR_DANGER)
                return

            self._mouse_api_connecting = True
            self._set_status_indicator(f"Status: HW {payload.get('mode', 'Hardware')} connecting...", COLOR_TEXT_DIM)

            def _worker():
                ok, err = self._execute_mouse_api_connect(payload)
                if ok:
                    try:
                        mouse_backend.test_move()
                    except Exception as move_exc:
                        ok, err = False, str(move_exc)
                self.after(0, lambda: self._on_test_mouse_move_done(payload.get("mode", "Hardware"), ok, err))

            threading.Thread(target=_worker, daemon=True, name="TestMouseMove").start()
        except Exception as e:
            self._set_status_indicator(f"Status: Mouse API test error: {e}", COLOR_DANGER)

    def _on_test_mouse_move_done(self, mode, success, error):
        self._mouse_api_connecting = False
        if success:
            try:
                from src.utils import mouse as mouse_backend

                backend = mouse_backend.get_active_backend() or mode
            except Exception:
                backend = mode
            self._set_status_indicator(f"Status: Test move sent via {backend}", COLOR_TEXT)
        else:
            err_text = str(error or "connect failed").strip()
            self._set_status_indicator(f"Status: Hardware failed: {err_text}", COLOR_DANGER)
        self._update_hardware_status_ui()

    def _switch_serial_to_4m(self):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("hardware")
            return
        if getattr(self, "_mouse_api_connecting", False):
            self._set_status_indicator("Status: HW connecting...", COLOR_TEXT_DIM)
            return
        if getattr(self, "_serial_baud_switching", False):
            self._set_status_indicator("Status: Serial baud switching...", COLOR_TEXT_DIM)
            return

        self._serial_baud_switching = True
        self._set_status_indicator("Status: Switching Serial to 4M", COLOR_TEXT_DIM)
        threading.Thread(target=self._switch_serial_to_4m_worker, daemon=True).start()

    def _switch_serial_to_4m_worker(self):
        success = False
        error = ""
        try:
            from src.utils import mouse as mouse_backend

            success = bool(mouse_backend.switch_to_4m())
            if not success:
                error = str(mouse_backend.get_last_connect_error() or "").strip()
        except Exception as e:
            success = False
            error = str(e)

        self.after(0, lambda: self._on_switch_serial_to_4m_done(success, error))

    def _on_switch_serial_to_4m_done(self, success, error):
        self._serial_baud_switching = False
        if success:
            self._set_status_indicator("Status: Serial switched to 4M", COLOR_TEXT)
        else:
            suffix = f": {error}" if error else ""
            self._set_status_indicator(f"Status: Switch to 4M failed{suffix}", COLOR_DANGER)
        self._update_hardware_status_ui()

    def _connect_mouse_api(self, target_mode=None, start_async=True):
        if start_async and getattr(self, "_mouse_api_connecting", False):
            self._set_status_indicator("Status: HW connecting...", COLOR_TEXT_DIM)
            return
        if start_async and getattr(self, "_serial_baud_switching", False):
            self._set_status_indicator("Status: Serial baud switching...", COLOR_TEXT_DIM)
            return

        mode = target_mode or getattr(config, "mouse_api", "Medius")
        mode_norm = str(mode).strip().lower()
        if mode_norm == "net":
            mode = "Net"
        elif mode_norm in ("kmboxa", "kmboxa_api", "kmboxaapi", "kma", "kmboxa-api"):
            mode = "KmboxA"
        elif mode_norm == "dhz":
            mode = "DHZ"
        elif mode_norm in ("makxdmakapi", "makxd_makapi", "makxd-makapi", "makxd makapi", "makxd_mak", "makxd-mak"):
            mode = "MakxdMakAPI"
        elif mode_norm in ("makapi", "mak_api", "mak-api", "mak api"):
            mode = "MakAPI"
        elif mode_norm in ("makv2binary", "makv2_binary", "makv2-binary", "binary"):
            mode = "MakV2Binary"
        elif mode_norm in ("makv2", "mak_v2", "mak-v2"):
            mode = "MakV2"
        elif mode_norm in ("makcucontroller", "makcu_controller", "makcu-controller", "makcu controller"):
            mode = "MakcuController"
        elif mode_norm == "arduino":
            mode = "Arduino"
        elif mode_norm in ("sendinput", "win32", "win32api", "win32_sendinput", "win32-sendinput"):
            mode = "SendInput"
        elif mode_norm == "ferrum":
            mode = "Ferrum"
        elif mode_norm in ("medius", "k4tech", "k4"):
            mode = "Medius"
        else:
            mode = "Serial"
        payload = {"mode": mode}

        if mode == "Serial":
            selected_serial_mode = "Manual" if str(self.saved_serial_port_mode).strip().lower() == "manual" else "Auto"
            self.saved_serial_port_mode = selected_serial_mode
            if selected_serial_mode == "Manual":
                if hasattr(self, "serial_port_entry") and self.serial_port_entry.winfo_exists():
                    self.saved_serial_port = self.serial_port_entry.get().strip()
            config.serial_port_mode = selected_serial_mode
            config.serial_port = self.saved_serial_port
            payload.update(
                {
                    "serial_port_mode": selected_serial_mode,
                    "serial_port": self.saved_serial_port,
                }
            )

        elif mode == "Arduino":
            if hasattr(self, "arduino_port_entry") and self.arduino_port_entry.winfo_exists():
                self.saved_arduino_port = self.arduino_port_entry.get().strip()
            if hasattr(self, "arduino_baud_entry") and self.arduino_baud_entry.winfo_exists():
                self.saved_arduino_baud = self.arduino_baud_entry.get().strip()

            config.arduino_port = self.saved_arduino_port
            try:
                config.arduino_baud = int(self.saved_arduino_baud)
            except ValueError:
                config.arduino_baud = 115200
            payload.update(
                {
                    "arduino_port": self.saved_arduino_port,
                    "arduino_baud": config.arduino_baud,
                }
            )

        elif mode == "Net":
            if hasattr(self, "net_ip_entry") and self.net_ip_entry.winfo_exists():
                self.saved_net_ip = self.net_ip_entry.get().strip()
            if hasattr(self, "net_port_entry") and self.net_port_entry.winfo_exists():
                self.saved_net_port = self.net_port_entry.get().strip()
            if hasattr(self, "net_uuid_entry") and self.net_uuid_entry.winfo_exists():
                self.saved_net_uuid = self.net_uuid_entry.get().strip()

            config.net_ip = self.saved_net_ip
            config.net_port = self.saved_net_port
            config.net_uuid = self.saved_net_uuid
            config.net_mac = self.saved_net_uuid
            payload.update({
                "ip": self.saved_net_ip,
                "port": self.saved_net_port,
                "uuid": self.saved_net_uuid,
            })
        elif mode == "KmboxA":
            if hasattr(self, "kmboxa_vid_pid_entry") and self.kmboxa_vid_pid_entry.winfo_exists():
                self.saved_kmboxa_vid_pid = self.kmboxa_vid_pid_entry.get().strip()
            config.kmboxa_vid_pid = self.saved_kmboxa_vid_pid
            payload.update({
                "kmboxa_vid_pid": self.saved_kmboxa_vid_pid,
            })

        elif mode == "MakV2":
            if hasattr(self, "makv2_port_entry") and self.makv2_port_entry.winfo_exists():
                self.saved_makv2_port = self.makv2_port_entry.get().strip()
            if hasattr(self, "makv2_baud_entry") and self.makv2_baud_entry.winfo_exists():
                self.saved_makv2_baud = self.makv2_baud_entry.get().strip()

            config.makv2_port = self.saved_makv2_port
            try:
                config.makv2_baud = int(self.saved_makv2_baud)
            except ValueError:
                config.makv2_baud = 4000000
            payload.update({
                "makv2_port": self.saved_makv2_port,
                "makv2_baud": config.makv2_baud,
            })
        elif mode == "MakcuController":
            if hasattr(self, "makcu_controller_port_entry") and self.makcu_controller_port_entry.winfo_exists():
                self.saved_makcu_controller_port = self.makcu_controller_port_entry.get().strip()
            if hasattr(self, "makcu_controller_baud_entry") and self.makcu_controller_baud_entry.winfo_exists():
                self.saved_makcu_controller_baud = self.makcu_controller_baud_entry.get().strip()

            config.makcu_controller_port = self.saved_makcu_controller_port
            try:
                config.makcu_controller_baud = int(self.saved_makcu_controller_baud)
            except ValueError:
                config.makcu_controller_baud = 115200
            payload.update({
                "makcu_controller_port": self.saved_makcu_controller_port,
                "makcu_controller_baud": config.makcu_controller_baud,
            })
        elif mode == "MakxdMakAPI":
            if hasattr(self, "makxd_mak_port_entry") and self.makxd_mak_port_entry.winfo_exists():
                self.saved_makxd_mak_port = self.makxd_mak_port_entry.get().strip()
            if hasattr(self, "makxd_mak_baud_entry") and self.makxd_mak_baud_entry.winfo_exists():
                self.saved_makxd_mak_baud = self.makxd_mak_baud_entry.get().strip()

            config.makxd_mak_port = self.saved_makxd_mak_port
            try:
                config.makxd_mak_baud = int(self.saved_makxd_mak_baud)
            except ValueError:
                config.makxd_mak_baud = 115200
            payload.update({
                "makxd_mak_port": self.saved_makxd_mak_port,
                "makxd_mak_baud": config.makxd_mak_baud,
            })
        elif mode == "DHZ":
            if hasattr(self, "dhz_ip_entry") and self.dhz_ip_entry.winfo_exists():
                self.saved_dhz_ip = self.dhz_ip_entry.get().strip()
            if hasattr(self, "dhz_port_entry") and self.dhz_port_entry.winfo_exists():
                self.saved_dhz_port = self.dhz_port_entry.get().strip()
            if hasattr(self, "dhz_random_entry") and self.dhz_random_entry.winfo_exists():
                self.saved_dhz_random = self.dhz_random_entry.get().strip()

            config.dhz_ip = self.saved_dhz_ip
            config.dhz_port = self.saved_dhz_port
            try:
                config.dhz_random = int(self.saved_dhz_random)
            except ValueError:
                config.dhz_random = 0
            payload.update({
                "dhz_ip": self.saved_dhz_ip,
                "dhz_port": self.saved_dhz_port,
                "dhz_random": config.dhz_random,
            })
        elif mode == "Ferrum":
            payload["ferrum_mode"] = self.saved_ferrum_mode
            config.ferrum_mode = self.saved_ferrum_mode
            if self.saved_ferrum_mode == "NetAPI":
                if hasattr(self, "ferrum_net_ip_entry") and self.ferrum_net_ip_entry.winfo_exists():
                    self.saved_ferrum_net_ip = self.ferrum_net_ip_entry.get().strip()
                if hasattr(self, "ferrum_net_port_entry") and self.ferrum_net_port_entry.winfo_exists():
                    self.saved_ferrum_net_port = self.ferrum_net_port_entry.get().strip()
                if hasattr(self, "ferrum_net_uuid_entry") and self.ferrum_net_uuid_entry.winfo_exists():
                    self.saved_ferrum_net_uuid = self.ferrum_net_uuid_entry.get().strip()
                config.ferrum_net_ip = self.saved_ferrum_net_ip
                config.ferrum_net_port = self.saved_ferrum_net_port
                config.ferrum_net_uuid = self.saved_ferrum_net_uuid
                payload.update({
                    "ferrum_net_ip": self.saved_ferrum_net_ip,
                    "ferrum_net_port": self.saved_ferrum_net_port,
                    "ferrum_net_uuid": self.saved_ferrum_net_uuid,
                })
            elif self.saved_ferrum_mode == "DhzAPI":
                if hasattr(self, "ferrum_dhz_ip_entry") and self.ferrum_dhz_ip_entry.winfo_exists():
                    self.saved_ferrum_dhz_ip = self.ferrum_dhz_ip_entry.get().strip()
                if hasattr(self, "ferrum_dhz_port_entry") and self.ferrum_dhz_port_entry.winfo_exists():
                    self.saved_ferrum_dhz_port = self.ferrum_dhz_port_entry.get().strip()
                if hasattr(self, "ferrum_dhz_random_entry") and self.ferrum_dhz_random_entry.winfo_exists():
                    self.saved_ferrum_dhz_random = self.ferrum_dhz_random_entry.get().strip()
                config.ferrum_dhz_ip = self.saved_ferrum_dhz_ip
                config.ferrum_dhz_port = self.saved_ferrum_dhz_port
                try:
                    config.ferrum_dhz_random = int(self.saved_ferrum_dhz_random)
                except ValueError:
                    config.ferrum_dhz_random = 0
                payload.update({
                    "ferrum_dhz_ip": self.saved_ferrum_dhz_ip,
                    "ferrum_dhz_port": self.saved_ferrum_dhz_port,
                    "ferrum_dhz_random": config.ferrum_dhz_random,
                })
            else:
                if hasattr(self, "ferrum_device_path_entry") and self.ferrum_device_path_entry.winfo_exists():
                    self.saved_ferrum_device_path = self.ferrum_device_path_entry.get().strip()
                config.ferrum_device_path = self.saved_ferrum_device_path
                payload.update({
                    "ferrum_device_path": self.saved_ferrum_device_path,
                    "ferrum_connection_type": "serial",
                })
        elif False and mode == "Ferrum":
            if hasattr(self, "ferrum_device_path_entry") and self.ferrum_device_path_entry.winfo_exists():
                self.saved_ferrum_device_path = self.ferrum_device_path_entry.get().strip()

            config.ferrum_device_path = self.saved_ferrum_device_path
            payload.update({
                "ferrum_device_path": self.saved_ferrum_device_path,
                "ferrum_connection_type": "serial",  # Ferrum 只支持串口
            })
        elif mode == "SendInput":
            pass
        elif mode == "Medius":
            selected_medius_mode = "Manual" if str(self.saved_medius_port_mode).strip().lower() == "manual" else "Auto"
            self.saved_medius_port_mode = selected_medius_mode
            if selected_medius_mode == "Manual":
                if hasattr(self, "medius_port_entry") and self.medius_port_entry.winfo_exists():
                    self.saved_medius_port = self.medius_port_entry.get().strip()
            config.medius_port_mode = selected_medius_mode
            config.medius_port = self.saved_medius_port
            payload.update({
                "medius_port_mode": selected_medius_mode,
                "medius_port": self.saved_medius_port,
            })
        elif mode == "MakAPI":
            if hasattr(self, "mak_api_port_entry") and self.mak_api_port_entry.winfo_exists():
                self.saved_mak_api_port = self.mak_api_port_entry.get().strip()
            if hasattr(self, "mak_api_baud_entry") and self.mak_api_baud_entry.winfo_exists():
                self.saved_mak_api_baud = self.mak_api_baud_entry.get().strip()
            config.mak_api_port = self.saved_mak_api_port
            try:
                config.mak_api_baud = int(self.saved_mak_api_baud) if str(self.saved_mak_api_baud).strip() else 0
            except ValueError:
                config.mak_api_baud = 0
            payload.update({
                "mak_api_port": self.saved_mak_api_port,
                "mak_api_baud": config.mak_api_baud,
            })

        if not start_async:
            return payload

        self._mouse_api_connecting = True
        self._mouse_api_connect_job_id += 1
        job_id = self._mouse_api_connect_job_id
        self._set_status_indicator(f"Status: HW {mode} connecting", COLOR_TEXT_DIM)

        threading.Thread(
            target=self._connect_mouse_api_worker,
            args=(job_id, payload),
            daemon=True,
        ).start()
        self.after(
            self._mouse_api_connect_timeout_ms,
            lambda: self._check_mouse_api_connect_timeout(job_id, mode),
        )

    def _connect_mouse_api_worker(self, job_id, payload):
        mode = payload.get("mode", "Serial")
        success, error = self._execute_mouse_api_connect(payload)
        self.after(0, lambda: self._on_mouse_api_connect_done(job_id, mode, payload, success, error))

    def _execute_mouse_api_connect(self, payload):
        mode = payload.get("mode", "Serial")
        success, error = False, "unknown error"
        try:
            from src.utils.mouse import connect_ferrum_mode, switch_backend

            if mode == "Net":
                success, error = switch_backend(
                    "Net",
                    ip=payload.get("ip", ""),
                    port=payload.get("port", ""),
                    uuid=payload.get("uuid", ""),
                )
            elif mode == "KmboxA":
                success, error = switch_backend(
                    "KmboxA",
                    kmboxa_vid_pid=payload.get("kmboxa_vid_pid", ""),
                )
            elif mode == "Arduino":
                success, error = switch_backend(
                    "Arduino",
                    arduino_port=payload.get("arduino_port", ""),
                    arduino_baud=payload.get("arduino_baud", 115200),
                )
            elif mode == "SendInput":
                success, error = switch_backend("SendInput")
            elif mode == "MakV2":
                success, error = switch_backend(
                    "MakV2",
                    makv2_port=payload.get("makv2_port", ""),
                    makv2_baud=payload.get("makv2_baud", 4000000),
                )
            elif mode == "MakV2Binary":
                success, error = switch_backend("MakV2Binary")
            elif mode == "MakcuController":
                success, error = switch_backend(
                    "MakcuController",
                    makcu_controller_port=payload.get("makcu_controller_port", ""),
                    makcu_controller_baud=payload.get("makcu_controller_baud", 115200),
                )
            elif mode == "MakxdMakAPI":
                success, error = switch_backend(
                    "MakxdMakAPI",
                    makxd_mak_port=payload.get("makxd_mak_port", ""),
                    makxd_mak_baud=payload.get("makxd_mak_baud", 115200),
                )
            elif mode == "DHZ":
                success, error = switch_backend(
                    "DHZ",
                    dhz_ip=payload.get("dhz_ip", ""),
                    dhz_port=payload.get("dhz_port", ""),
                    dhz_random=payload.get("dhz_random", 0),
                )
            elif mode == "Ferrum":
                success, error = connect_ferrum_mode(
                    payload.get("ferrum_mode", "KmAPI"),
                    ferrum_device_path=payload.get("ferrum_device_path", ""),
                    ferrum_connection_type=payload.get("ferrum_connection_type", "serial"),
                    ferrum_net_ip=payload.get("ferrum_net_ip", ""),
                    ferrum_net_port=payload.get("ferrum_net_port", ""),
                    ferrum_net_uuid=payload.get("ferrum_net_uuid", ""),
                    ferrum_dhz_ip=payload.get("ferrum_dhz_ip", ""),
                    ferrum_dhz_port=payload.get("ferrum_dhz_port", ""),
                    ferrum_dhz_random=payload.get("ferrum_dhz_random", 0),
                )
            elif mode == "Medius":
                success, error = switch_backend(
                    "Medius",
                    medius_port_mode=payload.get("medius_port_mode", "Auto"),
                    medius_port=payload.get("medius_port", ""),
                )
            elif mode == "MakAPI":
                success, error = switch_backend(
                    "MakAPI",
                    mak_api_port=payload.get("mak_api_port", ""),
                    mak_api_baud=payload.get("mak_api_baud", 0),
                )
            else:
                success, error = switch_backend(
                    "Serial",
                    serial_port_mode=payload.get("serial_port_mode", "Auto"),
                    serial_port=payload.get("serial_port", ""),
                )
        except Exception as e:
            success, error = False, str(e)
        return success, error

    def _on_mouse_api_connect_done(self, job_id, mode, payload, success, error):
        # Ignore stale callback results.
        if job_id != getattr(self, "_mouse_api_connect_job_id", 0):
            return

        self._mouse_api_connecting = False
        if success:
            if mode == "Net":
                self._set_status_indicator("Status: Mouse API connected (Net)", COLOR_TEXT)
            elif mode == "KmboxA":
                self._set_status_indicator("Status: Mouse API connected (KmboxA)", COLOR_TEXT)
            elif mode == "Arduino":
                self._set_status_indicator("Status: Mouse API connected (Arduino)", COLOR_TEXT)
            elif mode == "SendInput":
                self._set_status_indicator("Status: Mouse API connected (SendInput)", COLOR_TEXT)
            elif mode == "MakV2":
                self._set_status_indicator("Status: Mouse API connected (MakV2)", COLOR_TEXT)
            elif mode == "MakcuController":
                self._set_status_indicator("Status: Mouse API connected (MakcuController)", COLOR_TEXT)
            elif mode == "MakxdMakAPI":
                self._set_status_indicator("Status: Mouse API connected (MakxdMakAPI)", COLOR_TEXT)
            elif mode == "DHZ":
                self._set_status_indicator("Status: Mouse API connected (DHZ)", COLOR_TEXT)
            elif mode == "Ferrum":
                ferrum_mode = str(payload.get("ferrum_mode", "KmAPI"))
                self._set_status_indicator(f"Status: Mouse API connected (Ferrum {ferrum_mode})", COLOR_TEXT)
            elif mode == "Medius":
                self._set_status_indicator("Status: Mouse API connected (Medius)", COLOR_TEXT)
            elif mode == "MakAPI":
                self._set_status_indicator("Status: Mouse API connected (MAK API)", COLOR_TEXT)
            else:
                self._set_status_indicator("Status: Mouse API connected (Serial)", COLOR_TEXT)
            return

        self._set_status_indicator(f"Status: Mouse API error: {error}", COLOR_DANGER)

    def _check_mouse_api_connect_timeout(self, job_id, mode):
        if not getattr(self, "_mouse_api_connecting", False):
            return
        if job_id != getattr(self, "_mouse_api_connect_job_id", 0):
            return

        # Invalidate current job, ignore late callback from blocked worker.
        self._mouse_api_connect_job_id += 1
        self._mouse_api_connecting = False
        self._set_status_indicator(f"Status: Mouse API timeout ({mode})", COLOR_DANGER)

    def _update_capture_ui(self):
        """根據選擇的採集方法更新 UI"""
        if not hasattr(self, "capture_content_frame"):
            return
        try:
            if not self.capture_content_frame.winfo_exists():
                return
        except Exception:
            return
        prev_ignore = getattr(self, "_ignore_settings_events", False)
        self._ignore_settings_events = True
        # 淇濆瓨鐣跺墠 UDP 杓稿叆妗嗙殑鍊硷紙濡傛灉瀛樺湪锛?
        if hasattr(self, 'udp_ip_entry') and self.udp_ip_entry.winfo_exists():
            self.saved_udp_ip = self.udp_ip_entry.get()
        if hasattr(self, 'udp_port_entry') and self.udp_port_entry.winfo_exists():
            self.saved_udp_port = self.udp_port_entry.get()
        if hasattr(self, 'teleport_host_entry') and self.teleport_host_entry.winfo_exists():
            self.saved_teleport_host = self.teleport_host_entry.get()
        if hasattr(self, 'teleport_port_entry') and self.teleport_port_entry.winfo_exists():
            self.saved_teleport_port = self.teleport_port_entry.get()
        if hasattr(self, 'teleport_stream_option') and self.teleport_stream_option.winfo_exists():
            selected_display = self.teleport_stream_option.get()
            selected_key = self._teleport_stream_display_to_key.get(str(selected_display), "")
            self.saved_teleport_stream_key = str(selected_key)
        
        # 淇濆瓨鐣跺墠 NDI 閬告搰鐨勬簮锛堝鏋滃瓨鍦級
        if hasattr(self, 'source_option') and self.source_option.winfo_exists():
            current_selection = self.source_option.get()
            if current_selection not in ["(Scanning...)", "(no sources)"]:
                self.saved_ndi_source = current_selection
        
        # 娓呴櫎鑸婄殑 UI 鍏冪礌
        for widget in self.capture_content_frame.winfo_children():
            widget.destroy()
        
        # Add FPS Limit control at the top (applies to all capture methods)
        self._add_subtitle_in_frame(self.capture_content_frame, "PROCESSING FPS LIMIT")
        
        fps_limit_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
        fps_limit_frame.pack(fill="x", pady=5)
        ctk.CTkLabel(fps_limit_frame, text="Target FPS", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        self.fps_limit_entry = ctk.CTkEntry(fps_limit_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=150)
        self.fps_limit_entry.pack(side="right")
        target_fps = str(getattr(config, "target_fps", 144))
        self.fps_limit_entry.insert(0, target_fps)
        self.fps_limit_entry.bind("<KeyRelease>", self._on_fps_limit_changed)
        self.fps_limit_entry.bind("<FocusOut>", self._on_fps_limit_changed)
        
        self._add_spacer_in_frame(self.capture_content_frame)
            
        method = self.capture_method_var.get()
        # Map UI display name to internal mode for processing
        if method == "Capture Card (OpenCV)":
            method = "CaptureCard"
        elif method == "Capture Card (GStreamer)":
            method = "CaptureCardGStreamer"
        
        if method == "NDI":
            # NDI Controls
            self._add_subtitle_in_frame(self.capture_content_frame, "NDI SOURCE")
            self.source_option = self._add_option_menu(["(Scanning...)"], self._on_source_selected, parent=self.capture_content_frame)
            self.source_option.pack(fill="x", pady=5)
            
            # 濡傛灉鏈変繚瀛樼殑 NDI 婧愶紝鍢楄│鎭㈠京
            if self.saved_ndi_source:
                # 绋嶅緦鍦?_apply_sources_to_ui 涓渻鏇存柊婧愬垪琛ㄤ甫鎭㈠京閬告搰
                pass
            
            btn_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=10)
            self._add_text_button(btn_frame, "REFRESH", self._refresh_sources).pack(side="left")
            
            # NDI FOV 瑁佸垏瑷畾
            self._add_spacer_in_frame(self.capture_content_frame)
            self._add_subtitle_in_frame(self.capture_content_frame, "CENTER CROP (FOV)")
            
            # Enable FOV Crop Checkbox
            if not hasattr(self, 'var_ndi_fov_enabled'):
                self.var_ndi_fov_enabled = tk.BooleanVar(value=getattr(config, "ndi_fov_enabled", False))
            
            fov_enable_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_enable_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(fov_enable_frame, text="Enable Center Crop", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            ndi_fov_switch = ctk.CTkSwitch(
                fov_enable_frame,
                text="",
                variable=self.var_ndi_fov_enabled,
                command=self._on_ndi_fov_enabled_changed,
                fg_color=COLOR_SURFACE,
                progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT,
                button_hover_color=COLOR_ACCENT_HOVER,
                width=50,
                height=20
            )
            ndi_fov_switch.pack(side="right")
            
            # FOV Slider (姝ｆ柟褰㈣鍒囷紝鍙渶瑕佷竴鍊嬪€?
            fov_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_frame.pack(fill="x", pady=2)
            fov_header = ctk.CTkFrame(fov_frame, fg_color="transparent")
            fov_header.pack(fill="x")
            ctk.CTkLabel(fov_header, text="FOV (half-size, square crop)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.ndi_fov_entry = ctk.CTkEntry(
                fov_header, width=80, height=25, fg_color=COLOR_SURFACE,
                border_width=1, border_color=COLOR_BORDER,
                text_color=COLOR_TEXT, font=FONT_MAIN, justify="center"
            )
            init_fov = int(getattr(config, "ndi_fov", 320))
            self.ndi_fov_entry.insert(0, str(init_fov))
            self.ndi_fov_entry.pack(side="right")
            
            self.ndi_fov_slider = ctk.CTkSlider(
                fov_frame, from_=16, to=1920, number_of_steps=100,
                fg_color=COLOR_SURFACE, progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
                height=10,
                command=self._on_ndi_fov_slider_changed
            )
            self.ndi_fov_slider.set(init_fov)
            self.ndi_fov_slider.pack(fill="x", pady=(2, 5))
            self.ndi_fov_entry.bind("<Return>", self._on_ndi_fov_entry_changed)
            self.ndi_fov_entry.bind("<FocusOut>", self._on_ndi_fov_entry_changed)
            
            # 瑁佸垏绡勫湇璩囪▕
            total_size = init_fov * 2
            self.ndi_fov_info_label = ctk.CTkLabel(
                self.capture_content_frame,
                text=f"Crop area: {total_size} x {total_size} px (square, centered on frame)",
                font=("Roboto", 9), text_color=COLOR_TEXT_DIM
            )
            self.ndi_fov_info_label.pack(anchor="w", pady=(0, 5))
            
        elif method == "UDP":
            # UDP Controls
            self._add_subtitle_in_frame(self.capture_content_frame, "UDP SETTINGS")
            
            # IP Input - 浣跨敤淇濆瓨鐨勫€?
            ip_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            ip_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(ip_frame, text="IP Address", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            ip_controls = ctk.CTkFrame(ip_frame, fg_color="transparent")
            ip_controls.pack(side="right")
            self.udp_auto_ip_btn = self._add_hardware_action_button(
                ip_controls,
                "AUTO IP",
                self._auto_fill_udp_ip,
            )
            self.udp_auto_ip_btn.configure(width=72, height=28)
            self.udp_auto_ip_btn._allow_during_runtime = True
            self.udp_auto_ip_btn.pack(side="right", padx=(6, 0))
            self.udp_ip_entry = ctk.CTkEntry(ip_controls, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=150)
            self.udp_ip_entry.pack(side="right")
            self.udp_ip_entry.insert(0, self.saved_udp_ip)
            # 缍佸畾浜嬩欢浠ュ鏅備繚瀛?
            self.udp_ip_entry.bind("<KeyRelease>", self._on_udp_ip_changed)
            self.udp_ip_entry.bind("<FocusOut>", self._on_udp_ip_changed)
            
            # Port Input - 浣跨敤淇濆瓨鐨勫€?
            port_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.udp_port_entry = ctk.CTkEntry(port_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=150)
            self.udp_port_entry.pack(side="right")
            self.udp_port_entry.insert(0, self.saved_udp_port)
            # 缍佸畾浜嬩欢浠ュ鏅備繚瀛?
            self.udp_port_entry.bind("<KeyRelease>", self._on_udp_port_changed)
            self.udp_port_entry.bind("<FocusOut>", self._on_udp_port_changed)
            
            # UDP FOV 瑁佸垏瑷畾
            self._add_spacer_in_frame(self.capture_content_frame)
            self._add_subtitle_in_frame(self.capture_content_frame, "CENTER CROP (FOV)")
            
            # Enable FOV Crop Checkbox
            if not hasattr(self, 'var_udp_fov_enabled'):
                self.var_udp_fov_enabled = tk.BooleanVar(value=getattr(config, "udp_fov_enabled", False))
            
            fov_enable_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_enable_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(fov_enable_frame, text="Enable Center Crop", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            udp_fov_switch = ctk.CTkSwitch(
                fov_enable_frame,
                text="",
                variable=self.var_udp_fov_enabled,
                command=self._on_udp_fov_enabled_changed,
                fg_color=COLOR_SURFACE,
                progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT,
                button_hover_color=COLOR_ACCENT_HOVER,
                width=50,
                height=20
            )
            udp_fov_switch.pack(side="right")
            
            # FOV Slider (姝ｆ柟褰㈣鍒囷紝鍙渶瑕佷竴鍊嬪€?
            fov_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_frame.pack(fill="x", pady=2)
            fov_header = ctk.CTkFrame(fov_frame, fg_color="transparent")
            fov_header.pack(fill="x")
            ctk.CTkLabel(fov_header, text="FOV (half-size, square crop)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.udp_fov_entry = ctk.CTkEntry(
                fov_header, width=80, height=25, fg_color=COLOR_SURFACE,
                border_width=1, border_color=COLOR_BORDER,
                text_color=COLOR_TEXT, font=FONT_MAIN, justify="center"
            )
            init_fov = int(getattr(config, "udp_fov", 320))
            self.udp_fov_entry.insert(0, str(init_fov))
            self.udp_fov_entry.pack(side="right")
            
            self.udp_fov_slider = ctk.CTkSlider(
                fov_frame, from_=16, to=1920, number_of_steps=100,
                fg_color=COLOR_SURFACE, progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
                height=10,
                command=self._on_udp_fov_slider_changed
            )
            self.udp_fov_slider.set(init_fov)
            self.udp_fov_slider.pack(fill="x", pady=(2, 5))
            self.udp_fov_entry.bind("<Return>", self._on_udp_fov_entry_changed)
            self.udp_fov_entry.bind("<FocusOut>", self._on_udp_fov_entry_changed)
            
            # 瑁佸垏绡勫湇璩囪▕
            total_size = init_fov * 2
            self.udp_fov_info_label = ctk.CTkLabel(
                self.capture_content_frame,
                text=f"Crop area: {total_size} x {total_size} px (square, centered on frame)",
                font=("Roboto", 9), text_color=COLOR_TEXT_DIM
            )
            self.udp_fov_info_label.pack(anchor="w", pady=(0, 5))

        elif method == "Teleport":
            # Teleport Controls
            self._add_subtitle_in_frame(self.capture_content_frame, "OBS TELEPORT")
            ctk.CTkLabel(
                self.capture_content_frame,
                text="Use discovered stream or provide manual Host/Port.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
            ).pack(anchor="w", pady=(0, 8))

            if hasattr(self.capture, "ensure_teleport_discovery_running"):
                self.capture.ensure_teleport_discovery_running()

            self.teleport_stream_option = self._add_option_row_in_frame(
                self.capture_content_frame,
                "Discovered Stream",
                ["Manual Endpoint"],
                self._on_teleport_stream_selected,
            )
            self._refresh_teleport_streams(show_status=False)

            host_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            host_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(host_frame, text="Host", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.teleport_host_entry = ctk.CTkEntry(
                host_frame,
                fg_color=COLOR_SURFACE,
                border_width=0,
                text_color=COLOR_TEXT,
                width=180,
            )
            self.teleport_host_entry.pack(side="right")
            self.teleport_host_entry.insert(0, self.saved_teleport_host)
            self.teleport_host_entry.bind("<KeyRelease>", self._on_teleport_host_changed)
            self.teleport_host_entry.bind("<FocusOut>", self._on_teleport_host_changed)

            port_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            port_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(port_frame, text="Port", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.teleport_port_entry = ctk.CTkEntry(
                port_frame,
                fg_color=COLOR_SURFACE,
                border_width=0,
                text_color=COLOR_TEXT,
                width=180,
            )
            self.teleport_port_entry.pack(side="right")
            self.teleport_port_entry.insert(0, self.saved_teleport_port)
            self.teleport_port_entry.bind("<KeyRelease>", self._on_teleport_port_changed)
            self.teleport_port_entry.bind("<FocusOut>", self._on_teleport_port_changed)

            btn_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            btn_frame.pack(fill="x", pady=10)
            self._add_text_button(btn_frame, "REFRESH", self._refresh_teleport_streams).pack(side="left")
            
        elif method in ["CaptureCard", "CaptureCardGStreamer"]:
            # CaptureCard Controls (shared UI for both OpenCV and GStreamer)
            self._add_subtitle_in_frame(self.capture_content_frame, "CAPTURE CARD SETTINGS")

            if self._runtime_settings_locked():
                capture_devices = list(getattr(self, "_cached_capture_card_devices", []) or [])
                if not capture_devices:
                    idx = int(getattr(config, "capture_device_index", 0))
                    name = str(getattr(config, "capture_device_name", "")).strip()
                    label = name or f"Device {idx}"
                    capture_devices = [{"label": label, "index": idx, "name": name}]
                    self._capture_card_display_to_index = {label: idx}
                    self._capture_card_display_to_name = {label: name}
            else:
                capture_devices = self._scan_capture_card_devices()
                self._cached_capture_card_devices = list(capture_devices)

            if method == "CaptureCard":
                backend_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
                backend_frame.pack(fill="x", pady=5)
                ctk.CTkLabel(backend_frame, text="OpenCV Backend", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
                self.capture_opencv_backend_option = self._add_option_menu(
                    ["DirectShow", "UVC"],
                    self._on_capture_opencv_backend_selected,
                    parent=backend_frame,
                )
                self.capture_opencv_backend_option.pack(side="right")
                current_backend = str(getattr(config, "capture_opencv_backend", "dshow")).strip().lower()
                self.capture_opencv_backend_option.set("UVC" if current_backend in ("uvc", "msmf") else "DirectShow")
                ctk.CTkLabel(
                    self.capture_content_frame,
                    text="DirectShow = CAP_DSHOW. UVC = Windows Media Foundation (CAP_MSMF), typical for USB Video Class cards.",
                    font=("Roboto", 9),
                    text_color=COLOR_TEXT_DIM,
                    anchor="w",
                    justify="left",
                    wraplength=720,
                ).pack(fill="x", pady=(0, 6))

            # Device Selection
            device_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            device_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(device_frame, text="Capture Device", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            device_actions = ctk.CTkFrame(device_frame, fg_color="transparent")
            device_actions.pack(side="right")
            device_values = [item["label"] for item in capture_devices] if capture_devices else ["No devices detected"]
            self.capture_card_device_option = self._add_option_menu(
                device_values,
                self._on_capture_card_device_selected,
                parent=device_actions,
            )
            self.capture_card_device_option.pack(side="left")
            self._add_text_button(
                device_actions,
                "REFRESH",
                self._refresh_capture_card_devices,
            ).pack(side="left", padx=(8, 0))
            selected_device_label = self._get_capture_card_selected_label(capture_devices)
            self.capture_card_device_option.set(selected_device_label)

            probe_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            probe_frame.pack(fill="x", pady=(0, 5))
            self._add_text_button(
                probe_frame,
                "PROBE",
                self._probe_capture_card_device,
            ).pack(side="right")
            self.capture_card_probe_info_label = ctk.CTkLabel(
                probe_frame,
                text="Probe selected device to list resolution / FPS / format.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
                anchor="w",
                justify="left",
            )
            self.capture_card_probe_info_label.pack(side="left")

            self.capture_card_probe_result_label = ctk.CTkLabel(
                self.capture_content_frame,
                text="Supported formats to probe: MJPG, NV12, YUY2, YUYV, BGR24",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
                anchor="w",
                justify="left",
                wraplength=760,
            )
            self.capture_card_probe_result_label.pack(fill="x", pady=(0, 6))

            self.capture_card_probe_list = ctk.CTkScrollableFrame(
                self.capture_content_frame,
                fg_color=COLOR_SURFACE,
                corner_radius=8,
                border_width=1,
                border_color=COLOR_BORDER,
                height=150,
            )
            self.capture_card_probe_list.pack(fill="x", pady=(0, 8))
            self._render_capture_card_probe_rows([])
            
            # Resolution
            res_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            res_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(res_frame, text="Resolution (WxH)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            res_input_frame = ctk.CTkFrame(res_frame, fg_color="transparent")
            res_input_frame.pack(side="right")
            self.capture_card_width_entry = ctk.CTkEntry(res_input_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=70)
            self.capture_card_width_entry.pack(side="left", padx=2)
            ctk.CTkLabel(res_input_frame, text="x", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left", padx=5)
            self.capture_card_height_entry = ctk.CTkEntry(res_input_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=70)
            self.capture_card_height_entry.pack(side="left", padx=2)
            width = str(getattr(config, "capture_width", 1920))
            height = str(getattr(config, "capture_height", 1080))
            self.capture_card_width_entry.insert(0, width)
            self.capture_card_height_entry.insert(0, height)
            self.capture_card_width_entry.bind("<KeyRelease>", self._on_capture_card_resolution_changed)
            self.capture_card_width_entry.bind("<FocusOut>", self._on_capture_card_resolution_changed)
            self.capture_card_height_entry.bind("<KeyRelease>", self._on_capture_card_resolution_changed)
            self.capture_card_height_entry.bind("<FocusOut>", self._on_capture_card_resolution_changed)
            
            format_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            format_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(format_frame, text="Format", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            format_values = ["MJPG", "NV12", "YUY2", "YUYV", "BGR24"]
            self.capture_card_format_option = self._add_option_menu(
                format_values,
                self._on_capture_card_format_selected,
                parent=format_frame,
            )
            self.capture_card_format_option.pack(side="right")
            current_format = str((getattr(config, "capture_fourcc_preference", ["MJPG"]) or ["MJPG"])[0]).upper()
            if current_format == "BGR3":
                current_format = "BGR24"
            if current_format not in format_values:
                current_format = "MJPG"
            self.capture_card_format_option.set(current_format)
            
            self._add_spacer_in_frame(self.capture_content_frame)
            self._add_subtitle_in_frame(self.capture_content_frame, "CAPTURE REGION")
            
            # Capture Range X
            range_x_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            range_x_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(range_x_frame, text="Range X (min: 128)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.capture_card_range_x_entry = ctk.CTkEntry(range_x_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=150)
            self.capture_card_range_x_entry.pack(side="right")
            range_x = str(getattr(config, "capture_range_x", 128))
            self.capture_card_range_x_entry.insert(0, range_x)
            self.capture_card_range_x_entry.bind("<KeyRelease>", self._on_capture_card_range_keyrelease)
            self.capture_card_range_x_entry.bind("<FocusOut>", self._on_capture_card_range_focusout)
            
            # Capture Range Y
            range_y_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            range_y_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(range_y_frame, text="Range Y (min: 128)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.capture_card_range_y_entry = ctk.CTkEntry(range_y_frame, fg_color=COLOR_SURFACE, border_width=0, text_color=COLOR_TEXT, width=150)
            self.capture_card_range_y_entry.pack(side="right")
            range_y = str(getattr(config, "capture_range_y", 128))
            self.capture_card_range_y_entry.insert(0, range_y)
            self.capture_card_range_y_entry.bind("<KeyRelease>", self._on_capture_card_range_keyrelease)
            self.capture_card_range_y_entry.bind("<FocusOut>", self._on_capture_card_range_focusout)
            
            # 椤ず涓績榛炰俊鎭?
            center_info_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            center_info_frame.pack(fill="x", pady=5)
            self.capture_card_center_label = ctk.CTkLabel(
                center_info_frame, 
                text="Center: (0, 0)", 
                font=("Roboto", 10), 
                text_color=COLOR_TEXT_DIM
            )
            self.capture_card_center_label.pack(side="left")
            # 鏇存柊涓績榛為’绀?
            self._update_capture_card_center_display()
        
        elif method == "MSS":
            # MSS Screen Capture Controls
            self._add_subtitle_in_frame(self.capture_content_frame, "MSS SCREEN CAPTURE")
            ctk.CTkLabel(
                self.capture_content_frame,
                text="For dual-PC streaming users (e.g., Moonlight), pair MSS with SendInput.",
                font=("Roboto", 10, "bold"),
                text_color=COLOR_DANGER,
            ).pack(anchor="w", pady=(0, 8))
            
            # Monitor Index
            monitor_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            monitor_frame.pack(fill="x", pady=5)
            ctk.CTkLabel(monitor_frame, text="Monitor Index", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.mss_monitor_entry = ctk.CTkEntry(
                monitor_frame, fg_color=COLOR_SURFACE, border_width=0,
                text_color=COLOR_TEXT, width=150
            )
            self.mss_monitor_entry.pack(side="right")
            self.mss_monitor_entry.insert(0, str(getattr(config, "mss_monitor_index", 1)))
            self.mss_monitor_entry.bind("<KeyRelease>", self._on_mss_monitor_changed)
            self.mss_monitor_entry.bind("<FocusOut>", self._on_mss_monitor_changed)
            
            # 鍙敤铻㈠箷鍒楄〃璩囪▕
            try:
                from src.capture.mss_capture import MSSCapture, HAS_MSS
                if HAS_MSS:
                    temp_mss = MSSCapture()
                    monitor_list = temp_mss.get_monitor_list()
                    if monitor_list:
                        info_text = " | ".join(monitor_list)
                    else:
                        info_text = "No monitors detected"
                else:
                    info_text = "mss not installed (pip install mss)"
            except Exception:
                info_text = "Unable to detect monitors"
            
            ctk.CTkLabel(
                self.capture_content_frame, text=info_text,
                font=("Roboto", 9), text_color=COLOR_TEXT_DIM
            ).pack(anchor="w", pady=(0, 5))
            
            self._add_spacer_in_frame(self.capture_content_frame)
            self._add_subtitle_in_frame(self.capture_content_frame, "CAPTURE FOV (center-based)")
            
            # FOV X Slider
            fov_x_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_x_frame.pack(fill="x", pady=2)
            fov_x_header = ctk.CTkFrame(fov_x_frame, fg_color="transparent")
            fov_x_header.pack(fill="x")
            ctk.CTkLabel(fov_x_header, text="FOV X (half-width)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.mss_fov_x_entry = ctk.CTkEntry(
                fov_x_header, width=80, height=25, fg_color=COLOR_SURFACE,
                border_width=1, border_color=COLOR_BORDER,
                text_color=COLOR_TEXT, font=FONT_MAIN, justify="center"
            )
            init_fov_x = int(getattr(config, "mss_fov_x", 320))
            self.mss_fov_x_entry.insert(0, str(init_fov_x))
            self.mss_fov_x_entry.pack(side="right")
            
            self.mss_fov_x_slider = ctk.CTkSlider(
                fov_x_frame, from_=16, to=1920, number_of_steps=100,
                fg_color=COLOR_SURFACE, progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
                height=10,
                command=self._on_mss_fov_x_slider_changed
            )
            self.mss_fov_x_slider.set(init_fov_x)
            self.mss_fov_x_slider.pack(fill="x", pady=(2, 5))
            self.mss_fov_x_entry.bind("<Return>", self._on_mss_fov_x_entry_changed)
            self.mss_fov_x_entry.bind("<FocusOut>", self._on_mss_fov_x_entry_changed)
            
            # FOV Y Slider
            fov_y_frame = ctk.CTkFrame(self.capture_content_frame, fg_color="transparent")
            fov_y_frame.pack(fill="x", pady=2)
            fov_y_header = ctk.CTkFrame(fov_y_frame, fg_color="transparent")
            fov_y_header.pack(fill="x")
            ctk.CTkLabel(fov_y_header, text="FOV Y (half-height)", font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
            self.mss_fov_y_entry = ctk.CTkEntry(
                fov_y_header, width=80, height=25, fg_color=COLOR_SURFACE,
                border_width=1, border_color=COLOR_BORDER,
                text_color=COLOR_TEXT, font=FONT_MAIN, justify="center"
            )
            init_fov_y = int(getattr(config, "mss_fov_y", 320))
            self.mss_fov_y_entry.insert(0, str(init_fov_y))
            self.mss_fov_y_entry.pack(side="right")
            
            self.mss_fov_y_slider = ctk.CTkSlider(
                fov_y_frame, from_=16, to=1080, number_of_steps=100,
                fg_color=COLOR_SURFACE, progress_color=COLOR_ACCENT,
                button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
                height=10,
                command=self._on_mss_fov_y_slider_changed
            )
            self.mss_fov_y_slider.set(init_fov_y)
            self.mss_fov_y_slider.pack(fill="x", pady=(2, 5))
            self.mss_fov_y_entry.bind("<Return>", self._on_mss_fov_y_entry_changed)
            self.mss_fov_y_entry.bind("<FocusOut>", self._on_mss_fov_y_entry_changed)
            
            # 鎿峰彇绡勫湇璩囪▕
            total_w = init_fov_x * 2
            total_h = init_fov_y * 2
            self.mss_capture_info_label = ctk.CTkLabel(
                self.capture_content_frame,
                text=f"Capture area: {total_w} x {total_h} px (centered on screen)",
                font=("Roboto", 9), text_color=COLOR_TEXT_DIM
            )
            self.mss_capture_info_label.pack(anchor="w", pady=(0, 5))
        self._ignore_settings_events = prev_ignore
        self._apply_runtime_settings_lock()

    def _detect_local_ipv4(self) -> str:
        return detect_local_ipv4()

    def _auto_fill_udp_ip(self):
        detected_ip = self._detect_local_ipv4()
        self.saved_udp_ip = detected_ip
        config.udp_ip = detected_ip

        if hasattr(self, "udp_ip_entry") and self.udp_ip_entry.winfo_exists():
            prev_state = self.udp_ip_entry.cget("state")
            try:
                if prev_state != "normal":
                    self.udp_ip_entry.configure(state="normal")
                self.udp_ip_entry.delete(0, "end")
                self.udp_ip_entry.insert(0, detected_ip)
            finally:
                if prev_state != "normal":
                    self.udp_ip_entry.configure(state=prev_state)

        if getattr(self, "_runtime_active", False) and self.capture.mode == "UDP":
            port = str(getattr(self, "saved_udp_port", getattr(config, "udp_port", "1234"))).strip()
            if hasattr(self, "udp_port_entry") and self.udp_port_entry.winfo_exists():
                entry_port = self.udp_port_entry.get().strip()
                if entry_port:
                    port = entry_port
            self._set_status_indicator(f"Status: Rebinding UDP to {detected_ip}:{port}...", COLOR_TEXT_DIM)

            def _rebind_worker():
                ok, err = self.capture.connect_udp(detected_ip, port)
                self.after(0, lambda: self._on_udp_rebind_done(detected_ip, port, ok, err))

            threading.Thread(target=_rebind_worker, daemon=True, name="UdpAutoIpRebind").start()
        else:
            self._set_status_indicator(f"Status: UDP IP auto-filled ({detected_ip})", COLOR_TEXT)

    def _on_udp_rebind_done(self, ip: str, port: str, success: bool, error: str):
        if success:
            self._set_status_indicator(f"Status: UDP listening on {ip}:{port}", COLOR_SUCCESS)
            self.after(500, self._update_udp_fov_sliders_after_connect)
        else:
            self._set_status_indicator(f"Status: UDP connect failed: {error}", COLOR_DANGER)

    def _on_udp_ip_changed(self, event=None):
        """瀵︽檪淇濆瓨 UDP IP"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'udp_ip_entry') and self.udp_ip_entry.winfo_exists():
            val = self.udp_ip_entry.get()
            self.saved_udp_ip = val
            config.udp_ip = val

    def _on_udp_port_changed(self, event=None):
        """瀵︽檪淇濆瓨 UDP Port"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'udp_port_entry') and self.udp_port_entry.winfo_exists():
            val = self.udp_port_entry.get()
            self.saved_udp_port = val
            config.udp_port = val

    def _refresh_teleport_streams(self, show_status=True):
        """Refresh OBS Teleport discovered streams list."""
        if self.capture.mode != "Teleport":
            return

        streams = []
        if hasattr(self.capture, "ensure_teleport_discovery_running"):
            self.capture.ensure_teleport_discovery_running()
        if hasattr(self.capture, "get_teleport_discovered_streams"):
            streams = self.capture.get_teleport_discovered_streams()

        display_to_key = {"Manual Endpoint": ""}
        option_values = ["Manual Endpoint"]
        for stream in streams or []:
            stream_key = str(stream.get("key", "")).strip()
            if not stream_key:
                continue
            name = str(stream.get("name", "Unknown")).strip() or "Unknown"
            address = str(stream.get("address", "")).strip()
            try:
                port = int(stream.get("port", 0) or 0)
            except Exception:
                port = 0
            label_base = f"{name} ({address}:{port})" if address else f"{name} ({port})"
            label = label_base
            suffix = 2
            while label in display_to_key:
                label = f"{label_base} #{suffix}"
                suffix += 1
            display_to_key[label] = stream_key
            option_values.append(label)

        self._teleport_stream_display_to_key = display_to_key

        if hasattr(self, "teleport_stream_option") and self.teleport_stream_option.winfo_exists():
            self.teleport_stream_option.configure(values=option_values)

            selected_key = str(getattr(config, "teleport_stream_key", self.saved_teleport_stream_key)).strip()
            selected_display = "Manual Endpoint"
            for display_text, key in display_to_key.items():
                if key and key == selected_key:
                    selected_display = display_text
                    break
            self.teleport_stream_option.set(selected_display)
            self._on_teleport_stream_selected(selected_display)

        if show_status:
            self._set_status_indicator(
                f"Status: Teleport streams {max(0, len(option_values) - 1)}",
                COLOR_TEXT,
            )

    def _on_teleport_stream_selected(self, val):
        """Handle Teleport discovered stream selection."""
        if self._runtime_settings_locked():
            return
        stream_key = str(self._teleport_stream_display_to_key.get(str(val), "")).strip()
        self.saved_teleport_stream_key = stream_key
        config.teleport_stream_key = stream_key

    def _on_teleport_host_changed(self, event=None):
        """Handle Teleport host input update."""
        if self._runtime_settings_locked():
            return
        if hasattr(self, "teleport_host_entry") and self.teleport_host_entry.winfo_exists():
            host = self.teleport_host_entry.get().strip()
            self.saved_teleport_host = host
            config.teleport_host = host

    def _on_teleport_port_changed(self, event=None):
        """Handle Teleport port input update."""
        if self._runtime_settings_locked():
            return
        if hasattr(self, "teleport_port_entry") and self.teleport_port_entry.winfo_exists():
            port_text = self.teleport_port_entry.get().strip()
            self.saved_teleport_port = port_text
            config.teleport_port = port_text

    def _connect_teleport(self):
        """Connect OBS Teleport source."""
        if self.capture.mode != "Teleport":
            return

        host = str(getattr(config, "teleport_host", self.saved_teleport_host)).strip()
        port_value = str(getattr(config, "teleport_port", self.saved_teleport_port)).strip()
        stream_key = str(getattr(config, "teleport_stream_key", self.saved_teleport_stream_key)).strip()

        if hasattr(self, "teleport_host_entry") and self.teleport_host_entry.winfo_exists():
            host = self.teleport_host_entry.get().strip()
        if hasattr(self, "teleport_port_entry") and self.teleport_port_entry.winfo_exists():
            port_value = self.teleport_port_entry.get().strip()
        if hasattr(self, "teleport_stream_option") and self.teleport_stream_option.winfo_exists():
            selected_display = self.teleport_stream_option.get()
            stream_key = str(self._teleport_stream_display_to_key.get(str(selected_display), "")).strip()

        self.saved_teleport_host = host
        self.saved_teleport_port = port_value
        self.saved_teleport_stream_key = stream_key
        config.teleport_host = host
        config.teleport_port = port_value
        config.teleport_stream_key = stream_key

        success, error = self.capture.connect_teleport(
            host=host,
            port=port_value,
            stream_key=stream_key,
        )
        if success:
            snapshot = {}
            if hasattr(self.capture, "get_teleport_connection_snapshot"):
                snapshot = self.capture.get_teleport_connection_snapshot()
            phase = str(snapshot.get("phase", "")).strip()
            if phase == "Connected":
                self._set_status_indicator("Status: Teleport connected", COLOR_TEXT)
            elif phase in ("Connecting", "WaitingForDiscovery", "WaitingForEndpoint"):
                self._set_status_indicator(f"Status: Teleport {phase}", COLOR_WARNING)
            else:
                self._set_status_indicator("Status: Teleport started", COLOR_TEXT)
        else:
            self._set_status_indicator(f"Status: Teleport connect failed: {error}", COLOR_DANGER)
            log_print(f"[UI] Teleport connection failed: {error}")
    
    def _on_capture_card_device_changed(self, event=None):
        """瀵︽檪淇濆瓨 CaptureCard Device Index"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'capture_card_device_entry') and self.capture_card_device_entry.winfo_exists():
            try:
                val = int(self.capture_card_device_entry.get())
                config.capture_device_index = val
            except ValueError:
                pass

    def _scan_capture_card_devices(self):
        """Scan capture devices for OpenCV DirectShow / UVC."""
        devices = []
        self._capture_card_display_to_index = {}
        self._capture_card_display_to_name = {}
        try:
            from src.capture.CaptureCard import enumerate_capture_card_devices

            devices = enumerate_capture_card_devices(max_index=10)
        except Exception as e:
            log_print(f"[UI] Capture card device scan failed: {e}")

        for item in devices:
            label = str(item["label"])
            self._capture_card_display_to_index[label] = int(item["index"])
            self._capture_card_display_to_name[label] = str(item.get("name", "")).strip()
        return devices

    def _get_capture_card_selected_label(self, devices):
        current_index = int(getattr(config, "capture_device_index", 0))
        current_name = str(getattr(config, "capture_device_name", "")).strip().lower()
        if current_name:
            for item in devices:
                if str(item.get("name", "")).strip().lower() == current_name:
                    return str(item["label"])
        for item in devices:
            if int(item["index"]) == current_index:
                return str(item["label"])
        if devices:
            if self._runtime_settings_locked():
                return str(devices[0]["label"])
            first = devices[0]
            try:
                config.capture_device_index = int(first["index"])
                config.capture_device_name = str(first.get("name", "")).strip()
            except Exception:
                pass
            return str(first["label"])
        return "No devices detected"

    def _restore_locked_capture_card_device_option(self):
        if not hasattr(self, "capture_card_device_option"):
            return
        try:
            if not self.capture_card_device_option.winfo_exists():
                return
        except Exception:
            return
        devices = list(getattr(self, "_cached_capture_card_devices", []) or [])
        self._ignore_settings_events = True
        try:
            self.capture_card_device_option.set(self._get_capture_card_selected_label(devices))
        except Exception:
            pass
        self._ignore_settings_events = False

    def _restore_locked_capture_opencv_backend_option(self):
        if not hasattr(self, "capture_opencv_backend_option"):
            return
        try:
            if not self.capture_opencv_backend_option.winfo_exists():
                return
        except Exception:
            return
        current_backend = str(getattr(config, "capture_opencv_backend", "dshow")).strip().lower()
        self._ignore_settings_events = True
        try:
            self.capture_opencv_backend_option.set("UVC" if current_backend in ("uvc", "msmf") else "DirectShow")
        except Exception:
            pass
        self._ignore_settings_events = False

    def _on_capture_card_device_selected(self, selected_label):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._restore_locked_capture_card_device_option()
            self._warn_runtime_settings_locked("capture")
            return
        try:
            if str(selected_label) not in self._capture_card_display_to_index:
                return
            config.capture_device_index = int(self._capture_card_display_to_index[str(selected_label)])
            config.capture_device_name = str(self._capture_card_display_to_name.get(str(selected_label), "")).strip()
        except Exception:
            pass

    def _on_capture_opencv_backend_selected(self, selected_backend):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._restore_locked_capture_opencv_backend_option()
            self._warn_runtime_settings_locked("capture")
            return
        value = str(selected_backend or "").strip().lower()
        config.capture_opencv_backend = "uvc" if value == "uvc" else "dshow"
        self._refresh_capture_entry_card()

    def _refresh_capture_card_devices(self):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("capture")
            return
        devices = self._scan_capture_card_devices()
        self._cached_capture_card_devices = list(devices)
        values = [item["label"] for item in devices] if devices else ["No devices detected"]
        if hasattr(self, "capture_card_device_option") and self.capture_card_device_option.winfo_exists():
            self.capture_card_device_option.configure(values=values)
            self.capture_card_device_option.set(self._get_capture_card_selected_label(devices))
        if hasattr(self, "capture_card_probe_result_label") and self.capture_card_probe_result_label.winfo_exists():
            summary = f"Detected {len(devices)} capture device(s)." if devices else "No capture devices detected."
            self.capture_card_probe_result_label.configure(text=summary)
        self._set_status_indicator("Status: Capture devices refreshed", COLOR_TEXT_DIM)

    def _render_capture_card_probe_rows(self, formats):
        if not hasattr(self, "capture_card_probe_list") or not self.capture_card_probe_list.winfo_exists():
            return

        for widget in self.capture_card_probe_list.winfo_children():
            widget.destroy()

        header = ctk.CTkFrame(self.capture_card_probe_list, fg_color="transparent")
        header.pack(fill="x", pady=(2, 4))
        ctk.CTkLabel(header, text="Resolution", font=("Roboto", 10, "bold"), text_color=COLOR_TEXT, width=180, anchor="w").pack(side="left", padx=(6, 4))
        ctk.CTkLabel(header, text="FPS", font=("Roboto", 10, "bold"), text_color=COLOR_TEXT, width=120, anchor="w").pack(side="left", padx=4)
        ctk.CTkLabel(header, text="Format", font=("Roboto", 10, "bold"), text_color=COLOR_TEXT, width=120, anchor="w").pack(side="left", padx=4)

        if not formats:
            ctk.CTkLabel(
                self.capture_card_probe_list,
                text="No probed modes yet.",
                font=("Roboto", 9),
                text_color=COLOR_TEXT_DIM,
                anchor="w",
            ).pack(fill="x", padx=6, pady=(2, 6))
            return

        for item in formats:
            row = ctk.CTkFrame(self.capture_card_probe_list, fg_color="transparent")
            row.pack(fill="x", pady=1)
            resolution = f'{item.get("width")}x{item.get("height")}'
            fps_text = f'{item.get("fps")}'
            fmt = str(item.get("format", "")).upper()
            if fmt == "BGR3":
                fmt = "BGR24"
            ctk.CTkLabel(row, text=resolution, font=("Roboto", 9), text_color=COLOR_TEXT, width=180, anchor="w").pack(side="left", padx=(6, 4))
            ctk.CTkLabel(row, text=fps_text, font=("Roboto", 9), text_color=COLOR_TEXT, width=120, anchor="w").pack(side="left", padx=4)
            ctk.CTkLabel(row, text=fmt, font=("Roboto", 9), text_color=COLOR_TEXT, width=120, anchor="w").pack(side="left", padx=4)

    def _probe_capture_card_device(self):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("capture")
            return
        self._set_status_indicator("Status: Probing capture card...", COLOR_TEXT_DIM)
        if hasattr(self, "capture_card_probe_info_label") and self.capture_card_probe_info_label.winfo_exists():
            self.capture_card_probe_info_label.configure(text="Probing selected device...")

        device_index = int(getattr(config, "capture_device_index", 0))

        def _worker():
            try:
                from src.capture.CaptureCard import probe_capture_card_device

                result = probe_capture_card_device(
                    device_index=device_index,
                    fourcc_values=["MJPG", "NV12", "YUY2", "YUYV", "BGR3"],
                    backend=getattr(config, "capture_opencv_backend", "dshow"),
                    device_name=str(getattr(config, "capture_device_name", "")),
                )
                error = None
            except Exception as e:
                result = {}
                error = str(e)
            self.after(0, lambda: self._on_capture_card_probe_done(result, error))

        threading.Thread(target=_worker, daemon=True, name="CaptureCardProbe").start()

    def _on_capture_card_probe_done(self, result, error):
        if error:
            self._set_status_indicator(f"Status: Capture card probe failed: {error}", COLOR_DANGER)
            self._render_capture_card_probe_rows([])
            if hasattr(self, "capture_card_probe_result_label") and self.capture_card_probe_result_label.winfo_exists():
                self.capture_card_probe_result_label.configure(text=f"Probe failed: {error}")
            return

        if hasattr(self, "capture_card_probe_info_label") and self.capture_card_probe_info_label.winfo_exists():
            self.capture_card_probe_info_label.configure(text=str(result.get("message", "")))

        formats = result.get("formats", []) if isinstance(result, dict) else []
        if formats:
            probe_text = f"Detected {len(formats)} mode(s)."
            self._render_capture_card_probe_rows(formats)
            self._set_status_indicator("Status: Capture card probe complete", COLOR_TEXT)
        else:
            probe_text = str(result.get("message", "No supported modes detected."))
            self._render_capture_card_probe_rows([])
            self._set_status_indicator("Status: Capture card probe found no modes", COLOR_WARNING)

        if hasattr(self, "capture_card_probe_result_label") and self.capture_card_probe_result_label.winfo_exists():
            self.capture_card_probe_result_label.configure(text=probe_text)

    def _on_capture_card_format_selected(self, selected_format):
        if self._runtime_settings_locked():
            self._warn_runtime_settings_locked("capture")
            return
        fmt = str(selected_format or "").strip().upper()
        if not fmt:
            return
        if fmt == "BGR24":
            fmt = "BGR3"
        rest = []
        for item in getattr(config, "capture_fourcc_preference", []):
            item_name = str(item).upper()
            if item_name == fmt:
                continue
            rest.append(item_name)
        config.capture_fourcc_preference = [fmt] + rest
    
    def _on_capture_card_resolution_changed(self, event=None):
        """瀵︽檪淇濆瓨 CaptureCard Resolution"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'capture_card_width_entry') and hasattr(self, 'capture_card_height_entry'):
            if self.capture_card_width_entry.winfo_exists() and self.capture_card_height_entry.winfo_exists():
                try:
                    width = int(self.capture_card_width_entry.get())
                    height = int(self.capture_card_height_entry.get())
                    config.capture_width = width
                    config.capture_height = height
                except ValueError:
                    pass
    
    def _on_fps_limit_changed(self, event=None):
        """Handle FPS limit change"""
        if self._runtime_settings_locked():
            return
        try:
            if not hasattr(self, 'fps_limit_entry'):
                return
            fps = float(self.fps_limit_entry.get())
            if fps < 1 or fps > 1000:
                fps = 80
                self.fps_limit_entry.delete(0, "end")
                self.fps_limit_entry.insert(0, "80")
            config.target_fps = fps
            config.save_to_file()
            # Update tracker's target FPS dynamically
            if hasattr(self, 'tracker') and self.tracker:
                if hasattr(self.tracker, 'set_target_fps'):
                    self.tracker.set_target_fps(fps)
                else:
                    self.tracker._target_fps = float(fps)
        except ValueError:
            pass
    
    def _on_capture_card_range_keyrelease(self, event=None):
        """鍦ㄨ几鍏ラ亷绋嬩腑鏇存柊涓績榛為’绀猴紙涓嶅挤鍒朵慨鏀硅几鍏ユ锛?"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'capture_card_range_x_entry') and hasattr(self, 'capture_card_range_y_entry'):
            if self.capture_card_range_x_entry.winfo_exists() and self.capture_card_range_y_entry.winfo_exists():
                try:
                    range_x_str = self.capture_card_range_x_entry.get()
                    range_y_str = self.capture_card_range_y_entry.get()
                    
                    # 濡傛灉鏄┖瀛楃涓诧紝涓嶈檿鐞嗭紙鍏佽ū鐢ㄦ埗娓呯┖杓稿叆锛?
                    if not range_x_str or not range_y_str:
                        return
                    
                    range_x = int(range_x_str)
                    range_y = int(range_y_str)
                    
                    # 鍙洿鏂颁腑蹇冮粸椤ず锛屼笉鏇存柊閰嶇疆锛堥厤缃湪澶卞幓鐒﹂粸鏅傛洿鏂帮級
                    # 鍏佽ū鐢ㄦ埗杓稿叆浠讳綍鏁稿瓧锛岄璀夊湪澶卞幓鐒﹂粸鏅傞€茶
                    # 鏇存柊涓績榛為’绀猴紙浣跨敤杓稿叆鐨勫€硷紝鍗充娇灏忔柤128涔熼’绀猴級
                    self._update_capture_card_center_display_with_values(range_x, range_y)
                except ValueError:
                    # 濡傛灉杓稿叆涓嶆槸鏁稿瓧锛屼笉铏曠悊锛堝厑瑷辩敤鎴剁辜绾岃几鍏ワ級
                    pass
    
    def _on_capture_card_range_focusout(self, event=None):
        """澶卞幓鐒﹂粸鏅傞璀変甫淇 CaptureCard Range"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'capture_card_range_x_entry') and hasattr(self, 'capture_card_range_y_entry'):
            if self.capture_card_range_x_entry.winfo_exists() and self.capture_card_range_y_entry.winfo_exists():
                try:
                    range_x_str = self.capture_card_range_x_entry.get()
                    range_y_str = self.capture_card_range_y_entry.get()
                    
                    # 濡傛灉鏄┖瀛楃涓诧紝鎭㈠京鐐洪粯瑾嶅€?
                    if not range_x_str:
                        range_x = 128
                        self.capture_card_range_x_entry.delete(0, "end")
                        self.capture_card_range_x_entry.insert(0, "128")
                    else:
                        range_x = int(range_x_str)
                        # 纰轰繚鏈€浣庡€肩偤 128
                        if range_x < 128:
                            range_x = 128
                            self.capture_card_range_x_entry.delete(0, "end")
                            self.capture_card_range_x_entry.insert(0, "128")
                    
                    if not range_y_str:
                        range_y = 128
                        self.capture_card_range_y_entry.delete(0, "end")
                        self.capture_card_range_y_entry.insert(0, "128")
                    else:
                        range_y = int(range_y_str)
                        # 纰轰繚鏈€浣庡€肩偤 128
                        if range_y < 128:
                            range_y = 128
                            self.capture_card_range_y_entry.delete(0, "end")
                            self.capture_card_range_y_entry.insert(0, "128")
                    
                    # 鏇存柊閰嶇疆
                    config.capture_range_x = range_x
                    config.capture_range_y = range_y
                    # 鏇存柊涓績榛為’绀?
                    self._update_capture_card_center_display()
                except ValueError:
                    # 濡傛灉杓稿叆涓嶆槸鏁稿瓧锛屾仮寰╃偤鏈夋晥鍊?
                    try:
                        current_x = int(getattr(config, "capture_range_x", 128))
                        if current_x < 128:
                            current_x = 128
                        self.capture_card_range_x_entry.delete(0, "end")
                        self.capture_card_range_x_entry.insert(0, str(current_x))
                        config.capture_range_x = current_x
                    except:
                        self.capture_card_range_x_entry.delete(0, "end")
                        self.capture_card_range_x_entry.insert(0, "128")
                        config.capture_range_x = 128
                    
                    try:
                        current_y = int(getattr(config, "capture_range_y", 128))
                        if current_y < 128:
                            current_y = 128
                        self.capture_card_range_y_entry.delete(0, "end")
                        self.capture_card_range_y_entry.insert(0, str(current_y))
                        config.capture_range_y = current_y
                    except:
                        self.capture_card_range_y_entry.delete(0, "end")
                        self.capture_card_range_y_entry.insert(0, "128")
                        config.capture_range_y = 128
                    
                    # 鏇存柊涓績榛為’绀?
                    self._update_capture_card_center_display()
    
    def _update_capture_card_center_display(self):
        """鏇存柊 CaptureCard 涓績榛為’绀猴紙寰?config 璁€鍙栵級"""
        if hasattr(self, 'capture_card_center_label') and self.capture_card_center_label.winfo_exists():
            try:
                range_x = int(getattr(config, "capture_range_x", 128))
                range_y = int(getattr(config, "capture_range_y", 128))
                
                # 纰轰繚鏈€浣庡€肩偤 128
                if range_x < 128:
                    range_x = 128
                if range_y < 128:
                    range_y = 128
                
                # 濡傛灉绡勫湇鐐?0 鎴栨湭瑷疆锛屼娇鐢ㄩ粯瑾嶅€兼垨鍒嗚鲸鐜?
                if range_x <= 0:
                    range_x = max(128, int(getattr(config, "capture_width", 1920)))
                if range_y <= 0:
                    range_y = max(128, int(getattr(config, "capture_height", 1080)))
                
                # 瑷堢畻涓績榛烇細鍩烘柤 range_x 鍜?range_y 鐨?X/2, Y/2
                center_x = range_x // 2
                center_y = range_y // 2
                
                self.capture_card_center_label.configure(
                    text=f"Center: ({center_x}, {center_y}) | Range: {range_x}x{range_y}"
                )
            except (ValueError, AttributeError):
                self.capture_card_center_label.configure(text="Center: (0, 0)")
    
    def _update_capture_card_center_display_with_values(self, range_x, range_y):
        """鏇存柊 CaptureCard 涓績榛為’绀猴紙浣跨敤鎸囧畾鐨勫€硷級"""
        if hasattr(self, 'capture_card_center_label') and self.capture_card_center_label.winfo_exists():
            try:
                # 浣跨敤鍌冲叆鐨勫€硷紙鍗充娇灏忔柤128涔熼’绀猴紝璁撶敤鎴剁湅鍒拌几鍏ョ殑鍊硷級
                if range_x <= 0:
                    range_x = max(128, int(getattr(config, "capture_width", 1920)))
                if range_y <= 0:
                    range_y = max(128, int(getattr(config, "capture_height", 1080)))
                
                # 瑷堢畻涓績榛烇細鍩烘柤 range_x 鍜?range_y 鐨?X/2, Y/2
                center_x = range_x // 2
                center_y = range_y // 2
                
                self.capture_card_center_label.configure(
                    text=f"Center: ({center_x}, {center_y}) | Range: {range_x}x{range_y}"
                )
            except (ValueError, AttributeError):
                self.capture_card_center_label.configure(text="Center: (0, 0)")

    def _show_aimbot_tab(self):
        self._active_tab_name = "Main Aimbot"
        self._clear_content()
        self._add_title("Main Aimbot")

        is_bento = self._uses_two_col_grid()
        is_simple = is_bento and bool(getattr(self, "_ui_simple_mode", False))

        self.var_enableaim = tk.BooleanVar(value=getattr(config, "enableaim", False))
        self._checkbox_vars["enableaim"] = self.var_enableaim

        if is_bento:
            top_bar = ctk.CTkFrame(
                self.content_frame,
                fg_color=COLOR_SURFACE,
                border_color=COLOR_BORDER,
                border_width=1,
                corner_radius=4 if self._is_hud_mode() else 12,
            )
            top_bar.pack(fill="x", pady=(0, 8))
            top_inner = ctk.CTkFrame(top_bar, fg_color="transparent")
            top_inner.pack(fill="x", padx=14, pady=8)
            self._add_switch_in_frame(top_inner, "Enable Aimbot", self.var_enableaim, self._on_enableaim_changed)

            _, left_col, right_col = self._create_bento_grid(self.content_frame)
            mode_parent = left_col
            params_parent = right_col
            preview_parent = right_col
            meta_parent = left_col
        else:
            self._add_switch("Enable Aimbot", self.var_enableaim, self._on_enableaim_changed)
            mode_parent = self.content_frame
            params_parent = self.content_frame
            preview_parent = self.content_frame
            meta_parent = self.content_frame
        
        # ── OPERATION MODE (collapsible) ──
        sec_mode = self._create_collapsible_section(mode_parent, "Operation Mode", initially_open=True)
        self.mode_option = self._add_option_row_in_frame(sec_mode, "Mode", AIM_MODE_OPTIONS, self._on_mode_selected)
        self._option_widgets["mode"] = self.mode_option
        current_mode = self._aim_mode_display_to_value(getattr(config, "mode", "ABCurves"))
        if current_mode not in AIM_MODE_VALUE_TO_DISPLAY:
            current_mode = "ABCurves"
        config.mode = current_mode
        self.mode_option.set(self._aim_mode_value_to_display(current_mode))
        
        # 鈹€鈹€ MODE PARAMETERS (collapsible) 鈹€鈹€
        sec_params = self._create_collapsible_section(
            params_parent,
            f"{current_mode} Parameters",
            initially_open=True,
            state_key="mode_parameters",
        )
        
        if current_mode == "Normal":
            self._add_subtitle_in_frame(sec_params, "SENSITIVITY")
            self._add_slider_in_frame(sec_params, "X-Speed", "normal_x_speed", 0.1, 2000,
                                      float(getattr(config, "normal_x_speed", 0.5)),
                                      self._on_normal_x_speed_changed)
            self._add_slider_in_frame(sec_params, "Y-Speed", "normal_y_speed", 0.1, 2000,
                                      float(getattr(config, "normal_y_speed", 0.5)),
                                      self._on_normal_y_speed_changed)
            self._add_slider_in_frame(sec_params, "Smoothing", "normalsmooth", 1, 30,
                                      float(getattr(config, "normalsmooth", 10)),
                                      self._on_config_normal_smooth_changed)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_slider_in_frame(sec_params, "FOV Smooth", "normalsmoothfov", 1, 300,
                                      float(getattr(config, "normalsmoothfov", 10)),
                                      self._on_config_normal_smoothfov_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)

        elif current_mode == "Flick":
            self._add_subtitle_in_frame(sec_params, "FLICK PARAMETERS")
            self._add_slider_in_frame(sec_params, "Strength X", "flick_strength_x", 0.01, 5.0,
                                      float(getattr(config, "flick_strength_x", 5.0)),
                                      self._on_flick_strength_x_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Strength Y", "flick_strength_y", 0.01, 5.0,
                                      float(getattr(config, "flick_strength_y", 5.0)),
                                      self._on_flick_strength_y_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)

        elif current_mode == "Silent":
            self._add_subtitle_in_frame(sec_params, "SILENT PARAMETERS")
            self._add_slider_in_frame(sec_params, "Distance (Multiplier)", "silent_distance", 0.1, 10.0,
                                      float(getattr(config, "silent_distance", 1.0)),
                                      self._on_silent_distance_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Delay (ms)", "silent_delay", 0.001, 300.0,
                                      float(getattr(config, "silent_delay", 100.0)),
                                      self._on_silent_delay_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Move Delay (ms)", "silent_move_delay", 0.001, 300.0,
                                      float(getattr(config, "silent_move_delay", 500.0)),
                                      self._on_silent_move_delay_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Return Delay (ms)", "silent_return_delay", 0.001, 300.0,
                                      float(getattr(config, "silent_return_delay", 500.0)),
                                      self._on_silent_return_delay_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)
        
        elif current_mode == "NCAF":
            self._add_subtitle_in_frame(sec_params, "NCAF PARAMETERS")
            self._add_slider_in_frame(sec_params, "Alpha (Speed Curve)", "ncaf_alpha", 0.1, 5.0,
                                      float(getattr(config, "ncaf_alpha", 1.5)),
                                      self._on_ncaf_alpha_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Snap Boost Factor", "ncaf_snap_boost", 0.01, 2.0,
                                      float(getattr(config, "ncaf_snap_boost", 0.3)),
                                      self._on_ncaf_snap_boost_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "ncaf_max_step", 1, 200,
                                      float(getattr(config, "ncaf_max_step", 50)),
                                      self._on_ncaf_max_step_changed)
            self._add_slider_in_frame(sec_params, "Min Speed Multiplier", "ncaf_min_speed_multiplier", 0.01, 1.0,
                                      float(getattr(config, "ncaf_min_speed_multiplier", 0.01)),
                                      self._on_ncaf_min_speed_multiplier_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Speed Multiplier", "ncaf_max_speed_multiplier", 1.0, 20.0,
                                      float(getattr(config, "ncaf_max_speed_multiplier", 10.0)),
                                      self._on_ncaf_max_speed_multiplier_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Prediction Interval (ms)", "ncaf_prediction_interval", 1, 100,
                                      float(getattr(config, "ncaf_prediction_interval", 0.016)) * 1000,
                                      self._on_ncaf_prediction_interval_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "Snap Radius (Outer)", "ncaf_snap_radius", 10, 500,
                                      float(getattr(config, "ncaf_snap_radius", 150)),
                                      self._on_ncaf_snap_radius_changed)
            self._add_slider_in_frame(sec_params, "Near Radius (Inner)", "ncaf_near_radius", 5, 400,
                                      float(getattr(config, "ncaf_near_radius", 50)),
                                      self._on_ncaf_near_radius_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)
        
        elif current_mode == "WindMouse":
            self._add_subtitle_in_frame(sec_params, "WINDMOUSE PARAMETERS")
            self._add_slider_in_frame(sec_params, "Gravity", "wm_gravity", 0.1, 30.0,
                                      float(getattr(config, "wm_gravity", 9.0)),
                                      self._on_wm_gravity_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Wind", "wm_wind", 0.1, 20.0,
                                      float(getattr(config, "wm_wind", 3.0)),
                                      self._on_wm_wind_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "wm_max_step", 1, 100,
                                      float(getattr(config, "wm_max_step", 15)),
                                      self._on_wm_max_step_changed)
            self._add_slider_in_frame(sec_params, "Min Step", "wm_min_step", 0.1, 20,
                                      float(getattr(config, "wm_min_step", 2)),
                                      self._on_wm_min_step_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Min Delay (ms)", "wm_min_delay", 0.1, 50,
                                      float(getattr(config, "wm_min_delay", 0.001)) * 1000,
                                      self._on_wm_min_delay_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Delay (ms)", "wm_max_delay", 0.1, 50,
                                      float(getattr(config, "wm_max_delay", 0.003)) * 1000,
                                      self._on_wm_max_delay_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Distance Threshold", "wm_distance_threshold", 10, 200,
                                      float(getattr(config, "wm_distance_threshold", 50)),
                                      self._on_wm_distance_threshold_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)
        
        elif current_mode == "Bezier":
            self._add_subtitle_in_frame(sec_params, "BEZIER PARAMETERS")
            self._add_slider_in_frame(sec_params, "Segments", "bezier_segments", 1, 30,
                                      float(getattr(config, "bezier_segments", 8)),
                                      self._on_bezier_segments_changed)
            self._add_slider_in_frame(sec_params, "Ctrl X", "bezier_ctrl_x", 0.0, 100.0,
                                      float(getattr(config, "bezier_ctrl_x", 16.0)),
                                      self._on_bezier_ctrl_x_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Ctrl Y", "bezier_ctrl_y", 0.0, 100.0,
                                      float(getattr(config, "bezier_ctrl_y", 16.0)),
                                      self._on_bezier_ctrl_y_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Speed", "bezier_speed", 0.1, 20.0,
                                      float(getattr(config, "bezier_speed", 1.0)),
                                      self._on_bezier_speed_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Delay (ms)", "bezier_delay", 0.1, 50.0,
                                      float(getattr(config, "bezier_delay", 0.002)) * 1000,
                                      self._on_bezier_delay_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)
        
        elif current_mode == "PID":
            self._add_subtitle_in_frame(sec_params, "PID PARAMETERS")
            self._add_slider_in_frame(sec_params, "Kp Min", "pid_kp_min", 0.0, 20.0,
                                      float(getattr(config, "pid_kp_min", getattr(config, "pid_kp", 3.7))),
                                      self._on_pid_kp_min_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Kp Max", "pid_kp_max", 0.0, 20.0,
                                      float(getattr(config, "pid_kp_max", getattr(config, "pid_kp", 3.7))),
                                      self._on_pid_kp_max_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Ki", "pid_ki", 0.0, 100.0,
                                      float(getattr(config, "pid_ki", 24.0)),
                                      self._on_pid_ki_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Kd", "pid_kd", 0.0, 10.0,
                                      float(getattr(config, "pid_kd", 0.11)),
                                      self._on_pid_kd_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Output", "pid_max_output", 1.0, 200.0,
                                      float(getattr(config, "pid_max_output", 50.0)),
                                      self._on_pid_max_output_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "X Speed", "pid_x_speed", 0.1, 5.0,
                                      float(getattr(config, "pid_x_speed", 1.0)),
                                      self._on_pid_x_speed_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Y Speed", "pid_y_speed", 0.1, 5.0,
                                      float(getattr(config, "pid_y_speed", 1.0)),
                                      self._on_pid_y_speed_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)
            if not is_simple:
                self._add_pid_preview_section(is_sec=False, parent=preview_parent)

        elif current_mode == "ABCurves":
            self._add_subtitle_in_frame(sec_params, "ABCURVES PARAMETERS")
            self.abcurves_commitment_option = self._add_option_row_in_frame(
                sec_params,
                "Commitment Window",
                ["32 ms", "16 ms", "8 ms"],
                self._on_abcurves_commitment_changed,
            )
            self._option_widgets["abcurves_commitment_ms"] = self.abcurves_commitment_option
            self.abcurves_commitment_option.set(
                f"{self._normalize_abcurves_commitment_ms(getattr(config, 'abcurves_commitment_ms', 32))} ms"
            )
            self._add_slider_in_frame(sec_params, "X Speed", "abcurves_x_speed", 0.1, 5.0,
                                      float(getattr(config, "abcurves_x_speed", 1.0)),
                                      self._on_abcurves_x_speed_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Y Speed", "abcurves_y_speed", 0.1, 5.0,
                                      float(getattr(config, "abcurves_y_speed", 1.0)),
                                      self._on_abcurves_y_speed_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "abcurves_max_step", 1.0, 100.0,
                                      float(getattr(config, "abcurves_max_step", 50.0)),
                                      self._on_abcurves_max_step_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Seed", "abcurves_seed", 1, 9999,
                                      float(getattr(config, "abcurves_seed", 7)),
                                      self._on_abcurves_seed_changed)
            self.var_dynamic_capture_lag = tk.BooleanVar(
                value=bool(getattr(config, "dynamic_capture_lag_enabled", True))
            )
            self._add_switch_in_frame(
                sec_params,
                "Dynamic Capture Lag",
                self.var_dynamic_capture_lag,
                self._on_dynamic_lag_changed,
            )
            self._checkbox_vars["dynamic_capture_lag_enabled"] = self.var_dynamic_capture_lag
            self.var_velocity_lead = tk.BooleanVar(
                value=bool(getattr(config, "velocity_lead_enabled", True))
            )
            self._add_switch_in_frame(
                sec_params,
                "Velocity Lead Prediction",
                self.var_velocity_lead,
                self._on_velocity_lead_changed,
            )
            self._checkbox_vars["velocity_lead_enabled"] = self.var_velocity_lead
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize", 1, 1000,
                                      float(getattr(config, "fovsize", 300)),
                                      self._on_fovsize_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=False)

        if current_mode != "PID" and not is_simple:
            self._add_mouse_path_preview_section(is_sec=False, parent=preview_parent)
        
        # 鈹€鈹€ OFFSET (collapsible, hidden in Lite mode) 鈹€鈹€
        if not is_simple:
            sec_offset = self._create_collapsible_section(meta_parent, "Offset", initially_open=False)
            self._add_slider_in_frame(sec_offset, "X-Offset", "aim_offsetX", -100, 100,
                                      float(getattr(config, "aim_offsetX", 0)),
                                      self._on_aim_offsetX_changed)
            self._add_slider_in_frame(sec_offset, "Y-Offset", "aim_offsetY", -100, 100,
                                      float(getattr(config, "aim_offsetY", 0)),
                                      self._on_aim_offsetY_changed)
            self.aim_offset_dist_var = ctk.BooleanVar(
                value=bool(getattr(config, "aim_offset_distance_scaling", True))
            )
            self._add_switch_in_frame(
                sec_offset,
                "Distance Scaling (50m+)",
                self.aim_offset_dist_var,
                lambda: (
                    setattr(config, "aim_offset_distance_scaling", bool(self.aim_offset_dist_var.get())),
                    config.save_to_file(),
                ),
            )
        
        # 鈹€鈹€ AIM TYPE (collapsible) 鈹€鈹€
        sec_aim_type = self._create_collapsible_section(meta_parent, "Aim Type", initially_open=is_bento)
        self.aim_type_option = self._add_option_row_in_frame(sec_aim_type, "Target", ["head", "body", "nearest"], self._on_aim_type_selected)
        self._option_widgets["aim_type"] = self.aim_type_option
        current_aim_type = getattr(config, "aim_type", "head")
        self.aim_type_option.set(current_aim_type)
        
        # 鈹€鈹€ ACTIVATION (collapsible) 鈹€鈹€
        sec_activation = self._create_collapsible_section(meta_parent, "Activation", initially_open=is_bento)
        current_btn = self._ads_binding_to_display(getattr(config, "selected_mouse_button", 3))
        self.aim_key_bind_button = self._add_bind_capture_row_in_frame(
            sec_activation,
            "Keybind",
            current_btn,
            lambda: self._start_aim_key_capture(is_sec=False),
        )
        
        # Activation Type
        activation_types = ["Hold to Enable", "Hold to Disable", "Toggle", "Press to Enable"]
        activation_type_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
            "Press to Enable": "use_enable"
        }
        self.aimbot_activation_type_option = self._add_option_row_in_frame(sec_activation, "Type", activation_types, self._on_aimbot_activation_type_selected)
        self._option_widgets["aimbot_activation_type"] = self.aimbot_activation_type_option
        current_activation_type = getattr(config, "aimbot_activation_type", "hold_enable")
        # 鍙嶅悜鏄犲皠锛氬緸閰嶇疆鍊兼壘鍒伴’绀哄悕绋?
        for display_name, config_value in activation_type_map.items():
            if config_value == current_activation_type:
                self.aimbot_activation_type_option.set(display_name)
                break
        else:
            self.aimbot_activation_type_option.set("Hold to Enable")

        current_ads_key = self._ads_binding_to_display(getattr(config, "ads_key", "Right Mouse Button"))
        self.ads_key_bind_button = self._add_bind_capture_row_in_frame(
            sec_activation,
            "ADS Keybind",
            current_ads_key,
            lambda: self._start_ads_key_capture(is_sec=False),
        )
        self.ads_key_type_option = self._add_option_row_in_frame(
            sec_activation,
            "ADS Key Type",
            list(ADS_KEY_TYPE_DISPLAY_TO_VALUE.keys()),
            self._on_ads_key_type_selected,
        )
        self._option_widgets["ads_key_type"] = self.ads_key_type_option
        current_ads_key_type = str(getattr(config, "ads_key_type", "hold")).strip().lower()
        self.ads_key_type_option.set(ADS_KEY_TYPE_VALUE_TO_DISPLAY.get(current_ads_key_type, "Hold"))
        if is_simple:
            self._add_lite_mode_hint_card(
                meta_parent,
                "Offset fine-tuning, Anti-Smoke & Live Mouse Path Preview are hidden in Lite mode.",
            )

    def _show_sec_aimbot_tab(self):
        self._active_tab_name = "Sec Aimbot"
        self._clear_content()
        self._add_title("Secondary Aimbot")

        is_bento = self._uses_two_col_grid()
        is_simple = is_bento and bool(getattr(self, "_ui_simple_mode", False))
        
        self.var_enableaim_sec = tk.BooleanVar(value=getattr(config, "enableaim_sec", False))
        self._checkbox_vars["enableaim_sec"] = self.var_enableaim_sec
        self.var_anti_smoke_sec = tk.BooleanVar(value=getattr(config, "anti_smoke_enabled_sec", False))
        self._checkbox_vars["anti_smoke_enabled_sec"] = self.var_anti_smoke_sec

        if is_bento:
            top_bar = ctk.CTkFrame(
                self.content_frame,
                fg_color=COLOR_SURFACE,
                border_color=COLOR_BORDER,
                border_width=1,
                corner_radius=4 if self._is_hud_mode() else 12,
            )
            top_bar.pack(fill="x", pady=(0, 8))
            top_inner = ctk.CTkFrame(top_bar, fg_color="transparent")
            top_inner.pack(fill="x", padx=14, pady=8)
            top_inner.grid_columnconfigure((0, 1), weight=1, uniform="sec_aim_top")

            left_sw = ctk.CTkFrame(top_inner, fg_color="transparent")
            left_sw.grid(row=0, column=0, sticky="ew", padx=(0, 10))
            self._add_switch_in_frame(left_sw, "Enable Sec Aimbot", self.var_enableaim_sec, self._on_enableaim_sec_changed)

            if not is_simple:
                right_sw = ctk.CTkFrame(top_inner, fg_color="transparent")
                right_sw.grid(row=0, column=1, sticky="ew", padx=(10, 0))
                self._add_switch_in_frame(right_sw, "Enable Anti-Smoke", self.var_anti_smoke_sec, self._on_anti_smoke_sec_changed)

            _, left_col, right_col = self._create_bento_grid(self.content_frame)
            mode_parent = left_col
            params_parent = right_col
            preview_parent = right_col
            meta_parent = left_col
        else:
            self._add_switch("Enable Sec Aimbot", self.var_enableaim_sec, self._on_enableaim_sec_changed)
            self._add_switch("Enable Anti-Smoke", self.var_anti_smoke_sec, self._on_anti_smoke_sec_changed)
            mode_parent = self.content_frame
            params_parent = self.content_frame
            preview_parent = self.content_frame
            meta_parent = self.content_frame
        
        # 鈹€鈹€ OPERATION MODE (collapsible) 鈹€鈹€
        sec_mode = self._create_collapsible_section(mode_parent, "Operation Mode", initially_open=True)
        self.mode_option_sec = self._add_option_row_in_frame(sec_mode, "Mode", AIM_MODE_OPTIONS, self._on_mode_sec_selected)
        self._option_widgets["mode_sec"] = self.mode_option_sec
        current_mode_sec = self._aim_mode_display_to_value(getattr(config, "mode_sec", "ABCurves"))
        config.mode_sec = current_mode_sec
        self.mode_option_sec.set(self._aim_mode_value_to_display(current_mode_sec))
        
        # 鈹€鈹€ MODE PARAMETERS (collapsible) 鈹€鈹€
        sec_params = self._create_collapsible_section(
            params_parent,
            f"{current_mode_sec} Parameters",
            initially_open=True,
            state_key="mode_parameters",
        )
        
        if current_mode_sec == "Normal":
            self._add_subtitle_in_frame(sec_params, "SENSITIVITY")
            self._add_slider_in_frame(sec_params, "X-Speed", "normal_x_speed_sec", 0.1, 2000,
                                      float(getattr(config, "normal_x_speed_sec", 2)),
                                      self._on_normal_x_speed_sec_changed)
            self._add_slider_in_frame(sec_params, "Y-Speed", "normal_y_speed_sec", 0.1, 2000,
                                      float(getattr(config, "normal_y_speed_sec", 2)),
                                      self._on_normal_y_speed_sec_changed)
            self._add_slider_in_frame(sec_params, "Smoothing", "normalsmooth_sec", 1, 30,
                                      float(getattr(config, "normalsmooth_sec", 20)),
                                      self._on_config_normal_smooth_sec_changed)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_slider_in_frame(sec_params, "FOV Smooth", "normalsmoothfov_sec", 1, 300,
                                      float(getattr(config, "normalsmoothfov_sec", 20)),
                                      self._on_config_normal_smoothfov_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)

        elif current_mode_sec == "Flick":
            self._add_subtitle_in_frame(sec_params, "FLICK PARAMETERS")
            self._add_slider_in_frame(sec_params, "Strength X", "flick_strength_x_sec", 0.01, 5.0,
                                      float(getattr(config, "flick_strength_x_sec", 5.0)),
                                      self._on_flick_strength_x_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Strength Y", "flick_strength_y_sec", 0.01, 5.0,
                                      float(getattr(config, "flick_strength_y_sec", 5.0)),
                                      self._on_flick_strength_y_sec_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)

        elif current_mode_sec == "Silent":
            self._add_subtitle_in_frame(sec_params, "SENSITIVITY")
            self._add_slider_in_frame(sec_params, "X-Speed", "normal_x_speed_sec", 0.1, 2000,
                                      float(getattr(config, "normal_x_speed_sec", 2)),
                                      self._on_normal_x_speed_sec_changed)
            self._add_slider_in_frame(sec_params, "Y-Speed", "normal_y_speed_sec", 0.1, 2000,
                                      float(getattr(config, "normal_y_speed_sec", 2)),
                                      self._on_normal_y_speed_sec_changed)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)
        
        elif current_mode_sec == "NCAF":
            self._add_subtitle_in_frame(sec_params, "NCAF PARAMETERS")
            self._add_slider_in_frame(sec_params, "Alpha (Speed Curve)", "ncaf_alpha_sec", 0.1, 5.0,
                                      float(getattr(config, "ncaf_alpha_sec", 1.5)),
                                      self._on_ncaf_alpha_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Snap Boost Factor", "ncaf_snap_boost_sec", 0.01, 2.0,
                                      float(getattr(config, "ncaf_snap_boost_sec", 0.3)),
                                      self._on_ncaf_snap_boost_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "ncaf_max_step_sec", 1, 200,
                                      float(getattr(config, "ncaf_max_step_sec", 50)),
                                      self._on_ncaf_max_step_sec_changed)
            self._add_slider_in_frame(sec_params, "Min Speed Multiplier", "ncaf_min_speed_multiplier_sec", 0.01, 1.0,
                                      float(getattr(config, "ncaf_min_speed_multiplier_sec", 0.01)),
                                      self._on_ncaf_min_speed_multiplier_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Speed Multiplier", "ncaf_max_speed_multiplier_sec", 1.0, 20.0,
                                      float(getattr(config, "ncaf_max_speed_multiplier_sec", 10.0)),
                                      self._on_ncaf_max_speed_multiplier_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Prediction Interval (ms)", "ncaf_prediction_interval_sec", 1, 100,
                                      float(getattr(config, "ncaf_prediction_interval_sec", 0.016)) * 1000,
                                      self._on_ncaf_prediction_interval_sec_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "Snap Radius (Outer)", "ncaf_snap_radius_sec", 10, 500,
                                      float(getattr(config, "ncaf_snap_radius_sec", 150)),
                                      self._on_ncaf_snap_radius_sec_changed)
            self._add_slider_in_frame(sec_params, "Near Radius (Inner)", "ncaf_near_radius_sec", 5, 400,
                                      float(getattr(config, "ncaf_near_radius_sec", 50)),
                                      self._on_ncaf_near_radius_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)
        
        elif current_mode_sec == "WindMouse":
            self._add_subtitle_in_frame(sec_params, "WINDMOUSE PARAMETERS")
            self._add_slider_in_frame(sec_params, "Gravity", "wm_gravity_sec", 0.1, 30.0,
                                      float(getattr(config, "wm_gravity_sec", 9.0)),
                                      self._on_wm_gravity_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Wind", "wm_wind_sec", 0.1, 20.0,
                                      float(getattr(config, "wm_wind_sec", 3.0)),
                                      self._on_wm_wind_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "wm_max_step_sec", 1, 100,
                                      float(getattr(config, "wm_max_step_sec", 15)),
                                      self._on_wm_max_step_sec_changed)
            self._add_slider_in_frame(sec_params, "Min Step", "wm_min_step_sec", 0.1, 20,
                                      float(getattr(config, "wm_min_step_sec", 2)),
                                      self._on_wm_min_step_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Min Delay (ms)", "wm_min_delay_sec", 0.1, 50,
                                      float(getattr(config, "wm_min_delay_sec", 0.001)) * 1000,
                                      self._on_wm_min_delay_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Delay (ms)", "wm_max_delay_sec", 0.1, 50,
                                      float(getattr(config, "wm_max_delay_sec", 0.003)) * 1000,
                                      self._on_wm_max_delay_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Distance Threshold", "wm_distance_threshold_sec", 10, 200,
                                      float(getattr(config, "wm_distance_threshold_sec", 50)),
                                      self._on_wm_distance_threshold_sec_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)
        
        elif current_mode_sec == "Bezier":
            self._add_subtitle_in_frame(sec_params, "BEZIER PARAMETERS")
            self._add_slider_in_frame(sec_params, "Segments", "bezier_segments_sec", 1, 30,
                                      float(getattr(config, "bezier_segments_sec", 8)),
                                      self._on_bezier_segments_sec_changed)
            self._add_slider_in_frame(sec_params, "Ctrl X", "bezier_ctrl_x_sec", 0.0, 100.0,
                                      float(getattr(config, "bezier_ctrl_x_sec", 16.0)),
                                      self._on_bezier_ctrl_x_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Ctrl Y", "bezier_ctrl_y_sec", 0.0, 100.0,
                                      float(getattr(config, "bezier_ctrl_y_sec", 16.0)),
                                      self._on_bezier_ctrl_y_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Speed", "bezier_speed_sec", 0.1, 20.0,
                                      float(getattr(config, "bezier_speed_sec", 1.0)),
                                      self._on_bezier_speed_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Delay (ms)", "bezier_delay_sec", 0.1, 50.0,
                                      float(getattr(config, "bezier_delay_sec", 0.002)) * 1000,
                                      self._on_bezier_delay_sec_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)
        
        elif current_mode_sec == "PID":
            self._add_subtitle_in_frame(sec_params, "PID PARAMETERS")
            self._add_slider_in_frame(sec_params, "Kp Min", "pid_kp_min_sec", 0.0, 20.0,
                                      float(getattr(config, "pid_kp_min_sec", getattr(config, "pid_kp_sec", 3.7))),
                                      self._on_pid_kp_min_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Kp Max", "pid_kp_max_sec", 0.0, 20.0,
                                      float(getattr(config, "pid_kp_max_sec", getattr(config, "pid_kp_sec", 3.7))),
                                      self._on_pid_kp_max_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Ki", "pid_ki_sec", 0.0, 100.0,
                                      float(getattr(config, "pid_ki_sec", 24.0)),
                                      self._on_pid_ki_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Kd", "pid_kd_sec", 0.0, 10.0,
                                      float(getattr(config, "pid_kd_sec", 0.11)),
                                      self._on_pid_kd_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Output", "pid_max_output_sec", 1.0, 200.0,
                                      float(getattr(config, "pid_max_output_sec", 50.0)),
                                      self._on_pid_max_output_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "X Speed", "pid_x_speed_sec", 0.1, 5.0,
                                      float(getattr(config, "pid_x_speed_sec", 1.0)),
                                      self._on_pid_x_speed_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Y Speed", "pid_y_speed_sec", 0.1, 5.0,
                                      float(getattr(config, "pid_y_speed_sec", 1.0)),
                                      self._on_pid_y_speed_sec_changed, is_float=True)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)
            if not is_simple:
                self._add_pid_preview_section(is_sec=True, parent=preview_parent)

        elif current_mode_sec == "ABCurves":
            self._add_subtitle_in_frame(sec_params, "ABCURVES PARAMETERS")
            self.abcurves_commitment_option_sec = self._add_option_row_in_frame(
                sec_params,
                "Commitment Window",
                ["32 ms", "16 ms", "8 ms"],
                self._on_abcurves_commitment_sec_changed,
            )
            self._option_widgets["abcurves_commitment_ms_sec"] = self.abcurves_commitment_option_sec
            self.abcurves_commitment_option_sec.set(
                f"{self._normalize_abcurves_commitment_ms(getattr(config, 'abcurves_commitment_ms_sec', 32))} ms"
            )
            self._add_slider_in_frame(sec_params, "X Speed", "abcurves_x_speed_sec", 0.1, 5.0,
                                      float(getattr(config, "abcurves_x_speed_sec", 1.0)),
                                      self._on_abcurves_x_speed_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Y Speed", "abcurves_y_speed_sec", 0.1, 5.0,
                                      float(getattr(config, "abcurves_y_speed_sec", 1.0)),
                                      self._on_abcurves_y_speed_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Max Step", "abcurves_max_step_sec", 1.0, 100.0,
                                      float(getattr(config, "abcurves_max_step_sec", 50.0)),
                                      self._on_abcurves_max_step_sec_changed, is_float=True)
            self._add_slider_in_frame(sec_params, "Seed", "abcurves_seed_sec", 1, 9999,
                                      float(getattr(config, "abcurves_seed_sec", 7)),
                                      self._on_abcurves_seed_sec_changed)
            self._add_spacer_in_frame(sec_params)
            self._add_subtitle_in_frame(sec_params, "FOV")
            self._add_slider_in_frame(sec_params, "FOV Size", "fovsize_sec", 1, 1000,
                                      float(getattr(config, "fovsize_sec", 150)),
                                      self._on_fovsize_sec_changed)
            self._add_ads_fov_controls_in_frame(sec_params, is_sec=True)

        if current_mode_sec != "PID" and not is_simple:
            self._add_mouse_path_preview_section(is_sec=True, parent=preview_parent)
        
        # 鈹€鈹€ OFFSET (collapsible, hidden in Lite mode) 鈹€鈹€
        if not is_simple:
            sec_offset = self._create_collapsible_section(meta_parent, "Offset", initially_open=False)
            self._add_slider_in_frame(sec_offset, "X-Offset", "aim_offsetX_sec", -100, 100,
                                      float(getattr(config, "aim_offsetX_sec", 0)),
                                      self._on_aim_offsetX_sec_changed)
            self._add_slider_in_frame(sec_offset, "Y-Offset", "aim_offsetY_sec", -100, 100,
                                      float(getattr(config, "aim_offsetY_sec", 0)),
                                      self._on_aim_offsetY_sec_changed)
        
        # 鈹€鈹€ AIM TYPE (collapsible) 鈹€鈹€
        sec_aim_type = self._create_collapsible_section(meta_parent, "Aim Type", initially_open=is_bento)
        self.aim_type_option_sec = self._add_option_row_in_frame(sec_aim_type, "Target", ["head", "body", "nearest"], self._on_aim_type_sec_selected)
        self._option_widgets["aim_type_sec"] = self.aim_type_option_sec
        current_aim_type_sec = getattr(config, "aim_type_sec", "head")
        self.aim_type_option_sec.set(current_aim_type_sec)
        
        # 鈹€鈹€ ACTIVATION (collapsible) 鈹€鈹€
        sec_activation = self._create_collapsible_section(meta_parent, "Activation", initially_open=is_bento)
        current_btn_sec = self._ads_binding_to_display(getattr(config, "selected_mouse_button_sec", 2))
        self.aim_key_bind_button_sec = self._add_bind_capture_row_in_frame(
            sec_activation,
            "Keybind",
            current_btn_sec,
            lambda: self._start_aim_key_capture(is_sec=True),
        )
        
        # Activation Type
        activation_types = ["Hold to Enable", "Hold to Disable", "Toggle", "Press to Enable"]
        activation_type_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
            "Press to Enable": "use_enable"
        }
        self.aimbot_activation_type_option_sec = self._add_option_row_in_frame(sec_activation, "Type", activation_types, self._on_aimbot_activation_type_sec_selected)
        self._option_widgets["aimbot_activation_type_sec"] = self.aimbot_activation_type_option_sec
        current_activation_type_sec = getattr(config, "aimbot_activation_type_sec", "hold_enable")
        # 鍙嶅悜鏄犲皠锛氬緸閰嶇疆鍊兼壘鍒伴’绀哄悕绋?
        for display_name, config_value in activation_type_map.items():
            if config_value == current_activation_type_sec:
                self.aimbot_activation_type_option_sec.set(display_name)
                break
        else:
            self.aimbot_activation_type_option_sec.set("Hold to Enable")

        current_ads_key_sec = self._ads_binding_to_display(getattr(config, "ads_key_sec", "Right Mouse Button"))
        self.ads_key_bind_button_sec = self._add_bind_capture_row_in_frame(
            sec_activation,
            "ADS Keybind",
            current_ads_key_sec,
            lambda: self._start_ads_key_capture(is_sec=True),
        )
        self.ads_key_type_option_sec = self._add_option_row_in_frame(
            sec_activation,
            "ADS Key Type",
            list(ADS_KEY_TYPE_DISPLAY_TO_VALUE.keys()),
            self._on_ads_key_type_sec_selected,
        )
        self._option_widgets["ads_key_type_sec"] = self.ads_key_type_option_sec
        current_ads_key_type_sec = str(getattr(config, "ads_key_type_sec", "hold")).strip().lower()
        self.ads_key_type_option_sec.set(
            ADS_KEY_TYPE_VALUE_TO_DISPLAY.get(current_ads_key_type_sec, "Hold")
        )
        if is_simple:
            self._add_lite_mode_hint_card(
                meta_parent,
                "Offset fine-tuning, Anti-Smoke & Live Mouse Path Preview are hidden in Lite mode.",
            )

    def _show_tb_tab(self):
        self._active_tab_name = "Trigger"
        self._clear_content()
        self._add_title("Triggerbot")

        current_trigger_type = str(getattr(config, "trigger_type", "current")).strip().lower()
        if current_trigger_type not in TRIGGER_TYPE_DISPLAY:
            current_trigger_type = "current"
            config.trigger_type = current_trigger_type

        sec_core = self._create_collapsible_section(self.content_frame, "Core", initially_open=True)
        self.var_enabletb = tk.BooleanVar(value=getattr(config, "enabletb", False))
        self._add_switch_in_frame(sec_core, "Enable Triggerbot", self.var_enabletb, self._on_enabletb_changed)
        self._checkbox_vars["enabletb"] = self.var_enabletb

        self.trigger_type_option = self._add_option_row_in_frame(
            sec_core,
            "Trigger Type",
            list(TRIGGER_TYPE_DISPLAY.values()),
            self._on_trigger_type_selected,
        )
        self._option_widgets["trigger_type"] = self.trigger_type_option
        self.trigger_type_option.set(TRIGGER_TYPE_DISPLAY.get(current_trigger_type, "Classic Trigger"))

        if current_trigger_type == "rgb":
            sec_rgb = self._create_collapsible_section(self.content_frame, "RGB Parameters", initially_open=True)

            self._add_slider_in_frame(
                sec_rgb,
                "FOV Size",
                "tbfovsize",
                1,
                300,
                float(getattr(config, "tbfovsize", 70)),
                self._on_tbfovsize_changed,
            )
            self._add_trigger_ads_fov_controls_in_frame(sec_rgb)

            self.rgb_color_profile_option = self._add_option_row_in_frame(
                sec_rgb,
                "RGB Preset",
                list(RGB_TRIGGER_PROFILE_DISPLAY.values()),
                self._on_rgb_color_profile_selected,
            )
            self._option_widgets["rgb_color_profile"] = self.rgb_color_profile_option
            current_rgb_profile = str(getattr(config, "rgb_color_profile", "purple")).strip().lower()
            if current_rgb_profile not in RGB_TRIGGER_PROFILE_DISPLAY:
                current_rgb_profile = "purple"
                config.rgb_color_profile = "purple"
            self.rgb_color_profile_option.set(
                RGB_TRIGGER_PROFILE_DISPLAY.get(current_rgb_profile, "Purple")
            )

            # Custom RGB Settings (collapsible, only show when custom is selected)
            self.custom_rgb_section, self.custom_rgb_container = self._create_collapsible_section(
                sec_rgb, "Custom RGB", initially_open=True, auto_pack=False
            )
            if current_rgb_profile == "custom":
                self.custom_rgb_container.pack(fill="x", pady=(5, 0))

            # R, G, B sliders
            self._add_slider_in_frame(
                self.custom_rgb_section,
                "R",
                "rgb_custom_r",
                0,
                255,
                int(getattr(config, "rgb_custom_r", 161)),
                lambda v: self._on_rgb_custom_changed("rgb_custom_r", v),
            )
            self._add_slider_in_frame(
                self.custom_rgb_section,
                "G",
                "rgb_custom_g",
                0,
                255,
                int(getattr(config, "rgb_custom_g", 69)),
                lambda v: self._on_rgb_custom_changed("rgb_custom_g", v),
            )
            self._add_slider_in_frame(
                self.custom_rgb_section,
                "B",
                "rgb_custom_b",
                0,
                255,
                int(getattr(config, "rgb_custom_b", 163)),
                lambda v: self._on_rgb_custom_changed("rgb_custom_b", v),
            )

            # Color preview frame
            preview_frame = ctk.CTkFrame(self.custom_rgb_section, fg_color="transparent")
            preview_frame.pack(fill="x", pady=(10, 5))
            
            ctk.CTkLabel(
                preview_frame,
                text="Color Preview",
                font=FONT_MAIN,
                text_color=COLOR_TEXT
            ).pack(side="left")
            
            # Calculate initial RGB color hex
            r = max(0, min(255, int(getattr(config, "rgb_custom_r", 161))))
            g = max(0, min(255, int(getattr(config, "rgb_custom_g", 69))))
            b = max(0, min(255, int(getattr(config, "rgb_custom_b", 163))))
            initial_color_hex = f"#{r:02x}{g:02x}{b:02x}"
            
            # Color preview box
            self.rgb_color_preview = ctk.CTkFrame(
                preview_frame,
                width=100,
                height=30,
                corner_radius=4,
                fg_color=initial_color_hex,
                border_width=1,
                border_color=COLOR_BORDER
            )
            self.rgb_color_preview.pack(side="right", padx=(10, 0))

            self._add_range_slider_in_frame(
                sec_rgb,
                "Delay Range (s)",
                "rgb_tbdelay",
                0.0,
                1.0,
                float(getattr(config, "rgb_tbdelay_min", 0.08)),
                float(getattr(config, "rgb_tbdelay_max", 0.15)),
                self._on_rgb_tbdelay_range_changed,
                is_float=True,
            )
            self._add_range_slider_in_frame(
                sec_rgb,
                "Hold Range (ms)",
                "rgb_tbhold",
                5,
                500,
                float(getattr(config, "rgb_tbhold_min", 40)),
                float(getattr(config, "rgb_tbhold_max", 60)),
                self._on_rgb_tbhold_range_changed,
                is_float=False,
            )
            self._add_range_slider_in_frame(
                sec_rgb,
                "Cooldown Range (s)",
                "rgb_tbcooldown",
                0.0,
                5.0,
                float(getattr(config, "rgb_tbcooldown_min", 0.0)),
                float(getattr(config, "rgb_tbcooldown_max", 0.0)),
                self._on_rgb_tbcooldown_range_changed,
                is_float=True,
            )
        else:
            sec_params = self._create_collapsible_section(self.content_frame, "Parameters", initially_open=True)
            self._add_slider_in_frame(
                sec_params,
                "FOV Size",
                "tbfovsize",
                1,
                300,
                float(getattr(config, "tbfovsize", 70)),
                self._on_tbfovsize_changed,
            )
            self._add_trigger_ads_fov_controls_in_frame(sec_params)
            self._add_range_slider_in_frame(
                sec_params,
                "Delay Range (s)",
                "tbdelay",
                0.0,
                1.0,
                float(getattr(config, "tbdelay_min", 0.08)),
                float(getattr(config, "tbdelay_max", 0.15)),
                self._on_tbdelay_range_changed,
                is_float=True,
            )
            self._add_range_slider_in_frame(
                sec_params,
                "Hold Range (ms)",
                "tbhold",
                5,
                500,
                float(getattr(config, "tbhold_min", 40)),
                float(getattr(config, "tbhold_max", 60)),
                self._on_tbhold_range_changed,
                is_float=False,
            )

            sec_conditions = self._create_collapsible_section(
                self.content_frame,
                "Trigger Conditions",
                initially_open=False,
            )
            self._add_slider_in_frame(
                sec_conditions,
                "Min Pixels",
                "trigger_min_pixels",
                1,
                200,
                int(getattr(config, "trigger_min_pixels", 4)),
                self._on_trigger_min_pixels_changed,
                is_float=False,
            )
            self._add_slider_in_frame(
                sec_conditions,
                "Min Ratio",
                "trigger_min_ratio",
                0.0,
                1.0,
                float(getattr(config, "trigger_min_ratio", 0.03)),
                self._on_trigger_min_ratio_changed,
                is_float=True,
            )
            self._add_slider_in_frame(
                sec_conditions,
                "Confirm Frames",
                "trigger_confirm_frames",
                1,
                10,
                int(getattr(config, "trigger_confirm_frames", 2)),
                self._on_trigger_confirm_frames_changed,
                is_float=False,
            )

            sec_burst = self._create_collapsible_section(self.content_frame, "Burst Settings", initially_open=False)
            self._add_range_slider_in_frame(
                sec_burst,
                "Cooldown Range (s)",
                "tbcooldown",
                0.0,
                5.0,
                float(getattr(config, "tbcooldown_min", 0.0)),
                float(getattr(config, "tbcooldown_max", 0.0)),
                self._on_tbcooldown_range_changed,
                is_float=True,
            )
            self._add_range_slider_in_frame(
                sec_burst,
                "Burst Count Range",
                "tbburst_count",
                1,
                10,
                int(getattr(config, "tbburst_count_min", 1)),
                int(getattr(config, "tbburst_count_max", 1)),
                self._on_tbburst_count_range_changed,
                is_float=False,
            )
            self._add_range_slider_in_frame(
                sec_burst,
                "Burst Interval Range (ms)",
                "tbburst_interval",
                0,
                500,
                float(getattr(config, "tbburst_interval_min", 0.0)),
                float(getattr(config, "tbburst_interval_max", 0.0)),
                self._on_tbburst_interval_range_changed,
                is_float=True,
            )

        sec_activation = self._create_collapsible_section(self.content_frame, "Activation", initially_open=False)
        current_tb_btn = self._ads_binding_to_display(getattr(config, "selected_tb_btn", 3))
        self.tb_key_bind_button = self._add_bind_capture_row_in_frame(
            sec_activation,
            "Keybind",
            current_tb_btn,
            self._start_trigger_key_capture,
        )

        trigger_activation_types = ["Hold to Enable", "Hold to Disable", "Toggle"]
        self.trigger_activation_type_option = self._add_option_row_in_frame(
            sec_activation,
            "Trigger Mode",
            trigger_activation_types,
            self._on_trigger_activation_type_selected,
        )
        self._option_widgets["trigger_activation_type"] = self.trigger_activation_type_option
        current_trigger_activation_type = str(
            getattr(config, "trigger_activation_type", "hold_enable")
        ).strip().lower()
        trigger_activation_display = {
            "hold_enable": "Hold to Enable",
            "hold_disable": "Hold to Disable",
            "toggle": "Toggle",
        }
        self.trigger_activation_type_option.set(
            trigger_activation_display.get(current_trigger_activation_type, "Hold to Enable")
        )

        current_trigger_ads_key = self._ads_binding_to_display(
            getattr(config, "trigger_ads_key", "Right Mouse Button")
        )
        self.trigger_ads_key_bind_button = self._add_bind_capture_row_in_frame(
            sec_activation,
            "ADS Keybind",
            current_trigger_ads_key,
            self._start_trigger_ads_key_capture,
        )
        self.trigger_ads_key_type_option = self._add_option_row_in_frame(
            sec_activation,
            "ADS Key Type",
            list(ADS_KEY_TYPE_DISPLAY_TO_VALUE.keys()),
            self._on_trigger_ads_key_type_selected,
        )
        self._option_widgets["trigger_ads_key_type"] = self.trigger_ads_key_type_option
        current_trigger_ads_key_type = str(
            getattr(config, "trigger_ads_key_type", "hold")
        ).strip().lower()
        self.trigger_ads_key_type_option.set(
            ADS_KEY_TYPE_VALUE_TO_DISPLAY.get(current_trigger_ads_key_type, "Hold")
        )

        if self._supports_trigger_strafe_ui():
            sec_strafe_helper = self._create_collapsible_section(
                self.content_frame,
                "Strafe Helper",
                initially_open=False,
            )
            self.trigger_strafe_mode_option = self._add_option_row_in_frame(
                sec_strafe_helper,
                "Mode",
                list(TRIGGER_STRAFE_MODE_DISPLAY.values()),
                self._on_trigger_strafe_mode_selected,
            )
            self._option_widgets["trigger_strafe_mode"] = self.trigger_strafe_mode_option
            current_strafe_mode = str(getattr(config, "trigger_strafe_mode", "off")).strip().lower()
            if current_strafe_mode not in TRIGGER_STRAFE_MODE_DISPLAY:
                current_strafe_mode = "off"
                config.trigger_strafe_mode = "off"
            self.trigger_strafe_mode_option.set(
                TRIGGER_STRAFE_MODE_DISPLAY.get(current_strafe_mode, "Off")
            )

            if current_strafe_mode == "auto":
                self._add_slider_in_frame(
                    sec_strafe_helper,
                    "Auto Lead (ms)",
                    "trigger_strafe_auto_lead_ms",
                    0,
                    50,
                    int(getattr(config, "trigger_strafe_auto_lead_ms", 8)),
                    self._on_trigger_strafe_auto_lead_ms_changed,
                    is_float=False,
                )
            elif current_strafe_mode == "manual_wait":
                self._add_slider_in_frame(
                    sec_strafe_helper,
                    "Neutral Wait (ms)",
                    "trigger_strafe_manual_neutral_ms",
                    0,
                    300,
                    int(getattr(config, "trigger_strafe_manual_neutral_ms", 0)),
                    self._on_trigger_strafe_manual_neutral_ms_changed,
                    is_float=False,
                )
        else:
            config.trigger_strafe_mode = "off"

    def _show_magnet_trigger_tab(self):
        from src.ui_tabs.magnet_trigger_tab import build_magnet_trigger_tab

        build_magnet_trigger_tab(self)

    def _show_rcs_tab(self):
        """椤ず RCS 瑷疆妯欑堡"""
        self._active_tab_name = "RCS"
        self._clear_content()
        self._add_title("RCS (Recoil Control System)")
        
        # RCS 闁嬮棞
        self.var_enablercs = tk.BooleanVar(value=getattr(config, "enablercs", False))
        self._add_switch("Enable RCS", self.var_enablercs, self._on_enablercs_changed)
        self._checkbox_vars["enablercs"] = self.var_enablercs

        current_rcs_key = self._ads_binding_to_display(getattr(config, "rcs_keybind", 0))
        self.rcs_key_bind_button = self._add_bind_capture_row_in_frame(
            self.content_frame,
            "Keybind",
            current_rcs_key,
            self._start_rcs_key_capture,
        )
        
        self._add_spacer()
        self._add_subtitle("PARAMETERS")
        
        # Pull Speed (鍠粦濉?
        self._add_slider(
            "Pull Speed", 
            "rcs_pull_speed", 
            1, 20,
            int(getattr(config, "rcs_pull_speed", 10)),
            self._on_rcs_pull_speed_changed,
            is_float=False
        )
        
        # Activation Delay (鍠粦濉?
        self._add_slider(
            "Activation Delay (ms)", 
            "rcs_activation_delay", 
            50, 500,
            int(getattr(config, "rcs_activation_delay", 100)),
            self._on_rcs_activation_delay_changed,
            is_float=False
        )
        
        # Rapid Click Threshold (鍠粦濉?
        self._add_slider(
            "Rapid Click Threshold (ms)", 
            "rcs_rapid_click_threshold", 
            100, 1000,
            int(getattr(config, "rcs_rapid_click_threshold", 200)),
            self._on_rcs_rapid_click_threshold_changed,
            is_float=False
        )
        
        self._add_spacer()
        self._add_subtitle("Y-AXIS RELEASE")
        
        # Release Y-Axis on Fire 闁嬮棞
        self.var_rcs_release_y_enabled = tk.BooleanVar(value=getattr(config, "rcs_release_y_enabled", False))
        self._add_switch("Release Y-Axis on Fire", self.var_rcs_release_y_enabled, self._on_rcs_release_y_enabled_changed)
        self._checkbox_vars["rcs_release_y_enabled"] = self.var_rcs_release_y_enabled
        
        # Release Duration (鍠粦濉?
        self._add_slider(
            "Release Duration (s)", 
            "rcs_release_y_duration", 
            0.1, 5.0,
            float(getattr(config, "rcs_release_y_duration", 1.0)),
            self._on_rcs_release_y_duration_changed,
            is_float=True
        )

    def _show_config_tab(self):
        self._active_tab_name = "Config"
        self._clear_content()
        self._add_title("Configuration")

        os.makedirs(str(get_configs_dir()), exist_ok=True)

        columns = ctk.CTkFrame(self.content_frame, fg_color="transparent")
        columns.pack(fill="both", expand=True)
        columns.grid_columnconfigure(0, weight=1)
        columns.grid_columnconfigure(1, weight=1)

        left_col = ctk.CTkFrame(columns, fg_color=COLOR_SURFACE, corner_radius=6)
        left_col.grid(row=0, column=0, sticky="nsew", padx=(0, 6), pady=4)
        right_col = ctk.CTkFrame(columns, fg_color=COLOR_SURFACE, corner_radius=6)
        right_col.grid(row=0, column=1, sticky="nsew", padx=(6, 0), pady=4)

        ctk.CTkLabel(
            left_col, text=t("PROFILE MANAGER"), font=("Roboto", 11, "bold"), text_color=COLOR_TEXT_DIM
        ).pack(anchor="w", padx=12, pady=(10, 4))

        self.config_option = ctk.CTkOptionMenu(
            left_col,
            values=[],
            command=self._on_config_selected_with_diff,
            fg_color=COLOR_BG,
            button_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=FONT_MAIN,
        )
        self.config_option.pack(fill="x", padx=12, pady=6)

        btn_frame = ctk.CTkFrame(left_col, fg_color="transparent")
        btn_frame.pack(fill="x", padx=12, pady=6)
        self._add_text_button(btn_frame, "SAVE", self._save_config).pack(side="left", padx=(0, 6))
        self._add_text_button(btn_frame, "LOAD FULL", self._load_selected_config).pack(side="left", padx=(0, 6))
        self._add_text_button(btn_frame, "LOAD AIM", self._load_selected_config_aim_only).pack(side="left", padx=(0, 6))
        self._add_text_button(btn_frame, "DEL", self._delete_selected_config).pack(side="left", padx=(0, 6))
        self._add_text_button(btn_frame, "NEW", self._save_new_config).pack(side="left", padx=(0, 6))

        io_frame = ctk.CTkFrame(left_col, fg_color="transparent")
        io_frame.pack(fill="x", padx=12, pady=(0, 6))
        self._add_text_button(io_frame, "EXPORT", self._export_selected_config).pack(side="left", padx=(0, 6))
        self._add_text_button(io_frame, "IMPORT", self._import_config_file).pack(side="left", padx=(0, 6))
        self._add_text_button(io_frame, "PIN / UNPIN", self._toggle_pin_selected_profile).pack(side="left")

        hk_row = ctk.CTkFrame(left_col, fg_color="transparent")
        hk_row.pack(fill="x", padx=12, pady=(4, 8))
        ctk.CTkLabel(hk_row, text=t("Cycle Pinned Hotkey"), font=FONT_MAIN, text_color=COLOR_TEXT_DIM).pack(side="left")
        hk_opt = ctk.CTkOptionMenu(
            hk_row,
            values=["Off", "F5", "F6", "F7", "F8", "F9"],
            command=self._on_profile_cycle_hotkey_changed,
            fg_color=COLOR_BG,
            button_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=FONT_MAIN,
            width=85,
        )
        hk_opt.set(str(getattr(config, "profile_cycle_hotkey", "F8") or "F8"))
        hk_opt.pack(side="right")

        self.config_log = ctk.CTkTextbox(
            left_col,
            height=90,
            fg_color=COLOR_BG,
            text_color=COLOR_TEXT_DIM,
            font=("Consolas", 10),
            corner_radius=4,
        )
        self.config_log.pack(fill="both", expand=True, padx=12, pady=(4, 12))

        ctk.CTkLabel(
            right_col, text=t("PROFILE DIFF & SCOPE"), font=("Roboto", 11, "bold"), text_color=COLOR_TEXT_DIM
        ).pack(anchor="w", padx=12, pady=(10, 4))
        self.config_diff_box = ctk.CTkTextbox(
            right_col,
            height=220,
            fg_color=COLOR_BG,
            text_color=COLOR_TEXT,
            font=("Consolas", 10),
            corner_radius=4,
        )
        self.config_diff_box.pack(fill="both", expand=True, padx=12, pady=(4, 12))

        self._refresh_config_list()
        self._refresh_config_diff_inspector()
        self.after(100, self._maybe_prompt_clipboard_config_import)

    def _show_debug_tab(self):
        """椤ず Debug tab - 椤ず婊戦紶绉诲嫊鍜岄粸鎿婃棩瑾?"""
        self._active_tab_name = "Debug"
        self._clear_content()
        self._add_title("Debug")

        # 144Hz Pipeline Profiler & Pre-Flight Section
        self._add_subtitle("144HZ PIPELINE PROFILER (6.94MS BUDGET)")
        prof_frame = ctk.CTkFrame(self.content_frame, fg_color=COLOR_SURFACE, corner_radius=6)
        prof_frame.pack(fill="x", pady=(0, 10))
        self.debug_profiler_label = ctk.CTkLabel(
            prof_frame,
            text="Grab: -- ms | Detect: -- ms | Aim: -- ms | Budget: --% | Lag: -- ms",
            font=("Consolas", 11),
            text_color="#38BDF8",
            anchor="w",
        )
        self.debug_profiler_label.pack(fill="x", padx=12, pady=(8, 4))
        self.debug_preflight_label = ctk.CTkLabel(
            prof_frame,
            text="Pre-Flight: Checking Capture & Hardware...",
            font=("Consolas", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
        )
        self.debug_preflight_label.pack(fill="x", padx=12, pady=(0, 8))
        self._refresh_debug_profiler_card()

        # Mouse Input Debug Section
        self._add_subtitle("MOUSE INPUT DEBUG")
        
        # Enable switch (use existing var to preserve state)
        if not hasattr(self, 'debug_mouse_input_var'):
            self.debug_mouse_input_var = tk.BooleanVar(value=False)
        debug_switch = self._add_switch(
            "Enable Mouse Input Debug",
            self.debug_mouse_input_var,
            self._on_debug_mouse_input_changed
        )
        
        # Button status display container
        self.debug_mouse_frame = ctk.CTkFrame(self.content_frame, fg_color=COLOR_SURFACE, corner_radius=0)
        self.debug_mouse_frame.pack(fill="x", pady=10)
        
        # Create button status display
        self.debug_button_widgets = {}
        button_names = {
            0: "Left Button",
            1: "Right Button",
            2: "Middle Button",
            3: "Side Button 4",
            4: "Side Button 5"
        }
        
        for idx, name in button_names.items():
            btn_frame = ctk.CTkFrame(self.debug_mouse_frame, fg_color="transparent")
            btn_frame.pack(fill="x", padx=10, pady=5)
            
            # Button name
            name_label = ctk.CTkLabel(
                btn_frame,
                text=name,
                font=FONT_MAIN,
                text_color=COLOR_TEXT,
                width=120,
                anchor="w"
            )
            name_label.pack(side="left", padx=5)
            
            # Status indicator (circle)
            state_indicator = ctk.CTkLabel(
                btn_frame,
                text="●",
                font=("Arial", 16),
                text_color="#CF6679",  # Red (not pressed)
                width=30
            )
            state_indicator.pack(side="left", padx=5)
            
            # Count display
            count_label = ctk.CTkLabel(
                btn_frame,
                text="Count: 0",
                font=FONT_MAIN,
                text_color=COLOR_TEXT_DIM,
                anchor="w"
            )
            count_label.pack(side="left", padx=5, fill="x", expand=True)
            
            # Reset button
            reset_btn = ctk.CTkButton(
                btn_frame,
                text="Reset",
                width=60,
                height=25,
                fg_color=COLOR_BORDER,
                hover_color=COLOR_SURFACE,
                text_color=COLOR_TEXT,
                font=("Roboto", 9),
                command=lambda i=idx: self._reset_button_count(i)
            )
            reset_btn.pack(side="right", padx=5)
            
            self.debug_button_widgets[idx] = {
                "state_indicator": state_indicator,
                "count_label": count_label
            }
            
            # Restore button count from monitor (preserve state when switching tabs)
            try:
                count = self.mouse_input_monitor.get_button_count(idx)
                count_label.configure(text=f"Count: {count}")
            except Exception:
                pass
        
        # Reset all button
        reset_all_frame = ctk.CTkFrame(self.debug_mouse_frame, fg_color="transparent")
        reset_all_frame.pack(fill="x", padx=10, pady=5)
        
        reset_all_btn = ctk.CTkButton(
            reset_all_frame,
            text="Reset All Counts",
            width=120,
            height=30,
            fg_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT,
            font=FONT_MAIN,
            command=self._reset_all_button_counts
        )
        reset_all_btn.pack(side="right", padx=5)
        
        # Restore visibility state based on switch state
        if self.debug_mouse_input_var.get():
            self.debug_mouse_frame.pack(fill="x", pady=10)
            # Ensure monitor is enabled
            self.mouse_input_monitor.enable()
        else:
            self.debug_mouse_frame.pack_forget()
        
        # Debug Log Section
        self._add_spacer()
        self._add_subtitle("DEBUG LOG")
        
        # Control button area
        control_frame = ctk.CTkFrame(self.content_frame, fg_color="transparent")
        control_frame.pack(fill="x", pady=10)
        
        # Clear log button
        clear_btn = self._add_text_button(control_frame, "Clear Log", self._clear_debug_log)
        clear_btn.pack(side="left", padx=(0, 10))

        # Log count label
        self.debug_log_count_label = ctk.CTkLabel(
            control_frame,
            text="Log Count: 0",
            font=FONT_MAIN,
            text_color=COLOR_TEXT_DIM
        )
        self.debug_log_count_label.pack(side="left", padx=10)
        
        # Log display area
        self.debug_log_textbox = ctk.CTkTextbox(
            self.content_frame,
            height=400,
            fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT,
            font=("Consolas", 10),
            corner_radius=0
        )
        self.debug_log_textbox.pack(fill="both", expand=True, pady=10)

    def _open_webmenu(self):
        ensure_running = getattr(self, "_ensure_webmenu_running", None)
        if callable(ensure_running):
            ok = bool(ensure_running())
            if not ok:
                log_print("[UI] WebMenu failed to start.")
                return

        host = str(getattr(config, "webmenu_host", "127.0.0.1")).strip() or "127.0.0.1"
        if host in ("0.0.0.0", "::"):
            host = "127.0.0.1"
        try:
            port = int(getattr(config, "webmenu_port", 8765))
        except Exception:
            port = 8765
        port = max(1, min(65535, port))
        url = f"http://{host}:{port}"
        try:
            webbrowser.open(url, new=2)
            if not bool(getattr(config, "webmenu_enabled", False)):
                log_print(f"[UI] WebMenu is disabled in config. URL opened anyway: {url}")
        except Exception as e:
            log_print(f"[UI] Failed to open WebMenu URL: {e}")
        
        # Initialize log display
        self._update_debug_log()

    # --- 妤电啊绲勪欢妲嬪缓鍣?---

    def _add_title(self, text):
        ctk.CTkLabel(self.content_frame, text=t(text), font=FONT_TITLE, text_color=COLOR_TEXT).pack(anchor="w", pady=(0, 20))

    def _add_subtitle(self, text):
        ctk.CTkLabel(self.content_frame, text=heading(text), font=("Roboto", 10, "bold"), text_color=COLOR_TEXT_DIM).pack(anchor="w", pady=(10, 5))

    def _add_subtitle_in_frame(self, parent, text):
        ctk.CTkLabel(parent, text=heading(text), font=("Roboto", 10, "bold"), text_color=COLOR_TEXT_DIM).pack(anchor="w", pady=(10, 5))
    
    def _add_spacer_in_frame(self, parent):
        """鍦ㄦ寚瀹?frame 涓坊鍔犻枔璺?"""
        ctk.CTkFrame(parent, height=1, fg_color="transparent").pack(pady=5)
    
    def _create_tooltip(self, widget, text):
        """
        鐐?widget 鍓靛缓 tooltip
        
        Args:
            widget: 瑕佺秮瀹?tooltip 鐨?widget
            text: tooltip 鏂囧瓧鍏у
        """
        tooltip_window = [None]  # 浣跨敤鍒楄〃浠ヤ究鍦ㄥ祵濂楀嚱鏁镐腑淇敼
        
        def show_tooltip(event):
            if tooltip_window[0] is not None:
                return
            
            # 鐛插彇榧犳浣嶇疆
            x = event.x_root + 10
            y = event.y_root + 10
            
            # 鍓靛缓 tooltip 绐楀彛
            tooltip_win = ctk.CTkToplevel(widget)
            tooltip_win.overrideredirect(True)
            tooltip_win.attributes("-topmost", True)
            tooltip_win.configure(fg_color=COLOR_BG)
            
            # 鍓靛缓 tooltip 鍏у
            tooltip_frame = ctk.CTkFrame(tooltip_win, fg_color=COLOR_SURFACE, corner_radius=4)
            tooltip_frame.pack(fill="both", expand=True, padx=1, pady=1)
            
            tooltip_label = ctk.CTkLabel(
                tooltip_frame,
                text=t(text),
                font=("Roboto", 12.5),
                text_color=COLOR_TEXT,
                justify="left",
                anchor="w",
                wraplength=400
            )
            tooltip_label.pack(anchor="w", padx=12, pady=10)
            
            # 鏇存柊绐楀彛澶у皬涓﹁ō缃綅缃?
            tooltip_win.update_idletasks()
            tooltip_win.geometry(f"+{x}+{y}")
            
            tooltip_window[0] = tooltip_win
        
        def hide_tooltip(event):
            if tooltip_window[0] is not None:
                try:
                    tooltip_window[0].destroy()
                except:
                    pass
                tooltip_window[0] = None
        
        widget.bind("<Enter>", show_tooltip)
        widget.bind("<Leave>", hide_tooltip)

    def _get_collapsible_state_key(self, title, state_key=None):
        tab_key = str(getattr(self, "_active_tab_name", "General")).strip().lower().replace(" ", "_")
        section_key = str(state_key or title).strip().lower().replace(" ", "_")
        return f"{tab_key}:{section_key}"

    def _set_collapsible_state(self, cache_key, is_open):
        self._collapsible_section_states[str(cache_key)] = bool(is_open)
        config.ui_collapsible_states = dict(self._collapsible_section_states)

    def _create_collapsible_section(self, parent, title, initially_open=True, auto_pack=True, tooltip_text=None, state_key=None):
        """
        建立可展開/收起的 section (Bento mode 呈現圓角卡片，Classic/Neon 維持原有樣式)。
        """
        cache_key = self._get_collapsible_state_key(title, state_key=state_key)
        initial_open_state = bool(self._collapsible_section_states.get(cache_key, initially_open))
        is_open = [initial_open_state]

        if self._is_hud_mode():
            container = ctk.CTkFrame(
                parent,
                fg_color="#090D13",
                corner_radius=4,
                border_width=1,
                border_color="#15232D",
            )
            if auto_pack:
                container.pack(fill="x", pady=(0, 8))

            header = ctk.CTkFrame(container, fg_color="transparent", height=32, corner_radius=0)
            header.pack(fill="x", padx=10, pady=(4, 2))
            header.pack_propagate(False)

            title_label = ctk.CTkLabel(
                header,
                text=f"// {heading(title)}",
                font=("Consolas", 10, "bold"),
                text_color="#00F0FF",
                anchor="w",
            )
            title_label.pack(side="left")

            if tooltip_text:
                tooltip_icon = ctk.CTkLabel(
                    header,
                    text="[?]",
                    font=("Consolas", 9, "bold"),
                    text_color="#64748B",
                    cursor="hand2",
                )
                tooltip_icon.pack(side="left", padx=(6, 0))
                self._create_tooltip(tooltip_icon, tooltip_text)

            arrow_label = ctk.CTkLabel(
                header,
                text="[-]" if initial_open_state else "[+]",
                font=("Consolas", 9, "bold"),
                text_color="#64748B",
                width=24,
            )
            arrow_label.pack(side="right")

            sep = ctk.CTkFrame(container, height=1, fg_color="#132029")
            content = ctk.CTkFrame(container, fg_color="transparent")

            def toggle(_event=None):
                if is_open[0]:
                    sep.pack_forget()
                    content.pack_forget()
                    arrow_label.configure(text="[+]")
                    is_open[0] = False
                    self._set_collapsible_state(cache_key, False)
                else:
                    sep.pack(fill="x", padx=10, pady=(0, 4))
                    content.pack(fill="x", padx=12, pady=(5, 10))
                    arrow_label.configure(text="[-]")
                    is_open[0] = True
                    self._set_collapsible_state(cache_key, True)

            header.configure(cursor="hand2")
            for w in (header, title_label, arrow_label):
                w.bind("<Button-1>", toggle)

            if initial_open_state:
                sep.pack(fill="x", padx=10, pady=(0, 4))
                content.pack(fill="x", padx=12, pady=(5, 10))
            self._set_collapsible_state(cache_key, initial_open_state)

            if auto_pack:
                return content
            return content, container

        if self._is_bento_mode():
            container = ctk.CTkFrame(
                parent,
                fg_color=COLOR_SURFACE,
                corner_radius=12,
                border_width=1,
                border_color=COLOR_BORDER,
            )
            if auto_pack:
                container.pack(fill="x", pady=(0, 10))

            header = ctk.CTkFrame(container, fg_color="transparent", height=38, corner_radius=0)
            header.pack(fill="x", padx=12, pady=(4, 2))
            header.pack_propagate(False)

            accent_bar = ctk.CTkFrame(header, width=3, height=16, fg_color=COLOR_ACCENT, corner_radius=2)
            accent_bar.pack(side="left", padx=(0, 8), pady=10)

            title_label = ctk.CTkLabel(
                header,
                text=heading(title),
                font=("Segoe UI", 11, "bold"),
                text_color="#F8FAFC",
                anchor="w",
            )
            title_label.pack(side="left")

            if tooltip_text:
                tooltip_icon = ctk.CTkLabel(
                    header,
                    text="?",
                    font=("Consolas", 10, "bold"),
                    text_color=COLOR_ACCENT,
                    width=20,
                    cursor="hand2",
                )
                tooltip_icon.pack(side="left", padx=(6, 0))
                self._create_tooltip(tooltip_icon, tooltip_text)

            arrow_label = ctk.CTkLabel(
                header,
                text="▾" if initial_open_state else "▸",
                font=("Segoe UI", 11, "bold"),
                text_color=COLOR_TEXT_DIM,
                width=20,
            )
            arrow_label.pack(side="right")

            sep = ctk.CTkFrame(container, height=1, fg_color="#1F2A3E")
            content = ctk.CTkFrame(container, fg_color="transparent")

            def toggle(_event=None):
                if is_open[0]:
                    sep.pack_forget()
                    content.pack_forget()
                    arrow_label.configure(text="▸")
                    is_open[0] = False
                    self._set_collapsible_state(cache_key, False)
                else:
                    sep.pack(fill="x", padx=12, pady=(0, 4))
                    content.pack(fill="x", padx=14, pady=(6, 12))
                    arrow_label.configure(text="▾")
                    is_open[0] = True
                    self._set_collapsible_state(cache_key, True)

            header.configure(cursor="hand2")
            for w in (header, accent_bar, title_label, arrow_label):
                w.bind("<Button-1>", toggle)

            if initial_open_state:
                sep.pack(fill="x", padx=12, pady=(0, 4))
                content.pack(fill="x", padx=14, pady=(6, 12))
            self._set_collapsible_state(cache_key, initial_open_state)

            if auto_pack:
                return content
            return content, container

        container = ctk.CTkFrame(parent, fg_color="transparent")
        if auto_pack:
            container.pack(fill="x", pady=(5, 0))
        
        content = ctk.CTkFrame(container, fg_color="transparent")
        arrow_text = "▼" if initial_open_state else "▶"
        
        header = ctk.CTkFrame(
            container,
            fg_color=COLOR_SURFACE,
            corner_radius=8,
            height=32,
            border_width=1,
            border_color=COLOR_BORDER,
        )
        header.pack(fill="x")
        header.pack_propagate(False)
        
        arrow_label = ctk.CTkLabel(
            header, text=arrow_text, font=("Consolas", 10), text_color=COLOR_ACCENT,
            width=20
        )
        arrow_label.pack(side="left", padx=(8, 0))
        
        title_label = ctk.CTkLabel(
            header, text=heading(title), font=("Consolas", 10, "bold"), text_color=COLOR_TEXT
        )
        title_label.pack(side="left", padx=(4, 0))
        
        # 如果有 tooltip 文字，添加問號圖標
        if tooltip_text:
            tooltip_icon = ctk.CTkLabel(
                header, text="?", font=("Consolas", 10, "bold"), text_color=COLOR_ACCENT,
                width=20, cursor="hand2"
            )
            tooltip_icon.pack(side="left", padx=(8, 0))
            self._create_tooltip(tooltip_icon, tooltip_text)
        
        def toggle(_event=None):
            if is_open[0]:
                content.pack_forget()
                arrow_label.configure(text="▶")
                is_open[0] = False
                self._set_collapsible_state(cache_key, False)
            else:
                content.pack(fill="x", padx=(8, 0), pady=(2, 0))
                arrow_label.configure(text="▼")
                is_open[0] = True
                self._set_collapsible_state(cache_key, True)
        
        header.bind("<Button-1>", toggle)
        arrow_label.bind("<Button-1>", toggle)
        title_label.bind("<Button-1>", toggle)
        
        if initial_open_state:
            content.pack(fill="x", padx=(8, 0), pady=(2, 0))
        self._set_collapsible_state(cache_key, initial_open_state)
        
        if auto_pack:
            return content
        else:
            return content, container

    @staticmethod
    def _compute_slider_steps(min_val, max_val, is_float: bool):
        span = max(0.0, float(max_val) - float(min_val))
        if not is_float:
            int_span = max(1, int(round(span)))
            return int_span if int_span <= 500 else None
        float_steps = int(round(span / 0.05))
        return float_steps if 20 <= float_steps <= 500 else None

    def _add_slider_in_frame(self, parent, text, key, min_val, max_val, init_val, command, is_float=False):
        """鍦ㄦ寚瀹?parent frame 涓坊鍔?slider锛堣垏 _add_slider 閭忚集涓€鑷达級"""
        frame = ctk.CTkFrame(parent, fg_color="transparent")
        frame.pack(fill="x", pady=2)
        
        header = ctk.CTkFrame(frame, fg_color="transparent")
        header.pack(fill="x")
        ctk.CTkLabel(header, text=t(text), font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        
        val_str = f"{init_val:.2f}" if is_float else f"{int(init_val)}"
        val_entry = ctk.CTkEntry(
            header, width=80, height=25, fg_color=COLOR_SURFACE,
            border_width=1, border_color=COLOR_BORDER,
            text_color=COLOR_TEXT, font=FONT_MAIN, justify="center"
        )
        val_entry.insert(0, val_str)
        val_entry.pack(side="right")
        
        slider = ctk.CTkSlider(
            frame, from_=min_val, to=max_val, number_of_steps=self._compute_slider_steps(min_val, max_val, is_float),
            fg_color=COLOR_SURFACE, progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
            height=10,
            command=lambda v: self._on_slider_changed(v, val_entry, key, command, is_float, slider, min_val, max_val)
        )
        slider.set(init_val)
        slider.pack(fill="x", pady=(2, 5))
        
        val_entry.bind("<Return>", lambda e: self._on_entry_changed(val_entry, slider, key, command, is_float, min_val, max_val))
        val_entry.bind("<FocusOut>", lambda e: self._on_entry_changed(val_entry, slider, key, command, is_float, min_val, max_val))
        
        self._register_slider(key, slider, val_entry, min_val, max_val, is_float)

    def _add_option_row_in_frame(self, parent, label_text, values, command):
        """鍦ㄦ寚瀹?parent frame 涓坊鍔?OptionMenu锛堣垏 _add_option_row 閭忚集涓€鑷达級"""
        frame = ctk.CTkFrame(parent, fg_color="transparent")
        frame.pack(fill="x", pady=5)
        frame.grid_columnconfigure(0, weight=1)
        frame.grid_columnconfigure(1, weight=0)
        ctk.CTkLabel(frame, text=t(label_text), font=FONT_MAIN, text_color=COLOR_TEXT).grid(row=0, column=0, sticky="w", padx=(0, 10))
        menu = self._add_option_menu(values, command, parent=frame)
        menu.grid(row=0, column=1, sticky="e")
        return menu

    def _add_hardware_option_row_in_frame(self, parent, label_text, values, command):
        """Hardware API row with stronger accent / 強化 Hardware API row 視覺層次"""
        frame = ctk.CTkFrame(parent, fg_color="transparent")
        frame.pack(fill="x", pady=5)
        frame.grid_columnconfigure(0, weight=1)
        frame.grid_columnconfigure(1, weight=0)
        ctk.CTkLabel(frame, text=t(label_text), font=FONT_MAIN, text_color=COLOR_TEXT).grid(
            row=0, column=0, sticky="w", padx=(0, 10)
        )
        menu = self._add_hardware_option_menu(values, command, parent=frame)
        menu.grid(row=0, column=1, sticky="e")
        return menu

    def _add_bind_capture_row_in_frame(self, parent, label_text, button_text, command):
        frame = ctk.CTkFrame(parent, fg_color="transparent")
        frame.pack(fill="x", pady=5)
        frame.grid_columnconfigure(0, weight=1)
        frame.grid_columnconfigure(1, weight=0)
        ctk.CTkLabel(frame, text=t(label_text), font=FONT_MAIN, text_color=COLOR_TEXT).grid(
            row=0, column=0, sticky="w", padx=(0, 10)
        )
        button = ctk.CTkButton(
            frame,
            text=t(str(button_text)),
            command=command,
            font=FONT_MAIN,
            text_color=COLOR_TEXT,
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_NAV_HOVER_BG,
            border_width=1,
            border_color=COLOR_BORDER,
            corner_radius=8,
            height=28,
            width=180,
        )
        button.grid(row=0, column=1, sticky="e")
        return button

    def _add_switch_in_frame(self, parent, text, variable, command):
        """鍦ㄦ寚瀹?parent frame 涓坊鍔?Switch"""
        switch = ctk.CTkSwitch(
            parent, text=t(text), variable=variable, command=command,
            progress_color=COLOR_ACCENT, fg_color=COLOR_SURFACE,
            button_color=COLOR_ACCENT, button_hover_color=COLOR_ACCENT_HOVER,
            font=FONT_MAIN, text_color=COLOR_TEXT
        )
        switch.pack(anchor="w", pady=5)
        return switch

    def _add_spacer(self):
        ctk.CTkFrame(self.content_frame, height=1, fg_color="transparent").pack(pady=5)

    def _add_switch(self, text, variable, command):
        switch = ctk.CTkSwitch(
            self.content_frame, 
            text=t(text), 
            variable=variable, 
            command=command,
            progress_color=COLOR_ACCENT,
            fg_color=COLOR_SURFACE,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            font=FONT_MAIN,
            text_color=COLOR_TEXT
        )
        switch.pack(anchor="w", pady=5)
        return switch

    def _add_slider(self, text, key, min_val, max_val, init_val, command, is_float=False):
        frame = ctk.CTkFrame(self.content_frame, fg_color="transparent")
        frame.pack(fill="x", pady=2)
        
        # 妯欑堡鑸囪几鍏ユ鍚屽湪涓€琛?
        header = ctk.CTkFrame(frame, fg_color="transparent")
        header.pack(fill="x")
        ctk.CTkLabel(header, text=t(text), font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")
        
        # 鍙法杓殑杓稿叆妗嗭紙鏇挎彌鍘熸湰鐨?Label锛?
        val_str = f"{init_val:.2f}" if is_float else f"{int(init_val)}"
        val_entry = ctk.CTkEntry(
            header, 
            width=80,
            height=25,
            fg_color=COLOR_SURFACE,
            border_width=1,
            border_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=FONT_MAIN,
            justify="center"
        )
        val_entry.insert(0, val_str)
        val_entry.pack(side="right")
        
        # Slider
        slider = ctk.CTkSlider(
            frame, 
            from_=min_val, 
            to=max_val, 
            number_of_steps=self._compute_slider_steps(min_val, max_val, is_float),
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            height=10,
            command=lambda v: self._on_slider_changed(v, val_entry, key, command, is_float, slider, min_val, max_val)
        )
        slider.set(init_val)
        slider.pack(fill="x", pady=(2, 5))
        
        # 缍佸畾杓稿叆妗嗙殑浜嬩欢
        val_entry.bind("<Return>", lambda e: self._on_entry_changed(val_entry, slider, key, command, is_float, min_val, max_val))
        val_entry.bind("<FocusOut>", lambda e: self._on_entry_changed(val_entry, slider, key, command, is_float, min_val, max_val))
        
        # 瑷诲唺 slider锛堜繚瀛?entry 寮曠敤鑰屼笉鏄?label锛?
        self._register_slider(key, slider, val_entry, min_val, max_val, is_float)
    
    def _add_range_slider_in_frame(self, parent, text, key, min_val, max_val, init_min, init_max, command, is_float=False):
        self._add_range_slider_to_parent(
            parent,
            text,
            key,
            min_val,
            max_val,
            init_min,
            init_max,
            command,
            is_float=is_float,
        )

    def _add_range_slider(self, text, key, min_val, max_val, init_min, init_max, command, is_float=False):
        self._add_range_slider_to_parent(
            self.content_frame,
            text,
            key,
            min_val,
            max_val,
            init_min,
            init_max,
            command,
            is_float=is_float,
        )

    def _add_range_slider_to_parent(
        self,
        parent,
        text,
        key,
        min_val,
        max_val,
        init_min,
        init_max,
        command,
        is_float=False,
    ):
        """Add a dual-range slider in the given parent frame."""
        frame = ctk.CTkFrame(parent, fg_color="transparent")
        frame.pack(fill="x", pady=2)

        header = ctk.CTkFrame(frame, fg_color="transparent")
        header.pack(fill="x")
        ctk.CTkLabel(header, text=t(text), font=FONT_MAIN, text_color=COLOR_TEXT).pack(side="left")

        max_str = f"{init_max:.2f}" if is_float else f"{int(init_max)}"
        max_entry = ctk.CTkEntry(
            header,
            width=70,
            height=25,
            fg_color=COLOR_SURFACE,
            border_width=1,
            border_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=("Roboto", 10),
            justify="center",
        )
        max_entry.insert(0, max_str)
        max_entry.pack(side="right", padx=2)

        ctk.CTkLabel(header, text="~", font=("Roboto", 10), text_color=COLOR_TEXT_DIM).pack(side="right")

        min_str = f"{init_min:.2f}" if is_float else f"{int(init_min)}"
        min_entry = ctk.CTkEntry(
            header,
            width=70,
            height=25,
            fg_color=COLOR_SURFACE,
            border_width=1,
            border_color=COLOR_BORDER,
            text_color=COLOR_TEXT,
            font=("Roboto", 10),
            justify="center",
        )
        min_entry.insert(0, min_str)
        min_entry.pack(side="right", padx=2)

        slider_frame = ctk.CTkFrame(frame, fg_color="transparent")
        slider_frame.pack(fill="x", pady=(2, 5))

        min_slider = ctk.CTkSlider(
            slider_frame,
            from_=min_val,
            to=max_val,
            number_of_steps=100 if is_float else int(max_val - min_val),
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            height=10,
            command=lambda v: self._on_range_slider_changed(
                v, "min", min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )
        min_slider.set(init_min)
        min_slider.pack(fill="x", pady=1)

        max_slider = ctk.CTkSlider(
            slider_frame,
            from_=min_val,
            to=max_val,
            number_of_steps=100 if is_float else int(max_val - min_val),
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            height=10,
            command=lambda v: self._on_range_slider_changed(
                v, "max", min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )
        max_slider.set(init_max)
        max_slider.pack(fill="x", pady=1)

        min_entry.bind(
            "<Return>",
            lambda e: self._on_range_entry_changed(
                min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )
        min_entry.bind(
            "<FocusOut>",
            lambda e: self._on_range_entry_changed(
                min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )
        max_entry.bind(
            "<Return>",
            lambda e: self._on_range_entry_changed(
                min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )
        max_entry.bind(
            "<FocusOut>",
            lambda e: self._on_range_entry_changed(
                min_entry, max_entry, min_slider, max_slider, key, command, is_float, min_val, max_val
            ),
        )

        if not hasattr(self, "_range_slider_widgets"):
            self._range_slider_widgets = {}
        self._range_slider_widgets[key] = {
            "min_slider": min_slider,
            "max_slider": max_slider,
            "min_entry": min_entry,
            "max_entry": max_entry,
            "min_val": min_val,
            "max_val": max_val,
            "is_float": is_float,
        }
    
    def _on_range_slider_changed(self, value, slider_type, min_entry, max_entry, min_slider, max_slider, key, command, is_float, range_min, range_max):
        """鐣剁瘎鍦嶆粦濉婃敼璁婃檪鏇存柊"""
        val = float(value) if is_float else int(round(value))
        
        if slider_type == "min":
            # 纰轰繚 min 涓嶅ぇ鏂?max
            max_val = max_slider.get()
            if is_float:
                max_val = float(max_val)
            else:
                max_val = int(round(max_val))
            
            if val > max_val:
                val = max_val
                min_slider.set(val)
            
            # 鏇存柊杓稿叆妗?
            min_entry.delete(0, "end")
            min_entry.insert(0, f"{val:.2f}" if is_float else f"{val}")
        else:  # max
            # 纰轰繚 max 涓嶅皬鏂?min
            min_val = min_slider.get()
            if is_float:
                min_val = float(min_val)
            else:
                min_val = int(round(min_val))
            
            if val < min_val:
                val = min_val
                max_slider.set(val)
            
            # 鏇存柊杓稿叆妗?
            max_entry.delete(0, "end")
            max_entry.insert(0, f"{val:.2f}" if is_float else f"{val}")
        
        # 瑾跨敤鍥炶
        min_v = min_slider.get()
        max_v = max_slider.get()
        if is_float:
            command(float(min_v), float(max_v))
        else:
            command(int(round(min_v)), int(round(max_v)))
    
    def _on_range_entry_changed(self, min_entry, max_entry, min_slider, max_slider, key, command, is_float, range_min, range_max):
        """鐣剁瘎鍦嶈几鍏ユ鏀硅畩鏅傛洿鏂版粦濉?"""
        try:
            min_val = float(min_entry.get()) if is_float else int(float(min_entry.get()))
            max_val = float(max_entry.get()) if is_float else int(float(max_entry.get()))
            
            # 闄愬埗绡勫湇
            min_val = max(range_min, min(min_val, range_max))
            max_val = max(range_min, min(max_val, range_max))
            
            # 纰轰繚 min <= max
            if min_val > max_val:
                min_val, max_val = max_val, min_val
            
            # 鏇存柊婊戝
            min_slider.set(min_val)
            max_slider.set(max_val)
            
            # 鏇存柊杓稿叆妗嗛’绀?
            min_entry.delete(0, "end")
            min_entry.insert(0, f"{min_val:.2f}" if is_float else f"{min_val}")
            max_entry.delete(0, "end")
            max_entry.insert(0, f"{max_val:.2f}" if is_float else f"{max_val}")
            
            # 瑾跨敤鍥炶
            command(min_val, max_val)
        except ValueError:
            # 鐒℃晥杓稿叆锛屾仮寰╁埌鐣跺墠婊戝鍊?
            min_val = min_slider.get()
            max_val = max_slider.get()
            if is_float:
                min_val, max_val = float(min_val), float(max_val)
            else:
                min_val, max_val = int(round(min_val)), int(round(max_val))
            
            min_entry.delete(0, "end")
            min_entry.insert(0, f"{min_val:.2f}" if is_float else f"{min_val}")
            max_entry.delete(0, "end")
            max_entry.insert(0, f"{max_val:.2f}" if is_float else f"{max_val}")

    def _on_slider_changed(self, value, entry_widget, key, command, is_float, slider, min_val, max_val):
        """鐣舵粦姊濇敼璁婃檪鏇存柊杓稿叆妗?"""
        val = float(value) if is_float else int(round(value))
        # 闄愬埗绡勫湇
        val = max(min_val, min(val, max_val))
        
        # 鏇存柊杓稿叆妗?
        entry_widget.delete(0, "end")
        entry_widget.insert(0, f"{val:.2f}" if is_float else f"{val}")
        
        # 瑾跨敤鍘熷 command
        command(val)

    def _on_entry_changed(self, entry_widget, slider, key, command, is_float, min_val, max_val):
        """鐣惰几鍏ユ鏀硅畩鏅傛洿鏂版粦姊?"""
        try:
            text = entry_widget.get()
            val = float(text) if is_float else int(float(text))
            
            # 闄愬埗绡勫湇
            val = max(min_val, min(val, max_val))
            
            # 鏇存柊婊戞
            slider.set(val)
            
            # 鏇存柊杓稿叆妗嗛’绀猴紙鏍煎紡鍖栵級
            entry_widget.delete(0, "end")
            entry_widget.insert(0, f"{val:.2f}" if is_float else f"{val}")
            
            # 瑾跨敤鍘熷 command
            command(val)
        except ValueError:
            # 濡傛灉杓稿叆鐒℃晥锛屾仮寰╁埌婊戞鐣跺墠鍊?
            current_val = slider.get()
            val = float(current_val) if is_float else int(round(current_val))
            entry_widget.delete(0, "end")
            entry_widget.insert(0, f"{val:.2f}" if is_float else f"{val}")

    def _add_option_menu(self, values, command, parent=None):
        """鍓靛缓鐛ㄧ珛鐨?OptionMenu"""
        target_parent = parent if parent else self.content_frame
        return ctk.CTkOptionMenu(
            target_parent,
            values=values,
            command=command,
            fg_color=COLOR_SURFACE,
            button_color=COLOR_BORDER,
            button_hover_color=COLOR_ACCENT,
            text_color=COLOR_TEXT,
            font=FONT_MAIN,
            dropdown_fg_color=COLOR_SURFACE,
            dropdown_hover_color=COLOR_NAV_HOVER_BG,
            dropdown_text_color=COLOR_TEXT,
            corner_radius=8,
            height=28,
            width=180
        )

    def _add_option_row(self, label_text, values, command):
        """鍓靛缓甯舵绫ょ殑琛屽収 OptionMenu"""
        frame = ctk.CTkFrame(self.content_frame, fg_color="transparent")
        frame.pack(fill="x", pady=5)
        
        frame.grid_columnconfigure(0, weight=1)
        frame.grid_columnconfigure(1, weight=0)
        
        # Label
        ctk.CTkLabel(frame, text=t(label_text), font=FONT_MAIN, text_color=COLOR_TEXT).grid(row=0, column=0, sticky="w", padx=(0, 10))
        
        # OptionMenu (Parent is row frame)
        menu = self._add_option_menu(values, command, parent=frame)
        menu.grid(row=0, column=1, sticky="e")
        return menu

    def _add_text_button(self, parent, text, command):
        return ctk.CTkButton(
            parent,
            text=t(text),
            font=("Consolas", 10, "bold"),
            text_color=COLOR_TEXT,
            fg_color=COLOR_SURFACE,
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_NAV_HOVER_BG,
            height=28,
            corner_radius=8,
            command=command
        )

    def _add_hardware_action_button(self, parent, text, command):
        """Hardware API action button / 給 Hardware API 使用的 accent button"""
        btn = ctk.CTkButton(
            parent,
            text=t(text),
            font=("Consolas", 10, "bold"),
            text_color=COLOR_HARDWARE_BUTTON_TEXT,
            fg_color=COLOR_HARDWARE_BUTTON_BG,
            border_width=1,
            border_color=COLOR_HARDWARE_INPUT_BORDER,
            hover_color=COLOR_HARDWARE_BUTTON_HOVER,
            height=28,
            corner_radius=8,
            command=command,
        )
        if command == self._test_mouse_move:
            btn._allow_during_runtime = True
        return btn

    def _add_hardware_option_menu(self, values, command, parent=None):
        """Hardware API option menu / 強調色更明顯的下拉選單"""
        target_parent = parent if parent else self.content_frame
        return ctk.CTkOptionMenu(
            target_parent,
            values=values,
            command=command,
            fg_color=COLOR_HARDWARE_INPUT_BG,
            button_color=COLOR_HARDWARE_INPUT_BORDER,
            button_hover_color=COLOR_HARDWARE_INPUT_HOVER,
            text_color=COLOR_HARDWARE_BUTTON_TEXT,
            font=FONT_MAIN,
            dropdown_fg_color=COLOR_HARDWARE_DROPDOWN_BG,
            dropdown_hover_color=COLOR_HARDWARE_BUTTON_HOVER,
            dropdown_text_color=COLOR_HARDWARE_BUTTON_TEXT,
            corner_radius=8,
            height=28,
            width=180,
        )

    def _create_hardware_entry(self, parent, width=170):
        """Hardware API entry / 深色底加 accent border 的輸入框"""
        return ctk.CTkEntry(
            parent,
            fg_color=COLOR_HARDWARE_INPUT_BG,
            border_width=1,
            border_color=COLOR_HARDWARE_INPUT_BORDER,
            text_color=COLOR_HARDWARE_BUTTON_TEXT,
            width=width,
            corner_radius=8,
        )

    # --- 閭忚集鍔熻兘 ---

    def start_move(self, event):
        self._x = event.x
        self._y = event.y

    def do_move(self, event):
        if self._is_maximized:
            return
        x = self.winfo_pointerx() - self._x
        y = self.winfo_pointery() - self._y
        self.geometry(f"+{x}+{y}")

    def _on_window_map(self, _event=None):
        if self.state() == "normal":
            self.overrideredirect(True)
            if not self._taskbar_style_applied:
                self.after(0, self._ensure_taskbar_icon)

    def _on_minimize(self):
        self.overrideredirect(False)
        self.iconify()

    def _toggle_maximize(self):
        if self._is_maximized:
            if self._restore_geometry:
                self.geometry(self._restore_geometry)
            self._is_maximized = False
            return

        self._restore_geometry = self.geometry()
        self.update_idletasks()
        screen_w = self.winfo_screenwidth()
        screen_h = self.winfo_screenheight()
        self.geometry(f"{screen_w}x{screen_h}+0+0")
        self._is_maximized = True

    def _apply_window_icon(self, hwnd=None):
        """Apply CVM window and Windows taskbar icons cleanly."""
        bundle_dir = get_bundle_dir()
        ico_path = str(bundle_dir / "themes" / "icon" / "cvm.ico")
        logo_path = str(bundle_dir / "cvm.jpg")

        if hwnd is None:
            if os.path.isfile(ico_path):
                try:
                    self.iconbitmap(ico_path)
                except Exception:
                    pass
            if os.path.isfile(logo_path):
                try:
                    icon_img = Image.open(logo_path).convert("RGBA").resize((64, 64), Image.Resampling.LANCZOS)
                    self._window_icon_photo = ImageTk.PhotoImage(icon_img)
                    self.wm_iconphoto(True, self._window_icon_photo)
                except Exception:
                    pass
            return

        if os.name == "nt" and os.path.isfile(ico_path):
            try:
                user32 = ctypes.WinDLL("user32", use_last_error=True)
                user32.LoadImageW.argtypes = [
                    ctypes.c_void_p,
                    ctypes.c_wchar_p,
                    ctypes.c_uint,
                    ctypes.c_int,
                    ctypes.c_int,
                    ctypes.c_uint,
                ]
                user32.LoadImageW.restype = ctypes.c_void_p
                user32.SendMessageW.argtypes = [
                    ctypes.c_void_p,
                    ctypes.c_uint,
                    ctypes.c_void_p,
                    ctypes.c_void_p,
                ]
                user32.SendMessageW.restype = ctypes.c_void_p

                IMAGE_ICON = 1
                LR_LOADFROMFILE = 0x0010
                WM_SETICON = 0x0080
                ICON_SMALL = 0
                ICON_BIG = 1

                if self._hicon_big is None:
                    self._hicon_big = user32.LoadImageW(None, ico_path, IMAGE_ICON, 32, 32, LR_LOADFROMFILE)
                if self._hicon_small is None:
                    self._hicon_small = user32.LoadImageW(None, ico_path, IMAGE_ICON, 16, 16, LR_LOADFROMFILE)

                if self._hicon_big:
                    user32.SendMessageW(hwnd, WM_SETICON, ICON_BIG, self._hicon_big)
                if self._hicon_small:
                    user32.SendMessageW(hwnd, WM_SETICON, ICON_SMALL, self._hicon_small)
            except Exception as e:
                log_print(f"[UI] Failed to set Win32 taskbar icon: {e}")

    def _ensure_taskbar_icon(self):
        """在使用 overrideredirect 時強制顯示工作列圖示 / Force taskbar presence on Windows when using overrideredirect."""
        if os.name != "nt" or self._taskbar_style_applied:
            return
        try:
            user32 = ctypes.windll.user32
            hwnd = self.winfo_id()
            GA_ROOT = 2
            root_hwnd = user32.GetAncestor(hwnd, GA_ROOT)
            if root_hwnd:
                hwnd = root_hwnd

            GWL_EXSTYLE = -20
            WS_EX_TOOLWINDOW = 0x00000080
            WS_EX_APPWINDOW = 0x00040000
            SWP_NOSIZE = 0x0001
            SWP_NOMOVE = 0x0002
            SWP_NOZORDER = 0x0004
            SWP_FRAMECHANGED = 0x0020

            exstyle = user32.GetWindowLongW(hwnd, GWL_EXSTYLE)
            exstyle = (exstyle & ~WS_EX_TOOLWINDOW) | WS_EX_APPWINDOW
            user32.SetWindowLongW(hwnd, GWL_EXSTYLE, exstyle)
            user32.SetWindowPos(
                hwnd,
                0,
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED
            )

            self._apply_window_icon(hwnd=hwnd)

            # 一次性 shell 刷新（盡量避免可見閃爍）/ One-time shell refresh without visible blink.
            alpha_before = None
            try:
                alpha_before = float(self.attributes("-alpha"))
            except Exception:
                alpha_before = None
            try:
                if alpha_before is not None:
                    self.attributes("-alpha", 0.0)
                self.withdraw()
                self.update_idletasks()
                self.deiconify()
            finally:
                if alpha_before is not None:
                    self.after(20, lambda: self.attributes("-alpha", alpha_before))

            self._taskbar_style_applied = True
        except Exception as e:
            log_print(f"[UI] Failed to force taskbar icon: {e}")

    def _register_slider(self, key, slider, entry, vmin, vmax, is_float):
        self._slider_widgets[key] = {"slider": slider, "entry": entry, "min": vmin, "max": vmax, "is_float": is_float}

    def _set_slider_value(self, key, value):
        if key not in self._slider_widgets: return
        w = self._slider_widgets[key]
        is_float = w["is_float"]
        try:
            v = float(value) if is_float else int(round(float(value)))
        except: return
        v = max(w["min"], min(v, w["max"]))
        val_str = f"{v:.2f}" if is_float else f"{v}"
        try:
            cur_s = float(w["slider"].get())
            cur_e = str(w["entry"].get()).strip()
            if abs(cur_s - float(v)) <= 1e-6 and cur_e == val_str:
                return
        except Exception:
            pass
        w["slider"].set(v)
        # 更新输入框而不是标签
        w["entry"].delete(0, "end")
        w["entry"].insert(0, val_str)

    def _set_checkbox_value(self, key, value_bool):
        var = self._checkbox_vars.get(key)
        if not var:
            return
        target = bool(value_bool)
        try:
            if bool(var.get()) == target:
                return
        except Exception:
            pass
        var.set(target)

    def _set_option_value(self, key, value_str):
        menu = self._option_widgets.get(key)
        if not menu or value_str is None:
            return
        target_str = str(value_str)
        try:
            if hasattr(menu, "winfo_exists") and not bool(menu.winfo_exists()):
                self._option_widgets.pop(key, None)
                return
            if hasattr(menu, "get") and str(menu.get()) == target_str:
                return
            menu.set(target_str)
        except Exception:
            # Widget was likely destroyed while switching tabs.
            self._option_widgets.pop(key, None)

    def _set_btn_option_value(self, key, value_str):
        self._set_option_value(key, value_str)

    def _add_ads_fov_controls_in_frame(self, parent, is_sec=False):
        if is_sec:
            enabled_key = "ads_fov_enabled_sec"
            slider_key = "ads_fovsize_sec"
            fallback_fov = getattr(config, "fovsize_sec", 150)
            callback_enabled = self._on_ads_fov_enabled_sec_changed
            callback_slider = self._on_ads_fovsize_sec_changed
        else:
            enabled_key = "ads_fov_enabled"
            slider_key = "ads_fovsize"
            fallback_fov = getattr(config, "fovsize", 300)
            callback_enabled = self._on_ads_fov_enabled_changed
            callback_slider = self._on_ads_fovsize_changed

        var = tk.BooleanVar(value=bool(getattr(config, enabled_key, False)))
        if is_sec:
            self.var_ads_fov_enabled_sec = var
        else:
            self.var_ads_fov_enabled = var

        self._add_switch_in_frame(parent, "Enable ADS FOV", var, callback_enabled)
        self._checkbox_vars[enabled_key] = var

        if var.get():
            self._add_slider_in_frame(
                parent,
                "ADS FOV Size",
                slider_key,
                1,
                1000,
                float(getattr(config, slider_key, fallback_fov)),
                callback_slider,
            )

        self._add_deadzone_fov_controls_in_frame(parent, is_sec=is_sec)

    def _add_deadzone_fov_controls_in_frame(self, parent, is_sec=False):
        if is_sec:
            enabled_key = "deadzone_fov_enabled_sec"
            slider_key = "deadzone_fovsize_sec"
            delay_min_key = "deadzone_stop_delay_min_ms_sec"
            delay_max_key = "deadzone_stop_delay_max_ms_sec"
            callback_enabled = self._on_deadzone_fov_enabled_sec_changed
            callback_slider = self._on_deadzone_fovsize_sec_changed
            callback_delay_min = self._on_deadzone_stop_delay_min_sec_changed
            callback_delay_max = self._on_deadzone_stop_delay_max_sec_changed
        else:
            enabled_key = "deadzone_fov_enabled"
            slider_key = "deadzone_fovsize"
            delay_min_key = "deadzone_stop_delay_min_ms"
            delay_max_key = "deadzone_stop_delay_max_ms"
            callback_enabled = self._on_deadzone_fov_enabled_changed
            callback_slider = self._on_deadzone_fovsize_changed
            callback_delay_min = self._on_deadzone_stop_delay_min_changed
            callback_delay_max = self._on_deadzone_stop_delay_max_changed

        var = tk.BooleanVar(value=bool(getattr(config, enabled_key, False)))
        if is_sec:
            self.var_deadzone_fov_enabled_sec = var
        else:
            self.var_deadzone_fov_enabled = var

        self._add_switch_in_frame(parent, "Stop Aim Inside FOV", var, callback_enabled)
        self._checkbox_vars[enabled_key] = var

        if var.get():
            self._add_spacer_in_frame(parent)
            self._add_slider_in_frame(
                parent,
                "Stop Aim FOV Size",
                slider_key,
                0.5,
                50.0,
                float(getattr(config, slider_key, 6.0)),
                callback_slider,
                is_float=True,
            )
            self._add_spacer_in_frame(parent)
            self._add_slider_in_frame(
                parent,
                "Stop Delay Min (ms)",
                delay_min_key,
                0,
                150,
                int(round(float(getattr(config, delay_min_key, 15.0)))),
                callback_delay_min,
                is_float=False,
            )
            self._add_spacer_in_frame(parent)
            self._add_slider_in_frame(
                parent,
                "Stop Delay Max (ms)",
                delay_max_key,
                0,
                150,
                int(round(float(getattr(config, delay_max_key, 45.0)))),
                callback_delay_max,
                is_float=False,
            )

    def _add_trigger_ads_fov_controls_in_frame(self, parent):
        enabled_key = "trigger_ads_fov_enabled"
        slider_key = "trigger_ads_fovsize"
        fallback_fov = getattr(config, "tbfovsize", 70)

        self.var_trigger_ads_fov_enabled = tk.BooleanVar(
            value=bool(getattr(config, enabled_key, False))
        )
        self._add_switch_in_frame(
            parent,
            "Enable Trigger ADS FOV",
            self.var_trigger_ads_fov_enabled,
            self._on_trigger_ads_fov_enabled_changed,
        )
        self._checkbox_vars[enabled_key] = self.var_trigger_ads_fov_enabled

        if self.var_trigger_ads_fov_enabled.get():
            self._add_slider_in_frame(
                parent,
                "Trigger ADS FOV Size",
                slider_key,
                1,
                300,
                float(getattr(config, slider_key, fallback_fov)),
                self._on_trigger_ads_fovsize_changed,
            )

    def _add_pid_preview_section(self, is_sec=False, parent=None):
        state_key = "pid_preview_sec" if is_sec else "pid_preview_main"
        sec_preview = self._create_collapsible_section(
            parent if parent is not None else self.content_frame,
            "PID Preview",
            initially_open=True,
            state_key=state_key,
        )

        ctk.CTkLabel(
            sec_preview,
            text="Simulated response preview (average X/Y speed, single-axis model)",
            font=("Roboto", 10),
            text_color=COLOR_TEXT_DIM,
        ).pack(anchor="w", pady=(2, 6))

        canvas = tk.Canvas(
            sec_preview,
            height=180,
            bg=COLOR_BG,
            bd=0,
            highlightthickness=1,
            highlightbackground=COLOR_BORDER,
            highlightcolor=COLOR_BORDER,
        )
        canvas.pack(fill="x", pady=(0, 6))

        info_label = ctk.CTkLabel(
            sec_preview,
            text="",
            font=("Roboto", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
            justify="left",
        )
        info_label.pack(fill="x")

        if is_sec:
            self._pid_preview_canvas_sec = canvas
            self._pid_preview_info_sec = info_label
        else:
            self._pid_preview_canvas_main = canvas
            self._pid_preview_info_main = info_label

        canvas.bind("<Configure>", lambda _event, sec=is_sec: self._refresh_pid_preview(is_sec=sec))
        self.after(20, lambda sec=is_sec: self._refresh_pid_preview(is_sec=sec))

    def _get_pid_preview_widgets(self, is_sec=False):
        if is_sec:
            return getattr(self, "_pid_preview_canvas_sec", None), getattr(self, "_pid_preview_info_sec", None)
        return getattr(self, "_pid_preview_canvas_main", None), getattr(self, "_pid_preview_info_main", None)

    def _simulate_pid_preview(self, is_sec=False, steps=72):
        if is_sec:
            kp_default = float(getattr(config, "pid_kp_sec", 3.7))
            kp_min = float(getattr(config, "pid_kp_min_sec", kp_default))
            kp_max = float(getattr(config, "pid_kp_max_sec", kp_default))
            ki = float(getattr(config, "pid_ki_sec", 24.0))
            kd = float(getattr(config, "pid_kd_sec", 0.11))
            max_output = float(getattr(config, "pid_max_output_sec", 50.0))
            x_speed = float(getattr(config, "pid_x_speed_sec", 1.0))
            y_speed = float(getattr(config, "pid_y_speed_sec", 1.0))
            fov = float(getattr(config, "fovsize_sec", 150.0))
        else:
            kp_default = float(getattr(config, "pid_kp", 3.7))
            kp_min = float(getattr(config, "pid_kp_min", kp_default))
            kp_max = float(getattr(config, "pid_kp_max", kp_default))
            ki = float(getattr(config, "pid_ki", 24.0))
            kd = float(getattr(config, "pid_kd", 0.11))
            max_output = float(getattr(config, "pid_max_output", 50.0))
            x_speed = float(getattr(config, "pid_x_speed", 1.0))
            y_speed = float(getattr(config, "pid_y_speed", 1.0))
            fov = float(getattr(config, "fovsize", 100.0))

        if kp_min > kp_max:
            kp_min, kp_max = kp_max, kp_min

        fov = max(1.0, fov)
        max_output = max(0.1, abs(max_output))
        avg_speed = max(0.1, (x_speed + y_speed) / 2.0)
        target_fps = float(getattr(config, "target_fps", 144) or 144)
        dt = 1.0 / max(1.0, target_fps)
        plant_gain = max(0.06, min(0.35, 14.0 / max(14.0, fov)))
        err = max(8.0, min(fov * 0.6, 220.0))
        prev_err = err
        integral = 0.0

        integral_limit = None
        if abs(ki) > 1e-6:
            integral_limit = max_output / abs(ki)

        error_series = []
        output_series = []
        for idx in range(max(2, int(steps))):
            distance_factor = min(abs(err) / fov, 1.0)
            kp_dynamic = kp_min + (kp_max - kp_min) * distance_factor

            derivative = 0.0
            if idx > 0 and dt > 1e-6:
                integral += err * dt
                if integral_limit is not None:
                    integral = max(-integral_limit, min(integral_limit, integral))
                derivative = (err - prev_err) / dt

            output = (kp_dynamic * err) + (ki * integral) + (kd * derivative)
            output *= avg_speed
            output = max(-max_output, min(max_output, output))

            prev_err = err
            err = err - (output * plant_gain)
            err = max(-fov * 1.2, min(fov * 1.2, err))

            error_series.append(err)
            output_series.append(output)

        return {
            "error_series": error_series,
            "output_series": output_series,
            "start_error": max(8.0, min(fov * 0.6, 220.0)),
            "fov": fov,
            "target_fps": target_fps,
            "max_output": max_output,
        }

    def _find_pid_settle_frame(self, series, tolerance):
        if not series:
            return None
        window = 8
        for idx, _ in enumerate(series):
            chunk = series[idx:idx + window]
            if len(chunk) < window:
                break
            if all(abs(v) <= tolerance for v in chunk):
                return idx + 1
        return None

    def _refresh_pid_preview(self, is_sec=False):
        canvas, info_label = self._get_pid_preview_widgets(is_sec=is_sec)
        if canvas is None or info_label is None:
            return
        try:
            if not bool(canvas.winfo_exists()) or not bool(info_label.winfo_exists()):
                return
        except Exception:
            return

        data = self._simulate_pid_preview(is_sec=is_sec)
        error_series = data["error_series"]
        output_series = data["output_series"]
        if not error_series or not output_series:
            return

        canvas.delete("all")
        width = int(canvas.winfo_width())
        height = int(canvas.winfo_height())
        if width <= 2:
            width = int(float(canvas.cget("width")))
        if height <= 2:
            height = int(float(canvas.cget("height")))

        left = 36
        right = max(left + 20, width - 10)
        top = 16
        bottom = max(top + 20, height - 24)
        center_y = (top + bottom) / 2.0
        plot_height = max(8.0, (bottom - top) / 2.0)
        max_abs = max(
            1.0,
            max(abs(v) for v in error_series),
            max(abs(v) for v in output_series),
        )
        y_scale = plot_height / (max_abs * 1.1)
        x_span = max(1, len(error_series) - 1)

        canvas.create_rectangle(left, top, right, bottom, outline=COLOR_BORDER, width=1)
        canvas.create_line(left, center_y, right, center_y, fill=COLOR_BORDER, width=1, dash=(2, 2))

        for ratio in (-0.5, 0.5):
            y = center_y - (ratio * plot_height * 2.0)
            canvas.create_line(left, y, right, y, fill=COLOR_BORDER, width=1, dash=(2, 4))

        def _series_points(series):
            pts = []
            for idx, value in enumerate(series):
                x = left + ((right - left) * (idx / x_span))
                y = center_y - (value * y_scale)
                pts.extend((x, y))
            return pts

        canvas.create_line(_series_points(error_series), fill="#5EE173", width=2, smooth=True)
        canvas.create_line(_series_points(output_series), fill=COLOR_ACCENT, width=2, smooth=True)
        canvas.create_text(left + 6, top + 8, text="Error", fill="#5EE173", anchor="w", font=("Consolas", 9))
        canvas.create_text(left + 58, top + 8, text="Output", fill=COLOR_ACCENT, anchor="w", font=("Consolas", 9))
        canvas.create_text(left - 6, top + 2, text="+", fill=COLOR_TEXT_DIM, anchor="e", font=("Consolas", 9))
        canvas.create_text(left - 6, center_y, text="0", fill=COLOR_TEXT_DIM, anchor="e", font=("Consolas", 9))
        canvas.create_text(left - 6, bottom - 2, text="-", fill=COLOR_TEXT_DIM, anchor="e", font=("Consolas", 9))

        tolerance = max(1.0, data["fov"] * 0.03)
        settle_frame = self._find_pid_settle_frame(error_series, tolerance=tolerance)
        settle_text = f"{settle_frame} frames" if settle_frame is not None else "Not settled"
        info_label.configure(
            text=(
                f"Start Error: {data['start_error']:.1f}px | End Error: {error_series[-1]:.1f}px | "
                f"Peak Output: {max(abs(v) for v in output_series):.1f} | Settle: {settle_text} | "
                f"FPS: {data['target_fps']:.0f}"
            )
        )

    def _refresh_pid_preview_if_pid_mode(self, is_sec=False):
        mode_key = "mode_sec" if is_sec else "mode"
        mode_value = self._aim_mode_display_to_value(getattr(config, mode_key, "ABCurves"))
        if mode_value == "PID":
            self._refresh_pid_preview(is_sec=is_sec)

    # === Mouse Path Preview (Real Hotkey Trail) ===

    def _add_mouse_path_preview_section(self, is_sec=False, parent=None):
        state_key = "mouse_path_preview_sec" if is_sec else "mouse_path_preview_main"
        sec_preview = self._create_collapsible_section(
            parent if parent is not None else self.content_frame,
            "Mouse Path Preview",
            initially_open=True,
            state_key=state_key,
        )

        top_bar = ctk.CTkFrame(sec_preview, fg_color="transparent")
        top_bar.pack(fill="x", pady=(2, 6))

        slot_seg = ctk.CTkSegmentedButton(
            top_bar,
            values=["Live", "#1", "#2", "#3", "#4", "#5"],
            command=lambda val, sec=is_sec: self._on_mouse_path_slot_selected(val, is_sec=sec),
            font=("Consolas", 10, "bold"),
            fg_color=COLOR_SURFACE,
            selected_color="#0284C7",
            selected_hover_color="#0EA5E9",
            unselected_color=COLOR_SURFACE,
            unselected_hover_color=COLOR_BORDER,
            height=24,
        )
        slot_seg.set(getattr(self, "_mouse_path_replay_slot_main", "Live") if not is_sec else "Live")
        slot_seg._allow_during_runtime = True
        slot_seg.pack(side="left")
        if not is_sec:
            self._mouse_path_slot_seg_main = slot_seg

        clear_btn = ctk.CTkButton(
            top_bar,
            text="Clear",
            width=64,
            height=24,
            font=("Consolas", 10),
            fg_color=COLOR_SURFACE,
            hover_color=COLOR_BORDER,
            border_width=1,
            border_color=COLOR_BORDER,
            command=lambda sec=is_sec: self._clear_mouse_path_preview(is_sec=sec),
        )
        clear_btn._allow_during_runtime = True
        clear_btn.pack(side="right", padx=(6, 0))

        canvas = tk.Canvas(
            sec_preview,
            height=190,
            bg=COLOR_BG,
            bd=0,
            highlightthickness=1,
            highlightbackground=COLOR_BORDER,
            highlightcolor=COLOR_BORDER,
        )
        canvas.pack(fill="x", pady=(0, 6))

        info_label = ctk.CTkLabel(
            sec_preview,
            text="Waiting for Aim Hotkey movement...",
            font=("Consolas", 10),
            text_color=COLOR_TEXT_DIM,
            anchor="w",
            justify="left",
        )
        info_label.pack(fill="x")

        if is_sec:
            self._mouse_path_preview_canvas_sec = canvas
            self._mouse_path_preview_info_sec = info_label
        else:
            self._mouse_path_preview_canvas_main = canvas
            self._mouse_path_preview_info_main = info_label

        canvas.bind("<Configure>", lambda _event, sec=is_sec: self._refresh_mouse_path_preview(is_sec=sec))
        self.after(30, lambda sec=is_sec: self._refresh_mouse_path_preview(is_sec=sec))
        self.after(120, lambda sec=is_sec: self._poll_mouse_path_live_trail(is_sec=sec))

    def _get_mouse_path_preview_widgets(self, is_sec=False):
        if is_sec:
            return (
                getattr(self, "_mouse_path_preview_canvas_sec", None),
                getattr(self, "_mouse_path_preview_info_sec", None),
            )
        return (
            getattr(self, "_mouse_path_preview_canvas_main", None),
            getattr(self, "_mouse_path_preview_info_main", None),
        )

    def _clear_mouse_path_preview(self, is_sec=False):
        if not is_sec:
            self._mouse_path_replay_slot_main = "Live"
            if hasattr(self, "_mouse_path_slot_seg_main") and self._mouse_path_slot_seg_main.winfo_exists():
                try:
                    self._mouse_path_slot_seg_main.set("Live")
                except Exception:
                    pass
        if hasattr(self, "tracker") and hasattr(self.tracker, "clear_live_path"):
            self.tracker.clear_live_path()
        self._refresh_mouse_path_preview(is_sec=is_sec)

    def _schedule_mouse_path_preview_refresh(self, is_sec=False, force_sim=False):
        canvas, _ = self._get_mouse_path_preview_widgets(is_sec=is_sec)
        if canvas is None:
            return
        job_attr = "_mouse_path_refresh_job_sec" if is_sec else "_mouse_path_refresh_job_main"
        old_job = getattr(self, job_attr, None)
        if old_job is not None:
            try:
                self.after_cancel(old_job)
            except Exception:
                pass
        job = self.after(
            35,
            lambda sec=is_sec: self._refresh_mouse_path_preview(is_sec=sec),
        )
        setattr(self, job_attr, job)

    def _on_mouse_path_slot_selected(self, slot_val, is_sec=False):
        if not is_sec:
            self._mouse_path_replay_slot_main = str(slot_val or "Live")
        self._refresh_mouse_path_preview(is_sec=is_sec)

    def _poll_mouse_path_live_trail(self, is_sec=False):
        canvas, _ = self._get_mouse_path_preview_widgets(is_sec=is_sec)
        if canvas is None:
            return
        try:
            if not bool(canvas.winfo_exists()):
                return
        except Exception:
            return

        # Pause live canvas redraws while engine is running to prevent GIL micro-stutters during gameplay
        slot = "Live" if is_sec else str(getattr(self, "_mouse_path_replay_slot_main", "Live"))
        if not getattr(self, "_runtime_active", False) and slot == "Live":
            if hasattr(self, "tracker") and hasattr(self.tracker, "get_live_path_snapshot"):
                snap = self.tracker.get_live_path_snapshot()
                seq = int(snap[2]) if len(snap) >= 3 else -1
                seq_attr = "_mouse_path_live_last_seq_sec" if is_sec else "_mouse_path_live_last_seq_main"
                prev_seq = int(getattr(self, seq_attr, -1))
                if seq != prev_seq:
                    setattr(self, seq_attr, seq)
                    self._refresh_mouse_path_preview(is_sec=is_sec)

        delay_ms = 1000 if getattr(self, "_runtime_active", False) else 150
        self.after(delay_ms, lambda sec=is_sec: self._poll_mouse_path_live_trail(is_sec=sec))

    def _refresh_mouse_path_preview(self, is_sec=False, force_sim=False):
        canvas, info_label = self._get_mouse_path_preview_widgets(is_sec=is_sec)
        if canvas is None or info_label is None:
            return
        try:
            if not bool(canvas.winfo_exists()) or not bool(info_label.winfo_exists()):
                return
        except Exception:
            return

        canvas.delete("all")
        width = int(canvas.winfo_width())
        height = int(canvas.winfo_height())
        if width <= 2:
            width = 360
        if height <= 2:
            height = 190

        # Subtle background grid
        for frac in (0.25, 0.5, 0.75):
            canvas.create_line(0, height * frac, width, height * frac, fill=COLOR_BORDER, width=1, dash=(2, 4))
            canvas.create_line(width * frac, 0, width * frac, height, fill=COLOR_BORDER, width=1, dash=(2, 4))

        live_pts = [(0.0, 0.0)]
        rec_mode = str(getattr(config, "mode_sec" if is_sec else "mode", "ABCurves"))
        slot = "Live" if is_sec else str(getattr(self, "_mouse_path_replay_slot_main", "Live"))
        slot_prefix = ""
        if slot.startswith("#") and hasattr(self, "tracker") and hasattr(self.tracker, "get_live_path_history"):
            history = list(reversed(self.tracker.get_live_path_history()))
            try:
                h_idx = int(slot[1:]) - 1
            except Exception:
                h_idx = 0
            if 0 <= h_idx < len(history):
                entry = history[h_idx]
                live_pts = list(entry.get("points") or [(0.0, 0.0)])
                rec_mode = str(entry.get("mode") or rec_mode)
                slot_prefix = f"Slot {slot}/{len(history)} | "
            else:
                cx0, cy0 = width * 0.5, height * 0.5
                canvas.create_text(
                    cx0, cy0,
                    text=f"No engagement recorded in {slot} ({len(history)}/5)",
                    fill=COLOR_TEXT_DIM, font=("Consolas", 9),
                )
                info_label.configure(text=f"Slot {slot}: Empty ({len(history)}/5 recorded)")
                return
        elif hasattr(self, "tracker") and hasattr(self.tracker, "get_live_path_snapshot"):
            snap = self.tracker.get_live_path_snapshot()
            if len(snap) >= 1 and snap[0]:
                live_pts = list(snap[0])
            if len(snap) >= 4 and snap[3]:
                rec_mode = str(snap[3])

        if len(live_pts) < 2:
            cx0, cy0 = width * 0.5, height * 0.5
            canvas.create_line(cx0 - 8, cy0, cx0 + 8, cy0, fill=COLOR_BORDER, width=1)
            canvas.create_line(cx0, cy0 - 8, cx0, cy0 + 8, fill=COLOR_BORDER, width=1)
            canvas.create_text(
                cx0,
                cy0 - 18,
                text="Press your Aim Hotkey on a target to record the real mouse path",
                fill=COLOR_TEXT_DIM,
                font=("Consolas", 9),
            )
            info_label.configure(text="Waiting for Aim Hotkey movement...")
            return

        from src.aim_system.abcurves_controller import _compute_counts_per_px

        sens = float(getattr(config, "in_game_sens", 0.23))
        dpi = float(getattr(config, "mouse_dpi", 1100))
        rec_lower = rec_mode.strip().lower()
        if rec_lower in ("abcurves", "ab curves"):
            sx = float(getattr(config, "abcurves_x_speed_sec" if is_sec else "abcurves_x_speed", 1.0))
            sy = float(getattr(config, "abcurves_y_speed_sec" if is_sec else "abcurves_y_speed", 1.0))
            cx_px, cy_px = _compute_counts_per_px(sens, dpi, sx, sy)
        else:
            cx_px, cy_px = _compute_counts_per_px(sens, dpi, 1.0, 1.0)

        px_pts = [(float(lx) / cx_px, float(ly) / cy_px) for lx, ly in live_pts]
        path_len = 0.0
        peak_step = 0.0
        for idx in range(1, len(live_pts)):
            dx_c = float(live_pts[idx][0]) - float(live_pts[idx - 1][0])
            dy_c = float(live_pts[idx][1]) - float(live_pts[idx - 1][1])
            peak_step = max(peak_step, abs(dx_c), abs(dy_c))
            px0, py0 = px_pts[idx - 1]
            px1, py1 = px_pts[idx]
            path_len += float(math.hypot(px1 - px0, py1 - py0))

        end_cnt_x, end_cnt_y = live_pts[-1]
        chord_cnt = float(math.hypot(float(end_cnt_x), float(end_cnt_y)))
        end_x, end_y = px_pts[-1]
        chord_px = max(1e-6, float(math.hypot(end_x, end_y)))
        ratio = float(path_len / chord_px) if path_len > 0.0 and chord_px > 0.25 else 1.0

        pad_x = 26
        pad_y = 22
        usable_w = max(40.0, float(width - 2 * pad_x))
        usable_h = max(40.0, float(height - 2 * pad_y))
        fov_val = float(getattr(config, "fovsize_sec" if is_sec else "fovsize", 44.0))
        min_x = min(p[0] for p in px_pts)
        max_x = max(p[0] for p in px_pts)
        min_y = min(p[1] for p in px_pts)
        max_y = max(p[1] for p in px_pts)
        path_span = max(max_x - min_x, max_y - min_y, 1.0) * 1.25
        fov_ref = max(36.0, fov_val * 1.1, path_span)
        scale = min(usable_w / fov_ref, usable_h / fov_ref) * 0.90
        mid_x = (min_x + max_x) * 0.5
        mid_y = (min_y + max_y) * 0.5
        cx_c = width * 0.5
        cy_c = height * 0.5

        def to_canvas(px, py):
            return cx_c + (px - mid_x) * scale, cy_c + (py - mid_y) * scale

        sx_c, sy_c = to_canvas(0.0, 0.0)
        ex_c, ey_c = to_canvas(end_x, end_y)

        # Straight reference line (Start -> End)
        canvas.create_line(sx_c, sy_c, ex_c, ey_c, fill="#475569", width=1, dash=(4, 4))

        # Draw real recorded mouse path + step dots
        flat_pts = []
        canvas_pts = []
        for px, py in px_pts:
            cxp, cyp = to_canvas(px, py)
            flat_pts.extend((cxp, cyp))
            canvas_pts.append((cxp, cyp))
        canvas.create_line(flat_pts, fill="#0E3A52", width=4, smooth=False)
        canvas.create_line(flat_pts, fill="#38BDF8", width=2, smooth=False)
        for cxp, cyp in canvas_pts[1:]:
            canvas.create_oval(cxp - 1.5, cyp - 1.5, cxp + 1.5, cyp + 1.5, fill="#5EE173", outline="")

        # Start and End markers
        canvas.create_oval(sx_c - 4, sy_c - 4, sx_c + 4, sy_c + 4, fill="#F8FAFC", outline="")
        canvas.create_text(sx_c + 6, sy_c + 6, text="Start", fill="#CBD5E1", anchor="nw", font=("Consolas", 9))

        canvas.create_oval(ex_c - 5, ey_c - 5, ex_c + 5, ey_c + 5, fill="#EF4444", outline="#FCA5A5", width=1)
        canvas.create_text(ex_c + 7, ey_c - 7, text="End", fill="#FCA5A5", anchor="sw", font=("Consolas", 9))

        steps_count = max(0, len(live_pts) - 1)
        tag = "Curved" if ratio >= 1.02 else "Direct"
        info_label.configure(
            text=(
                f"{slot_prefix}{rec_mode} · {chord_px:.1f}px ({chord_cnt:.0f}cnt) · "
                f"{steps_count} steps · {ratio:.2f}x {tag} · Peak {int(round(peak_step))}cnt"
            )
        )

    def _ads_binding_to_display(self, binding_value):
        if binding_value is None:
            return "Right Mouse Button"
        try:
            idx = int(binding_value)
            if idx in BUTTONS:
                return BUTTONS[idx]
        except Exception:
            pass
        raw = str(binding_value).strip()
        if not raw:
            return "Right Mouse Button"
        if raw in BUTTON_NAME_TO_IDX:
            return raw
        if raw.isdigit():
            idx = int(raw)
            if idx in BUTTONS:
                return BUTTONS[idx]
        if raw in ADS_KEY_DISPLAY_TO_BINDING:
            return raw
        token = raw.upper()
        pretty_map = {
            "SPACE": "Space",
            "TAB": "Tab",
            "ENTER": "Enter",
            "ESCAPE": "Esc",
            "LSHIFT": "Left Shift",
            "RSHIFT": "Right Shift",
            "LCONTROL": "Left Ctrl",
            "RCONTROL": "Right Ctrl",
            "LMENU": "Left Alt",
            "RMENU": "Right Alt",
            "UP": "Up Arrow",
            "DOWN": "Down Arrow",
            "LEFT": "Left Arrow",
            "RIGHT": "Right Arrow",
        }
        if token in ADS_KEY_BINDING_TO_DISPLAY:
            return ADS_KEY_BINDING_TO_DISPLAY[token]
        if token in pretty_map:
            return pretty_map[token]
        if len(token) == 1 and token.isalnum():
            return token
        if token.startswith("F") and token[1:].isdigit():
            return token
        return raw

    def _ads_display_to_binding(self, display_value):
        return ADS_KEY_DISPLAY_TO_BINDING.get(str(display_value), "Right Mouse Button")

    def _set_bind_button_text(self, button, text):
        try:
            if button is not None and hasattr(button, "winfo_exists") and bool(button.winfo_exists()):
                button.configure(text=str(text))
        except Exception:
            pass

    def _cancel_binding_capture(self):
        ctx = getattr(self, "_binding_capture_ctx", None)
        if not isinstance(ctx, dict):
            self._binding_capture_ctx = None
            return
        button = ctx.get("button")
        self._set_bind_button_text(button, ctx.get("restore_text", "Set"))
        self._binding_capture_ctx = None

    def _is_binding_pressed_by_backend(self, binding):
        try:
            from src.utils import mouse as mouse_backend
        except Exception:
            mouse_backend = None

        mouse_idx = BUTTON_NAME_TO_IDX.get(str(binding), None)
        try:
            if mouse_backend is not None and getattr(mouse_backend, "is_connected", False):
                if mouse_idx is not None:
                    # Read mouse buttons strictly from the connected hardware backend (e.g. Medius box),
                    # not the local PC mouse.
                    return bool(mouse_backend.is_button_pressed(int(mouse_idx)))
                if bool(mouse_backend.is_key_pressed(binding)):
                    return True
                return self._is_binding_pressed_locally(binding)
        except Exception:
            pass
        return self._is_binding_pressed_locally(binding)

    def _get_binding_press_seq(self, binding) -> int:
        try:
            from src.utils import mouse as mouse_backend
        except Exception:
            return 0
        if not getattr(mouse_backend, "is_connected", False):
            return 0
        mouse_idx = BUTTON_NAME_TO_IDX.get(str(binding), None)
        try:
            if mouse_idx is not None and hasattr(mouse_backend, "get_button_press_seq"):
                return int(mouse_backend.get_button_press_seq(int(mouse_idx)))
            if mouse_idx is None and hasattr(mouse_backend, "get_key_press_seq"):
                return int(mouse_backend.get_key_press_seq(binding))
        except Exception:
            pass
        return 0

    def _ensure_medius_connected_for_capture(self):
        if self._is_input_backend_connected():
            return
        mode = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
        if mode != "Medius":
            return
        if getattr(self, "_mouse_api_connecting", False):
            return
        payload = self._connect_mouse_api(target_mode="Medius", start_async=False)
        if not payload:
            return
        self._mouse_api_connecting = True
        self._set_status_indicator("Status: Connecting Medius for hotkey...", COLOR_TEXT_DIM)

        def _worker():
            ok, err = self._execute_mouse_api_connect(payload)
            self.after(0, lambda: self._on_capture_medius_connect_done(ok, err))

        threading.Thread(target=_worker, daemon=True, name="MediusKeybindConnect").start()

    def _on_capture_medius_connect_done(self, success: bool, error: str):
        self._mouse_api_connecting = False
        if success:
            self._set_status_indicator("Status: Mouse API connected (Medius)", COLOR_TEXT)
        else:
            self._set_status_indicator(f"Status: Hardware failed: {error}", COLOR_DANGER)
        self._update_hardware_status_ui()

    def _is_binding_pressed_locally(self, binding):
        if USER32 is None:
            return False

        mouse_idx = BUTTON_NAME_TO_IDX.get(str(binding), None)
        if mouse_idx is not None:
            vk = BUTTON_IDX_TO_VK.get(int(mouse_idx))
            if vk is None:
                return False
            try:
                return bool(USER32.GetAsyncKeyState(int(vk)) & 0x8000)
            except Exception:
                return False

        vk = to_vk_code(binding)
        if vk is None:
            return False
        try:
            return bool(USER32.GetAsyncKeyState(int(vk)) & 0x8000)
        except Exception:
            return False

    def _is_input_backend_connected(self):
        try:
            from src.utils import mouse as mouse_backend

            return bool(getattr(mouse_backend, "is_connected", False))
        except Exception:
            return False

    def _get_binding_capture_candidates(self):
        keyboard_enabled = bool(getattr(config, "keyboard_api_enabled", False))
        mode = getattr(config, "keyboard_api", "Follow Mouse API")
        keyboard_supported = bool((keyboard_enabled and self._supports_keyboard_state(mode)) or USER32 is not None)

        # Keep deterministic order: mouse first, then keyboard.
        candidates = list(BUTTONS.values())
        if keyboard_supported:
            for _, binding in ADS_KEY_DISPLAY_TO_BINDING.items():
                if binding not in candidates:
                    candidates.append(binding)
            for binding in BIND_CAPTURE_KEY_TOKENS:
                if binding not in candidates:
                    candidates.append(binding)
        return candidates, keyboard_supported

    def _normalize_aim_binding_for_config(self, binding):
        if binding is None:
            return 3
        idx = BUTTON_NAME_TO_IDX.get(str(binding), None)
        if idx is not None:
            return int(idx)
        try:
            parsed = int(binding)
            if parsed in BUTTONS:
                return int(parsed)
        except Exception:
            pass
        return str(binding)

    def _aim_mode_display_to_value(self, value, default="ABCurves"):
        raw = str(value or "").strip()
        if not raw:
            return default
        mapped = AIM_MODE_DISPLAY_TO_VALUE.get(raw)
        if mapped:
            return mapped
        lowered = raw.lower()
        if lowered == "pid":
            return "PID"
        if lowered in {"pid controller", "pid controller (risk)", "pid controller ( risk )"}:
            return "PID"
        canonical = {
            "normal": "Normal",
            "flick": "Flick",
            "silent": "Silent",
            "ncaf": "NCAF",
            "windmouse": "WindMouse",
            "bezier": "Bezier",
            "abcurves": "ABCurves",
            "ab curves": "ABCurves",
        }
        return canonical.get(lowered, default)

    def _aim_mode_value_to_display(self, value, default="ABCurves"):
        canonical = self._aim_mode_display_to_value(value, default=default)
        return AIM_MODE_VALUE_TO_DISPLAY.get(canonical, default)

    def _start_aim_key_capture(self, is_sec=False):
        config_key = "selected_mouse_button_sec" if is_sec else "selected_mouse_button"
        tracker_key = "selected_mouse_button_sec" if is_sec else "selected_mouse_button"
        button = getattr(self, "aim_key_bind_button_sec" if is_sec else "aim_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")
        if not self._is_input_backend_connected() and self._normalize_mouse_api_name(getattr(config, "mouse_api", "")) != "Medius":
            self._log_config("Input API is not connected; key capture may timeout.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, config_key, 2 if is_sec else 3)
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": config_key,
            "tracker_key": tracker_key,
            "binding_kind": "aim",
            "log_label": "Sec Aim Key" if is_sec else "Aim Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _start_trigger_key_capture(self):
        config_key = "selected_tb_btn"
        tracker_key = "selected_tb_btn"
        button = getattr(self, "tb_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")
        if not self._is_input_backend_connected() and self._normalize_mouse_api_name(getattr(config, "mouse_api", "")) != "Medius":
            self._log_config("Input API is not connected; key capture may timeout.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, config_key, 3)
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": config_key,
            "tracker_key": tracker_key,
            "binding_kind": "trigger",
            "log_label": "Trigger Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _start_ads_key_capture(self, is_sec=False):
        key_name = "ads_key_sec" if is_sec else "ads_key"
        tracker_attr = "ads_key_sec" if is_sec else "ads_key"
        button = getattr(self, "ads_key_bind_button_sec" if is_sec else "ads_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")
        if not self._is_input_backend_connected() and self._normalize_mouse_api_name(getattr(config, "mouse_api", "")) != "Medius":
            self._log_config("Input API is not connected; key capture may timeout.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, key_name, "Right Mouse Button")
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": key_name,
            "tracker_key": tracker_attr,
            "binding_kind": "ads",
            "log_label": "Sec ADS Key" if is_sec else "ADS Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _start_trigger_ads_key_capture(self):
        config_key = "trigger_ads_key"
        tracker_key = "trigger_ads_key"
        button = getattr(self, "trigger_ads_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")
        if not self._is_input_backend_connected() and self._normalize_mouse_api_name(getattr(config, "mouse_api", "")) != "Medius":
            self._log_config("Input API is not connected; key capture may timeout.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, config_key, "Right Mouse Button")
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": config_key,
            "tracker_key": tracker_key,
            "binding_kind": "trigger_ads",
            "log_label": "Trigger ADS Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _start_rcs_key_capture(self):
        config_key = "rcs_keybind"
        button = getattr(self, "rcs_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, config_key, 0)
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": config_key,
            "tracker_key": None,
            "binding_kind": "aim",
            "log_label": "RCS Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _start_magnet_key_capture(self):
        config_key = "magnet_keybind"
        button = getattr(self, "magnet_key_bind_button", None)
        if button is None:
            return

        self._cancel_binding_capture()
        self._ensure_medius_connected_for_capture()

        candidates, keyboard_supported = self._get_binding_capture_candidates()
        if not keyboard_supported:
            self._log_config("Current Input API does not expose keyboard state; capture supports mouse buttons only.")

        prev_states = {binding: bool(self._is_binding_pressed_by_backend(binding)) for binding in candidates}
        prev_seqs = {binding: int(self._get_binding_press_seq(binding)) for binding in candidates}
        restore_binding = getattr(config, config_key, 0)
        restore_text = self._ads_binding_to_display(restore_binding)

        ctx = {
            "id": int(getattr(self, "_binding_capture_id", 0)) + 1,
            "config_key": config_key,
            "tracker_key": None,
            "binding_kind": "aim",
            "log_label": "Magnet Key",
            "button": button,
            "restore_text": restore_text,
            "candidates": candidates,
            "prev_states": prev_states,
            "prev_seqs": prev_seqs,
            "started_at": time.monotonic(),
            "arm_at": time.monotonic() + 0.35,
            "timeout_sec": 10.0,
        }
        self._binding_capture_id = ctx["id"]
        self._binding_capture_ctx = ctx
        self._set_bind_button_text(button, "Press key...")
        self.after(30, lambda capture_id=ctx["id"]: self._poll_binding_capture(capture_id))

    def _poll_binding_capture(self, capture_id):
        ctx = getattr(self, "_binding_capture_ctx", None)
        if not isinstance(ctx, dict):
            return
        if int(ctx.get("id", -1)) != int(capture_id):
            return

        now = time.monotonic()
        if now - float(ctx.get("started_at", now)) > float(ctx.get("timeout_sec", 10.0)):
            self._set_bind_button_text(ctx.get("button"), ctx.get("restore_text", "Set"))
            self._binding_capture_ctx = None
            label = str(ctx.get("log_label", "Key")).strip()
            self._log_config(f"{label} capture timed out.")
            return

        candidates = list(ctx.get("candidates", []))
        prev_states = dict(ctx.get("prev_states", {}))
        prev_seqs = dict(ctx.get("prev_seqs", {}))
        armed = (now >= float(ctx.get("arm_at", now))) and not getattr(self, "_mouse_api_connecting", False)
        selected_binding = None
        for binding in candidates:
            current_pressed = bool(self._is_binding_pressed_by_backend(binding))
            prev_pressed = bool(prev_states.get(binding, False))
            current_seq = int(self._get_binding_press_seq(binding))
            prev_seq = int(prev_seqs.get(binding, current_seq))
            if armed and ((current_pressed and not prev_pressed) or (current_seq > prev_seq)):
                selected_binding = binding
                prev_states[binding] = current_pressed
                prev_seqs[binding] = current_seq
                break
            prev_states[binding] = current_pressed
            prev_seqs[binding] = current_seq
        ctx["prev_states"] = prev_states
        ctx["prev_seqs"] = prev_seqs

        if selected_binding is not None:
            config_key = str(ctx.get("config_key", "ads_key"))
            tracker_key = ctx.get("tracker_key")
            binding_kind = str(ctx.get("binding_kind", "ads")).strip().lower()
            if binding_kind in {"aim", "trigger"}:
                stored_value = self._normalize_aim_binding_for_config(selected_binding)
            else:
                stored_value = selected_binding

            setattr(config, config_key, stored_value)
            if tracker_key and hasattr(self, "tracker"):
                setattr(self.tracker, tracker_key, stored_value)

            display_name = self._ads_binding_to_display(stored_value)
            self._set_bind_button_text(ctx.get("button"), display_name)
            label = str(ctx.get("log_label", "Key")).strip()
            self._log_config(f"{label}: {display_name}")
            self._binding_capture_ctx = None
            return

        self._binding_capture_ctx = ctx
        self.after(30, lambda: self._poll_binding_capture(capture_id))

    def _get_current_settings(self):
        """鐛插彇鐣跺墠鎵€鏈夎ō缃?- 鐩存帴浣跨敤 config.to_dict() 纰轰繚涓€鑷存€?"""
        return config.to_dict()

    def _load_initial_config(self):
        """鍒濆鍖栨檪杓夊叆閰嶇疆涓︽噳鐢ㄥ埌鎵€鏈?UI 鍏冪礌"""
        try:
            # 閰嶇疆宸茬稉鍦?config.py 鐨?__init__ 涓嚜鍕曡級鍏ヤ簡
            # 鐝惧湪闇€瑕佸皣閰嶇疆鍚屾鍒?tracker 鍜?UI
            self._sync_config_to_tracker()
            
            # 閲嶆柊椤ず鐣跺墠闋侀潰浠ユ洿鏂?UI 鍏冪礌
            # 閫欐渻纰轰繚鎵€鏈?slider銆乧heckbox銆乷ption menu 閮介’绀烘纰虹殑鍊?
            self._handle_nav_click("General", self._show_general_tab)
            
            log_print("[UI] Configuration loaded")
        except Exception as e:
            log_print(f"[UI] Init load error: {e}")
    
    def _sync_config_to_tracker(self):
        """灏?config 涓殑鍊煎悓姝ュ埌 tracker"""
        try:
            # 鍚屾鎵€鏈夊弮鏁?
            self.tracker.normal_x_speed = config.normal_x_speed
            self.tracker.normal_y_speed = config.normal_y_speed
            self.tracker.normalsmooth = config.normalsmooth
            self.tracker.normalsmoothfov = config.normalsmoothfov
            self.tracker.mouse_dpi = config.mouse_dpi
            self.tracker.fovsize = config.fovsize
            self.tracker.ads_fov_enabled = getattr(config, "ads_fov_enabled", False)
            self.tracker.ads_fovsize = getattr(config, "ads_fovsize", config.fovsize)
            self.tracker.deadzone_fov_enabled = getattr(config, "deadzone_fov_enabled", False)
            self.tracker.deadzone_fovsize = getattr(config, "deadzone_fovsize", 6.0)
            self.tracker.deadzone_stop_delay_min_ms = getattr(config, "deadzone_stop_delay_min_ms", 15.0)
            self.tracker.deadzone_stop_delay_max_ms = getattr(config, "deadzone_stop_delay_max_ms", 45.0)
            self.tracker.ads_key = getattr(config, "ads_key", "Right Mouse Button")
            self.tracker.tbfovsize = config.tbfovsize
            self.tracker.trigger_ads_fov_enabled = getattr(config, "trigger_ads_fov_enabled", False)
            self.tracker.trigger_ads_fovsize = getattr(config, "trigger_ads_fovsize", config.tbfovsize)
            self.tracker.trigger_ads_key = getattr(config, "trigger_ads_key", "Right Mouse Button")
            self.tracker.trigger_ads_key_type = getattr(config, "trigger_ads_key_type", "hold")
            self.tracker.selected_tb_btn = config.selected_tb_btn
            self.tracker.trigger_type = getattr(config, "trigger_type", "current")
            self.tracker.tbdelay_min = config.tbdelay_min
            self.tracker.tbdelay_max = config.tbdelay_max
            self.tracker.tbhold_min = config.tbhold_min
            self.tracker.tbhold_max = config.tbhold_max
            self.tracker.tbcooldown_min = config.tbcooldown_min
            self.tracker.tbcooldown_max = config.tbcooldown_max
            self.tracker.rgb_tbdelay_min = getattr(config, "rgb_tbdelay_min", 0.08)
            self.tracker.rgb_tbdelay_max = getattr(config, "rgb_tbdelay_max", 0.15)
            self.tracker.rgb_tbhold_min = getattr(config, "rgb_tbhold_min", 40)
            self.tracker.rgb_tbhold_max = getattr(config, "rgb_tbhold_max", 60)
            self.tracker.rgb_tbcooldown_min = getattr(config, "rgb_tbcooldown_min", 0.0)
            self.tracker.rgb_tbcooldown_max = getattr(config, "rgb_tbcooldown_max", 0.0)
            self.tracker.rgb_color_profile = getattr(config, "rgb_color_profile", "purple")
            self.tracker.tbburst_count_min = config.tbburst_count_min
            self.tracker.tbburst_count_max = config.tbburst_count_max
            self.tracker.tbburst_interval_min = config.tbburst_interval_min
            self.tracker.tbburst_interval_max = config.tbburst_interval_max
            self.tracker.trigger_roi_size = getattr(config, "trigger_roi_size", 8)
            self.tracker.trigger_min_pixels = getattr(config, "trigger_min_pixels", 4)
            self.tracker.trigger_min_ratio = getattr(config, "trigger_min_ratio", 0.03)
            self.tracker.trigger_confirm_frames = getattr(config, "trigger_confirm_frames", 2)
            self.tracker.switch_confirm_frames = getattr(config, "switch_confirm_frames", 3)
            self.tracker.ema_alpha = getattr(config, "ema_alpha", 0.35)
            if hasattr(self.tracker, "_target_smoother"):
                self.tracker._target_smoother.switch_confirm_frames = int(self.tracker.switch_confirm_frames)
                self.tracker._target_smoother.ema_alpha = float(self.tracker.ema_alpha)
            self.tracker.rcs_pull_speed = config.rcs_pull_speed
            self.tracker.rcs_activation_delay = config.rcs_activation_delay
            self.tracker.rcs_rapid_click_threshold = config.rcs_rapid_click_threshold
            # Silent Mode
            self.tracker.silent_distance = getattr(config, "silent_distance", 1.0)
            self.tracker.silent_delay = getattr(config, "silent_delay", 100.0)
            self.tracker.silent_move_delay = getattr(config, "silent_move_delay", 500.0)
            self.tracker.silent_return_delay = getattr(config, "silent_return_delay", 500.0)
            self.tracker.in_game_sens = config.in_game_sens
            self.tracker.color = config.color
            self.tracker.mode = getattr(config, "mode", "ABCurves")
            self.tracker.mode_sec = getattr(config, "mode_sec", "ABCurves")
            self.tracker.selected_mouse_button = config.selected_mouse_button
            self.tracker.selected_mouse_button_sec = config.selected_mouse_button_sec
            
            # Update target FPS
            target_fps = getattr(config, "target_fps", 144)
            if hasattr(self.tracker, 'set_target_fps'):
                self.tracker.set_target_fps(target_fps)
            else:
                self.tracker._target_fps = float(target_fps)
            
            # Sec Aimbot
            self.tracker.normal_x_speed_sec = config.normal_x_speed_sec
            self.tracker.normal_y_speed_sec = config.normal_y_speed_sec
            self.tracker.normalsmooth_sec = config.normalsmooth_sec
            self.tracker.normalsmoothfov_sec = config.normalsmoothfov_sec
            self.tracker.fovsize_sec = config.fovsize_sec
            self.tracker.ads_fov_enabled_sec = getattr(config, "ads_fov_enabled_sec", False)
            self.tracker.ads_fovsize_sec = getattr(config, "ads_fovsize_sec", config.fovsize_sec)
            self.tracker.deadzone_fov_enabled_sec = getattr(config, "deadzone_fov_enabled_sec", False)
            self.tracker.deadzone_fovsize_sec = getattr(config, "deadzone_fovsize_sec", 6.0)
            self.tracker.deadzone_stop_delay_min_ms_sec = getattr(config, "deadzone_stop_delay_min_ms_sec", 15.0)
            self.tracker.deadzone_stop_delay_max_ms_sec = getattr(config, "deadzone_stop_delay_max_ms_sec", 45.0)
            self.tracker.ads_key_sec = getattr(config, "ads_key_sec", "Right Mouse Button")
            self.tracker.selected_mouse_button_sec = config.selected_mouse_button_sec
            
        except Exception as e:
            log_print(f"[UI] Sync error: {e}")

    def _apply_settings(self, data, config_name=None):
        try:
            data = self._strip_config_metadata(data)
            allowed_keys = set(config.to_dict().keys())
            changed_keys = set()
            for k, v in data.items():
                if not isinstance(k, str) or k.startswith("_") or k not in allowed_keys or callable(v):
                    continue
                if k in ("mode", "mode_sec"):
                    v = self._aim_mode_display_to_value(v)
                elif k in ("abcurves_commitment_ms", "abcurves_commitment_ms_sec"):
                    v = self._normalize_abcurves_commitment_ms(v)
                elif k == "udp_ip" and (not str(v).strip() or str(v).strip().lower() == "auto"):
                    v = self._detect_local_ipv4()
                old_val = getattr(config, k, None)
                if old_val != v:
                    changed_keys.add(k)
                setattr(config, k, v)
                if hasattr(self.tracker, k) and not callable(getattr(self.tracker, k)):
                    setattr(self.tracker, k, v)
                if k == "udp_ip":
                    self.saved_udp_ip = str(v)
                    if hasattr(self, "udp_ip_entry") and self.udp_ip_entry.winfo_exists():
                        prev_state = self.udp_ip_entry.cget("state")
                        try:
                            if prev_state != "normal":
                                self.udp_ip_entry.configure(state="normal")
                            self.udp_ip_entry.delete(0, "end")
                            self.udp_ip_entry.insert(0, str(v))
                        finally:
                            if prev_state != "normal":
                                self.udp_ip_entry.configure(state=prev_state)
                elif k == "mouse_api":
                    self.saved_mouse_api = str(v)
                elif k == "capture_mode":
                    self.capture.set_mode(str(v))
                    if hasattr(self, "capture_method_var"):
                        self.capture_method_var.set(str(v))
                
                if k in self._slider_widgets: 
                    self._set_slider_value(k, v)
                if k in self._checkbox_vars: 
                    self._set_checkbox_value(k, v)
                if k in self._option_widgets: 
                    if k in ["selected_mouse_button", "selected_mouse_button_sec"]:
                        self._set_btn_option_value(k, BUTTONS.get(v, str(v)))
                    elif k in ("ads_key", "ads_key_sec"):
                        self._set_option_value(k, self._ads_binding_to_display(v))
                    elif k in ("ads_key_type", "ads_key_type_sec"):
                        self._set_option_value(
                            k,
                            ADS_KEY_TYPE_VALUE_TO_DISPLAY.get(str(v).strip().lower(), "Hold"),
                        )
                    elif k == "trigger_ads_key_type":
                        self._set_option_value(
                            k,
                            ADS_KEY_TYPE_VALUE_TO_DISPLAY.get(str(v).strip().lower(), "Hold"),
                        )
                    elif k == "trigger_type":
                        trigger_type_display = {
                            "current": "Classic Trigger",
                            "rgb": "RGB Trigger",
                        }
                        self._set_option_value(k, trigger_type_display.get(str(v).lower(), "Classic Trigger"))
                    elif k == "rgb_color_profile":
                        rgb_profile_display = {
                            "red": "Red",
                            "yellow": "Yellow",
                            "purple": "Purple",
                            "custom": "Custom",
                        }
                        self._set_option_value(k, rgb_profile_display.get(str(v).lower(), "Purple"))
                    elif k == "trigger_activation_type":
                        trigger_activation_display = {
                            "hold_enable": "Hold to Enable",
                            "hold_disable": "Hold to Disable",
                            "toggle": "Toggle",
                        }
                        self._set_option_value(k, trigger_activation_display.get(str(v), "Hold to Enable"))
                    elif k == "magnet_activation_type":
                        magnet_activation_display = {
                            "hold_enable": "Hold to Enable",
                            "hold_disable": "Hold to Disable",
                            "toggle": "Toggle",
                        }
                        self._set_option_value(k, magnet_activation_display.get(str(v), "Hold to Enable"))
                    elif k == "magnet_mode":
                        self._set_option_value(k, self._aim_mode_value_to_display(v))
                    elif k == "magnet_trigger_type":
                        trigger_display = {
                            "current": "Classic Trigger",
                            "rgb": "RGB Trigger",
                        }
                        self._set_option_value(k, trigger_display.get(str(v).strip().lower(), "Classic Trigger"))
                    elif k == "magnet_rgb_color_profile":
                        rgb_display = {
                            "red": "Red",
                            "yellow": "Yellow",
                            "purple": "Purple",
                            "custom": "Custom",
                        }
                        self._set_option_value(k, rgb_display.get(str(v).strip().lower(), "Purple"))
                    elif k == "trigger_strafe_mode":
                        strafe_mode_display = {
                            "off": "Off",
                            "auto": "Auto Strafe",
                            "manual_wait": "Manual Wait",
                        }
                        self._set_option_value(k, strafe_mode_display.get(str(v), "Off"))
                    elif k in ("mode", "mode_sec"):
                        self._set_option_value(k, self._aim_mode_value_to_display(v))
                    elif k in ("abcurves_commitment_ms", "abcurves_commitment_ms_sec"):
                        self._set_option_value(k, f"{self._normalize_abcurves_commitment_ms(v)} ms")
                    else:
                        self._set_option_value(k, v)

                if k == "selected_mouse_button" and hasattr(self, "aim_key_bind_button"):
                    self._set_bind_button_text(self.aim_key_bind_button, self._ads_binding_to_display(v))
                elif k == "selected_mouse_button_sec" and hasattr(self, "aim_key_bind_button_sec"):
                    self._set_bind_button_text(self.aim_key_bind_button_sec, self._ads_binding_to_display(v))
                elif k == "selected_tb_btn" and hasattr(self, "tb_key_bind_button"):
                    self._set_bind_button_text(self.tb_key_bind_button, self._ads_binding_to_display(v))
                elif k == "ads_key" and hasattr(self, "ads_key_bind_button"):
                    self._set_bind_button_text(self.ads_key_bind_button, self._ads_binding_to_display(v))
                elif k == "ads_key_sec" and hasattr(self, "ads_key_bind_button_sec"):
                    self._set_bind_button_text(self.ads_key_bind_button_sec, self._ads_binding_to_display(v))
                elif k == "trigger_ads_key" and hasattr(self, "trigger_ads_key_bind_button"):
                    self._set_bind_button_text(self.trigger_ads_key_bind_button, self._ads_binding_to_display(v))
                elif k == "rcs_keybind" and hasattr(self, "rcs_key_bind_button"):
                    self._set_bind_button_text(self.rcs_key_bind_button, self._ads_binding_to_display(v))
                elif k == "magnet_keybind" and hasattr(self, "magnet_key_bind_button"):
                    self._set_bind_button_text(self.magnet_key_bind_button, self._ads_binding_to_display(v))

                if k == "serial_auto_switch_4m":
                    self.saved_serial_auto_switch_4m = bool(v)
                    if hasattr(self, "var_serial_auto_switch_4m"):
                        self.var_serial_auto_switch_4m.set(bool(v))
                
                # 鏇存柊 OpenCV 椤ず瑷疆鐨?UI 璁婇噺
                if k == "show_opencv_windows" and hasattr(self, "show_opencv_var"):
                    self.show_opencv_var.set(v)
                elif k == "show_mode_text" and hasattr(self, "show_mode_var"):
                    self.show_mode_var.set(v)
                elif k == "show_aimbot_status" and hasattr(self, "show_aimbot_status_var"):
                    self.show_aimbot_status_var.set(v)
                elif k == "show_triggerbot_status" and hasattr(self, "show_triggerbot_status_var"):
                    self.show_triggerbot_status_var.set(v)
                elif k == "show_target_count" and hasattr(self, "show_target_count_var"):
                    self.show_target_count_var.set(v)
                elif k == "show_crosshair" and hasattr(self, "show_crosshair_var"):
                    self.show_crosshair_var.set(v)
                elif k == "show_distance_text" and hasattr(self, "show_distance_var"):
                    self.show_distance_var.set(v)
                # 鏇存柊 NDI FOV 瑷疆
                elif k == "ndi_fov_enabled" and hasattr(self, "var_ndi_fov_enabled"):
                    self.var_ndi_fov_enabled.set(v)
                elif k == "ndi_fov" and hasattr(self, "ndi_fov_entry") and self.ndi_fov_entry.winfo_exists():
                    self.ndi_fov_entry.delete(0, "end")
                    self.ndi_fov_entry.insert(0, str(v))
                    if hasattr(self, "ndi_fov_slider"):
                        self.ndi_fov_slider.set(v)
                    self._update_ndi_fov_info()
                # 鏇存柊 UDP FOV 瑷疆
                elif k == "udp_fov_enabled" and hasattr(self, "var_udp_fov_enabled"):
                    self.var_udp_fov_enabled.set(v)
                elif k == "udp_fov" and hasattr(self, "udp_fov_entry") and self.udp_fov_entry.winfo_exists():
                    self.udp_fov_entry.delete(0, "end")
                    self.udp_fov_entry.insert(0, str(v))
                    if hasattr(self, "udp_fov_slider"):
                        self.udp_fov_slider.set(v)
                    self._update_udp_fov_info()

            if str(getattr(self, "_active_tab_name", "")) == "Trigger":
                if (
                    "trigger_type" in data
                    or "trigger_strafe_mode" in data
                    or "mouse_api" in data
                    or "selected_tb_btn" in data
                    or "trigger_ads_fov_enabled" in data
                    or "trigger_ads_key" in data
                    or "trigger_ads_key_type" in data
                ):
                    if not self._supports_trigger_strafe_ui(getattr(config, "mouse_api", "Medius")):
                        config.trigger_strafe_mode = "off"
                    self._show_tb_tab()
            if str(getattr(self, "_active_tab_name", "")) == "Magnet Trigger":
                if any(str(key).startswith("magnet_") for key in data):
                    self._show_magnet_trigger_tab()
            if str(getattr(self, "_active_tab_name", "")) == "Main Aimbot":
                if (
                    "mode" in changed_keys
                    or "mouse_api" in changed_keys
                    or "ads_fov_enabled" in changed_keys
                    or "deadzone_fov_enabled" in changed_keys
                ):
                    self._show_aimbot_tab()
            if str(getattr(self, "_active_tab_name", "")) == "Sec Aimbot":
                if (
                    "mode_sec" in changed_keys
                    or "mouse_api" in changed_keys
                    or "ads_fov_enabled_sec" in changed_keys
                    or "deadzone_fov_enabled_sec" in changed_keys
                ):
                    self._show_sec_aimbot_tab()

            # Keep removed features disabled even when importing older profile JSONs
            config.enabletb = False
            config.enablercs = False
            config.enable_magnet_trigger = False
            config.enableaim_sec = False
            config.anti_smoke_enabled = False
            config.anti_smoke_enabled_sec = False
            if str(getattr(config, "mode", "ABCurves")) not in AIM_MODE_VALUE_TO_DISPLAY:
                config.mode = "ABCurves"
            if config_name:
                self._active_quick_profile = str(config_name)
                self._refresh_quick_profile_highlights()
            self._update_header_status_pills()

            if any(k == "color" or str(k).startswith("custom_hsv_") for k in changed_keys):
                from src.utils.detection import reload_model
                self.tracker.model, self.tracker.class_names = reload_model()

            if any(k in changed_keys for k in ("abcurves_commitment_ms", "abcurves_seed", "abcurves_kernel_backend")):
                try:
                    from src.aim_system.abcurves_controller import prewarm_abcurves_async
                    prewarm_abcurves_async(self.tracker)
                except Exception:
                    pass
            
            msg = f"Loaded: {config_name}" if config_name else "Loaded config"
            try:
                self._log_config(f"{msg}")
            except:
                pass
        except Exception as e:
            log_print(f"[UI] Apply error: {e}")
            try:
                self._log_config(f"Apply error: {e}")
            except:
                pass

    def _save_new_config(self):
        name = simpledialog.askstring("Config name", "Enter the config name:")
        if not name:
            return
        self._do_save(name)

    def _save_config(self):
        name = self.config_option.get() or "default"
        self._do_save(name)

    def _normalize_config_display_name(self, name):
        import re
        normalized = str(name or "").strip()
        if normalized.lower().endswith(".json"):
            normalized = normalized[:-5]
        if normalized.lower().endswith("_cvm"):
            normalized = normalized[:-4]
        normalized = os.path.basename(normalized.replace("\\", "/"))
        normalized = re.sub(r"[^A-Za-z0-9_\- .]", "", normalized).replace("..", "").strip(" .")
        return normalized or "default"

    def _config_display_name_from_filename(self, filename):
        base_name = str(filename or "").strip()
        if base_name.lower().endswith(".json"):
            base_name = base_name[:-5]
        if base_name.lower().endswith("_cvm"):
            base_name = base_name[:-4]
        base_name = base_name.strip()
        return base_name or "default"

    def _config_filename_from_display_name(self, display_name):
        normalized = self._normalize_config_display_name(display_name)
        return f"{normalized}_cvm.json"

    def _resolve_config_path(self, display_name, force_new_suffix=False):
        from pathlib import Path
        normalized = self._normalize_config_display_name(display_name)
        configs_root = Path(str(get_configs_dir())).resolve()
        if force_new_suffix:
            filename = self._config_filename_from_display_name(normalized)
        else:
            file_map = getattr(self, "_config_file_map", {})
            filename = os.path.basename(str(file_map.get(normalized) or self._config_filename_from_display_name(normalized)))
        target = (configs_root / filename).resolve()
        if not target.is_relative_to(configs_root):
            raise ValueError(f"Unsafe config path rejected: {display_name}")
        return str(target), normalized

    def _build_config_payload(self, data):
        payload = {CVM_CONFIG_COMMENT_KEY: CVM_CONFIG_COMMENT_VALUE}
        payload.update(dict(data or {}))
        return payload

    def _strip_config_metadata(self, data):
        if not isinstance(data, dict):
            return {}
        cleaned = dict(data)
        cleaned.pop(CVM_CONFIG_COMMENT_KEY, None)
        return cleaned

    def _has_valid_config_comment(self, data):
        if not isinstance(data, dict):
            return False
        comment = str(data.get(CVM_CONFIG_COMMENT_KEY, "")).strip()
        return comment == CVM_CONFIG_COMMENT_VALUE

    def _config_fingerprint(self, data):
        normalized = self._strip_config_metadata(data)
        try:
            return json.dumps(normalized, sort_keys=True, ensure_ascii=False, separators=(",", ":"))
        except Exception:
            fallback = {str(k): str(v) for k, v in dict(normalized).items()}
            return json.dumps(fallback, sort_keys=True, ensure_ascii=False, separators=(",", ":"))

    def _load_importable_settings_from_json_file(self, file_path):
        if os.path.getsize(file_path) > 2 * 1024 * 1024:
            raise ValueError("Config file exceeds 2MB size limit.")
        with open(file_path, "r", encoding="utf-8") as f:
            raw_data = json.load(f)
        if not isinstance(raw_data, dict):
            raise ValueError("Imported file must contain a JSON object.")
        if not self._has_valid_config_comment(raw_data):
            raise ValueError("Invalid config file: missing CVM colorBot comment marker.")
        settings = self._strip_config_metadata(raw_data)
        if not isinstance(settings, dict):
            raise ValueError("Imported config payload is invalid.")
        return settings

    def _center_modal_window(self, window, width, height):
        try:
            window.update_idletasks()
            if self.winfo_exists():
                x = self.winfo_x() + max(0, (self.winfo_width() - width) // 2)
                y = self.winfo_y() + max(0, (self.winfo_height() - height) // 2)
            else:
                x = max(0, (window.winfo_screenwidth() - width) // 2)
                y = max(0, (window.winfo_screenheight() - height) // 2)
            window.geometry(f"{width}x{height}+{x}+{y}")
        except Exception:
            window.geometry(f"{width}x{height}")

    def _ask_dark_yes_no(self, title, message, yes_text="Yes", no_text="No"):
        result = {"value": False}
        dialog = ctk.CTkToplevel(self)
        dialog.title(title)
        dialog.resizable(False, False)
        dialog.configure(fg_color=COLOR_BG)
        dialog.transient(self)
        dialog.grab_set()
        self._center_modal_window(dialog, 460, 190)

        def _close_with(value):
            result["value"] = bool(value)
            try:
                dialog.grab_release()
            except Exception:
                pass
            dialog.destroy()

        dialog.protocol("WM_DELETE_WINDOW", lambda: _close_with(False))

        frame = ctk.CTkFrame(dialog, fg_color=COLOR_BG, corner_radius=0)
        frame.pack(fill="both", expand=True, padx=16, pady=14)

        ctk.CTkLabel(
            frame,
            text=message,
            text_color=COLOR_TEXT,
            font=("Roboto", 12),
            wraplength=420,
            justify="left",
            anchor="w",
        ).pack(fill="x", pady=(8, 18))

        btn_row = ctk.CTkFrame(frame, fg_color="transparent")
        btn_row.pack(fill="x", side="bottom")

        ctk.CTkButton(
            btn_row,
            text=no_text,
            command=lambda: _close_with(False),
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            width=100,
        ).pack(side="right")

        ctk.CTkButton(
            btn_row,
            text=yes_text,
            command=lambda: _close_with(True),
            fg_color=COLOR_TEXT,
            hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_BG,
            width=100,
        ).pack(side="right", padx=(0, 10))

        dialog.wait_window()
        return result["value"]

    def _ask_dark_string(self, title, prompt, initialvalue=""):
        result = {"value": None}
        dialog = ctk.CTkToplevel(self)
        dialog.title(title)
        dialog.resizable(False, False)
        dialog.configure(fg_color=COLOR_BG)
        dialog.transient(self)
        dialog.grab_set()
        self._center_modal_window(dialog, 500, 210)

        def _close_with(value):
            result["value"] = value
            try:
                dialog.grab_release()
            except Exception:
                pass
            dialog.destroy()

        dialog.protocol("WM_DELETE_WINDOW", lambda: _close_with(None))

        frame = ctk.CTkFrame(dialog, fg_color=COLOR_BG, corner_radius=0)
        frame.pack(fill="both", expand=True, padx=16, pady=14)

        ctk.CTkLabel(
            frame,
            text=prompt,
            text_color=COLOR_TEXT,
            font=("Roboto", 12),
            anchor="w",
            justify="left",
            wraplength=460,
        ).pack(fill="x", pady=(8, 10))

        entry = ctk.CTkEntry(
            frame,
            fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT,
            border_color=COLOR_BORDER,
        )
        entry.pack(fill="x", pady=(0, 18))
        entry.insert(0, str(initialvalue or ""))
        entry.focus_set()
        entry.select_range(0, "end")

        def _confirm():
            _close_with(entry.get().strip())

        btn_row = ctk.CTkFrame(frame, fg_color="transparent")
        btn_row.pack(fill="x", side="bottom")

        ctk.CTkButton(
            btn_row,
            text="Cancel",
            command=lambda: _close_with(None),
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            width=100,
        ).pack(side="right")

        ctk.CTkButton(
            btn_row,
            text="OK",
            command=_confirm,
            fg_color=COLOR_TEXT,
            hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_BG,
            width=100,
        ).pack(side="right", padx=(0, 10))

        dialog.bind("<Return>", lambda _evt: _confirm())
        dialog.bind("<Escape>", lambda _evt: _close_with(None))
        dialog.wait_window()
        return result["value"]

    def _import_config_settings(self, settings, source_name, import_title="Import", source_path=None, use_dark_dialog=False):
        data = self._build_config_payload(settings)
        target_path, normalized_name = self._resolve_config_path(source_name, force_new_suffix=True)

        if os.path.exists(target_path):
            same_source = False
            if source_path:
                try:
                    same_source = os.path.abspath(target_path) == os.path.abspath(source_path)
                except Exception:
                    same_source = False
            if not same_source:
                prompt_text = f"Profile '{normalized_name}' already exists. Overwrite it?"
                if use_dark_dialog:
                    should_overwrite = self._ask_dark_yes_no(import_title, prompt_text)
                else:
                    should_overwrite = messagebox.askyesno(import_title, prompt_text)
                if not should_overwrite:
                    self._log_config(f"{import_title} canceled: {normalized_name}")
                    return False, normalized_name

        with open(target_path, "w", encoding="utf-8") as f:
            json.dump(data, f, indent=4, ensure_ascii=False)

        self._refresh_config_list()
        if hasattr(self, "config_option") and self.config_option.winfo_exists():
            self.config_option.set(normalized_name)
        self._apply_settings(settings, config_name=normalized_name)
        self._log_config(f"Imported: {normalized_name}")
        return True, normalized_name

    def _get_clipboard_file_paths(self):
        if os.name != "nt" or USER32 is None or SHELL32 is None:
            return []

        if not USER32.OpenClipboard(None):
            return []

        try:
            if not USER32.IsClipboardFormatAvailable(CF_HDROP):
                return []
            h_drop = USER32.GetClipboardData(CF_HDROP)
            if not h_drop:
                return []

            file_paths = []
            count = int(SHELL32.DragQueryFileW(h_drop, DRAG_QUERY_FILE_COUNT, None, 0))
            for idx in range(count):
                length = int(SHELL32.DragQueryFileW(h_drop, idx, None, 0))
                if length <= 0:
                    continue
                buffer = ctypes.create_unicode_buffer(length + 1)
                copied = int(SHELL32.DragQueryFileW(h_drop, idx, buffer, length + 1))
                if copied <= 0:
                    continue
                path = str(buffer.value).strip()
                if path:
                    file_paths.append(path)
            return file_paths
        finally:
            USER32.CloseClipboard()

    def _get_clipboard_import_candidate(self):
        try:
            clipboard_text = str(self.clipboard_get() or "").strip()
        except tk.TclError:
            clipboard_text = ""
        except Exception:
            clipboard_text = ""

        if clipboard_text:
            try:
                raw_data = json.loads(clipboard_text)
                if isinstance(raw_data, dict) and self._has_valid_config_comment(raw_data):
                    settings = self._strip_config_metadata(raw_data)
                    return settings, "clipboard", "clipboard text"
            except Exception:
                pass

            potential_path = clipboard_text.strip().strip("\"'")
            if os.path.isfile(potential_path) and str(potential_path).lower().endswith(".json"):
                try:
                    settings = self._load_importable_settings_from_json_file(potential_path)
                    source_name = self._normalize_config_display_name(
                        os.path.splitext(os.path.basename(potential_path))[0]
                    )
                    return settings, source_name, f"clipboard path: {potential_path}"
                except Exception:
                    pass

        for file_path in self._get_clipboard_file_paths():
            if not str(file_path).lower().endswith(".json"):
                continue
            try:
                settings = self._load_importable_settings_from_json_file(file_path)
                source_name = self._normalize_config_display_name(
                    os.path.splitext(os.path.basename(file_path))[0]
                )
                return settings, source_name, f"clipboard file: {file_path}"
            except Exception:
                continue

        return None

    def _poll_clipboard_config_import(self):
        try:
            if not getattr(self, "_runtime_active", False):
                self._maybe_prompt_clipboard_config_import()
        except Exception as e:
            log_print(f"[UI] Clipboard config poll error: {e}")
        finally:
            try:
                if self.winfo_exists():
                    delay = 2500 if getattr(self, "_runtime_active", False) else self._clipboard_import_poll_interval_ms
                    self.after(delay, self._poll_clipboard_config_import)
            except Exception:
                pass

    def _maybe_prompt_clipboard_config_import(self):
        if str(getattr(self, "_active_tab_name", "")) != "Config":
            return
        if not hasattr(self, "config_option") or not self.config_option.winfo_exists():
            return
        if self._clipboard_import_prompt_open:
            return

        candidate = self._get_clipboard_import_candidate()
        if not candidate:
            return

        settings, suggested_name, source_label = candidate
        current_settings = self._strip_config_metadata(self._get_current_settings())
        current_fingerprint = self._config_fingerprint(current_settings)
        incoming_fingerprint = self._config_fingerprint(settings)

        if incoming_fingerprint in self._clipboard_import_imported_signatures:
            return

        if incoming_fingerprint == current_fingerprint:
            return

        if (
            incoming_fingerprint == self._clipboard_import_last_declined_signature
            and current_fingerprint == self._clipboard_import_last_declined_config_fingerprint
        ):
            return

        self._clipboard_import_prompt_open = True
        try:
            should_import = self._ask_dark_yes_no(
                "Import",
                "Detected a CVM config in clipboard. Do you want to import it?",
            )
            if not should_import:
                self._clipboard_import_last_declined_signature = incoming_fingerprint
                self._clipboard_import_last_declined_config_fingerprint = current_fingerprint
                self._log_config(f"Clipboard import skipped: {source_label}")
                return

            default_name = self._normalize_config_display_name(suggested_name or "clipboard")
            entered_name = self._ask_dark_string(
                "Config name",
                "Enter the config name:",
                initialvalue=default_name,
            )
            if not entered_name:
                self._clipboard_import_last_declined_signature = incoming_fingerprint
                self._clipboard_import_last_declined_config_fingerprint = current_fingerprint
                self._log_config("Clipboard import canceled: no config name.")
                return

            success, normalized_name = self._import_config_settings(
                settings,
                source_name=entered_name,
                import_title="Import",
                use_dark_dialog=True,
            )
            if success:
                self._clipboard_import_last_declined_signature = None
                self._clipboard_import_last_declined_config_fingerprint = None
                self._clipboard_import_imported_signatures.add(incoming_fingerprint)
                messagebox.showinfo("Import", f"Imported config: {normalized_name}")
            else:
                self._clipboard_import_last_declined_signature = incoming_fingerprint
                self._clipboard_import_last_declined_config_fingerprint = current_fingerprint
        finally:
            self._clipboard_import_prompt_open = False

    def _copy_file_to_clipboard(self, file_path):
        if os.name != "nt" or USER32 is None or KERNEL32 is None:
            raise RuntimeError("File clipboard export is only supported on Windows.")

        abs_path = os.path.abspath(file_path)
        if not os.path.isfile(abs_path):
            raise FileNotFoundError(abs_path)

        file_list_bytes = f"{abs_path}\0\0".encode("utf-16-le")
        dropfiles = DROPFILES()
        dropfiles.pFiles = ctypes.sizeof(DROPFILES)
        dropfiles.pt_x = 0
        dropfiles.pt_y = 0
        dropfiles.fNC = False
        dropfiles.fWide = True

        total_size = ctypes.sizeof(DROPFILES) + len(file_list_bytes)
        h_global = KERNEL32.GlobalAlloc(GHND, total_size)
        if not h_global:
            raise OSError("Failed to allocate clipboard memory.")

        locked_mem = KERNEL32.GlobalLock(h_global)
        if not locked_mem:
            KERNEL32.GlobalFree(h_global)
            raise OSError("Failed to lock clipboard memory.")

        try:
            ctypes.memmove(locked_mem, ctypes.byref(dropfiles), ctypes.sizeof(DROPFILES))
            ctypes.memmove(int(locked_mem) + ctypes.sizeof(DROPFILES), file_list_bytes, len(file_list_bytes))
        finally:
            KERNEL32.GlobalUnlock(h_global)

        if not USER32.OpenClipboard(None):
            KERNEL32.GlobalFree(h_global)
            raise OSError("Failed to open clipboard.")

        try:
            if not USER32.EmptyClipboard():
                KERNEL32.GlobalFree(h_global)
                raise OSError("Failed to empty clipboard.")
            if not USER32.SetClipboardData(CF_HDROP, h_global):
                KERNEL32.GlobalFree(h_global)
                raise OSError("Failed to set clipboard data.")
            h_global = None
        finally:
            USER32.CloseClipboard()

    def _do_save(self, name):
        path, normalized_name = self._resolve_config_path(name, force_new_suffix=True)
        settings = self._get_current_settings()
        data = self._build_config_payload(settings)
        try:
            with open(path, "w", encoding="utf-8") as f:
                json.dump(data, f, indent=4, ensure_ascii=False)
            self._refresh_config_list()
            self._populate_hud_quick_profile_buttons()
            self.config_option.set(normalized_name)
            self._log_config(f"Saved: {normalized_name}")
        except Exception as e:
            self._log_config(f"Save error: {e}")

    def _load_selected_config(self):
        path, normalized_name = self._resolve_config_path(self.config_option.get())
        try:
            with open(path, "r", encoding="utf-8") as f:
                data = json.load(f)
            if not isinstance(data, dict):
                raise ValueError("Config file must contain a JSON object.")
            settings = self._strip_config_metadata(data)
            self._apply_settings(settings, config_name=normalized_name)
        except Exception as e:
            self._log_config(f"Load error: {e}")

    def _export_selected_config(self):
        path, normalized_name = self._resolve_config_path(self.config_option.get())
        try:
            with open(path, "r", encoding="utf-8") as f:
                raw_data = json.load(f)
            if not isinstance(raw_data, dict):
                raise ValueError("Config file must contain a JSON object.")

            settings = self._strip_config_metadata(raw_data)
            export_payload = self._build_config_payload(settings)
            if raw_data != export_payload:
                with open(path, "w", encoding="utf-8") as f:
                    json.dump(export_payload, f, indent=4, ensure_ascii=False)

            self._copy_file_to_clipboard(path)
            self._log_config(f"Exported file to clipboard: {normalized_name}")
            messagebox.showinfo("Export", "Config file copied to clipboard. You can now paste it elsewhere.")
        except Exception as e:
            self._log_config(f"Export error: {e}")
            messagebox.showerror("Export", f"Export failed:\n{e}")

    def _import_config_file(self):
        file_path = filedialog.askopenfilename(
            title="Import config file",
            filetypes=[("JSON files", "*.json"), ("All files", "*.*")],
        )
        if not file_path:
            return

        try:
            settings = self._load_importable_settings_from_json_file(file_path)
            source_name = self._normalize_config_display_name(os.path.splitext(os.path.basename(file_path))[0])
            success, normalized_name = self._import_config_settings(
                settings,
                source_name=source_name,
                import_title="Import",
                source_path=file_path,
                use_dark_dialog=True,
            )
            if success:
                messagebox.showinfo("Import", f"Imported config: {normalized_name}")
        except Exception as e:
            self._log_config(f"Import error: {e}")
            messagebox.showerror("Import", f"Import failed:\n{e}")

    def _delete_selected_config(self):
        try:
            self._refresh_config_list()
            file_map = dict(getattr(self, "_config_file_map", {}))
            display_names = sorted(file_map.keys(), key=lambda item: str(item).lower())

            if len(display_names) <= 1:
                self._log_config("Delete blocked: at least one config must remain.")
                messagebox.showwarning("Delete", "At least one config must remain.")
                return

            selected = self._normalize_config_display_name(self.config_option.get())
            if selected not in file_map:
                selected = display_names[0]

            filename = file_map.get(selected)
            if not filename:
                self._log_config("Delete error: no config selected.")
                return

            target_path = os.path.join(str(get_configs_dir()), filename)
            if not os.path.isfile(target_path):
                self._log_config(f"Delete error: file not found ({selected})")
                messagebox.showerror("Delete", f"Config file not found:\n{target_path}")
                return

            should_delete = self._ask_dark_yes_no(
                "Delete",
                f"Delete config '{selected}'?\nThis action cannot be undone.",
                yes_text="Delete",
                no_text="Cancel",
            )
            if not should_delete:
                self._log_config(f"Delete canceled: {selected}")
                return

            os.remove(target_path)
            self._log_config(f"Deleted: {selected}")
            self._refresh_config_list()
            self._populate_hud_quick_profile_buttons()
        except Exception as e:
            self._log_config(f"Delete error: {e}")
            messagebox.showerror("Delete", f"Delete failed:\n{e}")

    def _refresh_config_list(self):
        configs_dir = str(get_configs_dir())
        os.makedirs(configs_dir, exist_ok=True)
        raw_files = [f for f in os.listdir(configs_dir) if str(f).lower().endswith(".json")]
        file_map = {}
        for filename in sorted(raw_files, key=lambda item: str(item).lower()):
            display_name = self._config_display_name_from_filename(filename)
            existing = file_map.get(display_name)
            if existing:
                existing_is_new = str(existing).lower().endswith("_cvm.json")
                current_is_new = str(filename).lower().endswith("_cvm.json")
                if existing_is_new and not current_is_new:
                    continue
                if current_is_new and not existing_is_new:
                    file_map[display_name] = filename
                continue
            file_map[display_name] = filename

        if not file_map:
            file_map = {"default": self._config_filename_from_display_name("default")}

        self._config_file_map = file_map
        display_names = sorted(file_map.keys(), key=lambda item: str(item).lower())
        current = self._normalize_config_display_name(self.config_option.get())

        self.config_option.configure(values=display_names)
        if current in display_names:
            self.config_option.set(current)
        else:
            self.config_option.set(display_names[0])

    def _on_config_selected(self, val):
        self._log_config(f"Selected config: {self._normalize_config_display_name(val)}")

    def _log_config(self, msg):
        try:
            self.config_log.insert("end", f"> {msg}\n")
            self.config_log.see("end")
        except: pass

    # --- NDI & Capture Callbacks ---

    def _capture_display_mode(self, mode=None):
        internal = str(mode if mode is not None else getattr(self.capture, "mode", "NDI"))
        if internal == "CaptureCard":
            return "Capture Card (OpenCV)"
        if internal == "CaptureCardGStreamer":
            return "Capture Card (GStreamer)"
        return internal

    def _capture_internal_mode(self, display_name):
        if display_name == "Capture Card (OpenCV)":
            return "CaptureCard"
        if display_name == "Capture Card (GStreamer)":
            return "CaptureCardGStreamer"
        return str(display_name)

    def _capture_summary_text(self):
        mode = self._capture_display_mode()
        connected = False
        try:
            connected = bool(self.capture.is_connected())
        except Exception:
            connected = False
        state = t("Connected") if connected else t("Disconnected")
        extra = ""
        internal = str(getattr(self.capture, "mode", ""))
        if internal in ("CaptureCard", "CaptureCardGStreamer"):
            backend = ""
            if internal == "CaptureCard":
                backend_name = str(getattr(config, "capture_opencv_backend", "dshow")).strip().lower()
                backend = "  UVC" if backend_name in ("uvc", "msmf") else "  DirectShow"
            extra = (
                f"  ·{backend}  Device {int(getattr(config, 'capture_device_index', 0))}  "
                f"{int(getattr(config, 'capture_width', 1920))}x{int(getattr(config, 'capture_height', 1080))}"
            )
        return f"{mode}  ·  {state}{extra}"

    def _refresh_capture_entry_card(self):
        self._apply_runtime_settings_lock()

    def _on_capture_method_changed(self, val):
        if getattr(self, "_ignore_settings_events", False):
            return
        if self._runtime_settings_locked():
            self._restore_locked_capture_method_option()
            self._warn_runtime_settings_locked("capture")
            return
        self.capture_method_var.set(val)
        internal_mode = self._capture_internal_mode(val)
        previous_mode = str(getattr(self.capture, "mode", ""))
        config.capture_mode = internal_mode
        self._set_status_indicator(f"Status: Switching to {val}...", COLOR_TEXT_DIM)
        self._capture_switching = True
        self._capture_connect_job_id += 1

        def _switch():
            try:
                self.capture.set_mode(internal_mode)
                error = None
            except Exception as e:
                error = str(e)
            self.after(0, lambda: self._on_capture_mode_switched(val, internal_mode, previous_mode, error))

        threading.Thread(target=_switch, daemon=True, name="CaptureModeSwitch").start()

    def _on_capture_mode_switched(self, display_name, internal_mode, previous_mode, error):
        self._capture_switching = False
        if error:
            self._set_status_indicator(f"Status: Capture switch failed: {error}", COLOR_DANGER)
        else:
            self._set_status_indicator(f"Status: Mode {display_name}", COLOR_TEXT)
        self._update_capture_ui()
        self._refresh_capture_entry_card()

    def _process_source_updates(self):
        if self.capture.mode == "NDI":
            updates = self.capture.ndi.get_pending_source_updates()
            for names in updates:
                self._apply_sources_to_ui(names)
            self.after(150, self._process_source_updates)
        else:
            self.after(1000, self._process_source_updates)

    def _refresh_sources(self):
        if self.capture.mode == "NDI":
            names = self.capture.ndi.refresh_sources()
            self._apply_sources_to_ui(names)
            self._set_status_indicator("Status: Refreshing NDI", COLOR_TEXT)

    def _update_ndi_fov_slider_max(self, width, height):
        """鏇存柊 NDI FOV 婊戞鐨勬渶澶у€硷紙姝ｆ柟褰㈣鍒囷紝浣跨敤杓冨皬鐨勫昂瀵革級"""
        if hasattr(self, 'ndi_fov_slider') and self.ndi_fov_slider.winfo_exists():
            # 姝ｆ柟褰㈣鍒囷紝鏈€澶у€艰ō鐐哄搴﹀拰楂樺害涓純灏忕殑涓€鍗?
            max_fov = max(16, min(width, height) // 2) if (width and height) else 1920
            self.ndi_fov_slider.configure(to=max_fov)
            # 濡傛灉鐣跺墠鍊艰秴閬庢柊鐨勬渶澶у€硷紝瑾挎暣鐐烘渶澶у€?
            current_val = int(getattr(config, "ndi_fov", 320))
            if current_val > max_fov:
                config.ndi_fov = max_fov
                self.ndi_fov_slider.set(max_fov)
                if hasattr(self, 'ndi_fov_entry') and self.ndi_fov_entry.winfo_exists():
                    self.ndi_fov_entry.delete(0, "end")
                    self.ndi_fov_entry.insert(0, str(max_fov))
            # 鏇存柊璩囪▕椤ず
            self._update_ndi_fov_info()
    
    def _update_udp_fov_slider_max(self, width, height):
        """鏇存柊 UDP FOV 婊戞鐨勬渶澶у€硷紙姝ｆ柟褰㈣鍒囷紝浣跨敤杓冨皬鐨勫昂瀵革級"""
        if hasattr(self, 'udp_fov_slider') and self.udp_fov_slider.winfo_exists():
            # 姝ｆ柟褰㈣鍒囷紝鏈€澶у€艰ō鐐哄搴﹀拰楂樺害涓純灏忕殑涓€鍗?
            max_fov = max(16, min(width, height) // 2) if (width and height) else 1920
            self.udp_fov_slider.configure(to=max_fov)
            # 濡傛灉鐣跺墠鍊艰秴閬庢柊鐨勬渶澶у€硷紝瑾挎暣鐐烘渶澶у€?
            current_val = int(getattr(config, "udp_fov", 320))
            if current_val > max_fov:
                config.udp_fov = max_fov
                self.udp_fov_slider.set(max_fov)
                if hasattr(self, 'udp_fov_entry') and self.udp_fov_entry.winfo_exists():
                    self.udp_fov_entry.delete(0, "end")
                    self.udp_fov_entry.insert(0, str(max_fov))
            # 鏇存柊璩囪▕椤ず
            self._update_udp_fov_info()
    
    def _connect_to_selected(self):
        if self.capture.mode == "NDI":
            sources = self.capture.ndi.get_source_list()
            if not sources: return
            
            selected = self.source_option.get()
            if selected and selected not in ["(no sources)", "(Scanning...)"]:
                self.capture.ndi.set_selected_source(selected)
                # 淇濆瓨閬镐腑鐨?NDI 婧?
                self.saved_ndi_source = selected
                config.last_ndi_source = selected
            
            success, error = self.capture.connect_ndi(selected)
            if success:
                self._set_status_indicator("Status: NDI connected", COLOR_TEXT)
                # 閫ｆ帴鎴愬姛寰岋紝鍢楄│鐛插彇鐣潰灏哄涓︽洿鏂版粦姊濇渶澶у€?
                self.after(500, self._update_ndi_fov_sliders_after_connect)  # 寤堕伈涓€榛炰互纰轰繚鐣潰宸叉簴鍌欏ソ
            else:
                self._set_status_indicator(f"Status: NDI error: {error}", COLOR_DANGER)
    
    def _update_ndi_fov_sliders_after_connect(self):
        """閫ｆ帴鎴愬姛寰屾洿鏂?NDI FOV 婊戞鐨勬渶澶у€?"""
        width, height = self.capture.get_frame_dimensions()
        if width and height:
            self._update_ndi_fov_slider_max(width, height)
            log_print(f"[UI] NDI frame dimensions: {width}x{height}, updated FOV slider max values")
            if hasattr(self, '_ndi_retry_count'):
                self._ndi_retry_count = 0
        else:
            # 濡傛灉绗竴娆＄嵅鍙栧け鏁楋紝鍐嶈│涓€娆★紙鏈€澶氳│3娆★級
            if not hasattr(self, '_ndi_retry_count'):
                self._ndi_retry_count = 0
            self._ndi_retry_count += 1
            if self._ndi_retry_count < 3:
                self.after(500, self._update_ndi_fov_sliders_after_connect)
            else:
                self._ndi_retry_count = 0
                
    def _connect_udp(self):
        if self.capture.mode == "UDP":
            ip = self.udp_ip_entry.get()
            port = self.udp_port_entry.get()
            
            # 淇濆瓨鍒板収瀛樺拰 config
            self.saved_udp_ip = ip
            self.saved_udp_port = port
            config.udp_ip = ip
            config.udp_port = port
            
            success, error = self.capture.connect_udp(ip, port)
            if success:
                self._set_status_indicator("Status: UDP connected", COLOR_TEXT)
                # 閫ｆ帴鎴愬姛寰岋紝鍢楄│鐛插彇鐣潰灏哄涓︽洿鏂版粦姊濇渶澶у€?
                self.after(500, self._update_udp_fov_sliders_after_connect)  # 寤堕伈涓€榛炰互纰轰繚鐣潰宸叉簴鍌欏ソ
            else:
                self._set_status_indicator(f"Status: UDP connect failed: {error}", COLOR_DANGER)
                log_print(f"[UI] UDP connection failed: {error}")
    
    def _update_udp_fov_sliders_after_connect(self):
        """閫ｆ帴鎴愬姛寰屾洿鏂?UDP FOV 婊戞鐨勬渶澶у€?"""
        width, height = self.capture.get_frame_dimensions()
        if width and height:
            self._update_udp_fov_slider_max(width, height)
            log_print(f"[UI] UDP frame dimensions: {width}x{height}, updated FOV slider max values")
        else:
            # 濡傛灉绗竴娆＄嵅鍙栧け鏁楋紝鍐嶈│涓€娆★紙鏈€澶氳│3娆★級
            if not hasattr(self, '_udp_retry_count'):
                self._udp_retry_count = 0
            self._udp_retry_count += 1
            if self._udp_retry_count < 3:
                self.after(500, self._update_udp_fov_sliders_after_connect)
            else:
                self._udp_retry_count = 0
    
    def _connect_capture_card(self):
        """Connect CaptureCard off the UI thread so DirectShow open cannot freeze the panel."""
        if self.capture.mode not in ["CaptureCard", "CaptureCardGStreamer"]:
            return
        if hasattr(self, "capture_card_device_option") and self.capture_card_device_option.winfo_exists():
            self._on_capture_card_device_selected(self.capture_card_device_option.get())

        if hasattr(self, "capture_card_width_entry") and hasattr(self, "capture_card_height_entry"):
            try:
                width = int(self.capture_card_width_entry.get())
                height = int(self.capture_card_height_entry.get())
                config.capture_width = width
                config.capture_height = height
                self._update_capture_card_center_display()
            except ValueError:
                pass

        self._update_capture_card_center_display()
        self._capture_connect_job_id += 1
        job_id = self._capture_connect_job_id
        mode_name = "CaptureCardGStreamer" if self.capture.mode == "CaptureCardGStreamer" else "CaptureCard"
        self._set_status_indicator(f"Status: {mode_name} connecting...", COLOR_TEXT_DIM)

        def _worker():
            try:
                success, error = self.capture.connect_capture_card(config)
            except Exception as e:
                success, error = False, str(e)
            self.after(0, lambda: self._on_capture_card_connect_done(job_id, success, error))

        threading.Thread(target=_worker, daemon=True, name="CaptureCardConnect").start()

    def _on_capture_card_connect_done(self, job_id, success, error):
        if job_id != getattr(self, "_capture_connect_job_id", 0):
            return
        mode_name = "CaptureCardGStreamer" if self.capture.mode == "CaptureCardGStreamer" else "CaptureCard"
        if success:
            waiting = (
                mode_name == "CaptureCardGStreamer"
                and self.capture.capture_card_gstreamer_camera
                and hasattr(self.capture.capture_card_gstreamer_camera, "has_frame")
                and not self.capture.capture_card_gstreamer_camera.has_frame()
            )
            if waiting:
                self._set_status_indicator(
                    "Status: CaptureCardGStreamer connected (waiting first frame)",
                    COLOR_WARNING,
                )
                log_print("[UI] CaptureCardGStreamer connected, waiting for first frame.")
            else:
                self._set_status_indicator(f"Status: {mode_name} connected", COLOR_TEXT)
                log_print(f"[UI] {mode_name} connection successful.")
        else:
            self._set_status_indicator(f"Status: CaptureCard connect failed: {error}", COLOR_DANGER)
            log_print(f"[UI] CaptureCard connection failed: {error}")
        self._refresh_capture_entry_card()

    # --- MSS Callbacks ---
    def _on_mss_monitor_changed(self, event=None):
        """MSS Monitor Index 鏀硅畩"""
        if hasattr(self, 'mss_monitor_entry') and self.mss_monitor_entry.winfo_exists():
            try:
                val = int(self.mss_monitor_entry.get())
                config.mss_monitor_index = val
            except ValueError:
                pass
    
    def _on_mss_fov_x_slider_changed(self, val):
        """MSS FOV X 婊戞鏀硅畩"""
        if self._runtime_settings_locked():
            return
        int_val = int(round(val))
        config.mss_fov_x = int_val
        if hasattr(self, 'mss_fov_x_entry') and self.mss_fov_x_entry.winfo_exists():
            self.mss_fov_x_entry.delete(0, "end")
            self.mss_fov_x_entry.insert(0, str(int_val))
        self._update_mss_capture_info()
        # 鍗虫檪鏇存柊宸查€ｆ帴鐨?MSS 鎿峰彇鍣?
        if self.capture.mss_capture and self.capture.mss_capture.is_connected():
            fov_y = int(getattr(config, "mss_fov_y", 320))
            self.capture.mss_capture.set_fov(int_val, fov_y)
    
    def _on_mss_fov_x_entry_changed(self, event=None):
        """MSS FOV X 杓稿叆妗嗘敼璁?"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'mss_fov_x_entry') and self.mss_fov_x_entry.winfo_exists():
            try:
                val = int(self.mss_fov_x_entry.get())
                val = max(16, min(1920, val))
                config.mss_fov_x = val
                if hasattr(self, 'mss_fov_x_slider'):
                    self.mss_fov_x_slider.set(val)
                self._update_mss_capture_info()
                if self.capture.mss_capture and self.capture.mss_capture.is_connected():
                    fov_y = int(getattr(config, "mss_fov_y", 320))
                    self.capture.mss_capture.set_fov(val, fov_y)
            except ValueError:
                pass
    
    def _on_mss_fov_y_slider_changed(self, val):
        """MSS FOV Y slider"""
        if self._runtime_settings_locked():
            return
        int_val = int(round(val))
        config.mss_fov_y = int_val
        if hasattr(self, 'mss_fov_y_entry') and self.mss_fov_y_entry.winfo_exists():
            self.mss_fov_y_entry.delete(0, "end")
            self.mss_fov_y_entry.insert(0, str(int_val))
        self._update_mss_capture_info()
        if self.capture.mss_capture and self.capture.mss_capture.is_connected():
            fov_x = int(getattr(config, "mss_fov_x", 320))
            self.capture.mss_capture.set_fov(fov_x, int_val)
    
    def _on_mss_fov_y_entry_changed(self, event=None):
        """MSS FOV Y entry"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'mss_fov_y_entry') and self.mss_fov_y_entry.winfo_exists():
            try:
                val = int(self.mss_fov_y_entry.get())
                val = max(16, min(1080, val))
                config.mss_fov_y = val
                if hasattr(self, 'mss_fov_y_slider'):
                    self.mss_fov_y_slider.set(val)
                self._update_mss_capture_info()
                if self.capture.mss_capture and self.capture.mss_capture.is_connected():
                    fov_x = int(getattr(config, "mss_fov_x", 320))
                    self.capture.mss_capture.set_fov(fov_x, val)
            except ValueError:
                pass
    
    def _update_mss_capture_info(self):
        """鏇存柊 MSS 鎿峰彇绡勫湇璩囪▕椤ず"""
        if hasattr(self, 'mss_capture_info_label') and self.mss_capture_info_label.winfo_exists():
            fov_x = int(getattr(config, "mss_fov_x", 320))
            fov_y = int(getattr(config, "mss_fov_y", 320))
            total_w = fov_x * 2
            total_h = fov_y * 2
            self.mss_capture_info_label.configure(
                text=f"Capture area: {total_w} x {total_h} px (centered on screen)"
            )
    
    def _connect_mss(self):
        """閫ｆ帴 MSS 铻㈠箷鎿峰彇"""
        if self.capture.mode == "MSS":
            monitor_index = int(getattr(config, "mss_monitor_index", 1))
            fov_x = int(getattr(config, "mss_fov_x", 320))
            fov_y = int(getattr(config, "mss_fov_y", 320))
            
            # 寰炶几鍏ユ鏇存柊
            if hasattr(self, 'mss_monitor_entry') and self.mss_monitor_entry.winfo_exists():
                try:
                    monitor_index = int(self.mss_monitor_entry.get())
                    config.mss_monitor_index = monitor_index
                except ValueError:
                    pass
            
            success, error = self.capture.connect_mss(monitor_index, fov_x, fov_y)
            if success:
                self._set_status_indicator(f"Status: MSS connected (Monitor {monitor_index})", COLOR_TEXT)
            else:
                self._set_status_indicator(f"Status: MSS connect failed: {error}", COLOR_DANGER)
                log_print(f"[UI] MSS connection failed: {error}")
    
    # --- NDI FOV Callbacks ---
    def _on_ndi_fov_enabled_changed(self):
        """NDI FOV enable"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'var_ndi_fov_enabled'):
            config.ndi_fov_enabled = self.var_ndi_fov_enabled.get()
    
    def _on_ndi_fov_slider_changed(self, val):
        """NDI FOV slider"""
        if self._runtime_settings_locked():
            return
        int_val = int(round(val))
        config.ndi_fov = int_val
        if hasattr(self, 'ndi_fov_entry') and self.ndi_fov_entry.winfo_exists():
            self.ndi_fov_entry.delete(0, "end")
            self.ndi_fov_entry.insert(0, str(int_val))
        self._update_ndi_fov_info()
    
    def _on_ndi_fov_entry_changed(self, event=None):
        """NDI FOV entry"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'ndi_fov_entry') and self.ndi_fov_entry.winfo_exists():
            try:
                val = int(self.ndi_fov_entry.get())
                val = max(16, min(1920, val))
                config.ndi_fov = val
                if hasattr(self, 'ndi_fov_slider'):
                    self.ndi_fov_slider.set(val)
                self._update_ndi_fov_info()
            except ValueError:
                pass
    
    def _update_ndi_fov_info(self):
        """鏇存柊 NDI 瑁佸垏绡勫湇璩囪▕椤ず"""
        if hasattr(self, 'ndi_fov_info_label') and self.ndi_fov_info_label.winfo_exists():
            fov = int(getattr(config, "ndi_fov", 320))
            total_size = fov * 2
            self.ndi_fov_info_label.configure(
                text=f"Crop area: {total_size} x {total_size} px (square, centered on frame)"
            )
    
    # --- UDP FOV Callbacks ---
    def _on_udp_fov_enabled_changed(self):
        """UDP FOV enable"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'var_udp_fov_enabled'):
            config.udp_fov_enabled = self.var_udp_fov_enabled.get()
    
    def _on_udp_fov_slider_changed(self, val):
        """UDP FOV slider"""
        if self._runtime_settings_locked():
            return
        int_val = int(round(val))
        config.udp_fov = int_val
        if hasattr(self, 'udp_fov_entry') and self.udp_fov_entry.winfo_exists():
            self.udp_fov_entry.delete(0, "end")
            self.udp_fov_entry.insert(0, str(int_val))
        self._update_udp_fov_info()
    
    def _on_udp_fov_entry_changed(self, event=None):
        """UDP FOV entry"""
        if self._runtime_settings_locked():
            return
        if hasattr(self, 'udp_fov_entry') and self.udp_fov_entry.winfo_exists():
            try:
                val = int(self.udp_fov_entry.get())
                val = max(16, min(1920, val))
                config.udp_fov = val
                if hasattr(self, 'udp_fov_slider'):
                    self.udp_fov_slider.set(val)
                self._update_udp_fov_info()
            except ValueError:
                pass
    
    def _update_udp_fov_info(self):
        """鏇存柊 UDP 瑁佸垏绡勫湇璩囪▕椤ず"""
        if hasattr(self, 'udp_fov_info_label') and self.udp_fov_info_label.winfo_exists():
            fov = int(getattr(config, "udp_fov", 320))
            total_size = fov * 2
            self.udp_fov_info_label.configure(
                text=f"Crop area: {total_size} x {total_size} px (square, centered on frame)"
            )

    def _normalize_mouse_api_name(self, mode):
        mode_norm = str(mode).strip().lower()
        if mode_norm == "net":
            return "Net"
        if mode_norm in ("kmboxa", "kmboxa_api", "kmboxaapi", "kma", "kmboxa-api"):
            return "KmboxA"
        if mode_norm == "dhz":
            return "DHZ"
        if mode_norm in ("makxdmakapi", "makxd_makapi", "makxd-makapi", "makxd makapi", "makxd_mak", "makxd-mak"):
            return "MakxdMakAPI"
        if mode_norm in ("makapi", "mak_api", "mak-api", "mak api"):
            return "MakAPI"
        if mode_norm in ("makv2binary", "makv2_binary", "makv2-binary", "binary"):
            return "MakV2Binary"
        if mode_norm in ("makv2", "mak_v2", "mak-v2"):
            return "MakV2"
        if mode_norm in ("makcucontroller", "makcu_controller", "makcu-controller", "makcu controller"):
            return "MakcuController"
        if mode_norm == "arduino":
            return "Arduino"
        if mode_norm in ("sendinput", "win32", "win32api", "win32_sendinput", "win32-sendinput"):
            return "SendInput"
        if mode_norm == "ferrum":
            return "Ferrum"
        if mode_norm in ("medius", "k4tech", "k4"):
            return "Medius"
        return "Serial"

    def _normalize_keyboard_api_name(self, mode):
        raw = str(mode or "").strip()
        lowered = raw.lower()
        if lowered in {"", "follow", "follow mouse api", "follow_mouse_api", "follow-mouse-api"}:
            return "Follow Mouse API"
        if lowered == "serial (makcu)":
            return "Serial (Makcu)"
        if lowered in ("makapi", "mak_api", "mak-api", "mak api"):
            return "MAK API"
        return self._normalize_mouse_api_name(raw)

    def _supports_trigger_strafe_ui(self, mode=None) -> bool:
        selected_mode = mode if mode is not None else getattr(config, "mouse_api", "Medius")
        try:
            from src.utils import mouse as mouse_backend

            return bool(mouse_backend.supports_trigger_strafe_ui(selected_mode))
        except Exception:
            normalized = self._normalize_mouse_api_name(selected_mode)
            return normalized in {"SendInput", "Net", "KmboxA", "DHZ", "Ferrum", "MakcuController", "Medius", "MakAPI"}

    def _supports_keyboard_state(self, mode=None) -> bool:
        if not bool(getattr(config, "keyboard_api_enabled", False)):
            return False
        selected_mode = mode if mode is not None else getattr(config, "keyboard_api", "Follow Mouse API")
        if str(selected_mode).strip().lower() in {"", "follow", "follow mouse api", "follow_mouse_api", "follow-mouse-api"}:
            selected_mode = getattr(config, "mouse_api", "Medius")
        try:
            from src.utils import mouse as mouse_backend

            return bool(mouse_backend.supports_keyboard_state(selected_mode))
        except Exception:
            normalized = self._normalize_mouse_api_name(selected_mode)
            return normalized in {"SendInput", "Net", "KmboxA", "DHZ", "MakcuController", "Medius", "MakAPI"}

    def _toggle_hardware_info_details(self):
        self._hardware_info_expanded = not bool(getattr(self, "_hardware_info_expanded", False))

        if hasattr(self, "hardware_details_toggle") and self.hardware_details_toggle.winfo_exists():
            self.hardware_details_toggle.configure(
                text=f"{t('Hardware Info')} {'▼' if self._hardware_info_expanded else '▶'}"
            )

        if hasattr(self, "hardware_details_label") and self.hardware_details_label.winfo_exists():
            if self._hardware_info_expanded:
                self.hardware_details_label.pack(fill="x", pady=(2, 0))
                self._update_hardware_status_ui()
            else:
                self.hardware_details_label.pack_forget()

    def _build_hardware_details_text(self, mode: str, connected: bool) -> str:
        auto_connect = bool(getattr(config, "auto_connect_mouse_api", False))
        keyboard_enabled = bool(getattr(config, "keyboard_api_enabled", False))
        keyboard_api = str(getattr(config, "keyboard_api", "Follow Mouse API"))
        keyboard_connected = False
        keyboard_backend = keyboard_api if keyboard_enabled else "Disabled"
        details = [
            t("Backend: {value}", value=mode),
            t("Keyboard Enabled: {value}", value=t("Yes") if keyboard_enabled else t("No")),
            t("Keyboard API: {value}", value=keyboard_api),
            t("Connected: {value}", value=t("Yes") if connected else t("No")),
            t("Auto Start On Startup: {value}", value=t("Yes") if auto_connect else t("No")),
        ]

        mouse_backend = None
        mouse_state = None
        net_api_module = None
        kmboxa_api_module = None
        try:
            from src.utils import mouse as mouse_backend
            from src.utils.mouse import NetAPI as net_api_module
            from src.utils.mouse import KmboxAAPI as kmboxa_api_module
            from src.utils.mouse import state as mouse_state
            if keyboard_enabled:
                keyboard_connected = bool(mouse_backend.is_keyboard_backend_connected())
                keyboard_backend = mouse_backend.get_keyboard_active_backend()
        except Exception:
            pass

        details.append(t("Keyboard Backend Connected: {value}", value=t("Yes") if keyboard_connected else t("No")))
        details.append(t("Keyboard Active Backend: {value}", value=keyboard_backend))

        if mode == "Net":
            ip = str(getattr(config, "net_ip", ""))
            port = str(getattr(config, "net_port", ""))
            uuid = str(getattr(config, "net_uuid", getattr(config, "net_mac", "")))
            details.append(f"IP/Port: {ip}:{port}")
            details.append(f"UUID: {uuid or '(empty)'}")
            try:
                if mouse_backend is not None:
                    details.append(f"DLL: {mouse_backend.get_expected_kmnet_dll_name()}")
                loaded_path = getattr(net_api_module, "_loaded_module_path", "")
                if loaded_path:
                    details.append(f"Loaded: {os.path.basename(loaded_path)}")
            except Exception:
                pass
        elif mode == "DHZ":
            ip = str(getattr(config, "dhz_ip", ""))
            port = str(getattr(config, "dhz_port", ""))
            random_shift = str(getattr(config, "dhz_random", 0))
            details.append(f"IP/Port: {ip}:{port}")
            details.append(f"Random Shift: {random_shift}")
            try:
                dhz_client = getattr(mouse_state, "dhz_client", None)
                if dhz_client is not None and hasattr(dhz_client, "addr"):
                    details.append(f"Active Target: {dhz_client.addr[0]}:{dhz_client.addr[1]}")
            except Exception:
                pass
        elif mode == "KmboxA":
            vid_pid = str(getattr(config, "kmboxa_vid_pid", "")).strip()
            vid = int(getattr(config, "kmboxa_vid", 0))
            pid = int(getattr(config, "kmboxa_pid", 0))
            details.append(f"VID/PID Input: {vid_pid or '(empty)'}")
            details.append(f"VID/PID Parsed: {vid}/{pid}")
            try:
                if mouse_backend is not None:
                    details.append(f"DLL: {mouse_backend.get_expected_kmboxa_dll_name()}")
                loaded_path = getattr(kmboxa_api_module, "_loaded_module_path", "")
                if loaded_path:
                    details.append(f"Loaded: {os.path.basename(loaded_path)}")
            except Exception:
                pass
        elif mode == "MakV2":
            cfg_port = str(getattr(config, "makv2_port", "") or "auto")
            cfg_baud = str(getattr(config, "makv2_baud", 4000000))
            details.append(f"Port: {cfg_port}")
            details.append(f"Baud: {cfg_baud}")
            try:
                serial_dev = getattr(mouse_state, "makcu", None)
                if serial_dev is not None:
                    details.append(f"Active Port: {getattr(serial_dev, 'port', cfg_port)}")
                    details.append(f"Active Baud: {getattr(serial_dev, 'baudrate', cfg_baud)}")
            except Exception:
                pass
        elif mode == "MakxdMakAPI":
            cfg_port = str(getattr(config, "makxd_mak_port", "") or "auto")
            cfg_baud = str(getattr(config, "makxd_mak_baud", 115200))
            details.append(f"Port: {cfg_port}")
            details.append(f"Baud: {cfg_baud}")
            details.append("Protocol: Binary opcode surface")
            try:
                serial_dev = getattr(mouse_state, "makcu", None)
                if serial_dev is not None:
                    details.append(f"Active Port: {getattr(serial_dev, 'port', cfg_port)}")
                    details.append(f"Active Baud: {getattr(serial_dev, 'baudrate', cfg_baud)}")
            except Exception:
                pass
        elif mode == "MakcuController":
            cfg_port = str(getattr(config, "makcu_controller_port", "") or "auto")
            cfg_baud = str(getattr(config, "makcu_controller_baud", 115200))
            details.append(f"Port: {cfg_port}")
            details.append(f"Baud: {cfg_baud}")
            details.append("Movement Output: Serial ctl.stick")
            details.append("Click/Keyboard Output: Local SendInput fallback")
            try:
                serial_dev = getattr(mouse_state, "makcu", None)
                if serial_dev is not None:
                    details.append(f"Active Port: {getattr(serial_dev, 'port', cfg_port)}")
                    details.append(f"Active Baud: {getattr(serial_dev, 'baudrate', cfg_baud)}")
                buttons = int(getattr(mouse_state, "makcu_controller_buttons", 0))
                lt = int(getattr(mouse_state, "makcu_controller_lt", 0))
                rt = int(getattr(mouse_state, "makcu_controller_rt", 0))
                details.append(f"Controller State: buttons={buttons}, lt={lt}, rt={rt}")
            except Exception:
                pass
        elif mode == "Arduino":
            cfg_port = str(getattr(config, "arduino_port", "") or "auto")
            cfg_baud = str(getattr(config, "arduino_baud", 115200))
            details.append(f"Port: {cfg_port}")
            details.append(f"Baud: {cfg_baud}")
            details.append(f"16-bit Move: {'Yes' if bool(getattr(config, 'arduino_16_bit_mouse', True)) else 'No'}")
            try:
                serial_dev = getattr(mouse_state, "makcu", None)
                if serial_dev is not None:
                    details.append(f"Active Port: {getattr(serial_dev, 'port', cfg_port)}")
                    details.append(f"Active Baud: {getattr(serial_dev, 'baudrate', cfg_baud)}")
            except Exception:
                pass
        elif mode == "SendInput":
            details.append("Injection: Win32 SendInput")
            details.append("Transport: Local OS API")
        elif mode == "MakAPI":
            cfg_port = str(getattr(config, "mak_api_port", "") or "auto")
            cfg_baud = str(getattr(config, "mak_api_baud", 0) or "auto")
            details.append(f"Port: {cfg_port}")
            details.append(f"Baud: {cfg_baud}")
            details.append("Protocol: MAK_API DE AD binary frames")
            try:
                from src.utils.mouse.MakAPI import connection_info

                info = connection_info() or {}
                if info.get("port"):
                    details.append(f"Active Port: {info.get('port')}")
                    details.append(f"Active Baud: {info.get('baud')}")
                    details.append(f"Device kinds: 0x{int(info.get('kinds') or 0):02X}")
                    details.append(f"Firmware: {info.get('firmware')}")
            except Exception:
                pass
        elif mode == "Medius":
            medius_mode = str(getattr(config, "medius_port_mode", "Auto")).strip().lower()
            medius_mode_label = "Manual" if medius_mode == "manual" else "Auto"
            cfg_port = str(getattr(config, "medius_port", "")).strip()
            details.append(f"COM Mode: {medius_mode_label}")
            details.append(f"Configured Port: {cfg_port or '(empty)'}" if medius_mode_label == "Manual" else "Configured Port: auto-detect")
            try:
                from src.utils.mouse import MediusAPI

                info = MediusAPI.get_runtime_status_info()
                if info.get("transport"):
                    details.append(f"Transport: {info.get('transport')}")
                if info.get("port"):
                    details.append(f"Active Port: {info.get('port')}")
                if info.get("firmware"):
                    details.append(f"Firmware: {info.get('firmware')}")
            except Exception:
                pass
        else:
            serial_mode = str(getattr(config, "serial_port_mode", "Auto")).strip().lower()
            serial_mode_label = "Manual" if serial_mode == "manual" else "Auto"
            configured_port = str(getattr(config, "serial_port", "")).strip()
            auto_switch_4m = bool(getattr(config, "serial_auto_switch_4m", False))
            details.append(f"COM Mode: {serial_mode_label}")
            details.append(f"Auto Switch 4M On Startup: {'Yes' if auto_switch_4m else 'No'}")
            if serial_mode_label == "Manual":
                details.append(f"Configured Port: {configured_port or '(empty)'}")
            else:
                details.append("Configured Port: auto-detect")
            try:
                serial_dev = getattr(mouse_state, "makcu", None)
                if serial_dev is not None:
                    details.append(f"Active Port: {getattr(serial_dev, 'port', 'unknown')}")
                    details.append(f"Active Baud: {getattr(serial_dev, 'baudrate', 'unknown')}")
            except Exception:
                pass

        try:
            if mouse_backend is not None:
                last_error = str(mouse_backend.get_last_connect_error() or "").strip()
                if last_error and not connected:
                    details.append(f"Last Error: {last_error}")
        except Exception:
            pass

        return "\n".join(details)

    def _update_hardware_status_ui(self):
        mode = self._normalize_mouse_api_name(getattr(config, "mouse_api", "Medius"))
        connected = False

        try:
            from src.utils import mouse as mouse_backend

            connected = bool(getattr(mouse_backend, "is_connected", False))
            if connected:
                active_backend = mouse_backend.get_active_backend()
                if active_backend:
                    # 優先使用實際連接的 backend，而不是 config 中的 mouse_api
                    active_mode = self._normalize_mouse_api_name(active_backend)
                    if active_mode:
                        mode = active_mode
        except Exception:
            connected = False

        hw_sig = (mode, connected)
        if getattr(self, "_last_hw_ui_sig", None) != hw_sig:
            self._last_hw_ui_sig = hw_sig
            if hasattr(self, "hardware_type_label") and self.hardware_type_label.winfo_exists():
                self.hardware_type_label.configure(text=t("Hardware: {mode}", mode=mode))

            if hasattr(self, "hardware_conn_label") and self.hardware_conn_label.winfo_exists():
                if connected:
                    self.hardware_conn_label.configure(text=t("Hardware Status: Connected"), text_color=COLOR_SUCCESS)
                else:
                    self.hardware_conn_label.configure(text=t("Hardware Status: Disconnected"), text_color=COLOR_DANGER)

            self._update_header_status_pills()

        if (
            getattr(self, "_hardware_info_expanded", False)
            and hasattr(self, "hardware_details_label")
            and self.hardware_details_label.winfo_exists()
        ):
            self.hardware_details_label.configure(text=self._build_hardware_details_text(mode, connected))

    def _update_connection_status_loop(self):
        if not getattr(self, "_runtime_busy", False):
            is_conn = self.capture.is_connected()
            current_mode = self.capture.mode
            hw_ok = False
            try:
                from src.utils import mouse as mouse_backend

                hw_ok = bool(getattr(mouse_backend, "is_connected", False))
            except Exception:
                hw_ok = False
            if getattr(self, "_runtime_active", False):
                if hw_ok and is_conn:
                    self._set_status_indicator(t("Status: Running ({mode})", mode=current_mode), COLOR_SUCCESS)
                elif hw_ok:
                    self._set_status_indicator(t("Status: Running (capture down)"), COLOR_WARNING)
                elif is_conn:
                    self._set_status_indicator(t("Status: Running (hardware down)"), COLOR_WARNING)
                else:
                    self._set_status_indicator(t("Status: Runtime dropped"), COLOR_DANGER)
            elif is_conn:
                self._set_status_indicator(t("Status: Online ({mode})", mode=current_mode), COLOR_TEXT)
            else:
                self._set_status_indicator(t("Status: Offline"), COLOR_TEXT_DIM)
        self._update_hardware_status_ui()
        self._refresh_capture_entry_card()
        delay_ms = 1000 if getattr(self, "_runtime_active", False) else 500
        self.after(delay_ms, self._update_connection_status_loop)

    def _update_performance_stats(self):
        """鏇存柊鎬ц兘绲辫▓淇℃伅锛團PS 鍜屽欢閬诧級"""
        try:
            if self.state() == "iconic":
                self.after(1200, self._update_performance_stats)
                return
            self._refresh_debug_profiler_card()
            if self.capture.mode == "UDP" and self.capture.is_connected():
                # 寰?UDP receiver 鐛插彇鎬ц兘绲辫▓
                receiver = self.capture.udp_manager.get_receiver()
                if receiver:
                    stats = receiver.get_performance_stats()
                    
                    # 鏇存柊 FPS
                    current_fps = stats.get('current_fps', 0)
                    self.fps_label.configure(text=f"FPS: {current_fps:.1f}")
                    
                    # 鏇存柊瑙ｇ⒓寤堕伈
                    decode_delay = stats.get('decode_delay_ms', 0)
                    self.decode_delay_label.configure(text=f"Decode: {decode_delay:.1f} ms")
                    
                    # 鏇存柊绺藉欢閬诧紙鎺ユ敹 + 瑙ｇ⒓ + 铏曠悊锛?
                    receive_delay = stats.get('receive_delay_ms', 0)
                    processing_delay = stats.get('processing_delay_ms', 0)
                    total_delay = receive_delay + decode_delay + processing_delay
                    self.total_delay_label.configure(text=f"Delay: {total_delay:.1f} ms")

                    # Track xUDP LAN packet drops
                    cur_drops = int(stats.get("reassembly_drops", 0) or 0)
                    prev_drops = int(getattr(self, "_last_udp_reassembly_drops", cur_drops))
                    self._last_udp_reassembly_drops = cur_drops
                    self._udp_recent_drop_delta = max(0, cur_drops - prev_drops)
            elif self.capture.mode == "Teleport" and self.capture.is_connected():
                receiver = None
                if getattr(self.capture, "teleport_manager", None):
                    receiver = self.capture.teleport_manager.get_receiver()
                if receiver:
                    stats = receiver.get_performance_stats()
                    current_fps = stats.get('current_fps', 0)
                    decode_delay = stats.get('decode_delay_ms', 0)
                    self.fps_label.configure(text=f"FPS: {current_fps:.1f}")
                    self.decode_delay_label.configure(text=f"Decode: {decode_delay:.1f} ms")
                    self.total_delay_label.configure(text=f"Delay: {decode_delay:.1f} ms")
            elif self.capture.mode == "NDI" and self.capture.is_connected():
                # NDI 妯″紡锛氬緸 tracker 鐛插彇绨″柈鐨?FPS 淇℃伅
                if hasattr(self.tracker, '_frame_count'):
                    self.fps_label.configure(text=f"FPS: ~{self.tracker._target_fps}")
                    self.decode_delay_label.configure(text="Decode: N/A")
                    self.total_delay_label.configure(text="Delay: N/A")
            elif self.capture.mode == "MSS" and self.capture.is_connected():
                # MSS 妯″紡锛氬緸 mss_capture 鐛插彇鏁堣兘绲辫▓
                if self.capture.mss_capture:
                    stats = self.capture.mss_capture.get_performance_stats()
                    fps = stats.get('current_fps', 0)
                    grab_delay = stats.get('grab_delay_ms', 0)
                    self.fps_label.configure(text=f"FPS: {fps:.1f}")
                    self.decode_delay_label.configure(text=f"Grab: {grab_delay:.1f} ms")
                    self.total_delay_label.configure(text=f"Delay: {grab_delay:.1f} ms")
                else:
                    self.fps_label.configure(text="FPS: --")
                    self.decode_delay_label.configure(text="Grab: -- ms")
                    self.total_delay_label.configure(text="Delay: -- ms")
            elif self.capture.mode == "CaptureCard" and self.capture.is_connected():
                # CaptureCard 妯″紡锛氶’绀哄熀鏈?FPS 淇℃伅
                if hasattr(self.tracker, '_frame_count'):
                    self.fps_label.configure(text=f"FPS: ~{self.tracker._target_fps}")
                    self.decode_delay_label.configure(text="Decode: N/A")
                    self.total_delay_label.configure(text="Delay: N/A")
            else:
                # 未連接時顯示 --
                self.fps_label.configure(text="FPS: --")
                self.decode_delay_label.configure(text="Decode: -- ms")
                self.total_delay_label.configure(text="Delay: -- ms")
            self._update_header_status_pills()
        except Exception as e:
            log_print(f"[UI] Performance stats update error: {e}")
        
        # Throttle UI telemetry refresh to 1Hz while runtime is active to minimize GIL contention
        delay_ms = 1000 if getattr(self, "_runtime_active", False) else 500
        self.after(delay_ms, self._update_performance_stats)

    def _apply_sources_to_ui(self, names):
        # Only update if we are still on NDI mode and the widget exists
        if self.capture.mode == "NDI" and hasattr(self, 'source_option') and self.source_option.winfo_exists():
            if names:
                self.source_option.configure(values=names)
                
                # 鍢楄│鎭㈠京涔嬪墠淇濆瓨鐨勯伕鎿?
                if self.saved_ndi_source and self.saved_ndi_source in names:
                    self.source_option.set(self.saved_ndi_source)
                elif self.source_option.get() not in names:
                    self.source_option.set(names[0])
            else:
                self.source_option.configure(values=["(no sources)"])
                self.source_option.set("(no sources)")

    def _on_source_selected(self, val):
        if val and val not in ["(no sources)", "(Scanning...)"]:
            if self.capture.mode == "NDI":
                self.capture.ndi.set_selected_source(val)

    def _open_settings_window(self):
        existing = getattr(self, "_settings_window", None)
        if existing is not None:
            try:
                if existing.winfo_exists():
                    existing.lift()
                    existing.focus_force()
                    return
            except Exception:
                pass
        self._settings_window = SettingsWindow(self)
    
    def _on_close(self):
        # 寰?tracker 鍚屾鏈€鏂扮殑瑷疆鍒?config锛堢⒑淇濇墍鏈夐亱琛屾檪鐨勮畩鏇撮兘琚繚瀛橈級
        try:
            config.normal_x_speed = self.tracker.normal_x_speed
            config.normal_y_speed = self.tracker.normal_y_speed
            config.normalsmooth = self.tracker.normalsmooth
            config.normalsmoothfov = self.tracker.normalsmoothfov
            config.fovsize = self.tracker.fovsize
            config.ads_fov_enabled = getattr(self.tracker, "ads_fov_enabled", getattr(config, "ads_fov_enabled", False))
            config.ads_fovsize = getattr(self.tracker, "ads_fovsize", getattr(config, "ads_fovsize", config.fovsize))
            config.deadzone_fov_enabled = getattr(self.tracker, "deadzone_fov_enabled", getattr(config, "deadzone_fov_enabled", False))
            config.deadzone_fovsize = getattr(self.tracker, "deadzone_fovsize", getattr(config, "deadzone_fovsize", 6.0))
            config.deadzone_stop_delay_min_ms = getattr(self.tracker, "deadzone_stop_delay_min_ms", getattr(config, "deadzone_stop_delay_min_ms", 15.0))
            config.deadzone_stop_delay_max_ms = getattr(self.tracker, "deadzone_stop_delay_max_ms", getattr(config, "deadzone_stop_delay_max_ms", 45.0))
            config.ads_key = getattr(self.tracker, "ads_key", getattr(config, "ads_key", "Right Mouse Button"))
            config.tbfovsize = self.tracker.tbfovsize
            config.trigger_ads_fov_enabled = getattr(
                self.tracker, "trigger_ads_fov_enabled", getattr(config, "trigger_ads_fov_enabled", False)
            )
            config.trigger_ads_fovsize = getattr(
                self.tracker, "trigger_ads_fovsize", getattr(config, "trigger_ads_fovsize", config.tbfovsize)
            )
            config.trigger_ads_key = getattr(
                self.tracker, "trigger_ads_key", getattr(config, "trigger_ads_key", "Right Mouse Button")
            )
            config.trigger_ads_key_type = getattr(
                self.tracker, "trigger_ads_key_type", getattr(config, "trigger_ads_key_type", "hold")
            )
            config.selected_tb_btn = getattr(self.tracker, "selected_tb_btn", getattr(config, "selected_tb_btn", 3))
            config.tbdelay_min = self.tracker.tbdelay_min
            config.tbdelay_max = self.tracker.tbdelay_max
            config.tbhold_min = self.tracker.tbhold_min
            config.tbhold_max = self.tracker.tbhold_max
            config.in_game_sens = self.tracker.in_game_sens
            config.mouse_dpi = self.tracker.mouse_dpi
            
            # Sec Aimbot
            config.normal_x_speed_sec = self.tracker.normal_x_speed_sec
            config.normal_y_speed_sec = self.tracker.normal_y_speed_sec
            config.normalsmooth_sec = self.tracker.normalsmooth_sec
            config.normalsmoothfov_sec = self.tracker.normalsmoothfov_sec
            config.fovsize_sec = self.tracker.fovsize_sec
            config.ads_fov_enabled_sec = getattr(self.tracker, "ads_fov_enabled_sec", getattr(config, "ads_fov_enabled_sec", False))
            config.ads_fovsize_sec = getattr(self.tracker, "ads_fovsize_sec", getattr(config, "ads_fovsize_sec", config.fovsize_sec))
            config.deadzone_fov_enabled_sec = getattr(self.tracker, "deadzone_fov_enabled_sec", getattr(config, "deadzone_fov_enabled_sec", False))
            config.deadzone_fovsize_sec = getattr(self.tracker, "deadzone_fovsize_sec", getattr(config, "deadzone_fovsize_sec", 6.0))
            config.deadzone_stop_delay_min_ms_sec = getattr(self.tracker, "deadzone_stop_delay_min_ms_sec", getattr(config, "deadzone_stop_delay_min_ms_sec", 15.0))
            config.deadzone_stop_delay_max_ms_sec = getattr(self.tracker, "deadzone_stop_delay_max_ms_sec", getattr(config, "deadzone_stop_delay_max_ms_sec", 45.0))
            config.ads_key_sec = getattr(self.tracker, "ads_key_sec", getattr(config, "ads_key_sec", "Right Mouse Button"))
            config.selected_mouse_button_sec = self.tracker.selected_mouse_button_sec
            
        except Exception as e:
            log_print(f"[UI] Sync before save error: {e}")
        
        # 淇濆瓨鐣跺墠閰嶇疆
        try:
            config.save_to_file()
        except Exception as e:
            log_print(f"[UI] Failed to auto-save configuration: {e}")
        
        # 鍋滄杩借工鍣?
        try: 
            self.tracker.stop()
        except Exception as e:
            log_print(f"[UI] Tracker stop error: {e}")

        # Release any firmware button/axis locks and disconnect mouse hardware safely
        try:
            from src.utils.mouse import disconnect_all, unlock_all_locks
            unlock_all_locks()
            disconnect_all()
        except Exception as e:
            log_print(f"[UI] Mouse cleanup error: {e}")
        
        # 娓呯悊鎹曠嵅鏈嶅嫏
        try: 
            self.capture.cleanup()
        except Exception as e:
            log_print(f"[UI] Capture cleanup error: {e}")
        
        # 閵锋瘈绐楀彛
        self.destroy()
        
        # 闂滈枆鎵€鏈?OpenCV 绐楀彛
        try: 
            cv2.destroyAllWindows()
        except Exception as e:
            log_print(f"[UI] CV2 cleanup error: {e}")

    # Callbacks proxies
    def _on_normal_x_speed_changed(self, val): 
        config.normal_x_speed = val
        self.tracker.normal_x_speed = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_normal_y_speed_changed(self, val): 
        config.normal_y_speed = val
        self.tracker.normal_y_speed = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _on_flick_strength_x_changed(self, val):
        config.flick_strength_x = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _on_flick_strength_y_changed(self, val):
        config.flick_strength_y = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_silent_distance_changed(self, val):
        config.silent_distance = val
        self.tracker.silent_distance = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_silent_delay_changed(self, val):
        config.silent_delay = val
        self.tracker.silent_delay = val
    
    def _on_silent_move_delay_changed(self, val):
        config.silent_move_delay = val
        self.tracker.silent_move_delay = val
    
    def _on_silent_return_delay_changed(self, val):
        config.silent_return_delay = val
        self.tracker.silent_return_delay = val
    
    def _on_config_in_game_sens_changed(self, val): 
        config.in_game_sens = val
        self.tracker.in_game_sens = val

    def _on_config_mouse_dpi_changed(self, val):
        dpi = max(100, int(round(float(val))))
        config.mouse_dpi = dpi
        self.tracker.mouse_dpi = dpi

    def _on_hsv_lighting_guard_changed(self):
        config.hsv_lighting_guard_enabled = bool(self.var_hsv_lighting_guard.get())

    def _on_hybrid_ai_enabled_changed(self):
        enabled = bool(self.var_hybrid_ai_enabled.get())
        config.hybrid_ai_enabled = enabled
        if enabled:
            try:
                from src.utils.hybrid_head_refiner import inspect_onnx_model
                rep = inspect_onnx_model(getattr(config, "hybrid_ai_model_path", ""), run_benchmark=False)
                if rep.compatible:
                    self._show_status_toast(f"[OK] Hybrid AI ON: {os.path.basename(rep.path)} ({rep.input_hw[1]}x{rep.input_hw[0]})", "#10B981")
                else:
                    self._show_status_toast(f"[WARN] Hybrid AI: {rep.reason}", "#F59E0B")
            except Exception as exc:
                log_print(f"[UI] Hybrid AI toggle check error: {exc}")
        try:
            config.save_to_file()
        except Exception:
            pass

    def _on_select_hybrid_ai_model(self):
        try:
            from tkinter import filedialog
            from src.utils.app_paths import get_app_dir
            from src.utils.hybrid_head_refiner import inspect_onnx_model

            models_dir = get_app_dir() / "models"
            init_dir = str(models_dir if models_dir.exists() else get_app_dir())
            chosen = filedialog.askopenfilename(
                title="Select Valorant ONNX Head Model",
                initialdir=init_dir,
                filetypes=[("ONNX Model", "*.onnx"), ("All Files", "*.*")],
            )
            if not chosen:
                return
            rep = inspect_onnx_model(chosen, run_benchmark=True)
            if not rep.compatible:
                self._show_status_toast(f"[INVALID] {rep.reason}", "#EF4444")
                return
            try:
                rel = os.path.relpath(chosen, str(get_app_dir()))
                save_path = rel.replace("\\", "/") if not rel.startswith("..") else chosen
            except Exception:
                save_path = chosen
            config.hybrid_ai_model_path = save_path
            if hasattr(self, "hybrid_ai_model_btn") and self.hybrid_ai_model_btn.winfo_exists():
                self.hybrid_ai_model_btn.configure(text=f"AI Model: {os.path.basename(chosen)} ({rep.latency_ms:.1f}ms)")
            if hasattr(self, "tracker") and hasattr(self.tracker, "hybrid_head_refiner"):
                self.tracker.hybrid_head_refiner.ensure_model_loaded(save_path)
            config.save_to_file()
            self._show_status_toast(f"[{rep.verdict}] {os.path.basename(chosen)} ({rep.latency_ms:.1f}ms)", "#10B981")
        except Exception as exc:
            log_print(f"[UI] Select Hybrid AI model failed: {exc}")

    def _on_dynamic_lag_changed(self):
        config.dynamic_capture_lag_enabled = bool(self.var_dynamic_capture_lag.get())

    def _on_velocity_lead_changed(self):
        config.velocity_lead_enabled = bool(self.var_velocity_lead.get())

    def _on_profile_cycle_hotkey_changed(self, val):
        config.profile_cycle_hotkey = str(val or "F8")
        try:
            config.save_to_file()
        except Exception:
            pass

    def _toggle_pin_selected_profile(self):
        if not hasattr(self, "config_option"):
            return
        name = self.config_option.get()
        if not name:
            return
        pinned = list(getattr(config, "pinned_profiles", []) or [])
        if name in pinned:
            pinned.remove(name)
            msg = f"Unpinned: {name}"
        else:
            if len(pinned) >= 6:
                pinned.pop(0)
            pinned.append(name)
            msg = f"Pinned: {name}"
        config.pinned_profiles = pinned
        try:
            config.save_to_file()
        except Exception:
            pass
        self._refresh_quick_profile_highlights()
        if self._is_hud_mode():
            self._populate_hud_quick_profile_buttons()
        else:
            self._build_bento_quick_profile_bar()
        if hasattr(self, "config_log"):
            self.config_log.insert("end", f"\n{msg}")
            self.config_log.see("end")

    def _on_config_selected_with_diff(self, val):
        self._on_config_selected(val)
        self._refresh_config_diff_inspector()

    def _refresh_config_diff_inspector(self):
        if not hasattr(self, "config_diff_box") or not self.config_diff_box.winfo_exists():
            return
        try:
            name = self.config_option.get()
            file_map = getattr(self, "_config_file_map", {})
            filename = file_map.get(name)
            if not filename:
                return
            path = os.path.join(str(get_configs_dir()), filename)
            import json
            with open(path, "r", encoding="utf-8") as fh:
                target_dict = json.load(fh)
            from src.utils.profile_manager import compute_profile_diff
            diff = compute_profile_diff(config, target_dict, QUICK_PROFILE_AIM_KEYS)
            lines = [f"Selected: {name} ({len(diff.aim_changes)} aim, {len(diff.system_changes)} sys changes)"]
            lines.append("--- AIM KEYS (Safe Load Aim) ---")
            for k, old_v, new_v in diff.aim_changes[:10]:
                lines.append(f"  {k}: {old_v} -> {new_v}")
            if diff.system_changes:
                lines.append("--- SYSTEM / HW / HSV (Skipped by Load Aim) ---")
                for k, old_v, new_v in diff.system_changes[:8]:
                    lines.append(f"  {k}: {old_v} -> {new_v}")
            self.config_diff_box.delete("1.0", "end")
            self.config_diff_box.insert("1.0", "\n".join(lines))
        except Exception as exc:
            self.config_diff_box.delete("1.0", "end")
            self.config_diff_box.insert("1.0", f"Diff unavailable: {exc}")

    def _load_selected_config_aim_only(self):
        if not hasattr(self, "config_option"):
            return
        name = self.config_option.get()
        if name:
            self._quick_load_profile(name)
            self._refresh_config_diff_inspector()

    def _refresh_debug_profiler_card(self):
        if not hasattr(self, "debug_profiler_label") or not self.debug_profiler_label.winfo_exists():
            return
        try:
            profiler = getattr(self.tracker, "profiler", None)
            lag_est = getattr(self.tracker, "lag_estimator", None)
            if profiler is not None:
                st = profiler.get_stats()
                lag_ms = (lag_est.get_lag_seconds() * 1000.0) if lag_est else 28.0
                self.debug_profiler_label.configure(
                    text=(
                        f"Grab: {st.grab_p95_ms:.2f}ms | Detect: {st.detect_p95_ms:.2f}ms | "
                        f"Aim: {st.aim_p95_ms:.2f}ms | Budget: {st.budget_pct:.0f}% ({st.bottleneck}) | "
                        f"Lag: {lag_ms:.1f}ms | Q:{st.queue_depth}"
                    )
                )
            from src.utils.pipeline_profiler import run_preflight_check
            pf = run_preflight_check(self.tracker, self.capture)
            status_txt = "READY" if pf["ready"] else "CHECK"
            self.debug_preflight_label.configure(
                text=f"Pre-Flight [{status_txt}] — Capture: {pf['capture_msg']} | Hardware: {pf['hardware_msg']}"
            )
        except Exception:
            pass
    
    def _on_config_normal_smooth_changed(self, val): 
        config.normalsmooth = val
        self.tracker.normalsmooth = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_config_normal_smoothfov_changed(self, val): 
        config.normalsmoothfov = val
        self.tracker.normalsmoothfov = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_fovsize_changed(self, val): 
        config.fovsize = val
        self.tracker.fovsize = val
        self._refresh_pid_preview_if_pid_mode(is_sec=False)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_aim_offsetX_changed(self, val):
        config.aim_offsetX = val
    
    def _on_aim_offsetY_changed(self, val):
        config.aim_offsetY = val
    
    def _on_aim_type_selected(self, val):
        config.aim_type = val
    
    def _on_tbdelay_range_changed(self, min_val, max_val):
        """Triggerbot Delay 绡勫湇鏀硅畩"""
        config.tbdelay_min = min_val
        config.tbdelay_max = max_val
        if hasattr(self, 'tracker'):
            self.tracker.tbdelay_min = min_val
            self.tracker.tbdelay_max = max_val
    
    def _on_tbhold_range_changed(self, min_val, max_val):
        """Triggerbot Hold 绡勫湇鏀硅畩"""
        config.tbhold_min = min_val
        config.tbhold_max = max_val
        if hasattr(self, 'tracker'):
            self.tracker.tbhold_min = min_val
            self.tracker.tbhold_max = max_val

    def _on_rgb_tbdelay_range_changed(self, min_val, max_val):
        config.rgb_tbdelay_min = min_val
        config.rgb_tbdelay_max = max_val
        if hasattr(self, "tracker"):
            self.tracker.rgb_tbdelay_min = min_val
            self.tracker.rgb_tbdelay_max = max_val

    def _on_rgb_tbhold_range_changed(self, min_val, max_val):
        config.rgb_tbhold_min = min_val
        config.rgb_tbhold_max = max_val
        if hasattr(self, "tracker"):
            self.tracker.rgb_tbhold_min = min_val
            self.tracker.rgb_tbhold_max = max_val

    def _on_rgb_tbcooldown_range_changed(self, min_val, max_val):
        config.rgb_tbcooldown_min = min_val
        config.rgb_tbcooldown_max = max_val
        if hasattr(self, "tracker"):
            self.tracker.rgb_tbcooldown_min = min_val
            self.tracker.rgb_tbcooldown_max = max_val
    

    def _on_trigger_roi_size_changed(self, val):
        config.trigger_roi_size = int(val)
        if hasattr(self, "tracker"):
            self.tracker.trigger_roi_size = int(val)

    def _on_trigger_min_pixels_changed(self, val):
        config.trigger_min_pixels = int(val)
        if hasattr(self, "tracker"):
            self.tracker.trigger_min_pixels = int(val)

    def _on_trigger_min_ratio_changed(self, val):
        config.trigger_min_ratio = float(val)
        if hasattr(self, "tracker"):
            self.tracker.trigger_min_ratio = float(val)

    def _on_trigger_confirm_frames_changed(self, val):
        config.trigger_confirm_frames = int(val)
        if hasattr(self, "tracker"):
            self.tracker.trigger_confirm_frames = int(val)

    def _on_tbcooldown_range_changed(self, min_val, max_val):
        """Triggerbot Cooldown 绡勫湇鏀硅畩"""
        config.tbcooldown_min = min_val
        config.tbcooldown_max = max_val
        if hasattr(self, 'tracker'):
            self.tracker.tbcooldown_min = min_val
            self.tracker.tbcooldown_max = max_val
    
    def _on_tbburst_count_range_changed(self, min_val, max_val):
        """Triggerbot Burst Count 绡勫湇鏀硅畩"""
        config.tbburst_count_min = int(min_val)
        config.tbburst_count_max = int(max_val)
        if hasattr(self, 'tracker'):
            self.tracker.tbburst_count_min = int(min_val)
            self.tracker.tbburst_count_max = int(max_val)
    
    def _on_tbburst_interval_range_changed(self, min_val, max_val):
        """Triggerbot Burst Interval 绡勫湇鏀硅畩"""
        config.tbburst_interval_min = min_val
        config.tbburst_interval_max = max_val
        if hasattr(self, 'tracker'):
            self.tracker.tbburst_interval_min = min_val
            self.tracker.tbburst_interval_max = max_val
    
    def _on_tbfovsize_changed(self, val): 
        config.tbfovsize = val
        self.tracker.tbfovsize = val

    def _on_trigger_ads_fov_enabled_changed(self):
        config.trigger_ads_fov_enabled = self.var_trigger_ads_fov_enabled.get()
        if hasattr(self, "tracker"):
            self.tracker.trigger_ads_fov_enabled = config.trigger_ads_fov_enabled
        if str(getattr(self, "_active_tab_name", "")) == "Trigger":
            self._show_tb_tab()

    def _on_trigger_ads_fovsize_changed(self, val):
        config.trigger_ads_fovsize = val
        if hasattr(self, "tracker"):
            self.tracker.trigger_ads_fovsize = val

    def _on_trigger_ads_key_type_selected(self, val):
        config.trigger_ads_key_type = ADS_KEY_TYPE_DISPLAY_TO_VALUE.get(str(val), "hold")
        if hasattr(self, "tracker"):
            self.tracker.trigger_ads_key_type = config.trigger_ads_key_type
        self._log_config(f"Trigger ADS Key Type: {val}")

    def _on_enable_magnet_trigger_changed(self):
        config.enable_magnet_trigger = self.var_enable_magnet_trigger.get()

    def _on_magnet_fov_changed(self, val):
        config.magnet_fov = float(val)

    def _on_magnet_pull_x_changed(self, val):
        config.magnet_pull_x = float(val)

    def _on_magnet_pull_y_changed(self, val):
        config.magnet_pull_y = float(val)

    def _on_magnet_fire_radius_changed(self, val):
        config.magnet_fire_radius = float(val)

    def _on_magnet_cooldown_ms_changed(self, val):
        config.magnet_cooldown_ms = float(val)

    def _on_magnet_activation_type_selected(self, val):
        activation_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
        }
        config.magnet_activation_type = activation_map.get(str(val), "hold_enable")
        self._log_config(f"Magnet Trigger Mode: {val}")

    def _on_magnet_mode_selected(self, val):
        config.magnet_mode = self._aim_mode_display_to_value(val)
        if str(getattr(self, "_active_tab_name", "")) == "Magnet Trigger":
            self._show_magnet_trigger_tab()

    def _on_magnet_trigger_type_selected(self, val):
        trigger_map = {
            "Classic Trigger": "current",
            "RGB Trigger": "rgb",
        }
        config.magnet_trigger_type = trigger_map.get(str(val), "current")
        if str(getattr(self, "_active_tab_name", "")) == "Magnet Trigger":
            self._show_magnet_trigger_tab()

    def _on_magnet_rgb_color_profile_selected(self, val):
        profile_map = {
            "Red": "red",
            "Yellow": "yellow",
            "Purple": "purple",
            "Custom": "custom",
        }
        config.magnet_rgb_color_profile = profile_map.get(str(val), "purple")
        if str(getattr(self, "_active_tab_name", "")) == "Magnet Trigger":
            self._show_magnet_trigger_tab()

    def _on_tbhold_changed(self, val):
        config.tbhold = val
        self.tracker.tbhold = val
    
    def _on_enableaim_changed(self): 
        config.enableaim = self.var_enableaim.get()
        self._update_header_status_pills()

    def _on_ads_fov_enabled_changed(self):
        config.ads_fov_enabled = self.var_ads_fov_enabled.get()
        if hasattr(self, "tracker"):
            self.tracker.ads_fov_enabled = config.ads_fov_enabled
        if str(getattr(self, "_active_tab_name", "")) == "Main Aimbot":
            self._show_aimbot_tab()

    def _on_ads_fovsize_changed(self, val):
        config.ads_fovsize = val
        if hasattr(self, "tracker"):
            self.tracker.ads_fovsize = val

    def _on_deadzone_fov_enabled_changed(self):
        config.deadzone_fov_enabled = self.var_deadzone_fov_enabled.get()
        if hasattr(self, "tracker"):
            self.tracker.deadzone_fov_enabled = config.deadzone_fov_enabled
        if str(getattr(self, "_active_tab_name", "")) == "Main Aimbot":
            self._show_aimbot_tab()

    def _on_deadzone_fovsize_changed(self, val):
        config.deadzone_fovsize = float(val)
        if hasattr(self, "tracker"):
            self.tracker.deadzone_fovsize = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _update_stop_delay_setting(self, is_min: bool, val: float, is_sec: bool = False):
        suffix = "_sec" if is_sec else ""
        min_key = f"deadzone_stop_delay_min_ms{suffix}"
        max_key = f"deadzone_stop_delay_max_ms{suffix}"
        v = float(max(0, min(150, int(round(float(val))))))
        if is_min:
            setattr(config, min_key, v)
            cur_max = float(getattr(config, max_key, 45.0))
            if v > cur_max:
                setattr(config, max_key, v)
                self._set_slider_value(max_key, v)
        else:
            setattr(config, max_key, v)
            cur_min = float(getattr(config, min_key, 15.0))
            if v < cur_min:
                setattr(config, min_key, v)
                self._set_slider_value(min_key, v)
        if hasattr(self, "tracker"):
            setattr(self.tracker, min_key, float(getattr(config, min_key, 15.0)))
            setattr(self.tracker, max_key, float(getattr(config, max_key, 45.0)))

    def _on_deadzone_stop_delay_min_changed(self, val):
        self._update_stop_delay_setting(is_min=True, val=val, is_sec=False)

    def _on_deadzone_stop_delay_max_changed(self, val):
        self._update_stop_delay_setting(is_min=False, val=val, is_sec=False)
    
    def _on_anti_smoke_changed(self):
        """Main Aimbot Anti-Smoke 闁嬮棞鍥炶"""
        config.anti_smoke_enabled = self.var_anti_smoke.get()
        if hasattr(self.tracker, 'anti_smoke_detector'):
            self.tracker.anti_smoke_detector.set_enabled(config.anti_smoke_enabled)
    
    def _on_enabletb_changed(self): 
        config.enabletb = self.var_enabletb.get()
    
    def _on_enablercs_changed(self):
        """RCS 闁嬮棞鏀硅畩"""
        config.enablercs = self.var_enablercs.get()
    
    def _on_rcs_pull_speed_changed(self, val):
        """RCS Pull Speed 鏀硅畩"""
        config.rcs_pull_speed = int(val)
        if hasattr(self, 'tracker'):
            self.tracker.rcs_pull_speed = int(val)
    
    def _on_rcs_activation_delay_changed(self, val):
        """RCS Activation Delay 鏀硅畩"""
        config.rcs_activation_delay = int(val)
        if hasattr(self, 'tracker'):
            self.tracker.rcs_activation_delay = int(val)
    
    def _on_rcs_rapid_click_threshold_changed(self, val):
        """RCS Rapid Click Threshold 鏀硅畩"""
        config.rcs_rapid_click_threshold = int(val)
        if hasattr(self, 'tracker'):
            self.tracker.rcs_rapid_click_threshold = int(val)
    
    def _on_rcs_release_y_enabled_changed(self):
        """RCS Release Y-Axis 闁嬮棞鏀硅畩"""
        config.rcs_release_y_enabled = self.var_rcs_release_y_enabled.get()
    
    def _on_rcs_release_y_duration_changed(self, val):
        """RCS Release Y-Axis Duration 鏀硅畩"""
        config.rcs_release_y_duration = float(val)
    
    def _on_color_selected(self, val): 
        config.color = val
        self.tracker.color = val
        # 瀵︽檪閲嶆柊杓夊叆妯″瀷浠ユ噳鐢ㄦ柊鐨勯鑹茶ō瀹?
        from src.utils.detection import reload_model
        self.tracker.model, self.tracker.class_names = reload_model()
        # 鏇存柊 Custom HSV 鍗€濉婄殑鍙鎬?
        self._update_custom_hsv_visibility()
    
    def _update_custom_hsv_visibility(self):
        """Show or hide Custom HSV section based on selected color."""
        current_color = getattr(config, "color", "yellow")
        is_custom = current_color == "custom"

        if hasattr(self, 'custom_hsv_container'):
            if is_custom:
                if not self.custom_hsv_container.winfo_ismapped():
                    self.custom_hsv_container.pack(fill="x", pady=(0, 10) if self._uses_two_col_grid() else (5, 0))
            else:
                if self.custom_hsv_container.winfo_ismapped():
                    self.custom_hsv_container.pack_forget()

    def _on_custom_hsv_changed(self, key, val):
        """Custom HSV 鍊兼敼璁婃檪鐨勫洖瑾?"""
        setattr(config, key, int(val))
        # 濡傛灉鐣跺墠閬告搰鐨勬槸 custom锛屽鏅傞噸鏂拌級鍏ユā鍨?
        if getattr(config, "color", "yellow") == "custom":
            from src.utils.detection import reload_model
            if hasattr(self, 'tracker'):
                self.tracker.model, self.tracker.class_names = reload_model()
                log_print(f"[UI] Custom HSV updated: {key} = {int(val)}")
    
    def _update_custom_rgb_visibility(self):
        """Show or hide Custom RGB section based on selected RGB profile."""
        current_rgb_profile = str(getattr(config, "rgb_color_profile", "purple")).strip().lower()
        is_custom = current_rgb_profile == "custom"

        if hasattr(self, 'custom_rgb_container'):
            if is_custom:
                if not self.custom_rgb_container.winfo_ismapped():
                    self.custom_rgb_container.pack(fill="x", pady=(5, 0))
            else:
                if self.custom_rgb_container.winfo_ismapped():
                    self.custom_rgb_container.pack_forget()
    
    def _get_rgb_color_hex(self):
        """Get current RGB color as hex string."""
        r = max(0, min(255, int(getattr(config, "rgb_custom_r", 161))))
        g = max(0, min(255, int(getattr(config, "rgb_custom_g", 69))))
        b = max(0, min(255, int(getattr(config, "rgb_custom_b", 163))))
        return f"#{r:02x}{g:02x}{b:02x}"
    
    def _update_rgb_color_preview(self):
        """Update RGB color preview box."""
        if hasattr(self, "rgb_color_preview"):
            try:
                color_hex = self._get_rgb_color_hex()
                self.rgb_color_preview.configure(fg_color=color_hex)
            except Exception as e:
                log_print(f"[UI] Failed to update RGB color preview: {e}")
    
    def _on_rgb_custom_changed(self, key, val):
        """Custom RGB 值改變時的回調"""
        setattr(config, key, int(val))
        # 確保值在有效範圍內
        setattr(config, key, max(0, min(255, int(val))))
        if hasattr(self, "tracker"):
            self.tracker.rgb_color_profile = config.rgb_color_profile
        # Update color preview
        self._update_rgb_color_preview()
        log_print(f"[UI] Custom RGB updated: {key} = {int(val)}")
    
    def _open_hsv_preview(self):
        """Abre a janela de preview HSV em tempo real."""
        if hasattr(self, '_hsv_preview_window') and self._hsv_preview_window is not None:
            try:
                if self._hsv_preview_window.winfo_exists():
                    self._hsv_preview_window.lift()
                    self._hsv_preview_window.focus_force()
                    return
            except Exception:
                pass

        def _on_apply():
            # Recarrega o modelo de detecao com os novos valores
            if getattr(config, 'color', 'yellow') == 'custom':
                from src.utils.detection import reload_model
                if hasattr(self, 'tracker'):
                    self.tracker.model, self.tracker.class_names = reload_model()
                    log_print('[UI] Custom HSV aplicado via Preview.')
            # Atualiza os sliders da UI principal
            self._sync_hsv_sliders_from_config()

        self._hsv_preview_window = HsvPreviewWindow(
            self, self.capture, on_apply_callback=_on_apply
        )

    def _sync_hsv_sliders_from_config(self):
        """Atualiza os sliders HSV da UI principal a partir do config."""
        keys = [
            ('custom_hsv_min_h', 0), ('custom_hsv_min_s', 0), ('custom_hsv_min_v', 0),
            ('custom_hsv_max_h', 179), ('custom_hsv_max_s', 255), ('custom_hsv_max_v', 255),
        ]
        for key, default in keys:
            val = int(getattr(config, key, default))
            self._set_slider_value(key, val)

    def _on_detection_merge_distance_changed(self, val):
        """Detection Merge Distance 鏀硅畩鏅傜殑鍥炶"""
        config.detection_merge_distance = int(val)
        log_print(f"[UI] Detection merge distance updated: {int(val)}")
    
    def _on_detection_min_contour_points_changed(self, val):
        """Detection Min Contour Points 鏀硅畩鏅傜殑鍥炶"""
        config.detection_min_contour_points = int(val)
        log_print(f"[UI] Detection min contour points updated: {int(val)}")

    def _on_detection_hollow_filter_changed(self):
        config.detection_hollow_filter_enabled = bool(self.var_detection_hollow_filter.get())
        log_print(f"[UI] Hollow outline filter: {config.detection_hollow_filter_enabled}")

    def _on_detection_upright_filter_changed(self):
        config.detection_upright_filter_enabled = bool(self.var_detection_upright_filter.get())
        log_print(f"[UI] Reject wide flat shapes: {config.detection_upright_filter_enabled}")

    def _on_detection_disable_fallback_changed(self):
        config.detection_disable_empty_fallback = bool(self.var_detection_disable_fallback.get())
        log_print(f"[UI] Strict noise rejection: {config.detection_disable_empty_fallback}")
    
    def _on_mode_selected(self, val): 
        mode_value = self._aim_mode_display_to_value(val)
        config.mode = mode_value
        self.tracker.mode = mode_value
        # 閲嶆柊娓叉煋 Aimbot tab 浠ラ’绀哄皪鎳夋ā寮忕殑鍙冩暩
        self._show_aimbot_tab()
        # 閲嶆柊楂樹寒姝ｇ⒑鐨勫皫鑸寜閳?
        self._set_nav_active("Main Aimbot")
    
    def _on_mode_sec_selected(self, val):
        mode_value = self._aim_mode_display_to_value(val)
        config.mode_sec = mode_value
        self.tracker.mode_sec = mode_value
        # 閲嶆柊娓叉煋 Sec Aimbot tab 浠ラ’绀哄皪鎳夋ā寮忕殑鍙冩暩
        self._show_sec_aimbot_tab()
        # 閲嶆柊楂樹寒姝ｇ⒑鐨勫皫鑸寜閳?
        self._set_nav_active("Sec Aimbot")
    
    # Sec Aimbot Callbacks
    def _on_normal_x_speed_sec_changed(self, val): 
        config.normal_x_speed_sec = val
        self.tracker.normal_x_speed_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_normal_y_speed_sec_changed(self, val): 
        config.normal_y_speed_sec = val
        self.tracker.normal_y_speed_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_config_normal_smooth_sec_changed(self, val): 
        config.normalsmooth_sec = val
        self.tracker.normalsmooth_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_config_normal_smoothfov_sec_changed(self, val): 
        config.normalsmoothfov_sec = val
        self.tracker.normalsmoothfov_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_flick_strength_x_sec_changed(self, val):
        config.flick_strength_x_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_flick_strength_y_sec_changed(self, val):
        config.flick_strength_y_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_fovsize_sec_changed(self, val): 
        config.fovsize_sec = val
        self.tracker.fovsize_sec = val
        self._refresh_pid_preview_if_pid_mode(is_sec=True)
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_aim_offsetX_sec_changed(self, val):
        config.aim_offsetX_sec = val
    
    def _on_aim_offsetY_sec_changed(self, val):
        config.aim_offsetY_sec = val
    
    def _on_aim_type_sec_selected(self, val):
        config.aim_type_sec = val
    
    def _on_enableaim_sec_changed(self): 
        config.enableaim_sec = self.var_enableaim_sec.get()

    def _on_ads_fov_enabled_sec_changed(self):
        config.ads_fov_enabled_sec = self.var_ads_fov_enabled_sec.get()
        if hasattr(self, "tracker"):
            self.tracker.ads_fov_enabled_sec = config.ads_fov_enabled_sec
        if str(getattr(self, "_active_tab_name", "")) == "Sec Aimbot":
            self._show_sec_aimbot_tab()

    def _on_ads_fovsize_sec_changed(self, val):
        config.ads_fovsize_sec = val
        if hasattr(self, "tracker"):
            self.tracker.ads_fovsize_sec = val

    def _on_deadzone_fov_enabled_sec_changed(self):
        config.deadzone_fov_enabled_sec = self.var_deadzone_fov_enabled_sec.get()
        if hasattr(self, "tracker"):
            self.tracker.deadzone_fov_enabled_sec = config.deadzone_fov_enabled_sec
        if str(getattr(self, "_active_tab_name", "")) == "Sec Aimbot":
            self._show_sec_aimbot_tab()

    def _on_deadzone_fovsize_sec_changed(self, val):
        config.deadzone_fovsize_sec = float(val)
        if hasattr(self, "tracker"):
            self.tracker.deadzone_fovsize_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_deadzone_stop_delay_min_sec_changed(self, val):
        self._update_stop_delay_setting(is_min=True, val=val, is_sec=True)

    def _on_deadzone_stop_delay_max_sec_changed(self, val):
        self._update_stop_delay_setting(is_min=False, val=val, is_sec=True)
    
    def _on_anti_smoke_sec_changed(self):
        """Secondary Aimbot Anti-Smoke 闁嬮棞鍥炶"""
        config.anti_smoke_enabled_sec = self.var_anti_smoke_sec.get()
        if hasattr(self.tracker, 'anti_smoke_detector_sec'):
            self.tracker.anti_smoke_detector_sec.set_enabled(config.anti_smoke_enabled_sec)
    
    # === NCAF Callbacks (Main) ===
    def _on_ncaf_near_radius_changed(self, val):
        config.ncaf_near_radius = val
        snap = getattr(config, "ncaf_snap_radius", val)
        # Snap 鎳夊ぇ鏂?Near锛涜嫢涓嶇鍓囪嚜鍕曞線涓婅鏁翠甫鍚屾 UI
        if snap <= val:
            snap = min(500, val + 1)
            config.ncaf_snap_radius = snap
            self._set_slider_value("ncaf_snap_radius", snap)
    
    def _on_ncaf_snap_radius_changed(self, val):
        config.ncaf_snap_radius = val
        near = getattr(config, "ncaf_near_radius", val)
        if val <= near:
            near = max(5, val - 1)
            config.ncaf_near_radius = near
            self._set_slider_value("ncaf_near_radius", near)
    
    def _on_ncaf_alpha_changed(self, val):
        config.ncaf_alpha = val
    
    def _on_ncaf_snap_boost_changed(self, val):
        config.ncaf_snap_boost = val
    
    def _on_ncaf_max_step_changed(self, val):
        config.ncaf_max_step = val
    
    def _on_ncaf_min_speed_multiplier_changed(self, val):
        config.ncaf_min_speed_multiplier = val
    
    def _on_ncaf_max_speed_multiplier_changed(self, val):
        config.ncaf_max_speed_multiplier = val
    
    def _on_ncaf_prediction_interval_changed(self, val):
        config.ncaf_prediction_interval = val / 1000.0  # ms 鈫?s
    
    # === NCAF Callbacks (Sec) ===
    def _on_ncaf_near_radius_sec_changed(self, val):
        config.ncaf_near_radius_sec = val
        snap = getattr(config, "ncaf_snap_radius_sec", val)
        if snap <= val:
            snap = min(500, val + 1)
            config.ncaf_snap_radius_sec = snap
            self._set_slider_value("ncaf_snap_radius_sec", snap)
    
    def _on_ncaf_snap_radius_sec_changed(self, val):
        config.ncaf_snap_radius_sec = val
        near = getattr(config, "ncaf_near_radius_sec", val)
        if val <= near:
            near = max(5, val - 1)
            config.ncaf_near_radius_sec = near
            self._set_slider_value("ncaf_near_radius_sec", near)
    
    def _on_ncaf_alpha_sec_changed(self, val):
        config.ncaf_alpha_sec = val
    
    def _on_ncaf_snap_boost_sec_changed(self, val):
        config.ncaf_snap_boost_sec = val
    
    def _on_ncaf_max_step_sec_changed(self, val):
        config.ncaf_max_step_sec = val
    
    def _on_ncaf_min_speed_multiplier_sec_changed(self, val):
        config.ncaf_min_speed_multiplier_sec = val
    
    def _on_ncaf_max_speed_multiplier_sec_changed(self, val):
        config.ncaf_max_speed_multiplier_sec = val
    
    def _on_ncaf_prediction_interval_sec_changed(self, val):
        config.ncaf_prediction_interval_sec = val / 1000.0  # ms 鈫?s
    
    # === WindMouse Callbacks (Main) ===
    def _on_wm_gravity_changed(self, val):
        config.wm_gravity = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_wm_wind_changed(self, val):
        config.wm_wind = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_wm_max_step_changed(self, val):
        config.wm_max_step = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_wm_min_step_changed(self, val):
        config.wm_min_step = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_wm_min_delay_changed(self, val):
        config.wm_min_delay = val / 1000.0  # ms 鈫?s
    
    def _on_wm_max_delay_changed(self, val):
        config.wm_max_delay = val / 1000.0  # ms 鈫?s
    
    def _on_wm_distance_threshold_changed(self, val):
        config.wm_distance_threshold = val
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    # === WindMouse Callbacks (Sec) ===
    def _on_wm_gravity_sec_changed(self, val):
        config.wm_gravity_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_wm_wind_sec_changed(self, val):
        config.wm_wind_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_wm_max_step_sec_changed(self, val):
        config.wm_max_step_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_wm_min_step_sec_changed(self, val):
        config.wm_min_step_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_wm_min_delay_sec_changed(self, val):
        config.wm_min_delay_sec = val / 1000.0  # ms 鈫?s
    
    def _on_wm_max_delay_sec_changed(self, val):
        config.wm_max_delay_sec = val / 1000.0  # ms 鈫?s
    
    def _on_wm_distance_threshold_sec_changed(self, val):
        config.wm_distance_threshold_sec = val
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    # --- Bezier Callbacks (Main) ---
    def _on_bezier_segments_changed(self, val):
        config.bezier_segments = int(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_bezier_ctrl_x_changed(self, val):
        config.bezier_ctrl_x = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_bezier_ctrl_y_changed(self, val):
        config.bezier_ctrl_y = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_bezier_speed_changed(self, val):
        config.bezier_speed = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)
    
    def _on_bezier_delay_changed(self, val):
        config.bezier_delay = float(val) / 1000.0  # ms 鈫?s
    
    # --- Bezier Callbacks (Sec) ---
    def _on_bezier_segments_sec_changed(self, val):
        config.bezier_segments_sec = int(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_bezier_ctrl_x_sec_changed(self, val):
        config.bezier_ctrl_x_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_bezier_ctrl_y_sec_changed(self, val):
        config.bezier_ctrl_y_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_bezier_speed_sec_changed(self, val):
        config.bezier_speed_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)
    
    def _on_bezier_delay_sec_changed(self, val):
        config.bezier_delay_sec = float(val) / 1000.0  # ms 鈫?s
    
    # --- PID Callbacks (Main) ---
    def _on_pid_kp_changed(self, val):
        # Legacy callback compatibility: keep fixed Kp by syncing min/max.
        kp = float(val)
        config.pid_kp = kp
        config.pid_kp_min = kp
        config.pid_kp_max = kp
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_kp_min_changed(self, val):
        kp_min = float(val)
        config.pid_kp_min = kp_min
        if float(getattr(config, "pid_kp_max", kp_min)) < kp_min:
            config.pid_kp_max = kp_min
            self._set_slider_value("pid_kp_max", kp_min)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_kp_max_changed(self, val):
        kp_max = float(val)
        config.pid_kp_max = kp_max
        if float(getattr(config, "pid_kp_min", kp_max)) > kp_max:
            config.pid_kp_min = kp_max
            self._set_slider_value("pid_kp_min", kp_max)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_ki_changed(self, val):
        config.pid_ki = float(val)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_kd_changed(self, val):
        config.pid_kd = float(val)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_max_output_changed(self, val):
        config.pid_max_output = float(val)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_x_speed_changed(self, val):
        config.pid_x_speed = float(val)
        self._refresh_pid_preview(is_sec=False)

    def _on_pid_y_speed_changed(self, val):
        config.pid_y_speed = float(val)
        self._refresh_pid_preview(is_sec=False)

    # --- PID Callbacks (Sec) ---
    def _on_pid_kp_sec_changed(self, val):
        # Legacy callback compatibility: keep fixed Kp by syncing min/max.
        kp = float(val)
        config.pid_kp_sec = kp
        config.pid_kp_min_sec = kp
        config.pid_kp_max_sec = kp
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_kp_min_sec_changed(self, val):
        kp_min = float(val)
        config.pid_kp_min_sec = kp_min
        if float(getattr(config, "pid_kp_max_sec", kp_min)) < kp_min:
            config.pid_kp_max_sec = kp_min
            self._set_slider_value("pid_kp_max_sec", kp_min)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_kp_max_sec_changed(self, val):
        kp_max = float(val)
        config.pid_kp_max_sec = kp_max
        if float(getattr(config, "pid_kp_min_sec", kp_max)) > kp_max:
            config.pid_kp_min_sec = kp_max
            self._set_slider_value("pid_kp_min_sec", kp_max)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_ki_sec_changed(self, val):
        config.pid_ki_sec = float(val)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_kd_sec_changed(self, val):
        config.pid_kd_sec = float(val)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_max_output_sec_changed(self, val):
        config.pid_max_output_sec = float(val)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_x_speed_sec_changed(self, val):
        config.pid_x_speed_sec = float(val)
        self._refresh_pid_preview(is_sec=True)

    def _on_pid_y_speed_sec_changed(self, val):
        config.pid_y_speed_sec = float(val)
        self._refresh_pid_preview(is_sec=True)

    # --- ABCurves Callbacks (Main) ---
    @staticmethod
    def _normalize_abcurves_commitment_ms(val):
        try:
            ms = int(str(val).lower().replace("ms", "").strip())
        except Exception:
            ms = 32
        return ms if ms in (8, 16, 32) else 32

    def _on_abcurves_commitment_changed(self, val):
        ms = self._normalize_abcurves_commitment_ms(val)
        config.abcurves_commitment_ms = ms
        self._schedule_mouse_path_preview_refresh(is_sec=False)
        log_print(f"[UI] Main ABCurves commitment window: {ms} ms")

    def _on_abcurves_x_speed_changed(self, val):
        config.abcurves_x_speed = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _on_abcurves_y_speed_changed(self, val):
        config.abcurves_y_speed = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _on_abcurves_max_step_changed(self, val):
        config.abcurves_max_step = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    def _on_abcurves_seed_changed(self, val):
        config.abcurves_seed = int(val)
        self._schedule_mouse_path_preview_refresh(is_sec=False)

    # --- ABCurves Callbacks (Sec) ---
    def _on_abcurves_commitment_sec_changed(self, val):
        ms = self._normalize_abcurves_commitment_ms(val)
        config.abcurves_commitment_ms_sec = ms
        self._schedule_mouse_path_preview_refresh(is_sec=True)
        log_print(f"[UI] Sec ABCurves commitment window: {ms} ms")

    def _on_abcurves_x_speed_sec_changed(self, val):
        config.abcurves_x_speed_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_abcurves_y_speed_sec_changed(self, val):
        config.abcurves_y_speed_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_abcurves_max_step_sec_changed(self, val):
        config.abcurves_max_step_sec = float(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_abcurves_seed_sec_changed(self, val):
        config.abcurves_seed_sec = int(val)
        self._schedule_mouse_path_preview_refresh(is_sec=True)

    def _on_aimbot_button_selected(self, val):
        for k, name in BUTTONS.items():
            if name == val:
                config.selected_mouse_button = k
                if hasattr(self, "tracker"):
                    self.tracker.selected_mouse_button = k
                self._log_config(f"Aim Key: {val}")
                break

    def _on_ads_key_selected(self, val):
        config.ads_key = self._ads_display_to_binding(val)
        if hasattr(self, "tracker"):
            self.tracker.ads_key = config.ads_key
        self._log_config(f"ADS Key: {val}")

    def _on_ads_key_type_selected(self, val):
        config.ads_key_type = ADS_KEY_TYPE_DISPLAY_TO_VALUE.get(str(val), "hold")
        self._log_config(f"ADS Key Type: {val}")
    
    def _on_aimbot_activation_type_selected(self, val):
        activation_type_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
            "Press to Enable": "use_enable"
        }
        config.aimbot_activation_type = activation_type_map.get(val, "hold_enable")
        self._log_config(f"Aim Activation Type: {val}")
        self._update_header_status_pills()

    def _on_trigger_type_selected(self, val):
        trigger_type_map = {
            "Classic Trigger": "current",
            "Current": "current",
            "RGB Trigger": "rgb",
        }
        new_trigger_type = trigger_type_map.get(val, "current")
        old_trigger_type = str(getattr(config, "trigger_type", "current")).strip().lower()
        config.trigger_type = new_trigger_type
        self._log_config(f"Trigger Type: {val}")
        # Rebuild tab to show mode-specific controls immediately.
        if new_trigger_type != old_trigger_type:
            self._show_tb_tab()

    def _on_rgb_color_profile_selected(self, val):
        rgb_profile_map = {
            "Red": "red",
            "Yellow": "yellow",
            "Purple": "purple",
            "Custom": "custom",
        }
        config.rgb_color_profile = rgb_profile_map.get(val, "purple")
        # Reuse the same global custom HSV profile used by main color selection.
        if config.rgb_color_profile == "custom":
            config.color = "custom"
            if hasattr(self, "tracker"):
                self.tracker.color = "custom"
        if hasattr(self, "tracker"):
            self.tracker.rgb_color_profile = config.rgb_color_profile
        self._log_config(f"RGB Preset: {val}")
        # Update Custom RGB section visibility
        self._update_custom_rgb_visibility()

    def _on_tb_button_selected(self, val):
        for k, name in BUTTONS.items():
            if name == val:
                config.selected_tb_btn = k
                self._log_config(f"Trigger Key: {val}")
                break

    def _on_trigger_activation_type_selected(self, val):
        trigger_activation_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
            # backward compatibility for older saved labels
            "按下啟用": "hold_enable",
            "按下禁用": "hold_disable",
            "切換": "toggle",
        }
        config.trigger_activation_type = trigger_activation_map.get(val, "hold_enable")
        self._log_config(f"Trigger Mode: {val}")

    def _on_trigger_strafe_mode_selected(self, val):
        trigger_strafe_mode_map = {
            "Off": "off",
            "Auto Strafe": "auto",
            "Manual Wait": "manual_wait",
        }
        selected_mode = trigger_strafe_mode_map.get(str(val), "off")
        if selected_mode != "off" and not self._supports_trigger_strafe_ui():
            selected_mode = "off"
        old_mode = str(getattr(config, "trigger_strafe_mode", "off")).strip().lower()
        config.trigger_strafe_mode = selected_mode
        self._log_config(f"Trigger Strafe Mode: {val}")
        if selected_mode != old_mode and str(getattr(self, "_active_tab_name", "")) == "Trigger":
            self._show_tb_tab()

    def _on_trigger_strafe_auto_lead_ms_changed(self, val):
        config.trigger_strafe_auto_lead_ms = int(val)

    def _on_trigger_strafe_manual_neutral_ms_changed(self, val):
        config.trigger_strafe_manual_neutral_ms = int(val)
    
    # Mouse Input Debug Callbacks
    def _on_debug_mouse_input_changed(self):
        """婊戦紶杓稿叆瑾胯│闁嬮棞鏀硅畩"""
        enabled = self.debug_mouse_input_var.get()
        if enabled:
            self.mouse_input_monitor.enable()
            # Show debug area
            if hasattr(self, 'debug_mouse_frame'):
                try:
                    self.debug_mouse_frame.pack(fill="x", pady=10)
                except Exception:
                    pass
        else:
            self.mouse_input_monitor.disable()
            # Hide debug area
            if hasattr(self, 'debug_mouse_frame'):
                try:
                    self.debug_mouse_frame.pack_forget()
                except Exception:
                    pass
    
    def _on_gpu_opencl_changed(self):
        config.gpu_opencl_enabled = bool(self.var_gpu_opencl.get())
        self._update_header_status_pills()

    def _update_mouse_input_debug(self):
        """定期更新滑鼠輸入調試顯示 (idle-throttled to avoid GIL contention)"""
        active_monitor = False
        try:
            if (
                str(getattr(self, "_active_tab_name", "")) == "Debug"
                and hasattr(self, 'debug_mouse_input_var')
                and self.debug_mouse_input_var.get()
                and hasattr(self, 'debug_button_widgets')
                and self.debug_button_widgets
            ):
                active_monitor = True
                self.mouse_input_monitor.update()
                for idx, widgets in self.debug_button_widgets.items():
                    try:
                        state = self.mouse_input_monitor.get_button_state(idx)
                        count = self.mouse_input_monitor.get_button_count(idx)
                        color = "#4CAF50" if state else "#CF6679"
                        widgets["state_indicator"].configure(text_color=color)
                        widgets["count_label"].configure(text=f"Count: {count}")
                    except Exception:
                        pass
        except Exception:
            pass
        self.after(60 if active_monitor else 500, self._update_mouse_input_debug)
    
    def _reset_button_count(self, button_idx: int):
        """閲嶇疆鍠€嬫寜閳曠殑瑷堟暩"""
        if hasattr(self.mouse_input_monitor, 'button_counts'):
            self.mouse_input_monitor.button_counts[button_idx] = 0
        if hasattr(self, 'debug_button_widgets') and button_idx in self.debug_button_widgets:
            try:
                self.debug_button_widgets[button_idx]["count_label"].configure(text="Count: 0")
            except Exception:
                pass
    
    def _reset_all_button_counts(self):
        """閲嶇疆鎵€鏈夋寜閳曠殑瑷堟暩"""
        self.mouse_input_monitor.reset_counts()
        if hasattr(self, 'debug_button_widgets'):
            for idx, widgets in self.debug_button_widgets.items():
                try:
                    widgets["count_label"].configure(text="Count: 0")
                except Exception:
                    pass
    
    def _update_debug_log(self):
        """定期更新 Debug 日誌顯示"""
        try:
            if self._is_hud_mode() or self._is_bento_mode():
                from src.utils.activation import get_aimbot_toggle_state
                sig = (
                    bool(getattr(config, "enableaim", False)),
                    str(getattr(config, "aimbot_activation_type", "hold_enable")).strip().lower(),
                    bool(get_aimbot_toggle_state()),
                )
                if sig != getattr(self, "_last_toggle_indicator_sig", None):
                    self._last_toggle_indicator_sig = sig
                    self._update_header_status_pills()
        except Exception:
            pass
        try:
            if (
                str(getattr(self, "_active_tab_name", "")) == "Debug"
                and hasattr(self, 'debug_log_textbox')
                and self.debug_log_textbox.winfo_exists()
            ):
                try:
                    # Get recent logs (up to 500)
                    logs = get_recent_logs(500)
                    log_count = get_log_count()
                    
                    # Update log count
                    if hasattr(self, 'debug_log_count_label'):
                        try:
                            self.debug_log_count_label.configure(text=f"Log Count: {log_count}")
                        except Exception:
                            pass
                    
                    # Format log text
                    import datetime
                    log_text = ""
                    for log in logs:
                        timestamp = datetime.datetime.fromtimestamp(log["timestamp"]).strftime("%H:%M:%S.%f")[:-3]
                        log_type = log["type"]
                        source = log.get("source", "Unknown")
                        
                        if log_type == "MOVE":
                            dx = log.get("dx", 0)
                            dy = log.get("dy", 0)
                            log_text += f"[{timestamp}] {log_type:8s} [{source:15s}] dx={dx:8.2f}, dy={dy:8.2f}\n"
                        else:
                            message = str(log.get("message", ""))
                            if message:
                                log_text += f"[{timestamp}] {log_type:8s} [{source:15s}] {message}\n"
                            else:
                                log_text += f"[{timestamp}] {log_type:8s} [{source:15s}]\n"
                    
                    # Update text box only when changed; preserve scroll position if user scrolled up
                    try:
                        current_text = self.debug_log_textbox.get("1.0", "end-1c")
                        if current_text != log_text:
                            at_bottom = True
                            try:
                                _, y_end = self.debug_log_textbox._textbox.yview()
                                at_bottom = y_end >= 0.98
                            except Exception:
                                at_bottom = True
                            self.debug_log_textbox.delete("1.0", "end")
                            self.debug_log_textbox.insert("1.0", log_text)
                            if at_bottom:
                                self.debug_log_textbox.see("end")
                    except Exception:
                        pass
                except Exception as e:
                    # Ignore errors during tab switch
                    pass
        except Exception:
            # Tab might have been switched
            pass
        
        # Fast toggle indicator check (150ms); heavy log formatting only runs while Debug tab is open
        self.after(150, self._update_debug_log)
    
    def _clear_debug_log(self):
        """娓呯┖ Debug 鏃ヨ獙"""
        clear_logs()
        if hasattr(self, 'debug_log_textbox'):
            try:
                self.debug_log_textbox.delete("1.0", "end")
            except Exception:
                pass
        if hasattr(self, 'debug_log_count_label'):
            try:
                self.debug_log_count_label.configure(text="Log Count: 0")
            except Exception:
                pass
    
    def _on_aimbot_button_sec_selected(self, val):
        for k, name in BUTTONS.items():
            if name == val:
                config.selected_mouse_button_sec = k
                self.tracker.selected_mouse_button_sec = k
                break

    def _on_ads_key_sec_selected(self, val):
        config.ads_key_sec = self._ads_display_to_binding(val)
        if hasattr(self, "tracker"):
            self.tracker.ads_key_sec = config.ads_key_sec
        self._log_config(f"Sec ADS Key: {val}")

    def _on_ads_key_type_sec_selected(self, val):
        config.ads_key_type_sec = ADS_KEY_TYPE_DISPLAY_TO_VALUE.get(str(val), "hold")
        self._log_config(f"Sec ADS Key Type: {val}")
    
    def _on_aimbot_activation_type_sec_selected(self, val):
        activation_type_map = {
            "Hold to Enable": "hold_enable",
            "Hold to Disable": "hold_disable",
            "Toggle": "toggle",
            "Press to Enable": "use_enable"
        }
        config.aimbot_activation_type_sec = activation_type_map.get(val, "hold_enable")
        self._log_config(f"Sec Aim Activation Type: {val}")
    
    def _on_button_mask_enabled_changed(self):
        """Button Mask 绺介枊闂滃洖瑾?"""
        config.button_mask_enabled = self.var_button_mask_enabled.get()
    
    def _on_button_mask_changed(self, key, var):
        """鍠€嬫寜閳?Mask 鐙€鎱嬫敼璁婂洖瑾?"""
        value = var.get()
        setattr(config, key, value)
        button_names = {
            "mask_left_button": "Left (L)",
            "mask_right_button": "Right (R)",
            "mask_middle_button": "Middle (M)",
            "mask_side4_button": "Side 4 (S4)",
            "mask_side5_button": "Side 5 (S5)"
        }
    
    def _on_mouse_lock_main_x_changed(self):
        """Mouse Lock Main Aimbot X-Axis 闁嬮棞鍥炶"""
        try:
            config.mouse_lock_main_x = self.var_mouse_lock_main_x.get()
            # 涓嶅湪姝よ檿瑾跨敤 tick锛岃畵涓诲惊鐠拌檿鐞嗭紝閬垮厤闃诲 UI 绶氱▼
        except Exception as e:
            log_print(f"[Mouse Lock] Error in main_x callback: {e}")
    
    def _on_mouse_lock_main_y_changed(self):
        """Mouse Lock Main Aimbot Y-Axis 闁嬮棞鍥炶"""
        try:
            config.mouse_lock_main_y = self.var_mouse_lock_main_y.get()
            # 涓嶅湪姝よ檿瑾跨敤 tick锛岃畵涓诲惊鐠拌檿鐞嗭紝閬垮厤闃诲 UI 绶氱▼
        except Exception as e:
            log_print(f"[Mouse Lock] Error in main_y callback: {e}")
    
    def _on_mouse_lock_sec_x_changed(self):
        """Mouse Lock Sec Aimbot X-Axis 闁嬮棞鍥炶"""
        try:
            config.mouse_lock_sec_x = self.var_mouse_lock_sec_x.get()
            # 涓嶅湪姝よ檿瑾跨敤 tick锛岃畵涓诲惊鐠拌檿鐞嗭紝閬垮厤闃诲 UI 绶氱▼
        except Exception as e:
            log_print(f"[Mouse Lock] Error in sec_x callback: {e}")
    
    def _on_mouse_lock_sec_y_changed(self):
        """Mouse Lock Sec Aimbot Y-Axis 闁嬮棞鍥炶"""
        try:
            config.mouse_lock_sec_y = self.var_mouse_lock_sec_y.get()
            # 涓嶅湪姝よ檿瑾跨敤 tick锛岃畵涓诲惊鐠拌檿鐞嗭紝閬垮厤闃诲 UI 绶氱▼
        except Exception as e:
            log_print(f"[Mouse Lock] Error in sec_y callback: {e}")
    
    def _check_for_updates(self):
        """Check for updates in background"""
        if self._update_check_in_progress:
            return
        self._update_check_in_progress = True
        threading.Thread(target=self._check_for_updates_worker, daemon=True).start()

    def _check_for_updates_worker(self):
        try:
            has_update, latest_version, update_info = self.update_checker.check_update()
            if has_update:
                self.after(0, lambda: self._show_update_dialog(latest_version, update_info))
        except Exception as e:
            log_print(f"[Update] Failed to check for updates: {e}")
        finally:
            self._update_check_in_progress = False
    
    def _show_update_dialog(self, latest_version, update_info):
        """Show update dialog with update information"""
        UpdateDialog(self, latest_version, update_info)


class UpdateDialog(ctk.CTkToplevel):
    """Simple update prompt dialog."""

    def __init__(self, parent, latest_version, update_info):
        super().__init__(parent)
        self.parent = parent
        self.latest_version = str(latest_version or "unknown")
        self.update_info = update_info if isinstance(update_info, dict) else {}

        self.title("Update Available")
        self.geometry("580x380")
        self.resizable(False, False)
        self.transient(parent)
        self.grab_set()

        self.update_idletasks()
        x = parent.winfo_x() + max(0, (parent.winfo_width() - 580) // 2)
        y = parent.winfo_y() + max(0, (parent.winfo_height() - 380) // 2)
        self.geometry(f"+{x}+{y}")

        self._build_ui()

    def _pick_text(self):
        for key in ("notes", "changelog", "description", "message"):
            value = self.update_info.get(key)
            if isinstance(value, str) and value.strip():
                return self._format_text(value.strip())
        return "A new version is available."
    
    def _format_text(self, text: str) -> str:
        """Format update text with proper line breaks and spacing."""
        if not text:
            return text
        
        # Split by lines first
        lines = text.split('\n')
        formatted_lines = []
        prev_was_version_header = False
        
        for i, line in enumerate(lines):
            original_line = line
            line = line.strip()
            
            if not line:
                # Preserve intentional empty lines, but skip if previous was already empty
                if formatted_lines and formatted_lines[-1]:
                    formatted_lines.append('')
                continue
            
            # Check if this line is a version header
            # Patterns: **Version X.X.X:**, Version X.X.X:, **vX.X.X:**, etc.
            is_version_header = (
                ('**Version' in line and ':**' in line) or
                (line.startswith('Version') and ':' in line and any(c.isdigit() for c in line)) or
                ('**v' in line and ':**' in line) or
                (line.startswith('v') and ':' in line and any(c.isdigit() for c in line))
            )
            
            # Add spacing before version headers (except the first one)
            if is_version_header:
                if formatted_lines and formatted_lines[-1] and not prev_was_version_header:
                    formatted_lines.append('')  # Add empty line before version header
                prev_was_version_header = True
            else:
                prev_was_version_header = False
            
            # Remove markdown bold markers for cleaner display
            formatted_line = line.replace('**', '')
            
            formatted_lines.append(formatted_line)
        
        # Join with newlines
        result = '\n'.join(formatted_lines)
        
        # Clean up excessive empty lines (max 2 consecutive empty lines)
        while '\n\n\n' in result:
            result = result.replace('\n\n\n', '\n\n')
        
        return result.strip()

    @staticmethod
    def _is_safe_update_url(value):
        if not isinstance(value, str) or not value.startswith("https://"):
            return False
        try:
            from urllib.parse import urlparse

            host = (urlparse(value).hostname or "").lower()
            return host in ("github.com", "raw.githubusercontent.com", "gitee.com")
        except Exception:
            return False

    def _pick_repo_base_url(self):
        for key in ("repo_url", "repository_url"):
            value = self.update_info.get(key)
            if self._is_safe_update_url(value):
                return value.rstrip("/")
        return "https://github.com/prohpea/mousebot"

    def _pick_release_url(self):
        for key in ("release_url", "url"):
            value = self.update_info.get(key)
            if self._is_safe_update_url(value):
                return value
        return f"{self._pick_repo_base_url()}/commits/main"

    def _pick_download_url(self):
        value = self.update_info.get("download_url")
        if self._is_safe_update_url(value):
            return value
        return f"{self._pick_repo_base_url()}/archive/refs/heads/main.zip"

    def _build_ui(self):
        frame = ctk.CTkFrame(self, fg_color=COLOR_BG, corner_radius=0)
        frame.pack(fill="both", expand=True)

        ctk.CTkLabel(
            frame,
            text=f"New Version: v{self.latest_version}",
            font=("Roboto", 16, "bold"),
            text_color=COLOR_TEXT,
        ).pack(anchor="w", padx=20, pady=(18, 8))

        notes_box = ctk.CTkTextbox(
            frame,
            fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT,
            border_width=0,
            corner_radius=8,
            height=220,
            wrap="word",  # Enable word wrapping
        )
        notes_box.pack(fill="both", expand=True, padx=20, pady=(0, 12))
        
        # Insert formatted text with proper spacing
        formatted_text = self._pick_text()
        notes_box.insert("1.0", formatted_text)
        notes_box.configure(state="disabled")

        btn_row = ctk.CTkFrame(frame, fg_color="transparent")
        btn_row.pack(fill="x", padx=20, pady=(0, 18))

        ctk.CTkButton(
            btn_row,
            text="Later",
            command=self.destroy,
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            width=90,
        ).pack(side="left")

        ctk.CTkButton(
            btn_row,
            text="Skip This",
            command=self._on_skip,
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            width=100,
        ).pack(side="left", padx=(10, 0))

        ctk.CTkButton(
            btn_row,
            text="Never Check",
            command=self._on_never,
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_DANGER,
            width=110,
        ).pack(side="left", padx=(10, 0))

        download_url = self._pick_download_url()
        release_url = self._pick_release_url()

        if download_url:
            # Primary action button - Download Update
            ctk.CTkButton(
                btn_row,
                text="Update Now",
                command=lambda: self._open_url(download_url),
                fg_color=COLOR_ACCENT,
                hover_color=COLOR_ACCENT_HOVER,
                text_color=COLOR_BG,
                width=140,
            ).pack(side="right")

        if release_url and release_url != download_url:
            ctk.CTkButton(
                btn_row,
                text="Open Release",
                command=lambda: self._open_url(release_url),
                fg_color="transparent",
                border_width=1,
                border_color=COLOR_BORDER,
                hover_color=COLOR_SURFACE,
                text_color=COLOR_TEXT,
                width=120,
            ).pack(side="right", padx=(10, 0))

    def _on_skip(self):
        try:
            self.parent.update_checker.skip_update()
        except Exception:
            pass
        self.destroy()

    def _on_never(self):
        try:
            self.parent.update_checker.set_never_update(True)
        except Exception:
            pass
        self.destroy()

    def _open_url(self, url: str):
        try:
            webbrowser.open(url, new=2)
        except Exception:
            pass


class SettingsWindow(ctk.CTkToplevel):
    """OpenCV 椤ず瑷疆瑕栫獥"""
    
    def __init__(self, parent):
        super().__init__(parent)
        
        self.parent = parent
        self.title(t("display settings"))
        self.geometry("400x680")
        self.resizable(False, False)
        
        # 缃腑椤ず
        self.update_idletasks()
        x = parent.winfo_x() + (parent.winfo_width() - 400) // 2
        y = parent.winfo_y() + (parent.winfo_height() - 500) // 2
        self.geometry(f"+{x}+{y}")
        
        # 瑷疆鐐烘ā鎱嬭绐?
        self.transient(parent)
        self.grab_set()
        
        # 闂滈枆瑕栫獥鏅傝嚜鍕曚繚瀛樿ō缃?
        self.protocol("WM_DELETE_WINDOW", self._on_save)
        
        # 鑷ㄦ檪鍎插瓨瑷疆锛堢敤鏂煎彇娑堬級
        self.temp_settings = {
            "show_opencv_windows": getattr(config, "show_opencv_windows", True),
            "show_opencv_mask": getattr(config, "show_opencv_mask", True),
            "show_opencv_detection": getattr(config, "show_opencv_detection", True),
            "show_opencv_roi": getattr(config, "show_opencv_roi", True),
            "show_opencv_triggerbot_mask": getattr(config, "show_opencv_triggerbot_mask", True),
            "show_ndi_raw_stream_window": getattr(config, "show_ndi_raw_stream_window", False),
            "show_udp_raw_stream_window": getattr(config, "show_udp_raw_stream_window", False),
            "show_mode_text": getattr(config, "show_mode_text", True),
            "show_aimbot_status": getattr(config, "show_aimbot_status", True),
            "show_triggerbot_status": getattr(config, "show_triggerbot_status", True),
            "show_target_count": getattr(config, "show_target_count", True),
            "show_crosshair": getattr(config, "show_crosshair", True),
            "show_distance_text": getattr(config, "show_distance_text", True)
        }
        
        self._build_ui()
    
    def _build_ui(self):
        """妲嬪缓 UI"""
        # 涓诲鍣?- 浣跨敤娣辫壊鑳屾櫙锛屽～婊挎暣鍊嬭绐?
        main_frame = ctk.CTkFrame(self, fg_color=COLOR_BG, corner_radius=0)
        main_frame.pack(fill="both", expand=True, padx=0, pady=0)
        
        # 鍏ч儴瀹瑰櫒 (鐢ㄦ柤鍏у閭婅窛)
        content_frame = ctk.CTkFrame(main_frame, fg_color="transparent")
        content_frame.pack(fill="both", expand=True, padx=25, pady=25)
        
        # 妯欓
        title_label = ctk.CTkLabel(
            content_frame,
            text=t("DISPLAY SETTINGS"),
            font=("Roboto", 16, "bold"),
            text_color=COLOR_TEXT
        )
        title_label.pack(pady=(0, 20), anchor="w")

        self._add_section_title(content_frame, "LANGUAGE")
        language_row = ctk.CTkFrame(content_frame, fg_color="transparent")
        language_row.pack(fill="x", pady=(0, 8))
        ctk.CTkLabel(
            language_row,
            text=t("Language"),
            font=("Roboto", 12),
            text_color=COLOR_TEXT,
        ).pack(side="left")
        language_names = i18n.display_names()
        self.language_option = ctk.CTkOptionMenu(
            language_row,
            values=language_names or ["English"],
            command=self._on_language_changed,
            fg_color=COLOR_SURFACE,
            button_color=COLOR_SURFACE,
            button_hover_color=COLOR_BORDER,
            dropdown_fg_color=COLOR_SURFACE,
            text_color=COLOR_TEXT,
            font=("Roboto", 12),
            width=160,
        )
        self.language_option.pack(side="right")
        self.language_option.set(i18n.name_for_code())

        # 鍒嗙祫1: 鍏ㄥ眬椤ず瑷疆
        self._add_section_title(content_frame, "VISUAL SETTINGS")
        
        # OpenCV 瑕栫獥绺介枊闂?(Switch)
        self.show_opencv_var = tk.BooleanVar(value=self.temp_settings["show_opencv_windows"])
        self._add_switch(content_frame, "Show OpenCV Windows", self.show_opencv_var)

        # 鍒嗛殧
        self._add_spacer(content_frame)
        
        # 鍒嗙祫1.5: OpenCV 瑕栫獥瑭崇窗瑷疆
        self._add_section_title(content_frame, "OPENCV WINDOWS")
        
        # 浣跨敤 Grid 浣堝眬渚嗘帓鍒?OpenCV 瑕栫獥闁嬮棞
        opencv_grid_frame = ctk.CTkFrame(content_frame, fg_color="transparent")
        opencv_grid_frame.pack(fill="x", pady=5)
        opencv_grid_frame.grid_columnconfigure(0, weight=1)
        opencv_grid_frame.grid_columnconfigure(1, weight=1)
        
        # OpenCV Window Toggles (removed dead ROI / Triggerbot Mask switches)
        self.show_opencv_mask_var = tk.BooleanVar(value=self.temp_settings["show_opencv_mask"])
        self._add_grid_switch(opencv_grid_frame, "MASK", self.show_opencv_mask_var, 0, 0)
        
        self.show_opencv_detection_var = tk.BooleanVar(value=self.temp_settings["show_opencv_detection"])
        self._add_grid_switch(opencv_grid_frame, "Detection", self.show_opencv_detection_var, 0, 1)

        self.show_opencv_roi_var = tk.BooleanVar(value=False)
        self.show_opencv_triggerbot_mask_var = tk.BooleanVar(value=False)

        self.show_ndi_raw_stream_var = tk.BooleanVar(value=self.temp_settings["show_ndi_raw_stream_window"])
        self._add_grid_switch(opencv_grid_frame, "NDI Raw Stream", self.show_ndi_raw_stream_var, 1, 0)

        self.show_udp_raw_stream_var = tk.BooleanVar(value=self.temp_settings["show_udp_raw_stream_window"])
        self._add_grid_switch(opencv_grid_frame, "UDP Raw Stream", self.show_udp_raw_stream_var, 1, 1)

        # 分隔
        self._add_spacer(content_frame)
        
        # 分組2: 文字資訊 (Overlay Elements)
        self._add_section_title(content_frame, "OVERLAY ELEMENTS")
        
        # 使用 Grid 佈局來排列開關，使其更整齊
        grid_frame = ctk.CTkFrame(content_frame, fg_color="transparent")
        grid_frame.pack(fill="x", pady=5)
        grid_frame.grid_columnconfigure(0, weight=1)
        grid_frame.grid_columnconfigure(1, weight=1)

        # 各項開關 (removed dead Trigger Status switch)
        self.show_mode_var = tk.BooleanVar(value=self.temp_settings["show_mode_text"])
        self._add_grid_switch(grid_frame, "Mode Info", self.show_mode_var, 0, 0)
        
        self.show_aimbot_status_var = tk.BooleanVar(value=self.temp_settings["show_aimbot_status"])
        self._add_grid_switch(grid_frame, "Aim Status", self.show_aimbot_status_var, 0, 1)
        
        self.show_triggerbot_status_var = tk.BooleanVar(value=False)
        
        self.show_target_count_var = tk.BooleanVar(value=self.temp_settings["show_target_count"])
        self._add_grid_switch(grid_frame, "Target Count", self.show_target_count_var, 1, 0)
        
        self.show_crosshair_var = tk.BooleanVar(value=self.temp_settings["show_crosshair"])
        self._add_grid_switch(grid_frame, "Crosshair", self.show_crosshair_var, 1, 1)
        
        self.show_distance_var = tk.BooleanVar(value=self.temp_settings["show_distance_text"])
        self._add_grid_switch(grid_frame, "Distance Text", self.show_distance_var, 2, 0)
        
        # 搴曢儴鎸夐垥鍗€鍩?
        # 浣跨敤 Spacer 鎺ㄥ埌搴曢儴
        ctk.CTkFrame(content_frame, fg_color="transparent").pack(fill="both", expand=True)
        
        # 鍒嗛殧绶?
        ctk.CTkFrame(content_frame, height=1, fg_color=COLOR_BORDER).pack(fill="x", pady=(0, 15))
        
        # 鎸夐垥瀹瑰櫒
        button_frame = ctk.CTkFrame(content_frame, fg_color="transparent")
        button_frame.pack(fill="x", pady=(0, 5))
        
        # 鍙栨秷鎸夐垥 (Outlined)
        cancel_btn = ctk.CTkButton(
            button_frame,
            text=t("CANCEL"),
            command=self._on_cancel,
            fg_color="transparent",
            border_width=1,
            border_color=COLOR_BORDER,
            hover_color=COLOR_SURFACE,
            text_color=COLOR_TEXT_DIM,
            font=("Roboto", 11, "bold"),
            height=35
        )
        cancel_btn.pack(side="left", expand=True, fill="x", padx=(0, 5))
        
        # 淇濆瓨鎸夐垥 (Filled)
        save_btn = ctk.CTkButton(
            button_frame,
            text=t("SAVE"),
            command=self._on_save,
            fg_color=COLOR_TEXT,
            hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_BG,
            font=("Roboto", 11, "bold"),
            height=35
        )
        save_btn.pack(side="left", expand=True, fill="x", padx=(5, 0))

    def _add_section_title(self, parent, text):
        ctk.CTkLabel(
            parent,
            text=heading(text),
            font=("Roboto", 10, "bold"),
            text_color=COLOR_TEXT_DIM
        ).pack(anchor="w", pady=(10, 5))

    def _add_spacer(self, parent):
        ctk.CTkFrame(parent, height=1, fg_color=COLOR_BORDER).pack(fill="x", pady=10)

    def _add_switch(self, parent, text, variable):
        switch = ctk.CTkSwitch(
            parent,
            text=t(text),
            variable=variable,
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_TEXT,
            font=("Roboto", 12)
        )
        switch.pack(anchor="w", pady=5)

    def _add_grid_switch(self, parent, text, variable, row, col):
        switch = ctk.CTkSwitch(
            parent,
            text=t(text),
            variable=variable,
            fg_color=COLOR_SURFACE,
            progress_color=COLOR_ACCENT,
            button_color=COLOR_ACCENT,
            button_hover_color=COLOR_ACCENT_HOVER,
            text_color=COLOR_TEXT,
            font=("Roboto", 12)
        )
        switch.grid(row=row, column=col, sticky="w", pady=8, padx=5)

    def _snapshot_temp_settings(self):
        if not hasattr(self, "show_opencv_var"):
            return
        self.temp_settings.update({
            "show_opencv_windows": self.show_opencv_var.get(),
            "show_opencv_mask": self.show_opencv_mask_var.get(),
            "show_opencv_detection": self.show_opencv_detection_var.get(),
            "show_opencv_roi": self.show_opencv_roi_var.get(),
            "show_opencv_triggerbot_mask": self.show_opencv_triggerbot_mask_var.get(),
            "show_ndi_raw_stream_window": self.show_ndi_raw_stream_var.get(),
            "show_udp_raw_stream_window": self.show_udp_raw_stream_var.get(),
            "show_mode_text": self.show_mode_var.get(),
            "show_aimbot_status": self.show_aimbot_status_var.get(),
            "show_triggerbot_status": self.show_triggerbot_status_var.get(),
            "show_target_count": self.show_target_count_var.get(),
            "show_crosshair": self.show_crosshair_var.get(),
            "show_distance_text": self.show_distance_var.get(),
        })

    def _on_language_changed(self, val):
        code = i18n.code_for_name(val)
        if code == i18n.language:
            return
        self._snapshot_temp_settings()
        config.language = i18n.set_language(code)
        try:
            config.save_to_file()
        except Exception:
            pass
        if hasattr(self.parent, "_apply_language"):
            self.parent._apply_language()
        self._rebuild_ui()

    def _rebuild_ui(self):
        for child in self.winfo_children():
            try:
                child.destroy()
            except Exception:
                pass
        self.title(t("display settings"))
        self._build_ui()
        try:
            self.lift()
            self.grab_set()
            self.focus_force()
        except Exception:
            pass

    def _detach_from_parent(self):
        if getattr(self.parent, "_settings_window", None) is self:
            self.parent._settings_window = None

    def _on_save(self):
        """淇濆瓨瑷疆"""
        config.show_opencv_windows = self.show_opencv_var.get()
        config.show_opencv_mask = self.show_opencv_mask_var.get()
        config.show_opencv_detection = self.show_opencv_detection_var.get()
        config.show_opencv_roi = self.show_opencv_roi_var.get()
        config.show_opencv_triggerbot_mask = self.show_opencv_triggerbot_mask_var.get()
        config.show_ndi_raw_stream_window = self.show_ndi_raw_stream_var.get()
        config.show_udp_raw_stream_window = self.show_udp_raw_stream_var.get()
        config.show_mode_text = self.show_mode_var.get()
        config.show_aimbot_status = self.show_aimbot_status_var.get()
        config.show_triggerbot_status = self.show_triggerbot_status_var.get()
        config.show_target_count = self.show_target_count_var.get()
        config.show_crosshair = self.show_crosshair_var.get()
        config.show_distance_text = self.show_distance_var.get()
        config.language = i18n.language
        config.save_to_file()
        self._detach_from_parent()
        self.destroy()

    def _on_cancel(self):
        """鍙栨秷涓﹂棞闁?- 涓嶄繚瀛樹换浣曟洿鏀癸紝鎭㈠京鍘熷瑷疆"""
        self._detach_from_parent()
        self.destroy()
