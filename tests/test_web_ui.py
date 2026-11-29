import json
from pathlib import Path
import tempfile
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from src.utils.config import config
from src.utils.pipeline_profiler import CaptureLagEstimator, PipelineProfiler
from src.web_server import MAX_BODY_BYTES, WebUIServer


class _MockTracker:
    def __init__(self):
        self.fovsize = 25
        self.abcurves_x_speed = 1.2
        self.abcurves_commitment_ms = 16
        self._target_fps = 144
        self.model = None
        self.class_names = {}
        self.profiler = PipelineProfiler()
        self.lag_estimator = CaptureLagEstimator()
        self.hybrid_head_refiner = None

    def set_target_fps(self, fps):
        self._target_fps = float(fps)


class _MockCapture:
    def __init__(self):
        self.mode = "UDP"

    def is_connected(self):
        return True

    def get_performance_stats(self):
        return {
            "current_fps": 144.0,
            "decoding_fps": 144.0,
            "decode_time_ms": 0.42,
            "reassembly_drops": 0,
            "queue_drops": 0,
            "decode_errors": 0,
            "bitrate_mbps": 9.5,
        }


class WebUIServerTests(unittest.TestCase):
    def setUp(self):
        self._saved_cfg = config.to_dict()
        self._tmp = tempfile.TemporaryDirectory()
        self._tmp_root = Path(self._tmp.name)
        self._configs_dir = self._tmp_root / "configs"
        self._configs_dir.mkdir(parents=True, exist_ok=True)
        self._cfg_file = str(self._tmp_root / "test_config.json")

        # Seed a valid profile in temp configs/
        sample = dict(self._saved_cfg)
        sample["fovsize"] = 33
        sample["abcurves_x_speed"] = 1.45
        (self._configs_dir / "sample_cvm.json").write_text(
            json.dumps(sample, indent=2), encoding="utf-8"
        )

        self.tracker = _MockTracker()
        self.tracker.profiler.record(0.15, 0.70, 0.08, 0.93, queue_depth=0)
        self.capture = _MockCapture()
        self.server = WebUIServer(
            tracker=self.tracker,
            capture_service=self.capture,
            host="127.0.0.1",
            port=0,
            configs_dir=self._configs_dir,
            config_file=self._cfg_file,
        )
        self.local_url, _ = self.server.start(background=True)

    def tearDown(self):
        try:
            self.server.stop()
        finally:
            config.from_dict(self._saved_cfg)
            self._tmp.cleanup()

    def _request(self, method: str, path: str, payload=None):
        url = f"{self.local_url}{path}"
        data = None
        headers = {}
        if payload is not None:
            data = payload if isinstance(payload, bytes) else json.dumps(payload).encode("utf-8")
            headers["Content-Type"] = "application/json"
            headers["Content-Length"] = str(len(data))
        req = Request(url, data=data, headers=headers, method=method)
        try:
            with urlopen(req, timeout=3.0) as resp:
                return resp.status, resp.read()
        except HTTPError as err:
            return err.code, err.read()

    def test_get_index_serves_offline_html(self):
        status, body = self._request("GET", "/")
        self.assertEqual(status, 200)
        html = body.decode("utf-8")
        self.assertIn("CVM-ULTIMATE", html)
        self.assertNotIn("https://cdn", html)
        self.assertNotIn("http://cdn", html)

    def test_get_state_returns_telemetry_and_profiles(self):
        status, body = self._request("GET", "/api/state")
        self.assertEqual(status, 200)
        data = json.loads(body.decode("utf-8"))
        self.assertTrue(data["ok"])
        self.assertIn("sample_cvm.json", data["profiles"])
        self.assertEqual(data["udp"]["dropped_frames"], 0)
        self.assertAlmostEqual(data["udp"]["decode_time_ms"], 0.42, places=2)
        self.assertEqual(data["profiler"]["bottleneck"], "OK")
        self.assertTrue(data["status"]["capture_connected"])

    def test_post_config_valid_and_rejects_bad_keys_and_oversize(self):
        status, body = self._request("POST", "/api/config", {"fovsize": 29, "custom_hsv_min_v": 75})
        self.assertEqual(status, 200)
        data = json.loads(body.decode("utf-8"))
        self.assertTrue(data["ok"])
        self.assertEqual(config.fovsize, 29)
        self.assertEqual(self.tracker.fovsize, 29)
        self.assertTrue(Path(self._cfg_file).is_file())

        # Reject unknown / dunder keys
        status_bad, body_bad = self._request("POST", "/api/config", {"__class__": "x", "unknown_xyz": 1})
        self.assertEqual(status_bad, 400)
        self.assertFalse(json.loads(body_bad.decode("utf-8"))["ok"])

        # Reject > 64KB payload
        big_payload = b'{"fovsize":' + (b" " * (MAX_BODY_BYTES + 100)) + b"25}"
        status_big, _ = self._request("POST", "/api/config", big_payload)
        self.assertEqual(status_big, 413)

    def test_profile_load_save_and_blocks_path_traversal(self):
        # Valid load
        status, body = self._request("POST", "/api/profile/load", {"name": "sample_cvm.json"})
        self.assertEqual(status, 200)
        data = json.loads(body.decode("utf-8"))
        self.assertTrue(data["ok"])
        self.assertEqual(config.fovsize, 33)
        self.assertAlmostEqual(config.abcurves_x_speed, 1.45, places=2)
        self.assertLess(data["elapsed_ms"], 50.0)

        # Valid save
        status_s, body_s = self._request("POST", "/api/profile/save", {"name": "custom_test"})
        self.assertEqual(status_s, 200)
        self.assertTrue((self._configs_dir / "custom_test.json").is_file())

        # Strict path traversal rejection -> 400
        for evil in ("../../config.json", "..\\config.json", "sub/evil.json", "../x", "a/b.json"):
            st_l, _ = self._request("POST", "/api/profile/load", {"name": evil})
            st_s, _ = self._request("POST", "/api/profile/save", {"name": evil})
            self.assertEqual(st_l, 400, f"Path traversal not blocked on load: {evil}")
            self.assertEqual(st_s, 400, f"Path traversal not blocked on save: {evil}")

    def test_post_control_toggles_and_rejects_unknown_action(self):
        prev_aim = bool(config.enableaim)
        st, body = self._request("POST", "/api/control", {"action": "toggle_enableaim"})
        self.assertEqual(st, 200)
        self.assertEqual(json.loads(body.decode("utf-8"))["enableaim"], not prev_aim)

        st_bad, _ = self._request("POST", "/api/control", {"action": "exec_shell"})
        self.assertEqual(st_bad, 400)

    def test_security_hardening_csrf_nan_and_denied_keys(self):
        # 1. Reject cross-origin text/plain CSRF POST -> 415
        req = Request(
            f"{self.local_url}/api/config",
            data=b'{"fovsize":25}',
            headers={"Content-Type": "text/plain", "Content-Length": "14"},
            method="POST",
        )
        try:
            with urlopen(req, timeout=3.0) as resp:
                st_ct = resp.status
        except HTTPError as err:
            st_ct = err.code
        self.assertEqual(st_ct, 415)

        # 2. Reject NaN / Infinity JSON constants -> 400
        st_nan, _ = self._request("POST", "/api/config", b'{"target_fps": NaN}')
        self.assertEqual(st_nan, 400)

        # 3. Reject unsafe path/secret keys (e.g., hybrid_ai_model_path UNC) -> 400
        st_unc, _ = self._request(
            "POST", "/api/config", {"hybrid_ai_model_path": r"\\evil-host\share\bad.onnx"}
        )
        self.assertEqual(st_unc, 400)

        # 4. Reject mismatched type -> 400 without mutating config
        prev_fov = config.fovsize
        st_type, _ = self._request("POST", "/api/config", {"fovsize": "not_a_number"})
        self.assertEqual(st_type, 400)
        self.assertEqual(config.fovsize, prev_fov)

        # 5. Redact sensitive keys in GET /api/state
        st_get, body_get = self._request("GET", "/api/state")
        self.assertEqual(st_get, 200)
        cfg_state = json.loads(body_get.decode("utf-8"))["config"]
        self.assertNotIn("teleport_stream_key", cfg_state)
        self.assertNotIn("net_uuid", cfg_state)

    def test_auto_open_browser_helper_opens_local_url(self):
        from unittest.mock import patch
        import main as main_mod

        with patch("webbrowser.open") as mock_open:
            t = main_mod._open_web_ui_browser_async("http://127.0.0.1:8080", delay_sec=0.0)
            t.join(timeout=2.0)
            mock_open.assert_called_once_with("http://127.0.0.1:8080", new=2)


if __name__ == "__main__":
    unittest.main()
