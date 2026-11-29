import ctypes
import multiprocessing
import os
import sys

from src.utils.app_paths import (
    acquire_single_instance_lock,
    close_splash_screen,
    ensure_runtime_environment,
    get_bundle_dir,
    update_splash_text,
)

if __name__ == "__main__":
    if getattr(sys, "frozen", False):
        multiprocessing.freeze_support()
    if not acquire_single_instance_lock():
        close_splash_screen()
        sys.exit(0)
    if getattr(sys, "frozen", False):
        ensure_runtime_environment()
        update_splash_text("STAGE:90:Loading modules...")

import threading
import queue
import time
import math
from collections import deque
import numpy as np
import cv2

# 瑷疆 AppUserModelID 浠ヤ究鍦?Windows 浠诲嫏娆勬纰洪’绀哄湒妯?
try:
    myappid = 'mycompany.colorbot.v2.0' # 浠绘剰鍞竴鐨勫瓧绗︿覆
    ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID(myappid)
except Exception:
    pass

from src.utils.config import config
from src.utils.mouse import Mouse, is_button_pressed
from src.utils.activation import get_active_aim_fov, get_active_trigger_fov, get_aimbot_toggle_state
from src.utils.detection import load_model, perform_detection
from src.capture.capture_service import CaptureService
from src.aim_system.normal import process_normal_mode
from src.aim_system.anti_smoke_detector import AntiSmokeDetector
from src.aim_system.target_smoother import TargetSmoother
from src.utils.hybrid_head_refiner import HybridHeadRefiner
from src.utils.pipeline_profiler import CaptureLagEstimator, PipelineProfiler

class FrameInfo:
    """绨″柈鐨勫箑淇℃伅椤烇紝鐢ㄦ柤鍏煎鐝炬湁浠ｇ⒓"""
    def __init__(self, width, height):
        self.xres = width
        self.yres = height

