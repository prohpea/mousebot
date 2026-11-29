"""Zero-dependency headless local Web UI server for CVM-Ultimate.

Uses Python's standard-library ThreadingHTTPServer so PC2 can run CVM-Ultimate
completely headless (`main.py --web` / `run_web.bat`) with 0% Tkinter/CTk GIL
overhead while configuring profiles and monitoring 144Hz telemetry from PC1,
PC2, or a phone over LAN.
"""

from __future__ import annotations

from dataclasses import asdict
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
import os
from pathlib import Path
import re
import threading
import time
from typing import Any, Dict, List, Optional, Tuple
from urllib.parse import urlparse

from src.utils.activation import get_aimbot_toggle_state
from src.utils.app_paths import detect_local_ipv4, get_bundle_dir, get_configs_dir
from src.utils.config import config
from src.utils.debug_logger import log_print

MAX_BODY_BYTES = 65_536  # 64 KB hard limit per JSON request
_VALID_PROFILE_RE = re.compile(r"^[A-Za-z0-9_.-]+$")
_META_KEYS = {"_meta", "metadata", "meta"}
# Security: never allow remote Web UI to mutate arbitrary filesystem paths,
# GStreamer pipeline strings, or network credential secrets; redact secrets in GET /api/state.
_DENIED_CONFIG_KEYS = frozenset(
    {
        "hybrid_ai_model_path",
        "capture_gst_device_path",
        "capture_gst_pipeline",
        "teleport_stream_key",
        "net_uuid",
        "ferrum_net_uuid",
    }
)
_REDACTED_STATE_KEYS = frozenset({"teleport_stream_key", "net_uuid", "ferrum_net_uuid"})
_NUMERIC_BOUNDS: Dict[str, Tuple[float, float]] = {
    "target_fps": (30.0, 360.0),
    "fovsize": (5.0, 1000.0),
    "deadzone_fovsize": (0.0, 200.0),
    "aim_offsetX": (-200.0, 200.0),
    "aim_offsetY": (-200.0, 200.0),
    "custom_hsv_min_h": (0.0, 179.0),
    "custom_hsv_max_h": (0.0, 179.0),
    "custom_hsv_min_s": (0.0, 255.0),
    "custom_hsv_max_s": (0.0, 255.0),
    "custom_hsv_min_v": (0.0, 255.0),
    "custom_hsv_max_v": (0.0, 255.0),
    "abcurves_x_speed": (0.05, 10.0),
    "abcurves_y_speed": (0.05, 10.0),
    "abcurves_commitment_ms": (10.0, 500.0),
    "abcurves_max_step": (1.0, 127.0),
    "hybrid_ai_conf_threshold": (0.05, 0.99),
    "hybrid_ai_min_bbox_h": (4.0, 400.0),
    "switch_confirm_frames": (1.0, 20.0),
    "ema_alpha": (0.01, 1.0),
}


def _reject_json_constant(token: str) -> Any:
    raise ValueError(f"Non-standard JSON constant forbidden: {token}")


def _validate_and_coerce_config_value(key: str, value: Any, current_value: Any) -> Tuple[Any, Optional[str]]:
    """Strict type, finiteness, and numeric range validation before mutating config."""
    if callable(value):
        return None, f"Invalid value for key: {key}"
    if isinstance(current_value, bool):
        if not isinstance(value, bool):
            return None, f"Key '{key}' expects boolean"
        return value, None
    if isinstance(current_value, (int, float)) and not isinstance(current_value, bool):
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            return None, f"Key '{key}' expects number"
        fval = float(value)
        if not math.isfinite(fval):
            return None, f"Key '{key}' must be finite"
        if key in _NUMERIC_BOUNDS:
            lo, hi = _NUMERIC_BOUNDS[key]
            fval = max(lo, min(hi, fval))
        return (int(round(fval)) if isinstance(current_value, int) else fval), None
    if isinstance(current_value, str):
        if not isinstance(value, str) or len(value) > 256 or "\x00" in value:
            return None, f"Key '{key}' expects string (<=256 chars, no NUL)"
        return value, None
    if isinstance(value, (dict, list)):
        return None, f"Unsupported container value for key: {key}"
    return value, None


