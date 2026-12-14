"""Unit tests for parameterized scenarios ($var in launch, --set, --out-dir) and shot picture assertions."""
from __future__ import annotations

import contextlib
import io
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest import mock
import zlib

_HARNESS_DIR = Path(__file__).resolve().parents[1]
if str(_HARNESS_DIR) not in sys.path:
    sys.path.insert(0, str(_HARNESS_DIR))

from gowc_harness import cli, scenario  # noqa: E402
from gowc_harness.mcp_server import HarnessMCPServer  # noqa: E402
from gowc_harness.mock_game import MockGame  # noqa: E402


def _make_png(width: int, height: int, rgb: tuple[int, int, int], *, pixels: bytes | None = None) -> bytes:
    if pixels is None:
        r, g, b = rgb
        pixels = bytes([r, g, b]) * (width * height)

    def _chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    stride = width * 3
    raw = bytearray(height * (1 + stride))
    for y in range(height):
        dst = y * (1 + stride)
        raw[dst] = 0
        raw[dst + 1 : dst + 1 + stride] = pixels[y * stride : (y + 1) * stride]
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw))
    return b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", ihdr) + _chunk(b"IDAT", idat) + _chunk(b"IEND", b"")


class _ScriptedClient:
    def __init__(self, handlers: dict | None = None, *, port: int = 28771) -> None:
        self.port = port
        self.calls: list[tuple[str, dict]] = []
        self._handlers = dict(handlers or {})

    def close(self) -> None:
        pass

    def request(self, cmd: str, **args) -> dict:
        self.calls.append((cmd, dict(args)))
        if cmd == "ping" and "ping" not in self._handlers:
            return {"ok": True, "pong": True}
        h = self._handlers[cmd]
        return dict(h(args) if callable(h) else h)


class _ScriptedRunner:
    def __init__(self) -> None:
        self.launches: list[dict] = []
        self.stops: list[int] = []

    def running(self, port: int = 28771) -> dict | None:
        return None

    def launch(self, **kwargs) -> dict:
        self.launches.append(dict(kwargs))
        return {"pid": 999, "port": kwargs["port"], "game": kwargs["game"]}

    def stop(self, port: int = 28771, force: bool = False) -> bool:
        del force
        self.stops.append(port)
        return True


class _SequencePng:
    def __init__(self, sequence: list[bytes]) -> None:
        self._seq = list(sequence)
        self.calls = 0

    def bmp_to_png(self, _bmp_path: str, png_path: str | None = None) -> str:
        self.calls += 1
        data = self._seq[min(self.calls - 1, len(self._seq) - 1)]
        assert png_path is not None
        Path(png_path).write_bytes(data)
        return png_path


