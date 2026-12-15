"""Unit tests for gowc_harness.cli and launcher script."""
from __future__ import annotations

import contextlib
import io
import json
import os
import socket
import subprocess
import sys
import tempfile
import types
import unittest
from unittest import mock

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import cli
from gowc_harness.mock_game import MEM_BASE, MockGame


class TestCLI(unittest.TestCase):
    def setUp(self) -> None:
        self.game = MockGame(port=0, game="gow1").start()

    def tearDown(self) -> None:
        self.game.stop()

    def _run(self, argv: list[str], *, include_port: bool = True) -> tuple[int, str, str]:
        full = (["--port", str(self.game.port)] if include_port else []) + argv
        out_buf = io.StringIO()
        err_buf = io.StringIO()
        with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
            rc = cli.main(full)
        return rc, out_buf.getvalue(), err_buf.getvalue()

    def _run_json(self, argv: list[str], *, include_port: bool = True) -> tuple[int, dict, str]:
        rc, out, err = self._run(argv, include_port=include_port)
        self.assertTrue(out.strip(), f"expected JSON on stdout (rc={rc}, stderr={err!r})")
        parsed = json.loads(out)
        self.assertIsInstance(parsed, dict)
        return rc, parsed, err

    def test_core_commands_and_pretty_flag(self) -> None:
        rc, data, _ = self._run_json(["ping"])
        self.assertEqual(rc, 0)
        self.assertTrue(data["ok"])
        self.assertTrue(data["pong"])

        # Global options also work after the subcommand.
        rc, out, _ = self._run(["info", "--port", str(self.game.port), "--pretty"], include_port=False)
        self.assertEqual(rc, 0)
        self.assertIn("\n  ", out)
        self.assertEqual(json.loads(out)["game"], "gow1")

        rc, data, _ = self._run_json(["status"])
        self.assertEqual(rc, 0)
        self.assertIn("tick", data)

        rc, data, _ = self._run_json(["help-commands"])
        self.assertEqual(rc, 0)
        self.assertTrue(any(c["name"] == "game_state" for c in data["commands"]))

    def test_pause_step_resume_wait(self) -> None:
        rc, paused, _ = self._run_json(["pause"])
        self.assertEqual(rc, 0)
        self.assertTrue(paused["paused"])
        self.assertTrue(paused["parked"])

        rc, stepped, _ = self._run_json(["step", "5"])
        self.assertEqual(rc, 0)
        self.assertEqual(stepped["tick"], paused["tick"] + 5)

        rc, resumed, _ = self._run_json(["resume"])
        self.assertEqual(rc, 0)
        self.assertFalse(resumed["paused"])

        rc, waited, _ = self._run_json(["wait", "--ticks", "3", "--timeout-ms", "2000"])
        self.assertEqual(rc, 0)
        self.assertFalse(waited["timed_out"])

    def test_raw_key_value_and_json_parsing(self) -> None:
        rc, data, _ = self._run_json(
            ["raw", "hero_warp", "x=1.5", "y=-2", "z=3.25"]
        )
        self.assertEqual(rc, 0)
        self.assertEqual(data["hero_pos"], [1.5, -2.0, 3.25])

        rc, data, _ = self._run_json(
            ["raw", "input_mode", "script_only=true"]
        )
        self.assertEqual(rc, 0)
        self.assertIs(data["script_only"], True)

        rc, data, _ = self._run_json(
            ["raw", "poke", f"addr=0x{MEM_BASE:08x}", "type=u32", "values=[10,20]"]
        )
        self.assertEqual(rc, 0)
        self.assertEqual(data["len"], 8)

        rc, data, _ = self._run_json(
            ["raw", "settings_set", "--json", '{"name":"Upscaler","value":"FSR"}']
        )
        self.assertEqual(rc, 0)
        self.assertEqual(data["value"], "FSR")

        # Bad key=value -> exit 2 + JSON error
        rc, err_data, stderr = self._run_json(["raw", "ping", "no_equals"])
        self.assertEqual(rc, 2)
        self.assertFalse(err_data["ok"])
        self.assertTrue(stderr.strip())

    def test_shot_bmp_and_png_fallback_and_conversion(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            # 1. Explicit --bmp
            bmp_out = os.path.join(tmp, "explicit.bmp")
            rc, data, _ = self._run_json(["shot", "-o", bmp_out, "--bmp"])
            self.assertEqual(rc, 0)
            self.assertEqual(data["path"], os.path.abspath(bmp_out))
            self.assertEqual((data["width"], data["height"]), (320, 180))
            with open(bmp_out, "rb") as fh:
                self.assertEqual(fh.read(2), b"BM")

            # 2. Missing png.py -> falls back cleanly to BMP with note
            png_wanted = os.path.join(tmp, "fallback.png")
            with mock.patch.dict(sys.modules, {"gowc_harness.png": None}):
                rc, data, _ = self._run_json(["shot", "-o", png_wanted])
            self.assertEqual(rc, 0)
            self.assertTrue(data["ok"])
            self.assertIn("note", data)
            self.assertTrue(data["path"].endswith(".bmp"))
            self.assertTrue(os.path.isfile(data["path"]))
            with open(data["path"], "rb") as fh:
                self.assertEqual(fh.read(2), b"BM")

            # 3. Present png.py -> converts and removes temporary BMP
            png_target = os.path.join(tmp, "converted.png")
            fake_png = types.ModuleType("gowc_harness.png")
            seen_bmps: list[str] = []

            def _fake_bmp_to_png(bmp_path: str, png_path: str | None = None) -> str:
                seen_bmps.append(bmp_path)
                self.assertTrue(os.path.isfile(bmp_path))
                out_p = png_path or (bmp_path + ".png")
                with open(out_p, "wb") as fh:
                    fh.write(b"\x89PNG\r\n\x1a\nfake")
                return out_p

            fake_png.bmp_to_png = _fake_bmp_to_png  # type: ignore[attr-defined]
            with mock.patch.dict(sys.modules, {"gowc_harness.png": fake_png}):
                rc, data, _ = self._run_json(["shot", "-o", png_target])
            self.assertEqual(rc, 0)
            self.assertEqual(data["path"], os.path.abspath(png_target))
            self.assertNotIn("note", data)
            self.assertTrue(os.path.isfile(png_target))
            self.assertEqual(len(seen_bmps), 1)
            self.assertFalse(os.path.exists(seen_bmps[0]))

            # 4. If real png.py is installed, verify end-to-end conversion too.
            real_png = cli._try_import("png")
            if real_png is not None:
                real_png_out = os.path.join(tmp, "real_converted.png")
                rc, data, _ = self._run_json(["shot", "-o", real_png_out])
                self.assertEqual(rc, 0)
                self.assertEqual(data["path"], os.path.abspath(real_png_out))
                self.assertNotIn("note", data)
                with open(real_png_out, "rb") as fh:
                    self.assertEqual(fh.read(8), b"\x89PNG\r\n\x1a\n")
                self.assertFalse(os.path.exists(real_png_out + ".tmp.bmp"))

    def test_press_hold_release_pad_tap_input_mode(self) -> None:
        # Pure tap compiler check
        script, total = cli.compile_tap_sequence(
            ["cross wait:30 square,triangle:10 ls_up:120"]
        )
        self.assertEqual(script, "0+6:cross;36+10:square,triangle;46+120:ls_up")
        self.assertEqual(total, 166)

        rc, data, _ = self._run_json(["press", "cross", "--ticks", "4", "--wait"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["script"], "0+4:cross")
        self.assertFalse(data["timed_out"])

        rc, data, _ = self._run_json(["hold", "r1,ls_up"])
        self.assertEqual(rc, 0)
        self.assertTrue(data["script"].endswith(":r1,ls_up"))

        rc, data, _ = self._run_json(["release"])
        self.assertEqual(rc, 0)

        rc, data, _ = self._run_json(["pad", "0+8:circle", "--append"])
        self.assertEqual(rc, 0)

        rc, data, _ = self._run_json(
            ["tap", "cross", "wait:10", "square,triangle:5"]
        )
        self.assertEqual(rc, 0)
        self.assertEqual(data["script"], "0+6:cross;16+5:square,triangle")
        self.assertEqual(self.game.pad_scripts[-1]["script"], "0+6:cross;16+5:square,triangle")

        rc, data, _ = self._run_json(["input-mode", "--script-only"])
        self.assertEqual(rc, 0)
        self.assertTrue(data["script_only"])

        rc, data, _ = self._run_json(["input-mode", "--all"])
        self.assertEqual(rc, 0)
        self.assertFalse(data["script_only"])

    def test_settings_var_logs_state_warp_hero_window(self) -> None:
        rc, data, _ = self._run_json(["settings"])
        self.assertEqual(rc, 0)
        self.assertIn("VSync", data["settings"])

        rc, data, _ = self._run_json(["settings", "Sharpness", "8"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["value"], 8)

        rc, data, _ = self._run_json(["settings", "Sharpness"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["settings"]["Sharpness"], 8)

        rc, data, _ = self._run_json(["var"])
        self.assertEqual(rc, 0)
        self.assertTrue(any(v["name"] == "god" for v in data["vars"]))

        rc, data, _ = self._run_json(["var", "god", "1"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["value"], 1)

        rc, data, _ = self._run_json(["var", "god"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["value"], 1)

        rc, data, _ = self._run_json(["logs", "--max", "5"])
        self.assertEqual(rc, 0)
        self.assertIn("lines", data)

        rc, data, _ = self._run_json(["warp", "-10.5", "2.0", "3.5"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["hero_pos"], [-10.5, 2.0, 3.5])

        rc, data, _ = self._run_json(["hero", "--health", "88.5", "--red-orbs", "777"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["hero_health"], 88.5)
        self.assertEqual(data["red_orbs"], 777)

        rc, data, _ = self._run_json(["state"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["hero_pos"], [-10.5, 2.0, 3.5])

        rc, data, _ = self._run_json(["window", "--width", "1920", "--height", "1080", "--fullscreen", "1"])
        self.assertEqual(rc, 0)
        self.assertEqual((data["window_w"], data["window_h"]), (1920, 1080))
        self.assertIs(data["fullscreen"], True)

    def test_memory_peek_poke_call_and_symbol_resolution(self) -> None:
        addr = f"0x{MEM_BASE:08x}"
        rc, data, _ = self._run_json(["mem-write", addr, "cafe babe"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["len"], 4)

        rc, data, _ = self._run_json(["mem-read", addr, "4"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["hex"], "cafebabe")

        with tempfile.TemporaryDirectory() as tmp:
            bin_in = os.path.join(tmp, "in.bin")
            bin_out = os.path.join(tmp, "out.bin")
            with open(bin_in, "wb") as fh:
                fh.write(b"\xde\xad\xbe\xef")
            rc, data, _ = self._run_json(["mem-write", addr, f"@{bin_in}"])
            self.assertEqual(rc, 0)
            rc, data, _ = self._run_json(["mem-read", addr, "4", "--out", bin_out])
            self.assertEqual(rc, 0)
            with open(bin_out, "rb") as fh:
                self.assertEqual(fh.read(), b"\xde\xad\xbe\xef")

        rc, data, _ = self._run_json(["poke", addr, "u32", "0x12345678", "42"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["len"], 8)

        rc, data, _ = self._run_json(["peek", addr, "u32", "--count", "2"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["values"], [0x12345678, 42])

        rc, data, _ = self._run_json(["poke", addr, "u16", "0x1234", "--little"])
        self.assertEqual(rc, 0)
        rc, data, _ = self._run_json(["peek", addr, "u16", "--little"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["values"], [0x1234])

        rc, data, _ = self._run_json(["poke", addr, "cstr", "Sparta"])
        self.assertEqual(rc, 0)
        rc, data, _ = self._run_json(["peek", addr, "cstr"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["value"], "Sparta")

        rc, data, _ = self._run_json(["call", addr, "5", "7", "--ret", "u32"])
        self.assertEqual(rc, 0)
        self.assertEqual(data["ret"], 12)

        # Symbol name resolution via mocked symbols module
        fake_symbols = types.ModuleType("gowc_harness.symbols")

        class _FakeTable:
            def lookup(self, name: str):
                return MEM_BASE + 256 if name == "g_hero_hp" else None

            def find(self, text: str, limit: int = 50):
                return [("g_hero_hp", MEM_BASE + 256)] if "hero" in text else []

            def nearest(self, a: int):
                return ("g_hero_hp", a - (MEM_BASE + 256)) if a >= MEM_BASE + 256 else None

        fake_symbols.load = lambda exe_path: _FakeTable()  # type: ignore[attr-defined]
        with mock.patch.dict(sys.modules, {"gowc_harness.symbols": fake_symbols}):
            rc, data, _ = self._run_json(["poke", "g_hero_hp", "f32", "99.5"])
            self.assertEqual(rc, 0)
            rc, data, _ = self._run_json(["peek", "g_hero_hp", "f32"])
            self.assertEqual(rc, 0)
            self.assertAlmostEqual(data["values"][0], 99.5, places=4)

            rc, data, _ = self._run_json(["sym", "g_hero_hp"])
            self.assertEqual(rc, 0)
            self.assertEqual(data["addr"], f"0x{MEM_BASE + 256:08x}")

            rc, data, _ = self._run_json(["sym", "--find", "hero"])
            self.assertEqual(rc, 0)
            self.assertEqual(len(data["matches"]), 1)

            rc, data, _ = self._run_json(["sym", "--addr", f"0x{MEM_BASE + 260:08x}"])
            self.assertEqual(rc, 0)
            self.assertEqual(data["symbol"], "g_hero_hp")
            self.assertEqual(data["offset"], 4)

    def test_sibling_delegates_and_missing_module_exit_code_2(self) -> None:
        # Missing module -> exit code 2, JSON error on stdout, one-line stderr.
        with mock.patch.dict(sys.modules, {"gowc_harness.runner": None}):
            rc, data, err = self._run_json(["running"])
            self.assertEqual(rc, 2)
            self.assertFalse(data["ok"])
            self.assertIn("runner", data["error"])
            self.assertEqual(len(err.strip().splitlines()), 1)

        # Mocked runner & scenario delegates
        fake_runner = types.ModuleType("gowc_harness.runner")
        fake_runner.build = lambda targets=("gow1",), jobs=None, verbose=False: 0  # type: ignore[attr-defined]
        launch_calls: list[dict] = []

        def _fake_launch(**kw):
            launch_calls.append(kw)
            return {"pid": 4242, "port": kw["port"], "game": kw["game"]}

        fake_runner.launch = _fake_launch  # type: ignore[attr-defined]
        fake_runner.stop = lambda port=28771, force=False: True  # type: ignore[attr-defined]
        fake_runner.running = lambda port=28771: {"pid": 4242, "port": port, "game": "gow1"}  # type: ignore[attr-defined]

        with mock.patch.dict(sys.modules, {"gowc_harness.runner": fake_runner}):
            rc, data, _ = self._run_json(["build", "gow1", "gow2"])
            self.assertEqual(rc, 0)
            self.assertEqual(data["targets"], ["gow1", "gow2"])

            rc, data, _ = self._run_json(["launch", "gow1", "--env", "FOO=bar", "--paused"])
            self.assertEqual(rc, 0)
            self.assertEqual(data["pid"], 4242)
            self.assertNotIn("size", launch_calls[-1])

            rc, data, _ = self._run_json(["launch", "gow1", "--size", "3440x1440"])
            self.assertEqual(rc, 0)
            self.assertEqual(launch_calls[-1]["size"], "3440x1440")

            rc, data, _ = self._run_json(["running"])
            self.assertEqual(rc, 0)
            self.assertTrue(data["running"])

            rc, data, _ = self._run_json(["stop", "--force"])
            self.assertEqual(rc, 0)
            self.assertTrue(data["stopped"])

        fake_scenario = types.ModuleType("gowc_harness.scenario")

        def _fake_run_file(path: str, client, log=print) -> bool:
            log("running step 1")
            client.ping()
            return path.endswith("pass.json")

        fake_scenario.run_file = _fake_run_file  # type: ignore[attr-defined]
        with mock.patch.dict(sys.modules, {"gowc_harness.scenario": fake_scenario}):
            rc, data, err = self._run_json(["run", "pass.json"])
            self.assertEqual(rc, 0)
            self.assertTrue(data["passed"])
            self.assertIn("running step 1", err)

            rc, data, err = self._run_json(["run", "fail.json"])
            self.assertEqual(rc, 1)
            self.assertFalse(data["ok"])
            self.assertFalse(data["passed"])

    def test_env_catalog_present_and_absent(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = cli.Path(tmp)
            # Absent catalog tolerated cleanly
            with mock.patch.object(cli, "_harness_dir", return_value=tmp_path):
                rc, data, _ = self._run_json(["env"])
                self.assertEqual(rc, 0)
                self.assertEqual(data["entries"], [])
                self.assertIn("note", data)

            # Present catalog + --grep filter
            catalog = [
                {"name": "GOWC_GOD", "description": "Keep Kratos invincible"},
                {"name": "GOWC_HEADLESS", "description": "Run with null backend"},
            ]
            (tmp_path / "env_catalog.json").write_text(
                json.dumps(catalog), encoding="utf-8"
            )
            with mock.patch.object(cli, "_harness_dir", return_value=tmp_path):
                rc, data, _ = self._run_json(["env", "--grep", "null"])
                self.assertEqual(rc, 0)
                self.assertEqual(len(data["entries"]), 1)
                self.assertEqual(data["entries"][0]["name"], "GOWC_HEADLESS")

    def test_error_paths_and_quit(self) -> None:
        # Unknown protocol command -> exit 1
        rc, data, err = self._run_json(["raw", "does_not_exist"])
        self.assertEqual(rc, 1)
        self.assertFalse(data["ok"])
        self.assertIn("unknown command", data["error"])
        self.assertTrue(err.strip())

        # Missing subcommand -> exit 2
        rc, data, _ = self._run_json([], include_port=False)
        self.assertEqual(rc, 2)
        self.assertFalse(data["ok"])

        # Quit stops the server cleanly
        rc, data, _ = self._run_json(["quit"])
        self.assertEqual(rc, 0)
        self.assertTrue(data["ok"])

    def test_logs_follow_streams_text_until_interrupt(self) -> None:
        self.game.add_log("follow-line-alpha")

        def _stop_after_first(_sec: float) -> None:
            raise KeyboardInterrupt()

        with mock.patch.object(cli.time, "sleep", side_effect=_stop_after_first):
            rc, out, _ = self._run(["logs", "--follow"])
        self.assertEqual(rc, 0)
        self.assertIn("follow-line-alpha", out)

    def test_executable_launcher(self) -> None:
        launcher = os.path.join(_HARNESS_DIR, "gowc-harness")
        res = subprocess.run(
            [sys.executable, launcher, "--port", str(self.game.port), "ping"],
            cwd="/tmp",
            capture_output=True,
            text=True,
            timeout=5.0,
        )
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertTrue(json.loads(res.stdout)["pong"])

    def test_build_redirects_child_subprocess_stdout_to_stderr(self) -> None:
        # Finding #3: real child subprocess printing to fd 1 during `build` must not corrupt JSON stdout.
        script = (
            "import subprocess, sys, types\n"
            f"sys.path.insert(0, {_HARNESS_DIR!r})\n"
            "fake_runner = types.ModuleType('gowc_harness.runner')\n"
            "def _build(targets=('gow1',), jobs=None, verbose=False):\n"
            "    subprocess.run([sys.executable, '-c', \"print('[1/10] Building foo.cpp.obj')\"], check=True)\n"
            "    return 0\n"
            "fake_runner.build = _build\n"
            "sys.modules['gowc_harness.runner'] = fake_runner\n"
            "from gowc_harness import cli\n"
            "raise SystemExit(cli.main(['build', 'gow1']))\n"
        )
        res = subprocess.run(
            [sys.executable, "-c", script],
            capture_output=True,
            text=True,
            timeout=10.0,
        )
        self.assertEqual(res.returncode, 0, res.stderr)
        parsed = json.loads(res.stdout)
        self.assertTrue(parsed["ok"])
        self.assertEqual(parsed["targets"], ["gow1"])
        self.assertIn("[1/10] Building foo.cpp.obj", res.stderr)

    def test_run_does_not_connect_eagerly_before_scenario(self) -> None:
        # Finding #5: `run` must pass an unconnected client so scenarios with a launch block work.
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
            s.bind(("127.0.0.1", 0))
            free_port = s.getsockname()[1]

        seen_clients: list[object] = []
        fake_scenario = types.ModuleType("gowc_harness.scenario")

        def _fake_run_file(path: str, client, log=print) -> bool:
            seen_clients.append(client)
            self.assertIsNone(client._sock)
            return True

        fake_scenario.run_file = _fake_run_file  # type: ignore[attr-defined]
        with mock.patch.dict(sys.modules, {"gowc_harness.scenario": fake_scenario}):
            rc, data, _ = self._run_json(
                ["--port", str(free_port), "run", "launch_scen.json"],
                include_port=False,
            )
        self.assertEqual(rc, 0)
        self.assertTrue(data["passed"])
        self.assertEqual(len(seen_clients), 1)

    def test_symbol_offset_resolution_and_single_table_load_per_invocation(self) -> None:
        # Finding #6: symbol+offset / symbol-offset / addr+offset and single PE load per CLI call.
        load_count = 0
        fake_symbols = types.ModuleType("gowc_harness.symbols")

        class _FakeTable:
            def lookup(self, name: str):
                return {
                    "g_hero_hp": MEM_BASE + 256,
                    "ns::fn_target": MEM_BASE + 512,
                }.get(name)

            def find(self, text: str, limit: int = 50):
                return [("g_hero_hp", MEM_BASE + 256)]

            def nearest(self, a: int):
                return ("g_hero_hp", a - (MEM_BASE + 256))

        def _load(exe_path: str):
            nonlocal load_count
            load_count += 1
            return _FakeTable()

        fake_symbols.load = _load  # type: ignore[attr-defined]
        with mock.patch.dict(sys.modules, {"gowc_harness.symbols": fake_symbols}):
            # Poke ptr with 3 symbolic expressions -> table loaded ONCE.
            load_count = 0
            rc, data, _ = self._run_json(
                ["poke", "g_hero_hp+0x4", "ptr", "g_hero_hp+0x10", "ns::fn_target-8"]
            )
            self.assertEqual(rc, 0, data)
            self.assertEqual(load_count, 1)

            load_count = 0
            rc, data, _ = self._run_json(["peek", "g_hero_hp+0x4", "ptr", "--count", "2"])
            self.assertEqual(rc, 0, data)
            self.assertEqual(
                data["values"],
                [f"0x{MEM_BASE + 256 + 0x10:08x}", f"0x{MEM_BASE + 512 - 8:08x}"],
            )
            self.assertEqual(load_count, 1)

            # Numeric base+offset -> table NEVER loaded.
            load_count = 0
            rc, data, _ = self._run_json(
                ["peek", f"0x{MEM_BASE + 256:08x}+0x4", "ptr"]
            )
            self.assertEqual(rc, 0, data)
            self.assertEqual(data["values"], [f"0x{MEM_BASE + 256 + 0x10:08x}"])
            self.assertEqual(load_count, 0)

            # Call with symbolic addr and symbolic args -> table loaded ONCE.
            load_count = 0
            rc, data, _ = self._run_json(
                ["call", "ns::fn_target+4", "g_hero_hp+8", "ns::fn_target-4", "--ret", "u32"]
            )
            self.assertEqual(rc, 0, data)
            self.assertEqual(load_count, 1)

    def test_press_and_tap_wait_work_while_paused(self) -> None:
        # Finding #7: press --wait and tap --wait advance via step when paused.
        rc, p, _ = self._run_json(["pause"])
        self.assertEqual(rc, 0)
        t0 = p["tick"]

        rc, data, _ = self._run_json(["press", "cross", "--ticks", "4", "--wait"])
        self.assertEqual(rc, 0, data)
        self.assertEqual(data["tick"], t0 + 6)  # ticks + 2
        self.assertTrue(data["parked"])
        self.assertTrue(self.game.pad_scripts[-1]["append"])

        rc, data2, _ = self._run_json(["tap", "square:3", "wait:2", "circle:3", "--wait"])
        self.assertEqual(rc, 0, data2)
        self.assertEqual(data2["tick"], t0 + 6 + 8 + 2)
        self.assertTrue(data2["parked"])

    def test_shot_cleans_temp_bmp_on_conversion_failure(self) -> None:
        # Finding #17: corrupt BMP / conversion error must not leak <out>.tmp.bmp.
        with tempfile.TemporaryDirectory() as tmp:
            png_target = os.path.join(tmp, "shot.png")
            fake_png = types.ModuleType("gowc_harness.png")

            def _boom(bmp_path: str, png_path: str | None = None) -> str:
                raise ValueError("corrupt BMP")

            fake_png.bmp_to_png = _boom  # type: ignore[attr-defined]
            with mock.patch.dict(sys.modules, {"gowc_harness.png": fake_png}):
                rc, data, _ = self._run_json(["shot", "-o", png_target])
            self.assertEqual(rc, 1)
            self.assertFalse(data["ok"])
            self.assertIn("corrupt BMP", data["error"])
            self.assertEqual(os.listdir(tmp), [])

    def test_sym_find_rejects_non_positive_limit(self) -> None:
        # Finding #22: --limit -1 or 0 must fail with usage error (exit 2).
        for bad in ("-1", "0"):
            rc, data, _ = self._run_json(["sym", "--find", "hero", "--limit", bad])
            self.assertEqual(rc, 2)
            self.assertFalse(data["ok"])
            self.assertIn("--limit", data["error"])


if __name__ == "__main__":
    unittest.main()