def _validate_profile_filename(raw_name: Any, configs_dir: Path) -> Tuple[Optional[Path], Optional[str], Optional[str]]:
    """Validate profile name strictly against path traversal and resolve inside configs_dir."""
    if not isinstance(raw_name, str):
        return None, None, "Profile name must be a string"
    name = raw_name.strip()
    if not name or len(name) > 120:
        return None, None, "Invalid profile name length"
    if "/" in name or "\\" in name or ".." in name or "\x00" in name:
        return None, None, "Path traversal characters are forbidden"
    if not _VALID_PROFILE_RE.match(name):
        return None, None, "Profile name contains forbidden characters"
    if not name.lower().endswith(".json"):
        name = f"{name}.json"

    base_dir = configs_dir.resolve()
    target = (base_dir / name).resolve()
    try:
        target.relative_to(base_dir)
    except ValueError:
        return None, None, "Resolved path escapes configs directory"
    if target.parent != base_dir:
        return None, None, "Subdirectories are not permitted"
    return target, name, None


def _sync_config_to_tracker(tracker: Any, changed_keys: set) -> None:
    """Hot-sync updated config fields to AimTracker with selective heavy reloads."""
    if tracker is None:
        return
    for key in changed_keys:
        if hasattr(tracker, key) and not callable(getattr(tracker, key)):
            try:
                setattr(tracker, key, getattr(config, key))
            except Exception:
                pass

    if "target_fps" in changed_keys:
        try:
            fps = getattr(config, "target_fps", 144)
            if hasattr(tracker, "set_target_fps"):
                tracker.set_target_fps(fps)
            else:
                tracker._target_fps = float(fps)
        except Exception:
            pass

    if ("ema_alpha" in changed_keys or "switch_confirm_frames" in changed_keys) and hasattr(
        tracker, "_target_smoother"
    ):
        try:
            tracker._target_smoother.ema_alpha = float(getattr(config, "ema_alpha", 0.35))
            tracker._target_smoother.switch_confirm_frames = int(getattr(config, "switch_confirm_frames", 3))
        except Exception:
            pass

    if any(k == "color" or str(k).startswith("custom_hsv_") for k in changed_keys):
        try:
            from src.utils.detection import reload_model

            tracker.model, tracker.class_names = reload_model()
        except Exception as exc:
            log_print(f"[WebUI] reload_model error: {exc}")

    if any(k in changed_keys for k in ("abcurves_commitment_ms", "abcurves_seed", "abcurves_kernel_backend")):
        try:
            from src.aim_system.abcurves_controller import prewarm_abcurves_async

            prewarm_abcurves_async(tracker)
        except Exception as exc:
            log_print(f"[WebUI] prewarm_abcurves_async error: {exc}")


def _unpack_ok(res: Any) -> Tuple[bool, str]:
    if isinstance(res, tuple):
        ok = bool(res[0]) if len(res) > 0 else False
        detail = str(res[1]) if len(res) > 1 and res[1] else ""
        return ok, detail
    return bool(res), ""