class TestScenarioParams(unittest.TestCase):
    def test_launch_vars_validation_and_substitution(self) -> None:
        scen = {
            "name": "param launch ${size}",
            "vars": {
                "game": "gow1",
                "size": "3440x1440",
                "level": "athn04a",
                "fps": 60,
                "fixed": True,
                "extra_flag": "1",
            },
            "launch": {
                "game": "$game",
                "size": "$size",
                "level": "$level",
                "fps": "$fps",
                "fixed_step": "$fixed",
                "env": {"GOWC_TEST": "$extra_flag"},
            },
            "steps": [{"cmd": "ping", "expect": {"pong": True}}],
            "stop": True,
        }
        self.assertEqual(scenario.validate(scen), [])

        runner = _ScriptedRunner()
        client = _ScriptedClient()
        with tempfile.TemporaryDirectory() as tmp:
            ok = scenario.run(
                scen,
                client,
                log=lambda _m: None,
                runner=runner,
                out_dir=tmp,
                vars={"size": "5120x1440", "level": "dest01"},
            )
            self.assertTrue(ok)
            self.assertEqual(len(runner.launches), 1)
            launched = runner.launches[0]
            self.assertEqual(launched["size"], "5120x1440")
            self.assertEqual(launched["level"], "dest01")
            self.assertEqual(launched["fps"], 60)
            self.assertIs(launched["fixed_step"], True)
            self.assertEqual(launched["env"], {"GOWC_TEST": "1"})
            # Slug includes substituted size.
            report_path = Path(tmp) / "param_launch_5120x1440" / "report.json"
            self.assertTrue(report_path.is_file())
            report = json.loads(report_path.read_text(encoding="utf-8"))
            self.assertEqual(report["vars"]["size"], "5120x1440")
            self.assertEqual(report["vars"]["level"], "dest01")

    def test_invalid_resolved_launch_size_fails_cleanly(self) -> None:
        scen = {
            "name": "bad size",
            "vars": {"size": "not_a_size"},
            "launch": {"game": "gow1", "size": "$size"},
            "steps": [{"cmd": "ping"}],
        }
        self.assertEqual(scenario.validate(scen), [])
        runner = _ScriptedRunner()
        client = _ScriptedClient()
        with tempfile.TemporaryDirectory() as tmp:
            ok = scenario.run(scen, client, log=lambda _m: None, runner=runner, out_dir=tmp)
            self.assertFalse(ok)
            self.assertEqual(runner.launches, [])

    def test_cli_run_set_and_out_dir(self) -> None:
        game = MockGame(port=0, game="gow1").start()
        try:
            with tempfile.TemporaryDirectory() as tmp:
                base = Path(tmp)
                scen_path = base / "param_cli.json"
                out_dir = base / "custom_out"
                scen_path.write_text(
                    json.dumps(
                        {
                            "name": "cli param ${tag}",
                            "vars": {"tag": "orig", "target_hp": 100},
                            "steps": [
                                {
                                    "cmd": "hero_set",
                                    "args": {"health": "$target_hp"},
                                    "expect": {"hero_health": "$target_hp"},
                                }
                            ],
                        }
                    ),
                    encoding="utf-8",
                )

                out_buf = io.StringIO()
                err_buf = io.StringIO()
                with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
                    rc = cli.main(
                        [
                            "--port",
                            str(game.port),
                            "run",
                            str(scen_path),
                            "--set",
                            "tag=override",
                            "--set",
                            "target_hp=55",
                            "--out-dir",
                            str(out_dir),
                        ]
                    )
                self.assertEqual(rc, 0, err_buf.getvalue())
                rep_path = out_dir / "cli_param_override" / "report.json"
                self.assertTrue(rep_path.is_file())
                report = json.loads(rep_path.read_text(encoding="utf-8"))
                self.assertEqual(report["vars"]["target_hp"], 55)

                # Also verify MCP gowc_scenario accepts vars and out_dir.
                server = HarnessMCPServer(port=game.port)
                try:
                    res = server.call_tool(
                        "gowc_scenario",
                        {
                            "path": str(scen_path),
                            "vars": {"tag": "mcp", "target_hp": 42},
                            "out_dir": str(out_dir),
                        },
                    )
                    self.assertFalse(res["isError"], res)
                    self.assertTrue((out_dir / "cli_param_mcp" / "report.json").is_file())
                finally:
                    server.close()
        finally:
            game.stop()

    def test_merged_ultrawide_scenarios_validate(self) -> None:
        scens_dir = _HARNESS_DIR / "scenarios"
        self.assertTrue((scens_dir / "ultrawide_gow1.json").is_file())
        self.assertTrue((scens_dir / "ultrawide_gow2.json").is_file())
        self.assertFalse((scens_dir / "ultrawide_gow1_32x9.json").exists())
        self.assertFalse((scens_dir / "ultrawide_gow2_32x9.json").exists())
        for name in ("ultrawide_gow1.json", "ultrawide_gow2.json"):
            data = scenario.load_scenario(scens_dir / name)
            self.assertEqual(scenario.validate(data), [], name)
            self.assertEqual(data["launch"]["size"], "$size")
            self.assertEqual(data["vars"]["size"], "3440x1440")


