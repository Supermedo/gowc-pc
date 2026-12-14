"""Unit tests for gowc_harness.record, CLI 'record', MCP 'gowc_record', and scenario 'record' step."""
from __future__ import annotations

import ast
import contextlib
import io
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest import mock

_HARNESS_DIR = Path(__file__).resolve().parents[1]
if str(_HARNESS_DIR) not in sys.path:
    sys.path.insert(0, str(_HARNESS_DIR))

from gowc_harness import cli, record, scenario  # noqa: E402
from gowc_harness.client import HarnessClient  # noqa: E402
from gowc_harness.mcp_server import HarnessMCPServer  # noqa: E402
from gowc_harness.mock_game import MockGame  # noqa: E402


class TestRecord(unittest.TestCase):
    def setUp(self) -> None:
        self.game = MockGame(port=0, game="gow1").start()

    def tearDown(self) -> None:
        self.game.stop()

    def test_record_frames_every_1_and_restores_running(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with HarnessClient(port=self.game.port) as client:
                before = client.request("status")
                self.assertFalse(before["paused"])

                res = record.record_frames(
                    client,
                    frames=5,
                    every=1,
                    out_dir=tmp,
                    mp4=False,
                )

                after = client.request("status")
                self.assertFalse(after["paused"])

            self.assertTrue(res["ok"])
            self.assertEqual(res["count"], 5)
            self.assertEqual(res["frames_requested"], 5)
            self.assertEqual(res["every"], 1)
            self.assertIsNone(res["mp4"])
            self.assertEqual(res["last_frame"] - res["first_frame"], 4)
            self.assertEqual(len(res["frames"]), 5)
            for p in res["frames"]:
                self.assertTrue(os.path.isfile(p))
                with open(p, "rb") as fh:
                    self.assertEqual(fh.read(8), b"\x89PNG\r\n\x1a\n")
            # Temporary BMPs are cleaned up.
            leftover_bmps = [f for f in os.listdir(tmp) if f.endswith(".bmp")]
            self.assertEqual(leftover_bmps, [])

    def test_record_frames_every_k_and_preserves_paused(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with HarnessClient(port=self.game.port) as client:
                client.request("pause")
                res = record.record_frames(
                    client,
                    frames=10,
                    every=3,
                    out_dir=tmp,
                    mp4=False,
                )
                after = client.request("status")
                self.assertTrue(after["paused"])

            # Offsets 0, 3, 6, 9 => 4 shots spanning 9 frame intervals.
            self.assertEqual(res["count"], 4)
            self.assertEqual(res["last_frame"] - res["first_frame"], 9)

    def test_record_mp4_skips_clearly_when_ffmpeg_missing(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with HarnessClient(port=self.game.port) as client:
                with mock.patch("gowc_harness.record.shutil.which", return_value=None):
                    res = record.record_frames(
                        client,
                        frames=3,
                        every=1,
                        out_dir=tmp,
                        mp4=True,
                    )
            self.assertTrue(res["ok"])
            self.assertEqual(res["count"], 3)
            self.assertIsNone(res["mp4"])
            self.assertTrue(res.get("mp4_skipped"))
            self.assertIn("ffmpeg", res.get("note", "").lower())

    def test_record_mp4_encodes_with_ffmpeg_when_present(self) -> None:
        if not shutil.which("ffmpeg"):
            self.skipTest("ffmpeg not installed on PATH")
        with tempfile.TemporaryDirectory() as tmp:
            with HarnessClient(port=self.game.port) as client:
                res = record.record_frames(
                    client,
                    frames=6,
                    every=1,
                    out_dir=tmp,
                    mp4=True,
                    fps=30.0,
                )
            self.assertTrue(res["ok"])
            self.assertIsNotNone(res["mp4"])
            self.assertTrue(os.path.isfile(res["mp4"]))
            self.assertGreater(os.path.getsize(res["mp4"]), 0)
            self.assertNotIn("mp4_skipped", res)

    def test_record_headless_fails_cleanly(self) -> None:
        headless = MockGame(port=0, game="gow1", headless=True).start()
        try:
            with tempfile.TemporaryDirectory() as tmp:
                with HarnessClient(port=headless.port) as client:
                    with self.assertRaises(RuntimeError):
                        record.record_frames(client, frames=2, out_dir=tmp)
        finally:
            headless.stop()

    def test_cli_record_and_validation(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            out_buf = io.StringIO()
            err_buf = io.StringIO()
            with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
                rc = cli.main(
                    [
                        "--port",
                        str(self.game.port),
                        "record",
                        "--frames",
                        "4",
                        "--every",
                        "2",
                        "--out",
                        tmp,
                    ]
                )
            self.assertEqual(rc, 0, err_buf.getvalue())
            data = json.loads(out_buf.getvalue())
            self.assertTrue(data["ok"])
            self.assertEqual(data["count"], 2)
            self.assertEqual(len(data["frames"]), 2)

            # Invalid --frames -> exit 2
            out_buf = io.StringIO()
            err_buf = io.StringIO()
            with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
                rc = cli.main(["--port", str(self.game.port), "record", "--frames", "0"])
            self.assertEqual(rc, 2)

    def test_mcp_gowc_record(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            server = HarnessMCPServer(port=self.game.port)
            try:
                with mock.patch("gowc_harness.record.shutil.which", return_value=None):
                    res = server.call_tool(
                        "gowc_record",
                        {"frames": 3, "every": 1, "out_dir": tmp, "mp4": True},
                    )
                self.assertFalse(res["isError"], res)
                payload = json.loads(res["content"][0]["text"])
                self.assertEqual(payload["count"], 3)
                self.assertEqual(len(payload["frames"]), 3)
                self.assertTrue(payload.get("mp4_skipped"))
            finally:
                server.close()

    def test_scenario_record_step(self) -> None:
        scen = {
            "name": "record step test",
            "vars": {"clip_frames": 4, "clip_every": 2},
            "steps": [
                {
                    "record": {
                        "name": "action_clip",
                        "frames": "$clip_frames",
                        "every": "$clip_every",
                        "mp4": False,
                    },
                    "expect": {"count": 2},
                    "save": {"rec_dir": "out_dir"},
                }
            ],
        }
        self.assertEqual(scenario.validate(scen), [])
        with tempfile.TemporaryDirectory() as tmp:
            with HarnessClient(port=self.game.port) as client:
                ok = scenario.run(scen, client, log=lambda _m: None, out_dir=tmp)
            self.assertTrue(ok)
            report = json.loads((Path(tmp) / "record_step_test" / "report.json").read_text())
            self.assertTrue(report["passed"])
            self.assertEqual(len(report["recordings"]), 1)
            self.assertEqual(report["recordings"][0]["count"], 2)
            self.assertTrue(Path(report["vars"]["rec_dir"]).is_dir())

    def test_python39_ast_compatibility(self) -> None:
        src_path = _HARNESS_DIR / "gowc_harness" / "record.py"
        ast.parse(src_path.read_text(encoding="utf-8"), filename=str(src_path), feature_version=(3, 9))


if __name__ == "__main__":
    unittest.main()