def _reconnect_capture(capture_service: Any) -> Tuple[bool, str]:
    if capture_service is None:
        return False, "CaptureService unavailable"
    try:
        mode = str(getattr(config, "capture_mode", getattr(capture_service, "mode", "UDP")) or "UDP")
        capture_service.disconnect()
        capture_service.set_mode(mode)
        if mode == "UDP":
            ip = str(getattr(config, "udp_ip", "0.0.0.0") or "0.0.0.0").strip()
            if not ip or ip.lower() == "auto":
                ip = "0.0.0.0"
            port = int(getattr(config, "udp_port", 5000) or 5000)
            ok, detail = _unpack_ok(capture_service.connect_udp(ip, port))
            suffix = f" - {detail}" if detail and not ok else ""
            return ok, f"UDP {ip}:{port} ({'connected' if ok else 'failed'}{suffix})"
        if mode == "CaptureCard":
            ok, detail = _unpack_ok(capture_service.connect_capture_card(config))
            suffix = f" - {detail}" if detail and not ok else ""
            return ok, f"CaptureCard ({'connected' if ok else 'failed'}{suffix})"
        if mode == "MSS":
            ok, detail = _unpack_ok(
                capture_service.connect_mss(
                    monitor_index=int(getattr(config, "mss_monitor_index", 1)),
                    fov_x=int(getattr(config, "mss_fov_x", 320)),
                    fov_y=int(getattr(config, "mss_fov_y", 320)),
                )
            )
            suffix = f" - {detail}" if detail and not ok else ""
            return ok, f"MSS ({'connected' if ok else 'failed'}{suffix})"
        return bool(capture_service.is_connected()), f"Mode {mode} switched"
    except Exception as exc:
        return False, f"Capture reconnect error: {exc}"


def _reconnect_mouse() -> Tuple[bool, str]:
    try:
        from src.utils import mouse as mouse_mod

        api_name = str(getattr(config, "mouse_api", "Makcu") or "Makcu").strip()
        try:
            mouse_mod.unlock_all_locks()
        except Exception:
            pass
        try:
            mouse_mod.disconnect_all()
        except Exception:
            pass

        low = api_name.lower()
        if "makcu" in low or "mak" in low:
            ok = bool(mouse_mod.connect_to_makcu())
        elif "sendinput" in low or "win32" in low:
            ok = bool(mouse_mod.connect_to_sendinput())
        elif "net" in low:
            ok = bool(mouse_mod.connect_to_net())
        elif "arduino" in low:
            ok = bool(mouse_mod.connect_to_arduino())
        else:
            ok = bool(mouse_mod.connect_to_serial())
        return ok, f"{api_name} ({'connected' if ok else 'failed'})"
    except Exception as exc:
        return False, f"Mouse reconnect error: {exc}"


class _CVMThreadingHTTPServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, server_address, handler_cls, web_app: "WebUIServer"):
        self.web_app = web_app
        super().__init__(server_address, handler_cls)