class TestShotAssertions(unittest.TestCase):
    def _make_shot_client(self, *, paused: bool = False) -> _ScriptedClient:
        frame = [10]

        def _shot(args):
            frame[0] += 1
            return {"ok": True, "path": args["path"], "width": 16, "height": 12, "frame": frame[0]}

        def _wait(args):
            frame[0] += int(args.get("frames", 1))
            return {"ok": True, "tick": frame[0], "frame": frame[0], "timed_out": False}

        def _step(args):
            frame[0] += int(args.get("ticks", 1))
            return {"ok": True, "tick": frame[0], "frame": frame[0], "parked": True}

        return _ScriptedClient(
            {
                "screenshot": _shot,
                "wait": _wait,
                "step": _step,
                "status": lambda _a: {"ok": True, "paused": paused, "parked": paused, "can_shoot": True},
            }
        )

    def test_expect_brightness_and_not_black(self) -> None:
        black_png = _make_png(16, 12, (0, 0, 0))
        bright_png = _make_png(16, 12, (100, 120, 80))

        with tempfile.TemporaryDirectory() as tmp:
            # Pure black fails not_black.
            scen_black = {
                "name": "black fail",
                "steps": [{"shot": "s", "not_black": True}],
            }
            self.assertEqual(scenario.validate(scen_black), [])
            ok = scenario.run(
                scen_black,
                self._make_shot_client(),
                log=lambda _m: None,
                png=_SequencePng([black_png]),
                out_dir=tmp,
            )
            self.assertFalse(ok)
            rep = json.loads((Path(tmp) / "black_fail" / "report.json").read_text())
            self.assertIn("frame is black", rep["failures"][0]["error"])

            # Bright image passes not_black + expect_brightness.
            scen_bright = {
                "name": "bright pass",
                "steps": [
                    {
                        "shot": "s",
                        "not_black": True,
                        "expect_brightness": {">": 15, "<": 200},
                        "save": {"luma": "brightness"},
                    }
                ],
            }
            self.assertEqual(scenario.validate(scen_bright), [])
            ok = scenario.run(
                scen_bright,
                self._make_shot_client(),
                log=lambda _m: None,
                png=_SequencePng([bright_png]),
                out_dir=tmp,
            )
            self.assertTrue(ok)
            rep = json.loads((Path(tmp) / "bright_pass" / "report.json").read_text())
            self.assertGreater(rep["vars"]["luma"], 15.0)

            # expect_brightness fails when below threshold.
            scen_dim = {
                "name": "dim fail",
                "steps": [{"shot": "s", "expect_brightness": {">": 15}}],
            }
            ok = scenario.run(
                scen_dim,
                self._make_shot_client(),
                log=lambda _m: None,
                png=_SequencePng([_make_png(16, 12, (5, 5, 5))]),
                out_dir=tmp,
            )
            self.assertFalse(ok)

    def test_not_black_retry_succeeds_after_black_frames(self) -> None:
        black = _make_png(16, 12, (0, 0, 0))
        bright = _make_png(16, 12, (80, 80, 80))
        client = self._make_shot_client(paused=False)
        png_seq = _SequencePng([black, black, bright])

        scen = {
            "name": "retry pass",
            "steps": [
                {
                    "shot": "loaded",
                    "not_black": True,
                    "retry": {"times": 3, "wait_frames": 5},
                }
            ],
        }
        self.assertEqual(scenario.validate(scen), [])
        with tempfile.TemporaryDirectory() as tmp:
            ok = scenario.run(scen, client, log=lambda _m: None, png=png_seq, out_dir=tmp)
            self.assertTrue(ok)
            self.assertEqual(png_seq.calls, 3)
            wait_calls = [args for cmd, args in client.calls if cmd == "wait"]
            self.assertEqual(wait_calls, [{"frames": 5}, {"frames": 5}])
            rep = json.loads((Path(tmp) / "retry_pass" / "report.json").read_text())
            self.assertEqual(rep["shots"][0]["attempts"], 3)

        # Exhausted retries fail.
        client2 = self._make_shot_client(paused=True)
        png_all_black = _SequencePng([black, black, black])
        scen_fail = {
            "name": "retry fail",
            "steps": [{"shot": "loaded", "not_black": True, "retry": {"times": 2, "wait_frames": 3}}],
        }
        with tempfile.TemporaryDirectory() as tmp:
            ok = scenario.run(scen_fail, client2, log=lambda _m: None, png=png_all_black, out_dir=tmp)
            self.assertFalse(ok)
            self.assertEqual(png_all_black.calls, 3)
            # While paused, retry uses step instead of wait.
            step_calls = [args for cmd, args in client2.calls if cmd == "step"]
            self.assertEqual(step_calls, [{"ticks": 3}, {"ticks": 3}])

    def test_size_pixel_and_region_assertions(self) -> None:
        w, h = 16, 12
        buf = bytearray([20, 40, 60] * (w * h))
        # Paint a distinct 4x4 red square at (x=4, y=3) and a green pixel at (10, 8).
        for y in range(3, 7):
            for x in range(4, 8):
                off = (y * w + x) * 3
                buf[off : off + 3] = bytes([210, 30, 20])
        g_off = (8 * w + 10) * 3
        buf[g_off : g_off + 3] = bytes([10, 200, 50])
        img_png = _make_png(w, h, (0, 0, 0), pixels=bytes(buf))

        # Full-frame reference with different outside pixels, identical inside (4,3,4,4).
        ref_full_buf = bytearray([250, 250, 250] * (w * h))
        for y in range(3, 7):
            for x in range(4, 8):
                off = (y * w + x) * 3
                ref_full_buf[off : off + 3] = bytes([212, 30, 20])
        ref_full_png = _make_png(w, h, (0, 0, 0), pixels=bytes(ref_full_buf))

        # Pre-cropped 4x4 reference.
        ref_crop_png = _make_png(4, 4, (210, 30, 20))

        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            ref_full_path = base / "ref_full.png"
            ref_crop_path = base / "ref_crop.png"
            ref_new_path = base / "refs" / "created_crop.png"
            ref_full_path.write_bytes(ref_full_png)
            ref_crop_path.write_bytes(ref_crop_png)

            scen = {
                "name": "all pic checks",
                "vars": {"sz": "16x12"},
                "steps": [
                    {
                        "shot": "frame",
                        "size": [16, 12],
                        "pixel": [
                            {"x": 4, "y": 3, "rgb": [210, 30, 20], "tol": 0},
                            {"x": 10, "y": 8, "rgb": [12, 198, 52], "tol": 3},
                        ],
                        "region": [
                            {"x": 4, "y": 3, "w": 4, "h": 4, "to": str(ref_full_path), "tol": 0.01},
                            {"rect": [4, 3, 4, 4], "to": str(ref_crop_path), "max_diff": 0.0},
                            {"x": 4, "y": 3, "w": 4, "h": 4, "to": str(ref_new_path), "tol": 0.0, "update": True},
                        ],
                    },
                    {
                        "shot": "frame_str_size",
                        "size": "$sz",
                    },
                ],
            }
            self.assertEqual(scenario.validate(scen), [])
            ok = scenario.run(
                scen,
                self._make_shot_client(),
                log=lambda _m: None,
                png=_SequencePng([img_png]),
                out_dir=base / "out",
            )
            self.assertTrue(ok)
            self.assertTrue(ref_new_path.is_file())
            self.assertEqual(scenario.compare_png_region(base / "out" / "all_pic_checks" / "frame.png", ref_new_path, 4, 3, 4, 4), 0.0)

            # Wrong size fails.
            scen_bad_size = {"name": "bad size", "steps": [{"shot": "f", "size": [32, 24]}]}
            self.assertFalse(
                scenario.run(scen_bad_size, self._make_shot_client(), log=lambda _m: None, png=_SequencePng([img_png]), out_dir=base / "out")
            )

            # Wrong pixel fails.
            scen_bad_px = {
                "name": "bad px",
                "steps": [{"shot": "f", "pixel": {"x": 10, "y": 8, "rgb": [255, 0, 0], "tol": 5}}],
            }
            self.assertFalse(
                scenario.run(scen_bad_px, self._make_shot_client(), log=lambda _m: None, png=_SequencePng([img_png]), out_dir=base / "out")
            )

            # Region diff exceeding tolerance fails.
            wrong_crop = base / "wrong_crop.png"
            wrong_crop.write_bytes(_make_png(4, 4, (0, 0, 0)))
            scen_bad_reg = {
                "name": "bad reg",
                "steps": [
                    {
                        "shot": "f",
                        "region": {"x": 4, "y": 3, "w": 4, "h": 4, "to": str(wrong_crop), "tol": 0.01},
                    }
                ],
            }
            self.assertFalse(
                scenario.run(scen_bad_reg, self._make_shot_client(), log=lambda _m: None, png=_SequencePng([img_png]), out_dir=base / "out")
            )


if __name__ == "__main__":
    unittest.main()