class AimTracker:
    """
    鐩杩借工鍣ㄩ
    
    璨犺铂铏曠悊瑕栭牷骞€鐨勬崟鐛层€佺洰妯欐娓€佺瀯婧栬▓绠楀拰婊戦紶绉诲嫊鎺у埗銆?    鏀寔澶氱ó妯″紡锛圢ormal銆丼ilent锛夊拰閰嶇疆閬搁爡銆?    """
    
    RAW_STREAM_NDI_WINDOW = "NDI Raw Stream"
    RAW_STREAM_UDP_WINDOW = "UDP Raw Stream"

    def __init__(self, app, target_fps=144):
        """
        鍒濆鍖?AimTracker
        
        Args:
            app: 鎳夌敤绋嬪紡瀵︿緥锛岄渶瑕佸寘鍚?capture 灞€э紙CaptureService锛?            target_fps: 鐩骞€鐜囷紝榛樿獚鐐?144 FPS
        """
        self.app = app
        # --- Params (avec valeurs fallback) ---
        self.normal_x_speed = float(getattr(config, "normal_x_speed", 0.5))
        self.normal_y_speed = float(getattr(config, "normal_y_speed", 0.5))
        self.normalsmooth = float(getattr(config, "normalsmooth", 10))
        self.normalsmoothfov = float(getattr(config, "normalsmoothfov", 10))
        self.mouse_dpi = float(getattr(config, "mouse_dpi", 1100))
        self.fovsize = float(getattr(config, "fovsize", 300))
        self.ads_fov_enabled = bool(getattr(config, "ads_fov_enabled", False))
        self.ads_fovsize = float(getattr(config, "ads_fovsize", self.fovsize))
        self.deadzone_fov_enabled = bool(getattr(config, "deadzone_fov_enabled", False))
        self.deadzone_fovsize = float(getattr(config, "deadzone_fovsize", 6.0))
        self.deadzone_stop_delay_min_ms = float(getattr(config, "deadzone_stop_delay_min_ms", 15.0))
        self.deadzone_stop_delay_max_ms = float(getattr(config, "deadzone_stop_delay_max_ms", 45.0))
        self.ads_key = getattr(config, "ads_key", "Right Mouse Button")
        self.tbfovsize = float(getattr(config, "tbfovsize", 70))
        self.trigger_ads_fov_enabled = bool(getattr(config, "trigger_ads_fov_enabled", False))
        self.trigger_ads_fovsize = float(getattr(config, "trigger_ads_fovsize", self.tbfovsize))
        self.trigger_ads_key = getattr(config, "trigger_ads_key", "Right Mouse Button")
        self.trigger_ads_key_type = getattr(config, "trigger_ads_key_type", "hold")
        # Triggerbot delay range
        self.tbdelay_min = float(getattr(config, "tbdelay_min", 0.08))
        self.tbdelay_max = float(getattr(config, "tbdelay_max", 0.15))
        # Triggerbot hold range
        self.tbhold_min = float(getattr(config, "tbhold_min", 40))
        self.tbhold_max = float(getattr(config, "tbhold_max", 60))
        # Triggerbot 閫ｇ櫦瑷疆锛堢瘎鍦嶏級
        self.tbcooldown_min = float(getattr(config, "tbcooldown_min", 0.0))
        self.tbcooldown_max = float(getattr(config, "tbcooldown_max", 0.0))
        self.tbburst_count_min = int(getattr(config, "tbburst_count_min", 1))
        self.tbburst_count_max = int(getattr(config, "tbburst_count_max", 1))
        self.tbburst_interval_min = float(getattr(config, "tbburst_interval_min", 0.0))
        self.tbburst_interval_max = float(getattr(config, "tbburst_interval_max", 0.0))
        self.trigger_roi_size = int(getattr(config, "trigger_roi_size", 8))
        self.trigger_min_pixels = int(getattr(config, "trigger_min_pixels", 4))
        self.trigger_min_ratio = float(getattr(config, "trigger_min_ratio", 0.03))
        self.trigger_confirm_frames = int(getattr(config, "trigger_confirm_frames", 2))
        # 娉ㄦ剰锛歭ast_tb_click_time 鐝惧湪鐢?Triggerbot.py 涓殑鍏ㄥ眬鐙€鎱嬬鐞?        
        # RCS (Recoil Control System) 瑷疆
        self.rcs_pull_speed = int(getattr(config, "rcs_pull_speed", 10))
        self.rcs_activation_delay = int(getattr(config, "rcs_activation_delay", 100))
        self.rcs_rapid_click_threshold = int(getattr(config, "rcs_rapid_click_threshold", 200))
        
        # Silent Mode 瑷疆
        self.silent_distance = float(getattr(config, "silent_distance", 1.0))
        self.silent_delay = float(getattr(config, "silent_delay", 100.0))
        self.silent_move_delay = float(getattr(config, "silent_move_delay", 500.0))
        self.silent_return_delay = float(getattr(config, "silent_return_delay", 500.0))
        self.last_silent_click_time = 0  # 鐢ㄦ柤杩借工鏈€寰屼竴娆￠枊妲嶆檪闁?
        self.in_game_sens = float(getattr(config, "in_game_sens", 0.23))
        self.color = getattr(config, "color", "yellow")
        self.mode = getattr(config, "mode", "ABCurves")
        self.mode_sec = getattr(config, "mode_sec", "ABCurves")
        self.selected_mouse_button = getattr(config, "selected_mouse_button", 3)
        self.selected_tb_btn= getattr(config, "selected_tb_btn", 3)
        self.max_speed = float(getattr(config, "max_speed", 1000.0))

        # --- Main Aimbot Offset & Aim Type ---
        self.aim_offsetX = float(getattr(config, "aim_offsetX", 0))
        self.aim_offsetY = float(getattr(config, "aim_offsetY", 0))
        self.aim_type = getattr(config, "aim_type", "head")

        # --- Secondary Aimbot Parameters ---
        self.normal_x_speed_sec = float(getattr(config, "normal_x_speed_sec", 2))
        self.normal_y_speed_sec = float(getattr(config, "normal_y_speed_sec", 2))
        self.normalsmooth_sec = float(getattr(config, "normalsmooth_sec", 20))
        self.normalsmoothfov_sec = float(getattr(config, "normalsmoothfov_sec", 20))
        self.fovsize_sec = float(getattr(config, "fovsize_sec", 150))
        self.ads_fov_enabled_sec = bool(getattr(config, "ads_fov_enabled_sec", False))
        self.ads_fovsize_sec = float(getattr(config, "ads_fovsize_sec", self.fovsize_sec))
        self.deadzone_fov_enabled_sec = bool(getattr(config, "deadzone_fov_enabled_sec", False))
        self.deadzone_fovsize_sec = float(getattr(config, "deadzone_fovsize_sec", 6.0))
        self.deadzone_stop_delay_min_ms_sec = float(getattr(config, "deadzone_stop_delay_min_ms_sec", 15.0))
        self.deadzone_stop_delay_max_ms_sec = float(getattr(config, "deadzone_stop_delay_max_ms_sec", 45.0))
        self.ads_key_sec = getattr(config, "ads_key_sec", "Right Mouse Button")
        self.selected_mouse_button_sec = getattr(config, "selected_mouse_button_sec", 2)
        
        # --- Secondary Aimbot Offset & Aim Type ---
        self.aim_offsetX_sec = float(getattr(config, "aim_offsetX_sec", 0))
        self.aim_offsetY_sec = float(getattr(config, "aim_offsetY_sec", 0))
        self.aim_type_sec = getattr(config, "aim_type_sec", "head")

        self.controller = Mouse()
        self._stop_event = threading.Event()
        self._raw_stream_window_visible = {
            self.RAW_STREAM_NDI_WINDOW: False,
            self.RAW_STREAM_UDP_WINDOW: False,
        }
        self._debug_window_visible = {
            "MASK": False,
            "Detection": False,
        }
        self._last_udp_frame_seq = 0
        self._target_offset_scales = {}
        self._current_masked_buttons = set()
        self.move_queue = queue.Queue(maxsize=50)
        self._move_flush_lock = threading.Lock()
        self._pending_exact_item = None
        self._move_batch_size = 4
        self._move_batch_small_step = 3.0
        self._move_thread = threading.Thread(target=self._process_move_queue, daemon=True)

        self.model, self.class_names = load_model()
        print("Classes:", self.class_names)
        self._target_fps = target_fps
        
        # 骞€瑷堟暩鍣紙鐢ㄦ柤瑾胯│锛?
        self._frame_count = 0
        self._last_frame_log_time = time.time()
        
        # --- Anti-Smoke Detector 鍒濆鍖?---
        self.anti_smoke_detector = AntiSmokeDetector()
        self.anti_smoke_detector.set_enabled(getattr(config, "anti_smoke_enabled", False))
        
        self.anti_smoke_detector_sec = AntiSmokeDetector()
        self.anti_smoke_detector_sec.set_enabled(getattr(config, "anti_smoke_enabled_sec", False))
        
        self.ema_alpha = float(getattr(config, "ema_alpha", 0.35))
        self.switch_confirm_frames = int(getattr(config, "switch_confirm_frames", 3))
        self._target_smoother = TargetSmoother(
            ema_alpha=self.ema_alpha,
            switch_confirm_frames=self.switch_confirm_frames,
        )
        self.last_target = None
        self.stable_candidate = None
        self.stable_count = 0
        self._live_path_lock = threading.Lock()
        self._live_path_points = [(0.0, 0.0)]
        self._live_path_history = deque(maxlen=5)
        self._live_path_last_ts = 0.0
        self._live_path_seq = 0
        self._live_session_pending_reset = True
        self._live_session_mode = str(getattr(config, "mode", "ABCurves"))
        self._live_session_target_px = (0.0, 0.0)
        self._active_locked_target_main = None
        self.profiler = PipelineProfiler()
        self.lag_estimator = CaptureLagEstimator()
        self._lighting_guard_tick = 0
        self.hybrid_head_refiner = HybridHeadRefiner(start_worker=True)

        # Start worker threads only after every tracker field is initialized.
        self._move_thread.start()
        self._track_thread = threading.Thread(target=self._track_loop, daemon=True)
        self._track_thread.start()

        try:
            from src.aim_system.abcurves_controller import prewarm_abcurves_async
            prewarm_abcurves_async(self)
        except Exception:
            pass
        

    def stop(self):
        """
        鍋滄杩借工鍣?        
        瑷疆鍋滄浜嬩欢涓︾瓑寰呰拷韫ょ窔绋嬬祼鏉燂紝鐢ㄦ柤娓呯悊璩囨簮銆?        """
        self._stop_event.set()
        try:
            self._track_thread.join(timeout=1.0)
        except Exception:
            pass
        try:
            self._move_thread.join(timeout=1.0)
        except Exception:
            pass
        refiner = getattr(self, "hybrid_head_refiner", None)
        if refiner is not None:
            refiner.stop()
        self._close_raw_stream_windows()

    def _sleep_precise(self, seconds: float):
        """High-resolution sleep (assumes 1ms timer period is scoped on _move_thread)."""
        if seconds <= 0:
            return
        target_end = time.perf_counter() + seconds
        if seconds > 0.002:
            time.sleep(seconds - 0.0015)
        while time.perf_counter() < target_end:
            remaining = target_end - time.perf_counter()
            if remaining > 0.0005:
                time.sleep(0)

    def begin_live_aim_session(self, mode_name: str, init_dx_px: float = 0.0, init_dy_px: float = 0.0) -> None:
        with self._live_path_lock:
            self._live_session_pending_reset = True
            self._live_session_mode = str(mode_name or getattr(config, "mode", "ABCurves"))
            self._live_session_target_px = (float(init_dx_px), float(init_dy_px))

    def _archive_live_path_locked(self) -> None:
        if len(self._live_path_points) >= 3:
            self._live_path_history.append({
                "points": list(self._live_path_points),
                "mode": str(self._live_session_mode),
                "target_px": tuple(self._live_session_target_px),
                "ts": time.perf_counter(),
            })

    def end_live_aim_session(self) -> None:
        with self._live_path_lock:
            self._archive_live_path_locked()
            self._live_session_pending_reset = True

    def clear_live_path(self) -> None:
        with self._live_path_lock:
            self._live_path_points = [(0.0, 0.0)]
            self._live_path_last_ts = 0.0
            self._live_session_pending_reset = True
            self._live_path_seq += 1

    def _record_live_move(self, dx: float, dy: float) -> None:
        now = time.perf_counter()
        with self._live_path_lock:
            if self._live_session_pending_reset or (now - self._live_path_last_ts) > 0.45:
                self._archive_live_path_locked()
                self._live_path_points = [(0.0, 0.0)]
                self._live_session_pending_reset = False
            if len(self._live_path_points) < 2000:
                last_x, last_y = self._live_path_points[-1]
                self._live_path_points.append((last_x + float(dx), last_y + float(dy)))
                self._live_path_last_ts = now
                self._live_path_seq += 1

    def get_live_path_history(self):
        with self._live_path_lock:
            return list(self._live_path_history)

    def get_live_path_snapshot(self):
        with self._live_path_lock:
            return (
                list(self._live_path_points),
                float(self._live_path_last_ts),
                int(self._live_path_seq),
                str(getattr(self, "_live_session_mode", getattr(config, "mode", "ABCurves"))),
                tuple(getattr(self, "_live_session_target_px", (0.0, 0.0))),
            )

    def _process_move_queue(self):
        """Move queue worker with 1ms Windows timer period scoped once per thread lifecycle."""
        winmm = None
        if sys.platform == "win32":
            try:
                import ctypes
                winmm = ctypes.windll.winmm
                winmm.timeBeginPeriod(1)
            except Exception:
                winmm = None
        try:
            self._run_move_queue_loop()
        finally:
            if winmm is not None:
                try:
                    winmm.timeEndPeriod(1)
                except Exception:
                    pass

    def _run_move_queue_loop(self):
        while not self._stop_event.is_set() or self._pending_exact_item is not None or not self.move_queue.empty():
            try:
                item = None
                with self._move_flush_lock:
                    if self._pending_exact_item is not None:
                        item = self._pending_exact_item
                        self._pending_exact_item = None
                if item is None:
                    item = self.move_queue.get(timeout=0.25)
                if isinstance(item, tuple) and len(item) >= 4:
                    dx, dy, delay, exact_step = item[0], item[1], item[2], bool(item[3])
                else:
                    dx, dy, delay = item[0], item[1], item[2]
                    exact_step = False

                latest_only = bool(getattr(config, "aim_latest_frame_priority", True))
                if exact_step:
                    merged_dx = float(dx)
                    merged_dy = float(dy)
                    merged_delay = float(delay) if delay else 0.0
                elif latest_only:
                    pending = [(dx, dy, delay)]
                    with self._move_flush_lock:
                        while True:
                            try:
                                nxt = self.move_queue.get_nowait()
                            except queue.Empty:
                                break
                            if isinstance(nxt, tuple) and len(nxt) >= 4 and bool(nxt[3]):
                                self._pending_exact_item = nxt
                                break
                            pending.append((nxt[0], nxt[1], nxt[2]))
                    max_batch = max(
                        1,
                        int(getattr(config, "move_queue_merge_batch", self._move_batch_size)),
                    )
                    if len(pending) > max_batch:
                        pending = pending[-max_batch:]
                    merged_dx = float(sum(float(p[0]) for p in pending))
                    merged_dy = float(sum(float(p[1]) for p in pending))
                    merged_delay = min(
                        (max(0.0, float(p[2])) for p in pending),
                        default=0.0,
                    )
                else:
                    merged_dx = float(dx)
                    merged_dy = float(dy)
                    merged_delay = float(delay) if delay else 0.0

                try:
                    if merged_dx != 0.0 or merged_dy != 0.0:
                        self.controller.move(merged_dx, merged_dy)
                        self._record_live_move(merged_dx, merged_dy)
                except Exception as e:
                    print("[Mouse.move error]", e)
                if merged_delay > 0:
                    if exact_step:
                        self._sleep_precise(merged_delay)
                    else:
                        time.sleep(merged_delay)
            except queue.Empty:
                continue
            except Exception as e:
                print(f"[Move Queue Error] {e}")
                time.sleep(0.01)

    def _clip_movement(self, dx, dy):
        """
        闄愬埗绉诲嫊閫熷害
        
        灏囩Щ鍕曡窛闆㈤檺鍒跺湪鏈€澶ч€熷害绡勫湇鍏э紝闃叉绉诲嫊閬庡揩銆?        
        Args:
            dx: X 鏂瑰悜鐨勭Щ鍕曡窛闆?            dy: Y 鏂瑰悜鐨勭Щ鍕曡窛闆?            
        Returns:
            tuple: (clipped_dx, clipped_dy) 闄愬埗寰岀殑绉诲嫊璺濋洟
        """
        clipped_dx = np.clip(dx, -abs(self.max_speed), abs(self.max_speed))
        clipped_dy = np.clip(dy, -abs(self.max_speed), abs(self.max_speed))
        return float(clipped_dx), float(clipped_dy)

    def _track_loop(self):
        """
        主追蹤循環 (high-resolution perf_counter pacing; event-driven sync on UDP).
        """
        winmm = None
        if sys.platform == "win32":
            try:
                winmm = ctypes.windll.winmm
                winmm.timeBeginPeriod(1)
            except Exception:
                winmm = None
        try:
            while not self._stop_event.is_set():
                period = 1.0 / float(self._target_fps)
                start = time.perf_counter()
                used_event_udp = False
                try:
                    used_event_udp = bool(self.track_once())
                except Exception as e:
                    print("[Track error]", e)
                if not used_event_udp:
                    elapsed = time.perf_counter() - start
                    to_sleep = period - elapsed
                    if to_sleep > 0:
                        time.sleep(to_sleep)
        finally:
            if winmm is not None:
                try:
                    winmm.timeEndPeriod(1)
                except Exception:
                    pass
    
    def set_target_fps(self, fps):
        """
        Dynamically update target FPS
        
        Args:
            fps: New target FPS value
        """
        if fps < 1 or fps > 1000:
            print(f"[AimTracker] Invalid FPS: {fps}, using default 80")
            fps = 80
        self._target_fps = float(fps)
        print(f"[AimTracker] Target FPS updated to: {fps}")
    
    def _handle_button_mask(self):
        """
        铏曠悊鎸夐垥閬僵閭忚集
        
        鏍规摎閰嶇疆姹哄畾鏄惁閹栧畾鐗瑰畾鐨勬粦榧犳寜閳曪紝闃叉鍦ㄧ瀯婧栨檪瑾よЦ銆?        """
        if not hasattr(self, "_current_masked_buttons"):
            self._current_masked_buttons = set()

        # Only send unlock commands when transitioning from active masks to disabled
        # to avoid flooding the serial/hardware bus every frame.
        if not getattr(config, "button_mask_enabled", False):
            if self._current_masked_buttons:
                try:
                    from src.utils.mouse import unlock_all_locks
                    unlock_all_locks()
                except Exception:
                    pass
                self._current_masked_buttons.clear()
            return
        
        aimbot_running = (
            getattr(config, "enableaim", False) or 
            getattr(config, "enableaim_sec", False)
        )
        
        if not aimbot_running:
            if self._current_masked_buttons:
                try:
                    from src.utils.mouse import unlock_all_locks
                    unlock_all_locks()
                except Exception:
                    pass
                self._current_masked_buttons.clear()
            return
        
        # 妲嬪缓闇€瑕侀伄缃╃殑鎸夐垥闆嗗悎
        mask_set = set()
        
        button_mapping = {
            "mask_left_button": 0,    # L
            "mask_right_button": 1,   # R
            "mask_middle_button": 2,  # M
            "mask_side4_button": 3,   # S4
            "mask_side5_button": 4,   # S5
        }
        
        for config_key, button_idx in button_mapping.items():
            if getattr(config, config_key, False):
                mask_set.add(button_idx)
        
        # 鎳夌敤閬僵
        try:
            from src.utils.mouse import lock_button_idx, unlock_button_idx, is_connected
            
            if not is_connected:
                return
            
            # 杩借釜鐣跺墠宸查帠瀹氱殑鎸夐垥
            if not hasattr(self, '_current_masked_buttons'):
                self._current_masked_buttons = set()
            
            # 瑙ｉ帠涓嶅啀闇€瑕侀伄缃╃殑鎸夐垥
            for idx in list(self._current_masked_buttons - mask_set):
                unlock_button_idx(idx)
            
            # 閹栧畾鏂伴渶瑕侀伄缃╃殑鎸夐垥
            for idx in list(mask_set - self._current_masked_buttons):
                lock_button_idx(idx)
            
            # 鏇存柊鐣跺墠鐙€鎱?
            self._current_masked_buttons = mask_set
            
        except Exception as e:
            print(f"[Button Mask Error] {e}")

    def _draw_fovs(self, img, frame):
        """
        绻＝ FOV锛堣閲庣瘎鍦嶏級鍦撳湀
        
        鍦ㄥ湒鍍忎笂绻＝ Aimbot 鍜?Triggerbot 鐨?FOV 绡勫湇鍦撳湀锛?        鐢ㄦ柤瑕栬鍖栭’绀虹瀯婧栧拰瑙哥櫦鍗€鍩熴€?        
        Args:
            img: BGR 鍦栧儚闄ｅ垪
            frame: 瑕栭牷骞€鐗╀欢锛屽寘鍚В鏋愬害淇℃伅
        """
        center_x = int(frame.xres / 2)
        center_y = int(frame.yres / 2)
        if getattr(config, "enableaim", False):
            mode_main = getattr(config, "mode", "ABCurves")
            # 鍦?NCAF 涓嬩笉鐣師鏈?FOV 鍦擄紝鍙’绀?NCAF 鍗婂緫
            if mode_main != "NCAF":
                main_fov = int(get_active_aim_fov(is_sec=False, fallback=self.fovsize))
                cv2.circle(img, (center_x, center_y), main_fov, (255, 255, 255), 2)
                if mode_main == "Normal":
                    cv2.circle(img, (center_x, center_y), int(getattr(config, "normalsmoothfov", self.normalsmoothfov)), (51, 255, 255), 2)
                if getattr(config, "deadzone_fov_enabled", False):
                    dz_r = int(round(float(getattr(config, "deadzone_fovsize", self.deadzone_fovsize))))
                    if dz_r > 0:
                        cv2.circle(img, (center_x, center_y), dz_r, (255, 0, 255), 2, cv2.LINE_AA)
            # NCAF Radius 鍦?(Main)
            if mode_main == "NCAF":
                snap_r = int(getattr(config, "ncaf_snap_radius", 150))
                near_r = int(getattr(config, "ncaf_near_radius", 50))
                self._draw_dashed_circle(img, center_x, center_y, snap_r, (180, 180, 180), 1)
                cv2.circle(img, (center_x, center_y), near_r, (255, 200, 100), 1)
        if getattr(config, "enabletb", False):
            tb_fov = int(get_active_trigger_fov(fallback=self.tbfovsize))
            cv2.circle(img, (center_x, center_y), tb_fov, (255, 255, 255), 2)

    def _update_raw_stream_windows(self, raw_img):
        """Show or close raw-stream windows for NDI/UDP based on settings."""
        mode = getattr(self.app.capture, "mode", "")
        show_windows = bool(getattr(config, "show_opencv_windows", True))
        show_ndi = show_windows and mode == "NDI" and bool(getattr(config, "show_ndi_raw_stream_window", False))
        show_udp = show_windows and mode == "UDP" and bool(getattr(config, "show_udp_raw_stream_window", False))

        try:
            if show_ndi:
                cv2.imshow(self.RAW_STREAM_NDI_WINDOW, raw_img)
                self._raw_stream_window_visible[self.RAW_STREAM_NDI_WINDOW] = True
            elif self._raw_stream_window_visible.get(self.RAW_STREAM_NDI_WINDOW, False):
                cv2.destroyWindow(self.RAW_STREAM_NDI_WINDOW)
                self._raw_stream_window_visible[self.RAW_STREAM_NDI_WINDOW] = False
        except Exception:
            pass

        try:
            if show_udp:
                cv2.imshow(self.RAW_STREAM_UDP_WINDOW, raw_img)
                self._raw_stream_window_visible[self.RAW_STREAM_UDP_WINDOW] = True
            elif self._raw_stream_window_visible.get(self.RAW_STREAM_UDP_WINDOW, False):
                cv2.destroyWindow(self.RAW_STREAM_UDP_WINDOW)
                self._raw_stream_window_visible[self.RAW_STREAM_UDP_WINDOW] = False
        except Exception:
            pass

        if show_ndi or show_udp:
            try:
                cv2.waitKey(1)
            except Exception:
                pass

    def _close_raw_stream_windows(self):
        """Close raw-stream and debug OpenCV windows if open."""
        for win_map in (self._raw_stream_window_visible, getattr(self, "_debug_window_visible", {})):
            for win_name in list(win_map.keys()):
                try:
                    if win_map.get(win_name, False):
                        cv2.destroyWindow(win_name)
                        win_map[win_name] = False
                except Exception:
                    win_map[win_name] = False

    def _filter_targets_with_anti_smoke(self, targets, target_bboxes, mask, frame_shape, detector):
        """Filter targets using nearest bbox contour checks from anti-smoke detector."""
        if not targets or not target_bboxes or detector is None:
            return targets
        if not detector.is_enabled() or mask is None:
            return targets

        filtered_targets = []
        for target in targets:
            if len(target) < 2:
                continue
            tx, ty = float(target[0]), float(target[1])
            nearest_bbox = min(
                target_bboxes,
                key=lambda item: (float(item[0][0]) - tx) ** 2 + (float(item[0][1]) - ty) ** 2,
            )[1]
            if detector.is_bbox_plausible(nearest_bbox, mask, frame_shape):
                filtered_targets.append(target)
        return filtered_targets

    def track_once(self):
        """
        鍩疯涓€娆″畬鏁寸殑杩借工铏曠悊
        
        閫欐槸杩借工鍣ㄧ殑鏍稿績鏂规硶锛屽煼琛屼互涓嬫椹燂細
        1. 妾㈡煡閫ｆ帴鐙€鎱?        2. 铏曠悊 Button Mask
        3. 鎹曠嵅鐣跺墠瑕栭牷骞€
        4. 鍩疯鐩妾㈡脯
        5. 铏曠悊妾㈡脯绲愭灉涓︿及绠楅牠閮ㄤ綅缃?        6. 绻＝ FOV 鍜岀洰妯欐瑷?        7. 鍩疯鐬勬簴鍜岀Щ鍕曢倧杓?        8. 椤ず妾㈡脯绲愭灉绐楀彛
        """
        if not self.app.capture.is_connected():
            self._last_udp_frame_seq = 0
            self._close_raw_stream_windows()
            return

        # Button Mask 管理
        self._handle_button_mask()
        
        # Mouse Lock 管理器 tick
        try:
            from src.utils.mouse import tick_movement_lock_manager
            tick_movement_lock_manager()
        except Exception:
            pass

        # 读取 BGR 帧 (UDP 模式按 frame_seq 同步去重，避免重复处理旧帧与相位抖动)
        t_loop_start = time.perf_counter()
        capture_mode = getattr(self.app.capture, "mode", None)
        used_event_udp = False
        if capture_mode == "UDP" and hasattr(self.app.capture, "read_udp_frame_with_seq"):
            wait_budget = min(0.012, 1.0 / max(1.0, float(getattr(self, "_target_fps", 144.0))))
            last_seq = getattr(self, "_last_udp_frame_seq", 0)
            raw_bgr_img, udp_seq = self.app.capture.read_udp_frame_with_seq(
                last_seq=last_seq,
                wait_timeout=wait_budget,
                apply_fov=False,
            )
            if raw_bgr_img is not None and udp_seq > 0:
                self._last_udp_frame_seq = udp_seq
                used_event_udp = True
        else:
            raw_bgr_img = self.app.capture.read_frame(apply_fov=False)
        t_grab_end = time.perf_counter()
        grab_ms = (t_grab_end - t_loop_start) * 1000.0
        if raw_bgr_img is None:
            # Keep OpenCV HighGUI event loop responsive while waiting for frames.
            if (getattr(config, "show_opencv_windows", True) and
                getattr(config, "show_opencv_detection", True)):
                try:
                    cv2.waitKey(1)
                except Exception:
                    pass
            return True if capture_mode == "UDP" else False

        # 纰轰繚鍦栧儚鏄€ｇ簩涓斿彲瀵殑鏁哥祫锛屼互閬垮厤 OpenCV 閷
        if not raw_bgr_img.flags['C_CONTIGUOUS']:
            raw_bgr_img = np.ascontiguousarray(raw_bgr_img)

        self._update_raw_stream_windows(raw_bgr_img)

        bgr_img = self.app.capture.apply_mode_fov(raw_bgr_img)
        if bgr_img is None:
            return
        if not bgr_img.flags['C_CONTIGUOUS']:
            bgr_img = np.ascontiguousarray(bgr_img)

        # 骞€瑷堟暩锛堜緵 UI 璁€鍙栵紝涓嶅啀鍙嶈鎵撳嵃锛?
        self._frame_count += 1
        current_time = time.time()
        if current_time - self._last_frame_log_time >= 5.0:
            self._frame_count = 0
            self._last_frame_log_time = current_time
        
        # 椹楄瓑骞€鐨勬湁鏁堟€?
        if bgr_img.size == 0:
            print("[Track] Empty frame received")
            return

        # 鍓靛缓铏涙摤骞€灏嶈薄浠ュ吋瀹硅垔浠ｇ⒓
        h, w = bgr_img.shape[:2]
        if w == 0 or h == 0: 
            print(f"[Track] Invalid frame dimensions: {w}x{h}")
            return
        frame = FrameInfo(w, h)
        draw_overlays = bool(
            getattr(config, "show_opencv_windows", False)
            and getattr(config, "show_opencv_detection", False)
        )

        need_opencv_pump = False
        show_mask_win = bool(
            getattr(config, "show_opencv_windows", False)
            and getattr(config, "show_opencv_mask", False)
        )
        # Dynamic FOV ROI crop (skip only when full-frame MASK debug window is open)
        det_img = bgr_img
        roi_x0 = 0
        roi_y0 = 0
        if not show_mask_win:
            try:
                from src.utils.activation import get_active_aim_fov

                active_fov = float(get_active_aim_fov(is_sec=False, fallback=getattr(config, "fovsize", 48)))
                if bool(getattr(config, "enableaim_sec", False)):
                    sec_fov_val = float(get_active_aim_fov(is_sec=True, fallback=getattr(config, "fovsize_sec", 150)))
                    active_fov = max(active_fov, sec_fov_val)
                if str(getattr(config, "mode", "ABCurves")) == "NCAF":
                    active_fov = max(active_fov, float(getattr(config, "ncaf_snap_radius", 150.0)))
                half_roi_x = int(math.ceil(active_fov + max(48.0, active_fov * 0.45)))
                half_roi_y = max(half_roi_x, 115)
                if 2 * half_roi_x < w - 16 or 2 * half_roi_y < h - 16:
                    cx0, cy0 = w // 2, h // 2
                    roi_x0 = max(0, cx0 - half_roi_x)
                    roi_y0 = max(0, cy0 - half_roi_y)
                    rx1 = min(w, cx0 + half_roi_x)
                    ry1 = min(h, cy0 + half_roi_y)
                    if (rx1 - roi_x0) >= 32 and (ry1 - roi_y0) >= 32:
                        det_img = bgr_img[roi_y0:ry1, roi_x0:rx1]
            except Exception:
                det_img = bgr_img
                roi_x0 = 0
                roi_y0 = 0

        try:
            t_det_start = time.perf_counter()
            detection_results, mask = perform_detection(
                self.model,
                det_img,
                roi_offset=(roi_x0, roi_y0),
                full_frame_size=(w, h),
            )
            detect_ms = (time.perf_counter() - t_det_start) * 1000.0
            # 显示 MASK 视窗（如果启用）
            if show_mask_win and mask is not None:
                cv2.imshow("MASK", mask)
                self._debug_window_visible["MASK"] = True
                need_opencv_pump = True
            elif self._debug_window_visible.get("MASK", False):
                try:
                    cv2.destroyWindow("MASK")
                except Exception:
                    pass
                self._debug_window_visible["MASK"] = False
        except Exception as e:
            print("[perform_detection error]", e)
            detect_ms = 0.0
            detection_results = []
            mask = None
            if (getattr(config, "show_opencv_windows", True) and 
                getattr(config, "show_opencv_detection", True)):
                try:
                    cv2.imshow("Detection", bgr_img)
                    need_opencv_pump = True
                except Exception:
                    pass

        # Keep bgr_img 100% clean and read-only for Detection and async Hybrid AI worker;
        # draw debug overlays onto a separate buffer only when the Detection window is enabled.
        overlay_img = bgr_img.copy() if draw_overlays else None

        targets = []
        target_bboxes = []
        if detection_results:
            aim_type = getattr(config, "aim_type", "head")
            frame_area = max(1, int(frame.xres) * int(frame.yres))
            dynamic_min_area = int(
                getattr(
                    config,
                    "min_detection_bbox_area",
                    max(120, int(frame_area * 0.0015)),
                )
            )
            fcx, fcy = frame.xres * 0.5, frame.yres * 0.5
            locked_main = getattr(self, "_active_locked_target_main", None)

            def _det_priority_key(d):
                bx, by, bw_d, bh_d = d["bbox"]
                dcx = float(bx) + 0.5 * float(bw_d)
                dcy = float(by) + 0.15 * float(bh_d)
                if locked_main is not None and len(locked_main) >= 2:
                    lock_d = math.hypot(dcx - float(locked_main[0]), dcy - float(locked_main[1]))
                    if lock_d <= max(28.0, float(max(bw_d, bh_d)) * 0.85):
                        return (-1, lock_d)
                return (0, math.hypot(dcx - fcx, dcy - fcy))

            ordered_detections = sorted(detection_results, key=_det_priority_key)
            act_mode = str(getattr(config, "aimbot_activation_type", "hold_enable") or "").strip().lower()
            ai_armed = bool(getattr(config, "enableaim", False)) and (aim_type != "body") and (
                get_aimbot_toggle_state() if act_mode == "toggle" else True
            )
            primary_ai_dispatched = False
            for det in ordered_detections:
                try:
                    x, y, w, h = det['bbox']
                    conf = det.get('confidence', 1.0)
                    if int(w) <= 0 or int(h) <= 0:
                        continue
                    box_area = int(w) * int(h)
                    near_fovea = math.hypot((float(x) + 0.5 * float(w)) - fcx, (float(y) + 0.5 * float(h)) - fcy) <= 44.0
                    eff_min_area = min(dynamic_min_area, 35) if near_fovea else dynamic_min_area
                    if box_area < eff_min_area:
                        continue
                    x1, y1 = int(x), int(y)
                    x2, y2 = int(x + w), int(y + h)
                    if overlay_img is not None:
                        self._draw_body(overlay_img, x1, y1, x2, y2, conf)
                    
                    body_cx = (x1 + x2) / 2.0
                    body_cy = (y1 + y2) / 2.0
                    body_y_min = y1
                    body_y_max = y2
                    if aim_type == "body":
                        head_positions = []
                    else:
                        head_positions = self._estimate_head_positions(
                            x1,
                            y1,
                            x2,
                            y2,
                            bgr_img,
                            mask,
                            roi_offset=(roi_x0, roi_y0),
                            allow_ai_dispatch=(ai_armed and not primary_ai_dispatched),
                            overlay_img=overlay_img,
                        )
                        if ai_armed and head_positions:
                            primary_ai_dispatched = True
                    
                    if aim_type == "body":
                        # Body 妯″紡锛氫娇鐢?body 涓績榛?
                        d = math.hypot(body_cx - frame.xres / 2.0, body_cy - frame.yres / 2.0)
                        target_tuple = (body_cx, body_cy, d, None, None)
                        targets.append(target_tuple)  # 鏈€寰屽叐鍊嬪弮鏁哥偤 head_y_min, body_y_max锛坆ody 妯″紡涓嶉渶瑕侊級
                        target_bboxes.append(((body_cx, body_cy), (x1, y1, int(w), int(h))))
                    else:
                        # Head 鎴?Nearest 妯″紡锛氫娇鐢?head 浣嶇疆
                        for head_cx, head_cy, bbox in head_positions:
                            if overlay_img is not None:
                                self._draw_head_bbox(overlay_img, head_cx, head_cy)
                            d = math.hypot(head_cx - frame.xres / 2.0, head_cy - frame.yres / 2.0)
                            
                            # 瑷堢畻 head 鐨?Y 绡勫湇锛堢敤鏂?nearest 妯″紡锛?
                            # head_y_min 鏄?head 鐨勬渶楂?Y 鍊硷紙鏈€灏忕殑 y锛屽湪鍦栧儚搴ф绯讳腑锛?
                            # 浣跨敤 head_cy 娓涘幓涓€鍊嬩及绠楃殑 head 鍗婇珮锛堢磩 15 鍍忕礌锛?
                            estimated_head_height = max(8, int(round(int(h) * 0.35)))
                            head_y_min = head_cy - estimated_head_height // 2  # head 最高 Y 值
                            if aim_type == "nearest":
                                # Nearest 妯″紡锛氫繚瀛?Y 绡勫湇淇℃伅
                                target_tuple = (head_cx, head_cy, d, head_y_min, body_y_max)
                            else:  # head 妯″紡
                                target_tuple = (head_cx, head_cy, d, None, None)
                            targets.append(target_tuple)
                            target_bboxes.append(((head_cx, head_cy), (x1, y1, int(w), int(h))))
                except Exception as e:
                    print("Erreur dans _estimate_head_positions:", e)

        targets_all = targets
        use_temporal_smoothing = bool(getattr(config, "enable_target_temporal_smoothing", False))
        if targets_all and use_temporal_smoothing:
            targets_all = self._target_smoother.stabilize(targets_all, frame.xres / 2.0, frame.yres / 2.0)
            self.last_target = self._target_smoother.last_target
            self.stable_candidate = self._target_smoother.stable_candidate
            self.stable_count = self._target_smoother.stable_count

        targets_main = targets_all
        if targets_all and target_bboxes and getattr(config, "anti_smoke_enabled", False):
            targets_main = self._filter_targets_with_anti_smoke(
                targets_all, target_bboxes, mask, bgr_img.shape, self.anti_smoke_detector
            )

        # FOVs once per frame (only when OpenCV Detection window is enabled)
        if overlay_img is not None:
            try:
                self._draw_fovs(overlay_img, frame)
            except Exception:
                pass

        # Compute per-target distance scale from bbox height (1.0 at <=25m / h>=64px, gentle 0.72..1.0 curve at 50m+ so aim stays on head, never drops to chest)
        self._target_offset_scales = {}
        if getattr(config, "aim_offset_distance_scaling", True) and target_bboxes:
            ref_h = max(16.0, float(getattr(config, "aim_offset_ref_height", 64.0)))
            for (tx, ty), bbox in target_bboxes:
                bh = float(bbox[3]) if len(bbox) >= 4 else ref_h
                ratio = min(1.0, max(0.0, bh / ref_h))
                scale = 0.72 + 0.28 * ratio
                self._target_offset_scales[(round(float(tx), 1), round(float(ty), 1))] = scale
            if use_temporal_smoothing and targets_all:
                for tgt in targets_all:
                    sx, sy = float(tgt[0]), float(tgt[1])
                    nearest_item = min(
                        target_bboxes,
                        key=lambda item: (float(item[0][0]) - sx) ** 2 + (float(item[0][1]) - sy) ** 2,
                    )
                    bh = float(nearest_item[1][3]) if len(nearest_item[1]) >= 4 else ref_h
                    ratio = min(1.0, max(0.0, bh / ref_h))
                    self._target_offset_scales[(round(sx, 1), round(sy, 1))] = 0.72 + 0.28 * ratio

        t_aim_start = time.perf_counter()
        try:
            self._aim_and_move(
                targets_main,
                frame,
                bgr_img,
                targets_sec=None,
            )
        except Exception as e:
            print("[Aim error]", e)
        t_aim_end = time.perf_counter()
        aim_ms = (t_aim_end - t_aim_start) * 1000.0
        total_ms = (t_aim_end - t_loop_start) * 1000.0

        # Record 144Hz pipeline telemetry & update dynamic capture lag estimator
        try:
            q_depth = int(self.move_queue.qsize())
            eff_grab_ms = grab_ms
            decode_ms = 0.0
            cap_stats_fn = getattr(self.app.capture, "get_performance_stats", None)
            if callable(cap_stats_fn):
                st = cap_stats_fn() or {}
                decode_ms = float(st.get("decode_time_ms", 0.0) or 0.0)
                if used_event_udp:
                    # Exclude idle network frame-wait time from capture latency estimation
                    eff_grab_ms = min(grab_ms, max(0.05, float(st.get("processing_delay_ms", 0.15) or 0.15)))
            elif used_event_udp:
                eff_grab_ms = min(grab_ms, 0.15)
            self.profiler.record(eff_grab_ms, detect_ms, aim_ms, (t_aim_end - t_grab_end) * 1000.0 + eff_grab_ms, queue_depth=q_depth)
            self.lag_estimator.update(decode_ms=decode_ms, grab_ms=eff_grab_ms, detect_ms=detect_ms)

            # Optional ~2Hz Lighting-Drift Guard (custom HSV mode only; updates live model without mutating config.json)
            if (
                getattr(config, "hsv_lighting_guard_enabled", False)
                and getattr(config, "color", "custom") == "custom"
                and isinstance(self.model, tuple)
                and len(self.model) >= 2
            ):
                self._lighting_guard_tick = (getattr(self, "_lighting_guard_tick", 0) + 1) % 72
                if self._lighting_guard_tick == 0:
                    from src.utils.hsv_calibrator import compute_lighting_v_floor
                    base_v = int(getattr(config, "custom_hsv_min_v", 90))
                    new_v = compute_lighting_v_floor(bgr_img, base_v)
                    lo_arr = self.model[0].copy()
                    hi_arr = self.model[1].copy()
                    if int(lo_arr[2]) != int(new_v):
                        lo_arr[2] = int(new_v)
                        self.model = (lo_arr, hi_arr)
        except Exception:
            pass

        # 显示 Detection 视窗（根据设置）
        if (getattr(config, "show_opencv_windows", True) and 
            getattr(config, "show_opencv_detection", True)):
            try:
                src_disp = overlay_img if overlay_img is not None else bgr_img.copy()
                display_img = self._draw_enhanced_detection(src_disp, targets_all, frame)
                if roi_x0 > 0 or roi_y0 > 0:
                    roi_h, roi_w = det_img.shape[:2]
                    cv2.rectangle(
                        display_img,
                        (roi_x0, roi_y0),
                        (roi_x0 + roi_w - 1, roi_y0 + roi_h - 1),
                        (255, 220, 0),
                        1,
                    )
                    cv2.putText(
                        display_img,
                        f"ROI {roi_w}x{roi_h}",
                        (roi_x0 + 4, max(12, roi_y0 + 12)),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.38,
                        (255, 220, 0),
                        1,
                        cv2.LINE_AA,
                    )
                cv2.imshow("Detection", display_img)
                self._debug_window_visible["Detection"] = True
                need_opencv_pump = True
            except Exception as e:
                print(f"[OpenCV display error] {e}")
        elif self._debug_window_visible.get("Detection", False):
            try:
                cv2.destroyWindow("Detection")
            except Exception:
                pass
            self._debug_window_visible["Detection"] = False

        # Consolidate OpenCV HighGUI event pump to at most once per frame
        if need_opencv_pump:
            try:
                cv2.waitKey(1)
            except Exception:
                pass
        return used_event_udp
    
    def _draw_enhanced_detection(self, img, targets, frame):
        """
        绻＝澧炲挤鐨勬娓瑕哄寲
        
        Args:
            img: BGR 鍦栧儚
            targets: 鐩鍒楄〃 [(cx, cy, distance), ...]
            frame: 骞€淇℃伅灏嶈薄
            
        Returns:
            绻＝寰岀殑鍦栧儚
        """
        center_x = int(frame.xres / 2)
        center_y = int(frame.yres / 2)
        
        # 1. 绻＝鍗佸瓧婧栨槦锛堜腑蹇冿級- 鏍规摎瑷疆
        if getattr(config, "show_crosshair", True):
            crosshair_size = 20
            crosshair_color = (0, 255, 0)  # 缍犺壊
            cv2.line(img, (center_x - crosshair_size, center_y), 
                    (center_x + crosshair_size, center_y), crosshair_color, 2)
            cv2.line(img, (center_x, center_y - crosshair_size), 
                    (center_x, center_y + crosshair_size), crosshair_color, 2)
            cv2.circle(img, (center_x, center_y), 3, crosshair_color, -1)
        
        # 2. 绻＝ FOV 鍦撳湀
        if getattr(config, "enableaim", False):
            mode_main = getattr(config, "mode", "ABCurves")
            # NCAF 鏅備笉绻＝鍘熸湰鐨?FOV 鍦?
            if mode_main != "NCAF":
                # Main Aimbot FOV
                main_fov = int(get_active_aim_fov(is_sec=False, fallback=self.fovsize))
                cv2.circle(img, (center_x, center_y), main_fov, (255, 255, 255), 2)
                if mode_main == "Normal":
                    smooth_fov = int(getattr(config, "normalsmoothfov", self.normalsmoothfov))
                    cv2.circle(img, (center_x, center_y), smooth_fov, (0, 255, 255), 1)
                if getattr(config, "deadzone_fov_enabled", False):
                    dz_r = int(round(float(getattr(config, "deadzone_fovsize", self.deadzone_fovsize))))
                    if dz_r > 0:
                        cv2.circle(img, (center_x, center_y), dz_r, (255, 0, 255), 2, cv2.LINE_AA)
            
            # NCAF Radius 鍦?(Main Aimbot)
            if mode_main == "NCAF":
                snap_r = int(getattr(config, "ncaf_snap_radius", 150))
                near_r = int(getattr(config, "ncaf_near_radius", 50))
                # Snap Radius (outer) 鈥?铏涚窔棰ㄦ牸
                self._draw_dashed_circle(img, center_x, center_y, snap_r, (180, 180, 180), 1, dash_len=12)
                # Near Radius (inner) 鈥?娣鸿棈鑹?
                cv2.circle(img, (center_x, center_y), near_r, (255, 200, 100), 1)
            
            # Sec Aimbot FOV (濡傛灉鍟熺敤)
            if getattr(config, "enableaim_sec", False):
                mode_sec = getattr(config, "mode_sec", "ABCurves")
                if mode_sec != "NCAF":
                    sec_fov = int(get_active_aim_fov(is_sec=True, fallback=self.fovsize_sec))
                    # 鑸囦富鐬勬簴涓嶅悓鑹诧紝鎺＄敤闈掕壊
                    cv2.circle(img, (center_x, center_y), sec_fov, (255, 255, 0), 2)
                
                # NCAF Radius 鍦?(Sec Aimbot)
                if mode_sec == "NCAF":
                    snap_r_sec = int(getattr(config, "ncaf_snap_radius_sec", 150))
                    near_r_sec = int(getattr(config, "ncaf_near_radius_sec", 50))
                    self._draw_dashed_circle(img, center_x, center_y, snap_r_sec, (200, 100, 200), 1, dash_len=12)
                    cv2.circle(img, (center_x, center_y), near_r_sec, (200, 150, 255), 1)
        
        # Triggerbot FOV
        if getattr(config, "enabletb", False):
            tb_fov = int(get_active_trigger_fov(fallback=self.tbfovsize))
            cv2.circle(img, (center_x, center_y), tb_fov, (0, 165, 255), 2)
        
        # 3. 绻＝鐩淇℃伅
        if targets:
            locked_t = getattr(self, "_active_locked_target_main", None)
            if locked_t is not None:
                best_target = min(
                    targets,
                    key=lambda t: math.hypot(float(t[0]) - float(locked_t[0]), float(t[1]) - float(locked_t[1])),
                )
            else:
                best_target = min(targets, key=lambda t: t[2])
            
            for i, target in enumerate(targets):
                # targets 绲愭: (cx, cy, distance, head_y_min, body_y_max)
                if len(target) >= 5:
                    tx, ty, dist, _, _ = target
                else:
                    # 鍏煎鑸婃牸寮?
                    tx, ty, dist = target[:3]
                
                is_best = target == best_target
                
                # 鐩榛為鑹诧紙鏈€浣崇洰妯欑敤涓嶅悓椤忚壊锛?
                if is_best:
                    target_color = (0, 0, 255)  # 绱呰壊
                    circle_radius = 8
                    thickness = -1  # 瀵﹀績
                else:
                    target_color = (255, 0, 0)  # 钘嶈壊
                    circle_radius = 5
                    thickness = 2
                
                # 绻＝鐩榛?
                cv2.circle(img, (int(tx), int(ty)), circle_radius, target_color, thickness)
                
                # 绻＝寰炰腑蹇冨埌鐩鐨勯€ｇ窔锛堝儏鏈€浣崇洰妯欙級
                if is_best:
                    cv2.line(img, (center_x, center_y), (int(tx), int(ty)), 
                            (0, 255, 0), 1, cv2.LINE_AA)
                
                # 绻＝璺濋洟鏂囧瓧 - 鏍规摎瑷疆
                if getattr(config, "show_distance_text", True):
                    dist_text = f"{int(dist)}px"
                    cv2.putText(img, dist_text, (int(tx) + 10, int(ty) - 10),
                               cv2.FONT_HERSHEY_SIMPLEX, 0.5, target_color, 1, cv2.LINE_AA)
        
        # 4. 绻＝鐙€鎱嬩俊鎭紙宸︿笂瑙掞級- 鏍规摎瑷疆
        y_offset = 30
        line_height = 25
        
        # 妯″紡淇℃伅
        if getattr(config, "show_mode_text", True):
            mode = getattr(config, "mode", "ABCurves")
            cv2.putText(img, f"Mode: {mode}", (10, y_offset),
                       cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2, cv2.LINE_AA)
            y_offset += line_height
        
        # Aimbot 鐙€鎱?
        if getattr(config, "show_aimbot_status", True):
            if getattr(config, "enableaim", False):
                main_status = "ON" if getattr(config, "enableaim", False) else "OFF"
                status_color = (0, 255, 0) if main_status == "ON" else (0, 0, 255)
                cv2.putText(img, f"Main Aim: {main_status}", (10, y_offset),
                           cv2.FONT_HERSHEY_SIMPLEX, 0.6, status_color, 2, cv2.LINE_AA)
                y_offset += line_height

                if str(getattr(config, "aimbot_activation_type", "hold_enable")).strip().lower() == "toggle":
                    toggle_on = get_aimbot_toggle_state()
                    toggle_color = (0, 255, 0) if toggle_on else (0, 0, 255)
                    cv2.putText(img, f"Toggle: {'ON' if toggle_on else 'OFF'}", (10, y_offset),
                               cv2.FONT_HERSHEY_SIMPLEX, 0.6, toggle_color, 2, cv2.LINE_AA)
                    y_offset += line_height
            
            if getattr(config, "enableaim_sec", False):
                sec_status = "ON" if getattr(config, "enableaim_sec", False) else "OFF"
                status_color = (255, 0, 255) if sec_status == "ON" else (128, 128, 128)
                cv2.putText(img, f"Sec Aim: {sec_status}", (10, y_offset),
                           cv2.FONT_HERSHEY_SIMPLEX, 0.6, status_color, 2, cv2.LINE_AA)
                y_offset += line_height
        
        # Triggerbot 鐙€鎱?
        if getattr(config, "show_triggerbot_status", True) and getattr(config, "enabletb", False):
            tb_status = "ON" if getattr(config, "enabletb", False) else "OFF"
            status_color = (0, 165, 255) if tb_status == "ON" else (128, 128, 128)
            cv2.putText(img, f"Trigger: {tb_status}", (10, y_offset),
                       cv2.FONT_HERSHEY_SIMPLEX, 0.6, status_color, 2, cv2.LINE_AA)
            y_offset += line_height
        
        # 鐩鏁搁噺
        if getattr(config, "show_target_count", True):
            cv2.putText(img, f"Targets: {len(targets)}", (10, y_offset),
                       cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2, cv2.LINE_AA)
        
        return img

    @staticmethod
    def _draw_dashed_circle(img, cx, cy, radius, color, thickness=1, dash_len=10):
        """
        绻＝铏涚窔鍦撳湀

        Args:
            img: BGR 鍦栧儚
            cx, cy: 鍦撳績
            radius: 鍗婂緫 (px)
            color: BGR 椤忚壊
            thickness: 绶氱矖
            dash_len: 姣忔寮х殑瑙掑害 (搴?
        """
        import numpy as np
        if radius <= 0:
            return
        for angle_start in range(0, 360, dash_len * 2):
            angle_end = min(angle_start + dash_len, 360)
            cv2.ellipse(img, (cx, cy), (radius, radius), 0,
                        angle_start, angle_end, color, thickness, cv2.LINE_AA)

    def _draw_head_bbox(self, img, headx, heady):
        """
        绻＝闋儴浣嶇疆妯欒锛堝劒鍖栫増鏈級
        
        鍦ㄥ湒鍍忎笂绻＝涓€鍊嬪付澶栧湀鐨勯牠閮ㄦ瑷橈紝鏇村鏄撹瓨鍒ャ€?        
        Args:
            img: BGR 鍦栧儚闄ｅ垪
            headx: 闋儴 X 搴ф
            heady: 闋儴 Y 搴ф
        """
        # 澶栧湀锛堢櫧鑹诧級
        cv2.circle(img, (int(headx), int(heady)), 6, (255, 255, 255), 2)
        # 鍏у湀锛堢磪鑹诧級
        cv2.circle(img, (int(headx), int(heady)), 3, (0, 0, 255), -1)

    def _estimate_head_positions(
        self,
        x1,
        y1,
        x2,
        y2,
        img,
        mask=None,
        roi_offset=(0, 0),
        allow_ai_dispatch: bool = True,
        overlay_img=None,
    ):
        """
        Unified head position estimator synchronized across HSV mask, Hybrid ONNX AI, and Main Aim.
        Invariant: Geometric estimation ALWAYS remains inside [y1, y2] (never guesses into empty
        space above y1); only verified RGB Hybrid AI detections may refine to exact head coordinates.
        """
        if not img.flags['C_CONTIGUOUS']:
            img = np.ascontiguousarray(img)

        offset_y = float(getattr(config, "offsetY", 0))
        offset_x = float(getattr(config, "offsetX", 0))

        width = max(1, int(x2) - int(x1))
        height = max(1, int(y2) - int(y1))
        aspect = float(width) / float(height)

        top_crop_factor = 0.10
        side_crop_factor = 0.10
        effective_height = float(height) * (1.0 - top_crop_factor)
        effective_x1 = float(x1) + float(width) * side_crop_factor
        effective_x2 = float(x2) - float(width) * side_crop_factor
        effective_width = max(1.0, effective_x2 - effective_x1)
        center_x = (effective_x1 + effective_x2) / 2.0

        base_head_ratio = float(getattr(config, "head_estimate_ratio", 0.14))
        # Continuous vertical ratio inside [y1, y2] (eliminating hard jumps across height=20..36):
        if height <= 20 and width <= 20 and 0.72 <= aspect <= 1.02:
            eff_ratio = max(base_head_ratio, 0.24)  # Narrow square head-only peek behind cover
        elif height >= 36:
            eff_ratio = min(base_head_ratio, 0.095)  # Full/upper-body silhouette
        elif height <= 20:
            eff_ratio = min(base_head_ratio, 0.105)
        else:
            t_h = (float(height) - 20.0) / 16.0
            eff_ratio = min(base_head_ratio, 0.105 - 0.010 * t_h)

        geom_hx = center_x
        geom_hy = max(float(y1) + 1.0, float(y1) + float(height) * eff_ratio)

        # Refine geometric X strictly from the narrow top 12% head crown in the HSV mask
        # (above the shoulders, so sideways arms/rifles never pull X off-head).
        if mask is not None:
            rox, roy = int(roi_offset[0]), int(roi_offset[1])
            mx1 = max(0, min(int(x1) - rox, mask.shape[1] - 1))
            my1 = max(0, min(int(y1) - roy, mask.shape[0] - 1))
            mx2 = max(mx1 + 1, min(int(x2) - rox, mask.shape[1]))
            my2 = max(my1 + 1, min(int(y2) - roy, mask.shape[0]))
            bh_m = max(1, my2 - my1)

            min_refine_px = int(getattr(config, "head_refine_min_pixels", 20))
            crown_h = max(3, int(round(bh_m * 0.12)))
            crown_mask = mask[my1:min(my2, my1 + crown_h), mx1:mx2]
            cxs = np.where(crown_mask > 0)[1] if crown_mask.size > 0 else np.empty(0, dtype=np.intp)
            min_crown_px = max(4, min(12, min_refine_px // 2))
            if len(cxs) >= min_crown_px:
                geom_hx = float(rox + mx1) + 0.5 * float(int(cxs.min()) + int(cxs.max()))
            else:
                upper_h = max(5, int(round(bh_m * 0.24)))
                upper_mask = mask[my1:min(my2, my1 + upper_h), mx1:mx2]
                if upper_mask.size > 0:
                    _, uxs = np.where(upper_mask > 0)
                    if len(uxs) >= min_refine_px:
                        geom_hx = float(rox + mx1) + 0.5 * float(int(uxs.min()) + int(uxs.max()))

        final_hx = geom_hx
        final_hy = geom_hy

        if allow_ai_dispatch and bool(getattr(config, "hybrid_ai_enabled", False)):
            sync_ai = bool(getattr(config, "hybrid_ai_sync_mode", False))
            smoke_veto_on = bool(getattr(config, "hybrid_ai_smoke_veto_enabled", True))
            default_min_bh = 24 if smoke_veto_on else 44
            min_ai_bh = int(getattr(config, "hybrid_ai_min_bbox_h", default_min_bh))
            img_h, img_w = img.shape[:2]
            active_fov = float(get_active_aim_fov(is_sec=False, fallback=getattr(config, "fovsize", 48)))
            dist_center = math.hypot(center_x - img_w * 0.5, float(y1) - img_h * 0.5)
            if sync_ai or (height >= min_ai_bh and dist_center <= max(96.0, active_fov + 64.0)):
                refiner = getattr(self, "hybrid_head_refiner", None)
                if refiner is None:
                    refiner = HybridHeadRefiner(start_worker=not sync_ai)
                    self.hybrid_head_refiner = refiner
                model_path = str(getattr(config, "hybrid_ai_model_path", "models/v11_192_Valorant_180.onnx"))
                raw_conf_thr = float(getattr(config, "hybrid_ai_conf_threshold", 0.42))
                conf_thr = raw_conf_thr if sync_ai else max(0.42, raw_conf_thr)
                ai_hx, ai_hy, used_ai = refiner.refine_head(
                    x1,
                    y1,
                    x2,
                    y2,
                    img,
                    geom_hx,
                    geom_hy,
                    model_path=model_path,
                    conf_threshold=conf_thr,
                    sync=sync_ai,
                )
                if used_ai:
                    final_hx = ai_hx
                    final_hy = ai_hy
                elif smoke_veto_on and refiner.is_bbox_vetoed(x1, y1, x2, y2, min_veto_h=min_ai_bh):
                    # Confirmed non-enemy purple smoke/orb/clutter -> veto out of targets_main
                    return []

        # Apply user offset exactly once (no double-offset discrepancy between Geom and Hybrid AI)
        headx_base = final_hx + effective_width * (offset_x / 100.0)
        heady_base = final_hy + effective_height * (offset_y / 100.0)

        pixel_marginx = max(12, int(width * 0.20))
        pixel_marginy = max(8, int(height * 0.10))
        x1_roi = int(max(headx_base - pixel_marginx, 0))
        y1_roi = int(max(heady_base - pixel_marginy, 0))
        x2_roi = int(min(headx_base + pixel_marginx, img.shape[1]))
        y2_roi = int(min(heady_base + pixel_marginy, img.shape[0]))

        if x2_roi <= x1_roi or y2_roi <= y1_roi:
            return [(float(headx_base), float(heady_base), (x1_roi, y1_roi, x2_roi, y2_roi))]

        if overlay_img is not None:
            cv2.rectangle(overlay_img, (x1_roi, y1_roi), (x2_roi, y2_roi), (0, 255, 255), 1)

        return [(float(headx_base), float(heady_base), (x1_roi, y1_roi, x2_roi, y2_roi))]

    def _draw_body(self, img, x1, y1, x2, y2, conf):
        """
        绻＝韬珨妾㈡脯妗嗭紙鍎寲鐗堟湰锛?        
        鍦ㄥ湒鍍忎笂绻＝韬珨妾㈡脯妗嗗拰缃俊搴︽绫わ紝浣跨敤鏇村ソ鐨勮瑕烘晥鏋溿€?        
        Args:
            img: BGR 鍦栧儚闄ｅ垪
            x1, y1: 妾㈡脯妗嗗乏涓婅搴ф
            x2, y2: 妾㈡脯妗嗗彸涓嬭搴ф
            conf: 妾㈡脯缃俊搴?        """
        # 绻＝鐭╁舰妗嗭紙钘嶈壊锛岃純绮楋級
        cv2.rectangle(img, (int(x1), int(y1)), (int(x2), int(y2)), (255, 0, 0), 2)
        
        # 绻＝瑙掓锛堜娇鍏舵洿鏄庨’锛?
        corner_len = 20
        thickness = 3
        # 宸︿笂瑙?
        cv2.line(img, (int(x1), int(y1)), (int(x1 + corner_len), int(y1)), (0, 255, 0), thickness)
        cv2.line(img, (int(x1), int(y1)), (int(x1), int(y1 + corner_len)), (0, 255, 0), thickness)
        # 鍙充笂瑙?
        cv2.line(img, (int(x2), int(y1)), (int(x2 - corner_len), int(y1)), (0, 255, 0), thickness)
        cv2.line(img, (int(x2), int(y1)), (int(x2), int(y1 + corner_len)), (0, 255, 0), thickness)
        # 宸︿笅瑙?
        cv2.line(img, (int(x1), int(y2)), (int(x1 + corner_len), int(y2)), (0, 255, 0), thickness)
        cv2.line(img, (int(x1), int(y2)), (int(x1), int(y2 - corner_len)), (0, 255, 0), thickness)
        # 鍙充笅瑙?
        cv2.line(img, (int(x2), int(y2)), (int(x2 - corner_len), int(y2)), (0, 255, 0), thickness)
        cv2.line(img, (int(x2), int(y2)), (int(x2), int(y2 - corner_len)), (0, 255, 0), thickness)
        
        # 绻＝妯欑堡鑳屾櫙锛堝崐閫忔槑榛戣壊鐭╁舰锛?
        label_text = f"Body {conf:.2f}"
        font = cv2.FONT_HERSHEY_SIMPLEX
        font_scale = 0.6
        font_thickness = 2
        (text_width, text_height), baseline = cv2.getTextSize(label_text, font, font_scale, font_thickness)
        
        # 妯欑堡浣嶇疆
        label_x1 = int(x1)
        label_y1 = int(y1) - text_height - 10
        label_x2 = int(x1) + text_width + 10
        label_y2 = int(y1)
        
        # 绻＝鑳屾櫙鐭╁舰
        cv2.rectangle(img, (label_x1, label_y1), (label_x2, label_y2), (0, 0, 0), -1)
        
        # 绻＝鏂囧瓧
        cv2.putText(img, label_text, (int(x1) + 5, int(y1) - 5), 
                   font, font_scale, (255, 255, 255), font_thickness, cv2.LINE_AA)

    def _aim_and_move(
        self,
        targets_main,
        frame,
        img,
        targets_sec=None,
        targets_trigger=None,
        trigger_img=None,
    ):
        """
        铏曠悊鐬勬簴鍜岀Щ鍕曢倧杓?        
        绲变竴瑾垮害鍣細Main Aimbot 鍜?Sec Aimbot 鍚勮嚜浣跨敤鐛ㄧ珛鐨?Operation Mode銆?        鏀寔 Normal銆丼ilent銆丯CAF銆乄indMouse 鍥涚ó妯″紡銆?        
        Args:
            targets_main: Main Aimbot target list
            frame: 瑕栭牷骞€鐗╀欢
            img: BGR 鍦栧儚闄ｅ垪
            targets_sec: Secondary Aimbot target list
            targets_trigger: Triggerbot target list
            trigger_img: Source frame for Triggerbot detection (without overlay drawings)
        """
        try:
            process_normal_mode(
                targets_main,
                frame,
                img,
                self,
                targets_sec=targets_sec,
                targets_trigger=targets_trigger,
                trigger_img=trigger_img,
            )
        except Exception as e:
            print("[Aim dispatch error]", e)


def _open_web_ui_browser_async(url: str, delay_sec: float = 0.25) -> threading.Thread:
    """Open the local Web UI URL in PC2's default browser without blocking startup."""
    def _worker() -> None:
        try:
            if delay_sec > 0:
                time.sleep(delay_sec)
            import webbrowser

            webbrowser.open(url, new=2)
        except Exception as exc:
            print(f"[Headless] Auto-open browser skipped: {exc}")

    t = threading.Thread(target=_worker, name="CVMWebBrowserOpen", daemon=True)
    t.start()
    return t


def _run_headless_web_mode(host: str = "0.0.0.0", port: int = 8080, open_browser: bool = True) -> None:
    """Run CVM-Ultimate headless with zero Tkinter/CustomTkinter overhead + local Web UI."""
    from src.web_server import WebUIServer, _reconnect_capture, _reconnect_mouse
    from src.utils.mouse import disconnect_all, unlock_all_locks

    close_splash_screen()
    config.load_from_file()

    capture_service = CaptureService()

    class _HeadlessApp:
        def __init__(self, capture):
            self.capture = capture

    headless_app = _HeadlessApp(capture_service)
    target_fps = getattr(config, "target_fps", 144)
    tracker = AimTracker(app=headless_app, target_fps=target_fps)

    cap_ok, cap_msg = _reconnect_capture(capture_service)
    hw_ok, hw_msg = _reconnect_mouse()
    print(f"[Headless] Capture: {cap_msg} (ok={cap_ok})")
    print(f"[Headless] Hardware: {hw_msg} (ok={hw_ok})")

    web_server = WebUIServer(
        tracker=tracker,
        capture_service=capture_service,
        host=host,
        port=port,
    )
    try:
        local_url, lan_url = web_server.start(background=True)
        print("========================================================")
        print("  CVM-Ultimate HEADLESS WEB UI READY (0% Tkinter GIL)")
        print(f"  Local URL : {local_url}")
        print(f"  LAN URL   : {lan_url}")
        print("  Press Ctrl+C to stop cleanly.")
        print("========================================================")

        if open_browser:
            print(f"[Headless] Opening browser at {local_url} ...")
            _open_web_ui_browser_async(local_url)

        while True:
            time.sleep(0.5)
    except KeyboardInterrupt:
        print("\n[Headless] Shutting down cleanly...")
    finally:
        try:
            web_server.stop()
        except Exception:
            pass
        try:
            tracker.stop()
        except Exception:
            pass
        try:
            unlock_all_locks()
        except Exception:
            pass
        try:
            disconnect_all()
        except Exception:
            pass
        try:
            capture_service.cleanup()
        except Exception:
            pass
        print("[Headless] Shutdown complete.")


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description="CVM-Ultimate Launcher")
    parser.add_argument("--web", action="store_true", help="Run headless with local Web UI (0% Tkinter overhead)")
    parser.add_argument("--host", default="0.0.0.0", help="Web UI bind host (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=8080, help="Web UI bind port (default: 8080)")
    parser.add_argument("--no-browser", action="store_true", help="Do not auto-open browser in --web mode")
    cli_args, _unknown = parser.parse_known_args()

    if cli_args.web:
        _run_headless_web_mode(
            host=cli_args.host,
            port=cli_args.port,
            open_browser=not cli_args.no_browser,
        )
        sys.exit(0)

    try:
        update_splash_text("STAGE:95:Starting interface...")
        import customtkinter as ctk
        from src.ui import ViewerApp
        
        # 鍒濆鍖栨崟鐛叉湇鍕?
        capture_service = CaptureService()
        
        # 鍓靛缓涓€鍊嬭嚚鏅傛噳鐢ㄥ渚嬬敤鏂?AimTracker
        class TempApp:
            """鑷ㄦ檪鎳夌敤椤?"""
            def __init__(self, capture):
                self.capture = capture
        
        temp_app = TempApp(capture_service)
        
        # Load persisted config.json BEFORE AimTracker initializes HSV model, target FPS, and prewarm
        config.load_from_file()

        # 鍓靛缓 AimTracker (use config value if available)
        target_fps = getattr(config, "target_fps", 144)
        tracker = AimTracker(app=temp_app, target_fps=target_fps)
        
        # 瑷疆澶栬
        ctk.set_appearance_mode("Dark")
        try:
            ctk.set_default_color_theme(str(get_bundle_dir() / "themes" / "metal.json"))
        except Exception:
            pass
        
        # 鍓靛缓 UI 鎳夌敤
        app = ViewerApp(tracker=tracker, capture_service=capture_service)
        
        # 鏇存柊 tracker 鐨?app 寮曠敤
        tracker.app = app
        app._sync_config_to_tracker()
        
        print("[Main] Application initialized")
        
        # Print version info
        from src.utils.updater import get_update_checker
        updater = get_update_checker()
        print(f"[Main] Current version: v{updater.get_current_version()}")
        
        app.protocol("WM_DELETE_WINDOW", app._on_close)
        
        # Schedule update check after UI is ready (2 seconds delay)
        app.after(2000, app._check_for_updates)
        app.update_idletasks()
        update_splash_text("STAGE:100:Ready")
        close_splash_screen()
    except Exception:
        close_splash_screen()
        raise
    
    app.mainloop()