class _WebUIRequestHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def setup(self) -> None:
        super().setup()
        try:
            self.request.settimeout(5.0)
        except Exception:
            pass

    def log_message(self, format: str, *args: Any) -> None:
        # Suppress noisy per-poll HTTP logs in console to keep stdout & GIL clean
        return

    def _send_bytes(self, status: int, content_type: str, body: bytes) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header(
            "Content-Security-Policy",
            "default-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'",
        )
        self.end_headers()
        self.wfile.write(body)

    def _send_json(self, status: int, payload: Dict[str, Any]) -> None:
        raw = json.dumps(payload, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode("utf-8")
        self._send_bytes(status, "application/json; charset=utf-8", raw)

    def _check_csrf_and_content_type(self) -> Optional[Tuple[int, str]]:
        # Require application/json to block cross-origin HTML form / no-cors text/plain CSRF
        ctype = (self.headers.get("Content-Type") or "").split(";", 1)[0].strip().lower()
        if ctype != "application/json":
            return HTTPStatus.UNSUPPORTED_MEDIA_TYPE, "Content-Type must be application/json"
        origin = (self.headers.get("Origin") or "").strip()
        host = (self.headers.get("Host") or "").strip()
        if origin and host:
            parsed_origin = urlparse(origin)
            if parsed_origin.netloc and parsed_origin.netloc.lower() != host.lower():
                return HTTPStatus.FORBIDDEN, "Cross-origin POST rejected"
        return None

    def _read_json_body(self) -> Tuple[Optional[Dict[str, Any]], Optional[Tuple[int, str]]]:
        csrf_err = self._check_csrf_and_content_type()
        if csrf_err is not None:
            return None, csrf_err
        raw_len = self.headers.get("Content-Length")
        if raw_len is None:
            return None, (HTTPStatus.LENGTH_REQUIRED, "Missing Content-Length header")
        try:
            length = int(raw_len.strip())
        except ValueError:
            return None, (HTTPStatus.BAD_REQUEST, "Invalid Content-Length header")
        if length < 0:
            return None, (HTTPStatus.BAD_REQUEST, "Negative Content-Length")
        if length > MAX_BODY_BYTES:
            return None, (HTTPStatus.REQUEST_ENTITY_TOO_LARGE, f"Payload exceeds {MAX_BODY_BYTES} bytes")
        raw = self.rfile.read(length) if length > 0 else b"{}"
        try:
            parsed = json.loads(raw.decode("utf-8"), parse_constant=_reject_json_constant)
        except Exception as exc:
            return None, (HTTPStatus.BAD_REQUEST, f"Invalid JSON: {exc}")
        if not isinstance(parsed, dict):
            return None, (HTTPStatus.BAD_REQUEST, "JSON body must be an object")
        return parsed, None

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        app: WebUIServer = self.server.web_app  # type: ignore[attr-defined]
        if path in ("/", "/index.html"):
            html = app.get_index_html()
            if html is None:
                self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "index.html not found"})
                return
            self._send_bytes(HTTPStatus.OK, "text/html; charset=utf-8", html)
            return

        if path == "/api/state":
            self._send_json(HTTPStatus.OK, app.build_state_payload())
            return

        self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "Endpoint not found"})

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        app: WebUIServer = self.server.web_app  # type: ignore[attr-defined]
        body, err = self._read_json_body()
        if err is not None:
            self._send_json(err[0], {"ok": False, "error": err[1]})
            return
        assert body is not None

        if path == "/api/config":
            status, resp = app.handle_update_config(body)
            self._send_json(status, resp)
            return

        if path == "/api/profile/load":
            status, resp = app.handle_load_profile(body)
            self._send_json(status, resp)
            return

        if path == "/api/profile/save":
            status, resp = app.handle_save_profile(body)
            self._send_json(status, resp)
            return

        if path == "/api/control":
            status, resp = app.handle_control(body)
            self._send_json(status, resp)
            return

        self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "Endpoint not found"})


class WebUIServer:
    """Thread-safe local HTTP server exposing CVM-Ultimate config & live telemetry."""

    def __init__(
        self,
        tracker: Any = None,
        capture_service: Any = None,
        host: str = "0.0.0.0",
        port: int = 8080,
        configs_dir: Optional[Path] = None,
        config_file: Optional[str] = None,
    ):
        self.tracker = tracker
        self.capture = capture_service
        self.host = str(host or "0.0.0.0")
        self.port = int(port)
        self._configs_dir = Path(configs_dir) if configs_dir is not None else get_configs_dir()
        self._config_file = config_file or "config.json"
        self._lock = threading.RLock()
        self._active_profile: str = ""
        self._html_cache: Optional[bytes] = None
        self._html_mtime: float = 0.0
        self._httpd: Optional[_CVMThreadingHTTPServer] = None
        self._thread: Optional[threading.Thread] = None

    @property
    def bound_port(self) -> int:
        if self._httpd is not None:
            return int(self._httpd.server_address[1])
        return self.port

    def _html_path(self) -> Path:
        return get_bundle_dir() / "src" / "web_ui" / "index.html"

    def get_index_html(self) -> Optional[bytes]:
        path = self._html_path()
        if not path.is_file():
            return None
        try:
            mtime = path.stat().st_mtime
            if self._html_cache is None or mtime != self._html_mtime:
                self._html_cache = path.read_bytes()
                self._html_mtime = mtime
            return self._html_cache
        except Exception:
            return None

    def list_profiles(self) -> List[str]:
        try:
            if not self._configs_dir.is_dir():
                return []
            return sorted(p.name for p in self._configs_dir.glob("*.json") if p.is_file())
        except Exception:
            return []

    def build_state_payload(self) -> Dict[str, Any]:
        with self._lock:
            cfg_dict = {
                k: v for k, v in config.to_dict().items()
                if k not in _REDACTED_STATE_KEYS
            }
            active_profile = self._active_profile

        profiler_dict: Dict[str, Any] = {
            "grab_p50_ms": 0.0,
            "grab_p95_ms": 0.0,
            "detect_p50_ms": 0.0,
            "detect_p95_ms": 0.0,
            "aim_p50_ms": 0.0,
            "aim_p95_ms": 0.0,
            "total_p50_ms": 0.0,
            "total_p95_ms": 0.0,
            "queue_depth": 0,
            "effective_fps": 0.0,
            "budget_pct": 0.0,
            "bottleneck": "OK",
        }
        lag_ms = 28.0
        hybrid_info: Dict[str, Any] = {
            "enabled": bool(cfg_dict.get("hybrid_ai_enabled", True)),
            "smoke_veto": bool(cfg_dict.get("hybrid_ai_smoke_veto_enabled", True)),
            "min_bbox_h": int(cfg_dict.get("hybrid_ai_min_bbox_h", 24)),
            "conf_threshold": float(cfg_dict.get("hybrid_ai_conf_threshold", 0.42)),
            "backend": "Idle",
            "last_infer_ms": 0.0,
            "last_confidence": 0.0,
            "status": "Idle",
        }

        if self.tracker is not None:
            prof = getattr(self.tracker, "profiler", None)
            if prof is not None and hasattr(prof, "get_stats"):
                try:
                    profiler_dict = asdict(prof.get_stats())
                except Exception:
                    pass
            lag_est = getattr(self.tracker, "lag_estimator", None)
            if lag_est is not None and hasattr(lag_est, "get_lag_seconds"):
                try:
                    lag_ms = round(float(lag_est.get_lag_seconds()) * 1000.0, 1)
                except Exception:
                    pass
            refiner = getattr(self.tracker, "hybrid_head_refiner", None)
            if refiner is not None:
                try:
                    runner = getattr(refiner, "_runner", None)
                    hybrid_info["backend"] = getattr(runner, "backend_name", "Idle") if runner else "Idle"
                    hybrid_info["last_infer_ms"] = round(float(getattr(refiner, "last_infer_ms", 0.0)), 2)
                    hybrid_info["last_confidence"] = round(float(getattr(refiner, "last_confidence", 0.0)), 3)
                    if hasattr(refiner, "get_status_summary"):
                        hybrid_info["status"] = str(refiner.get_status_summary())
                except Exception:
                    pass

        udp_stats: Dict[str, Any] = {
            "current_fps": 0.0,
            "decoding_fps": 0.0,
            "decode_time_ms": 0.0,
            "dropped_frames": 0,
            "reassembly_drops": 0,
            "queue_drops": 0,
            "decode_errors": 0,
            "bitrate_mbps": 0.0,
        }
        capture_connected = False
        capture_mode = str(cfg_dict.get("capture_mode", "UDP"))
        if self.capture is not None:
            try:
                capture_connected = bool(self.capture.is_connected())
                capture_mode = str(getattr(self.capture, "mode", capture_mode) or capture_mode)
                if hasattr(self.capture, "get_performance_stats"):
                    st = self.capture.get_performance_stats() or {}
                    reasm = int(st.get("reassembly_drops", 0) or 0)
                    qdrop = int(st.get("queue_drops", 0) or 0)
                    derr = int(st.get("decode_errors", 0) or 0)
                    udp_stats = {
                        "current_fps": round(float(st.get("current_fps", 0.0) or 0.0), 1),
                        "decoding_fps": round(float(st.get("decoding_fps", 0.0) or 0.0), 1),
                        "decode_time_ms": round(float(st.get("decode_time_ms", 0.0) or 0.0), 2),
                        "dropped_frames": reasm + qdrop + derr,
                        "reassembly_drops": reasm,
                        "queue_drops": qdrop,
                        "decode_errors": derr,
                        "bitrate_mbps": round(float(st.get("bitrate_mbps", 0.0) or 0.0), 2),
                    }
            except Exception:
                pass

        hw_connected = False
        try:
            from src.utils import mouse as mouse_mod

            hw_connected = bool(getattr(mouse_mod, "is_connected", False))
        except Exception:
            hw_connected = False

        toggle_active = False
        try:
            toggle_active = bool(get_aimbot_toggle_state())
        except Exception:
            toggle_active = False

        return {
            "ok": True,
            "config": cfg_dict,
            "profiles": self.list_profiles(),
            "active_profile": active_profile,
            "profiler": profiler_dict,
            "lag_ms": lag_ms,
            "udp": udp_stats,
            "hybrid": hybrid_info,
            "status": {
                "capture_connected": capture_connected,
                "capture_mode": capture_mode,
                "hardware_connected": hw_connected,
                "hardware_api": str(cfg_dict.get("mouse_api", "Makcu")),
                "toggle_active": toggle_active,
                "enableaim": bool(cfg_dict.get("enableaim", False)),
            },
        }

    def handle_update_config(self, patch: Dict[str, Any]) -> Tuple[int, Dict[str, Any]]:
        with self._lock:
            allowed_keys = set(config.to_dict().keys()) - _DENIED_CONFIG_KEYS
            bad_keys = [
                k for k in patch.keys()
                if not isinstance(k, str) or k.startswith("_") or k not in allowed_keys
            ]
            if bad_keys:
                return HTTPStatus.BAD_REQUEST, {
                    "ok": False,
                    "error": f"Disallowed config keys: {', '.join(map(str, bad_keys[:8]))}",
                }

            clean_patch: Dict[str, Any] = {}
            before_vals: Dict[str, Any] = {}
            for k, v in patch.items():
                cur = getattr(config, k, None)
                coerced, verr = _validate_and_coerce_config_value(k, v, cur)
                if verr is not None:
                    return HTTPStatus.BAD_REQUEST, {"ok": False, "error": verr}
                before_vals[k] = cur
                clean_patch[k] = coerced

            config.from_dict(clean_patch)
            changed_keys = {k for k in clean_patch if getattr(config, k, None) != before_vals[k]}
            _sync_config_to_tracker(self.tracker, changed_keys)
            config.save_to_file(self._config_file)

            safe_cfg = {k: v for k, v in config.to_dict().items() if k not in _REDACTED_STATE_KEYS}
            return HTTPStatus.OK, {
                "ok": True,
                "changed": sorted(changed_keys),
                "config": safe_cfg,
            }

    def handle_load_profile(self, body: Dict[str, Any]) -> Tuple[int, Dict[str, Any]]:
        t0 = time.perf_counter()
        target, filename, err = _validate_profile_filename(body.get("name"), self._configs_dir)
        if err is not None or target is None or filename is None:
            return HTTPStatus.BAD_REQUEST, {"ok": False, "error": err or "Invalid profile name"}
        if not target.is_file():
            return HTTPStatus.NOT_FOUND, {"ok": False, "error": f"Profile not found: {filename}"}

        try:
            raw = json.loads(target.read_text(encoding="utf-8"), parse_constant=_reject_json_constant)
        except Exception as exc:
            return HTTPStatus.BAD_REQUEST, {"ok": False, "error": f"Failed to parse profile: {exc}"}
        if not isinstance(raw, dict):
            return HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Profile JSON must be an object"}

        with self._lock:
            allowed_keys = set(config.to_dict().keys()) - _DENIED_CONFIG_KEYS
            filtered: Dict[str, Any] = {}
            for k, v in raw.items():
                if not isinstance(k, str) or k.startswith("_") or k in _META_KEYS or k not in allowed_keys:
                    continue
                coerced, verr = _validate_and_coerce_config_value(k, v, getattr(config, k, None))
                if verr is None:
                    filtered[k] = coerced
            before_vals = {k: getattr(config, k, None) for k in filtered}
            config.from_dict(filtered)
            changed_keys = {k for k in filtered if getattr(config, k, None) != before_vals[k]}
            _sync_config_to_tracker(self.tracker, changed_keys)
            self._active_profile = filename
            config.save_to_file(self._config_file)

        elapsed_ms = round((time.perf_counter() - t0) * 1000.0, 2)
        safe_cfg = {k: v for k, v in config.to_dict().items() if k not in _REDACTED_STATE_KEYS}
        return HTTPStatus.OK, {
            "ok": True,
            "profile": filename,
            "changed": sorted(changed_keys),
            "elapsed_ms": elapsed_ms,
            "config": safe_cfg,
        }

    def handle_save_profile(self, body: Dict[str, Any]) -> Tuple[int, Dict[str, Any]]:
        target, filename, err = _validate_profile_filename(body.get("name"), self._configs_dir)
        if err is not None or target is None or filename is None:
            return HTTPStatus.BAD_REQUEST, {"ok": False, "error": err or "Invalid profile name"}

        try:
            self._configs_dir.mkdir(parents=True, exist_ok=True)
            with self._lock:
                payload = config.to_dict()
                tmp_path = target.with_suffix(f".tmp.{os.getpid()}.{threading.get_ident()}")
                tmp_path.write_text(json.dumps(payload, indent=4, ensure_ascii=False) + "\n", encoding="utf-8")
                os.replace(str(tmp_path), str(target))
                self._active_profile = filename
        except Exception as exc:
            return HTTPStatus.INTERNAL_SERVER_ERROR, {"ok": False, "error": f"Failed to save profile: {exc}"}

        return HTTPStatus.OK, {
            "ok": True,
            "profile": filename,
            "profiles": self.list_profiles(),
        }

    def handle_control(self, body: Dict[str, Any]) -> Tuple[int, Dict[str, Any]]:
        action = str(body.get("action") or "").strip().lower()
        if action == "reconnect_capture":
            with self._lock:
                ok, msg = _reconnect_capture(self.capture)
            return HTTPStatus.OK, {"ok": ok, "action": action, "message": msg}

        if action == "reconnect_mouse":
            with self._lock:
                ok, msg = _reconnect_mouse()
            return HTTPStatus.OK, {"ok": ok, "action": action, "message": msg}

        if action == "toggle_enableaim":
            with self._lock:
                config.enableaim = not bool(getattr(config, "enableaim", False))
                config.save_to_file(self._config_file)
                val = bool(config.enableaim)
            return HTTPStatus.OK, {"ok": True, "action": action, "enableaim": val}

        if action == "toggle_hybrid_ai":
            with self._lock:
                config.hybrid_ai_enabled = not bool(getattr(config, "hybrid_ai_enabled", True))
                config.save_to_file(self._config_file)
                val = bool(config.hybrid_ai_enabled)
            return HTTPStatus.OK, {"ok": True, "action": action, "hybrid_ai_enabled": val}

        return HTTPStatus.BAD_REQUEST, {"ok": False, "error": f"Unsupported control action: {action}"}

    def start(self, background: bool = True) -> Tuple[str, str]:
        self._httpd = _CVMThreadingHTTPServer((self.host, self.port), _WebUIRequestHandler, self)
        actual_port = self.bound_port
        lan_ip = detect_local_ipv4()
        local_url = f"http://127.0.0.1:{actual_port}"
        lan_url = f"http://{lan_ip}:{actual_port}"
        if background:
            self._thread = threading.Thread(target=self._httpd.serve_forever, name="CVMWebUI", daemon=True)
            self._thread.start()
        return local_url, lan_url

    def serve_forever(self) -> None:
        if self._httpd is None:
            self.start(background=False)
        assert self._httpd is not None
        self._httpd.serve_forever()

    def stop(self) -> None:
        httpd = self._httpd
        self._httpd = None
        if httpd is not None:
            try:
                httpd.shutdown()
            except Exception:
                pass
            try:
                httpd.server_close()
            except Exception:
                pass
        if self._thread is not None and self._thread.is_alive():
            self._thread.join(timeout=1.5)
        self._thread = None
