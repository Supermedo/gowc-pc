"""Unit tests for gowc_harness.mock_game (MockGame)."""
from __future__ import annotations

import json
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import PROTOCOL, paths
from gowc_harness.client import HarnessClient, HarnessError
from gowc_harness.mock_game import MEM_BASE, MEM_SIZE, MockGame


class TestMockGame(unittest.TestCase):
    def setUp(self) -> None:
        self.game = MockGame(port=0, game="gow1").start()

    def tearDown(self) -> None:
        self.game.stop()

    def test_ticks_advance_in_realtime_and_pause_step_wait(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            s1 = c.status()
            time.sleep(0.12)
            s2 = c.status()
            self.assertGreater(s2["tick"], s1["tick"])
            self.assertGreater(s2["frame"], s1["frame"])
            self.assertFalse(s2["paused"])
            self.assertFalse(s2["parked"])

            p = c.pause()
            self.assertTrue(p["paused"])
            self.assertTrue(p["parked"])
            paused_tick = p["tick"]

            time.sleep(0.08)
            self.assertEqual(c.status()["tick"], paused_tick)

            # Wait while paused fails immediately when target is not yet reached.
            with self.assertRaises(HarnessError) as ctx_wait:
                c.wait(ticks=5, timeout_ms=80)
            self.assertIn("cannot wait while the game is paused", str(ctx_wait.exception))
            self.assertEqual(c.status()["tick"], paused_tick)

            # Wait while paused succeeds if target is already reached.
            w_already = c.wait(until_tick=paused_tick, timeout_ms=80)
            self.assertFalse(w_already["timed_out"])
            self.assertEqual(w_already["tick"], paused_tick)

            # Step N ticks advances exactly N ticks and re-parks.
            st = c.step(7)
            self.assertEqual(st["tick"], paused_tick + 7)
            self.assertTrue(st["parked"])
            self.assertTrue(c.status()["paused"])

            # Resume lets wait succeed.
            r = c.resume()
            self.assertFalse(r["paused"])
            w_ok = c.wait(until_frame=r["frame"] + 3, timeout_ms=2000)
            self.assertFalse(w_ok["timed_out"])
            self.assertGreaterEqual(w_ok["frame"], r["frame"] + 3)

    def test_settings_real_names_enum_and_clamping(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            all_s = c.settings_get()["settings"]
            for key in (
                "Fullscreen",
                "TextureFilter",
                "Vibration",
                "BackgroundAudio",
                "WindowWidth",
                "WindowHeight",
                "UnlockedFPS",
                "MaxFPS",
                "RenderScale",
                "VSync",
                "AntiAliasing",
                "Upscaler",
                "UpscaleMode",
                "Sharpness",
            ):
                self.assertIn(key, all_s)

            self.assertEqual(c.settings_set("upscaler", "FSR")["value"], "FSR")
            self.assertEqual(c.settings_get("Upscaler")["settings"], {"Upscaler": "FSR"})

            self.assertEqual(
                c.settings_set("UpscaleMode", "UltraPerformance")["value"],
                "UltraPerformance",
            )
            self.assertEqual(c.settings_set("UpscaleMode", "DLAA")["value"], "Native")

            # Out-of-range values clamp to [lo, hi] like settings.cpp.
            self.assertEqual(c.settings_set("Sharpness", 99)["value"], 10)
            self.assertEqual(c.settings_set("Sharpness", -5)["value"], 0)

            # RenderScale updates window size.
            self.assertEqual(c.settings_set("RenderScale", 2)["value"], 2)
            st = c.status()
            self.assertEqual(st["window_w"], 2560)
            self.assertEqual(st["window_h"], 1440)

            with self.assertRaises(HarnessError):
                c.settings_get("NotARealSetting")

    def test_variables_and_logs(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            names = {v["name"] for v in c.var_list()["vars"]}
            self.assertTrue({"fixed_step", "mute_paused", "god", "magic"}.issubset(names))

            self.assertEqual(c.var_get("mute_paused")["value"], 1)
            self.assertEqual(c.var_set("fixed_step", 1)["value"], 1)
            self.assertEqual(c.var_get("fixed_step")["value"], 1)

            with self.assertRaises(HarnessError):
                c.var_get("nonexistent_var")

            tail1 = c.log_tail()
            self.assertGreaterEqual(len(tail1["lines"]), 1)
            nxt = tail1["next"]

            self.game.add_log("custom test log 1")
            self.game.add_log("custom test log 2")
            tail2 = c.log_tail(since=nxt, max=1)
            self.assertEqual(len(tail2["lines"]), 1)
            self.assertEqual(tail2["lines"][0]["text"], "custom test log 1")

            tail3 = c.log_tail(since=tail2["next"])
            self.assertEqual([l["text"] for l in tail3["lines"]], ["custom test log 2"])

    def test_memory_peek_poke_and_bounds(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            # Raw write / read
            c.mem_write(f"0x{MEM_BASE:08x}", "01020304")
            rd = c.mem_read(MEM_BASE, 4)
            self.assertEqual(rd["addr"], f"0x{MEM_BASE:08x}")
            self.assertEqual(rd["hex"], "01020304")

            # Big-endian default vs little-endian
            self.assertEqual(c.peek(MEM_BASE, "u32")["values"], [0x01020304])
            self.assertEqual(
                c.peek(MEM_BASE, "u32", endian="little")["values"], [0x04030201]
            )

            # Float, signed, ptr, cstr round trips
            c.poke(MEM_BASE + 32, "f32", [1.5, -2.25])
            vals = c.peek(MEM_BASE + 32, "f32", count=2)["values"]
            self.assertAlmostEqual(vals[0], 1.5, places=5)
            self.assertAlmostEqual(vals[1], -2.25, places=5)

            c.poke(MEM_BASE + 64, "s16", [-123, 456], endian="little")
            self.assertEqual(
                c.peek(MEM_BASE + 64, "s16", count=2, endian="little")["values"],
                [-123, 456],
            )

            c.poke(MEM_BASE + 96, "ptr", ["0x10a4f000"])
            self.assertEqual(
                c.peek(MEM_BASE + 96, "ptr")["values"], ["0x10a4f000"]
            )

            c.poke(MEM_BASE + 128, "cstr", "Kratos")
            self.assertEqual(c.peek(MEM_BASE + 128, "cstr")["value"], "Kratos")

            # Out-of-bounds errors
            with self.assertRaises(HarnessError):
                c.mem_read(0x10000000, 4)
            with self.assertRaises(HarnessError):
                c.mem_write(MEM_BASE + MEM_SIZE - 2, "aabbcc")
            with self.assertRaises(HarnessError):
                c.peek(MEM_BASE + MEM_SIZE, "u8")

    def test_screenshot_bmp_and_paused_frame_advance(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            shot1 = os.path.join(tmp, "shot1.bmp")
            shot2 = os.path.join(tmp, "shot2.bmp")
            with HarnessClient(port=self.game.port) as c:
                c.pause()
                r1 = c.screenshot(paths.to_game_path(shot1))
                self.assertEqual(r1["width"], 320)
                self.assertEqual(r1["height"], 180)
                self.assertTrue(c.status()["parked"])

                r2 = c.screenshot(paths.to_game_path(shot2))
                self.assertGreater(r2["frame"], r1["frame"])

            with open(shot1, "rb") as fh:
                data1 = fh.read()
            with open(shot2, "rb") as fh:
                data2 = fh.read()
            self.assertEqual(data1[:2], b"BM")
            bf_size, _, _, bf_off = struct.unpack("<IHHI", data1[2:14])
            bi_size, w, h, planes, bpp, comp = struct.unpack("<IiiHHI", data1[14:34])
            self.assertEqual(bf_size, len(data1))
            self.assertEqual(bf_off, 54)
            self.assertEqual((bi_size, w, h, planes, bpp, comp), (40, 320, 180, 1, 32, 0))
            self.assertEqual(len(data1), 54 + 320 * 180 * 4)
            self.assertNotEqual(data1[54:70], data2[54:70])

    def test_headless_screenshot_fails(self) -> None:
        headless = MockGame(port=0, headless=True).start()
        try:
            with HarnessClient(port=headless.port) as c:
                self.assertTrue(c.info()["headless"])
                self.assertFalse(c.status()["can_shoot"])
                with self.assertRaises(HarnessError):
                    c.screenshot()
        finally:
            headless.stop()

    def test_pad_scripts_and_hero_commands(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            c.pad("0+6:cross")
            c.pad("0+10:square", append=True)
            self.assertEqual(
                self.game.pad_scripts,
                [
                    {"script": "0+6:cross", "append": False},
                    {"script": "0+10:square", "append": True},
                ],
            )
            c.pad_clear()

            warp_reply = c.hero_warp(12.5, -4.0, 99.25)
            self.assertEqual(warp_reply["hero_pos"], [12.5, -4.0, 99.25])
            self.assertIs(warp_reply["queued"], True)
            set_reply = c.hero_set(health=42.0, magic=75.0, red_orbs=1234)
            self.assertEqual(set_reply["hero_health"], 42.0)
            self.assertEqual(set_reply["hero_health_max"], 100.0)
            self.assertEqual(set_reply["hero_magic"], 75.0)
            self.assertEqual(set_reply["hero_magic_max"], 100.0)
            self.assertEqual(set_reply["red_orbs"], 1234)
            self.assertEqual(set_reply["hero_rage"], 0.0)
            st = c.game_state()
            self.assertEqual(st["game"], "gow1")
            self.assertEqual(st["hero_pos"], [12.5, -4.0, 99.25])
            self.assertEqual(st["hero_health"], 42.0)
            self.assertEqual(st["hero_magic"], 75.0)
            self.assertEqual(st["red_orbs"], 1234)

    def test_malformed_json_keeps_connection_open(self) -> None:
        with socket.create_connection(("127.0.0.1", self.game.port), timeout=2.0) as s:
            s.sendall(b"{not valid json\n")
            line1 = s.recv(4096).decode("utf-8").strip()
            r1 = json.loads(line1)
            self.assertFalse(r1["ok"])
            self.assertTrue(r1["error"].startswith("bad request:"))

            s.sendall(b'{"id":7,"cmd":"ping"}\n')
            line2 = s.recv(4096).decode("utf-8").strip()
            r2 = json.loads(line2)
            self.assertEqual(r2, {"id": 7, "ok": True, "pong": True})

    def test_multiple_simultaneous_connections(self) -> None:
        c1 = HarnessClient(port=self.game.port).connect()
        c2 = HarnessClient(port=self.game.port).connect()
        try:
            # Hold c1 in a wait while c2 runs commands concurrently.
            c1_reply: list[dict] = []

            def _waiter() -> None:
                c1_reply.append(c1.wait(ticks=4, timeout_ms=2000))

            t = threading.Thread(target=_waiter)
            t.start()
            self.assertTrue(c2.ping()["pong"])
            self.assertEqual(c2.info()["protocol"], PROTOCOL)
            t.join(timeout=3.0)
            self.assertEqual(len(c1_reply), 1)
            self.assertFalse(c1_reply[0]["timed_out"])
        finally:
            c1.close()
            c2.close()

    def test_quit_stops_server(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            r = c.quit(code=0)
            self.assertTrue(r["ok"])
            self.assertEqual(r["code"], 0)
        deadline = time.monotonic() + 2.0
        while self.game.is_running() and time.monotonic() < deadline:
            time.sleep(0.02)
        self.assertFalse(self.game.is_running())

    def test_module_cli_entry_point(self) -> None:
        env = dict(os.environ)
        env["PYTHONPATH"] = _HARNESS_DIR + (
            os.pathsep + env["PYTHONPATH"] if env.get("PYTHONPATH") else ""
        )
        with subprocess.Popen(
            [sys.executable, "-m", "gowc_harness.mock_game", "--port", "0", "--game", "gow2"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            env=env,
        ) as proc:
            try:
                assert proc.stdout is not None
                banner = json.loads(proc.stdout.readline())
                self.assertEqual(banner["game"], "gow2")
                self.assertGreater(banner["port"], 0)
                with HarnessClient(port=banner["port"], timeout=3.0) as c:
                    self.assertEqual(c.info()["game"], "gow2")
                    c.quit()
                self.assertEqual(proc.wait(timeout=5.0), 0)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=2.0)

    # ------------------------------------------------------------------
    # Finding #18: one test per mock-vs-real C++ alignment row
    # ------------------------------------------------------------------

    def test_paused_launch_parks_at_tick_1(self) -> None:
        g = MockGame(port=0, paused=True).start()
        try:
            with HarnessClient(port=g.port) as c:
                st = c.status()
                self.assertTrue(st["paused"])
                self.assertTrue(st["parked"])
                self.assertEqual(st["tick"], 1)
        finally:
            g.stop()

    def test_row01_wait_while_paused_fails(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            c.pause()
            with self.assertRaises(HarnessError) as ctx:
                c.wait(ticks=1, timeout_ms=500)
            self.assertIn("cannot wait while the game is paused", str(ctx.exception))

    def test_row02_wait_multiple_keys_rejected(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.wait(ticks=1, frames=1)
            self.assertIn("exactly one", str(ctx.exception))

    def test_row03_fullscreen_is_json_bool(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            st = c.status()
            self.assertIs(st["fullscreen"], False)
            w = c.window(fullscreen=True)
            self.assertIs(w["fullscreen"], True)
            self.assertIs(c.status()["fullscreen"], True)

    def test_row04_settings_enum_names(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            all_s = c.settings_get()["settings"]
            self.assertEqual(all_s["Upscaler"], "Off")
            self.assertEqual(all_s["UpscaleMode"], "Quality")
            res = c.settings_set("Upscaler", 2)
            self.assertEqual(res["value"], "FSR")
            self.assertEqual(c.settings_get("Upscaler")["settings"], {"Upscaler": "FSR"})

    def test_row05_peek_has_no_addr_key(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            c.poke(MEM_BASE, "u32", [42])
            p_num = c.peek(MEM_BASE, "u32")
            self.assertNotIn("addr", p_num)
            self.assertEqual(p_num["values"], [42])

            c.poke(MEM_BASE + 16, "cstr", "hi")
            p_str = c.peek(MEM_BASE + 16, "cstr")
            self.assertNotIn("addr", p_str)
            self.assertEqual(p_str["value"], "hi")

    def test_row06_log_tail_since_beyond_head_returns_real_next(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            cur = c.log_tail()
            real_next = cur["next"]
            fut = c.log_tail(since=99999)
            self.assertEqual(fut["lines"], [])
            self.assertEqual(fut["next"], real_next)

    def test_row07_headless_window_and_status(self) -> None:
        headless = MockGame(port=0, headless=True).start()
        try:
            with HarnessClient(port=headless.port) as c:
                st = c.status()
                self.assertEqual(st["window_w"], 0)
                self.assertEqual(st["window_h"], 0)
                self.assertIs(st["fullscreen"], False)
                self.assertIs(st["focused"], False)

                win = c.window()
                self.assertEqual(win["window_w"], 0)
                self.assertEqual(win["window_h"], 0)
                self.assertIs(win["fullscreen"], False)
                self.assertIs(win["focused"], False)

                with self.assertRaises(HarnessError) as ctx:
                    c.window(width=800, height=600)
                self.assertIn("no window (headless)", str(ctx.exception))
        finally:
            headless.stop()

    def test_row08_mem_write_rejects_spaces_in_hex(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.mem_write(MEM_BASE, "de ad be ef")
            self.assertIn("bad hex", str(ctx.exception))

    def test_row09_screenshot_default_directory_beside_exe(self) -> None:
        with tempfile.TemporaryDirectory() as exe_dir, tempfile.TemporaryDirectory() as cwd_dir:
            g = MockGame(
                port=0,
                exe_path=os.path.join(exe_dir, "gow1.exe"),
                cwd=cwd_dir,
            ).start()
            try:
                with HarnessClient(port=g.port) as c:
                    r = c.screenshot()
                    host_path = paths.to_host_path(r["path"])
                    self.assertEqual(os.path.dirname(host_path), os.path.abspath(exe_dir))
                    self.assertTrue(os.path.isfile(host_path))
            finally:
                g.stop()

    def test_row10_pause_and_step_timeout_clear_step_budget(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            c.pause()
            # Timeout a huge step -> leftover _step_budget must be cleared to 0.
            c.step(100000, timeout_ms=0)
            self.assertEqual(self.game._step_budget, 0)
            # Setting a non-zero budget and calling pause clears it.
            with self.game._lock:
                self.game._step_budget = 50
            c.pause()
            self.assertEqual(self.game._step_budget, 0)

    def test_row11_input_mode_query_when_omitted(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            q0 = c.request("input_mode")
            self.assertIs(q0["script_only"], False)
            c.input_mode(True)
            q1 = c.request("input_mode")
            self.assertIs(q1["script_only"], True)

    def test_row12_settings_get_empty_name_errors(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.request("settings_get", name="")
            self.assertIn("unknown setting:", str(ctx.exception))

    def test_row13_var_set_bool_and_settings_set_float(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            r_var = c.request("var_set", name="god", value=True)
            self.assertEqual(r_var["value"], 1)
            r_var_f = c.request("var_set", name="god", value=False)
            self.assertEqual(r_var_f["value"], 0)
            r_set = c.request("settings_set", name="Sharpness", value=7.9)
            self.assertEqual(r_set["value"], 7)

    def test_row14_peek_non_finite_floats_are_null(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            # Big-endian f32 NaN (7fc00000) and +Inf (7f800000)
            c.mem_write(MEM_BASE, "7fc000007f800000")
            r32 = c.peek(MEM_BASE, "f32", count=2)
            self.assertEqual(r32["values"], [None, None])
            # Big-endian f64 -Inf (fff0000000000000)
            c.mem_write(MEM_BASE + 16, "fff0000000000000")
            r64 = c.peek(MEM_BASE + 16, "f64", count=1)
            self.assertEqual(r64["values"], [None])

    def test_row15_call_scalar_or_null_args_and_zero_addr_rejected(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            # null/omitted args
            self.assertEqual(c.request("call", addr=MEM_BASE)["ret"], 0)
            # scalar arg
            self.assertEqual(c.request("call", addr=MEM_BASE, args=42)["ret"], 42)
            # addr == 0 rejected
            with self.assertRaises(HarnessError) as ctx:
                c.call(0, [1])
            self.assertIn("not executable", str(ctx.exception))

    def test_row16_mem_zero_len_skips_range_check(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            rd = c.mem_read(0, 0)
            self.assertEqual(rd["hex"], "")
            wr = c.mem_write(0, "")
            self.assertEqual(wr["len"], 0)

    def test_row17_hero_validation_clamping_rage_and_gamesel(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            # Clamping and rage support + aligned keys
            r = c.request(
                "hero_set",
                health=999.0,
                magic=-10.0,
                red_orbs=999999,
                rage=150.0,
            )
            self.assertEqual(r["hero_health"], 100.0)
            self.assertEqual(r["hero_health_max"], 100.0)
            self.assertEqual(r["hero_magic"], 0.0)
            self.assertEqual(r["hero_magic_max"], 100.0)
            self.assertEqual(r["red_orbs"], 60000)
            self.assertEqual(r["hero_rage"], 100.0)

            # Non-finite rejected
            with self.assertRaises(HarnessError):
                c.request("hero_warp", x="nan", y=0, z=0)
            with self.assertRaises(HarnessError):
                c.request("hero_set", health="inf")

            # Missing hero fails
            self.game._hero_present = False
            with self.assertRaises(HarnessError) as ctx1:
                c.hero_warp(1.0, 2.0, 3.0)
            self.assertIn("no hero", str(ctx1.exception))
            with self.assertRaises(HarnessError) as ctx2:
                c.hero_set(health=50.0)
            self.assertIn("no hero", str(ctx2.exception))

        # gamesel registers no game commands
        gs = MockGame(port=0, game="gamesel").start()
        try:
            with HarnessClient(port=gs.port) as c:
                cmd_names = {entry["name"] for entry in c.help()["commands"]}
                self.assertNotIn("game_state", cmd_names)
                self.assertNotIn("hero_warp", cmd_names)
                self.assertNotIn("hero_set", cmd_names)
                with self.assertRaises(HarnessError):
                    c.game_state()
        finally:
            gs.stop()

    def test_row18_wire_framing_empty_line_non_scalar_id_and_oversized_line(self) -> None:
        def _recv_line(sock: socket.socket, buf: bytearray) -> dict:
            while b"\n" not in buf:
                chunk = sock.recv(65536)
                self.assertTrue(chunk, "unexpected EOF")
                buf.extend(chunk)
            nl = buf.index(b"\n")
            line = bytes(buf[:nl])
            del buf[: nl + 1]
            return json.loads(line.decode("utf-8"))

        with socket.create_connection(("127.0.0.1", self.game.port), timeout=5.0) as s:
            buf = bytearray()

            # 1. Empty line -> error
            s.sendall(b"\n")
            r_empty = _recv_line(s, buf)
            self.assertFalse(r_empty["ok"])
            self.assertEqual(r_empty["error"], "bad request: empty line")

            # 2. Non-scalar id -> error without echoing id
            s.sendall(b'{"id":[1,2],"cmd":"ping"}\n')
            r_id = _recv_line(s, buf)
            self.assertFalse(r_id["ok"])
            self.assertEqual(r_id["error"], "bad request: id must be a scalar")
            self.assertNotIn("id", r_id)

            # 3. Oversized (> 1 MiB) line produces ONE error and next line succeeds
            big = b'{"cmd":"ping","pad":"' + (b"x" * (1024 * 1024 + 2048)) + b'"}\n'
            s.sendall(big + b'{"id":9,"cmd":"ping"}\n')
            r_big = _recv_line(s, buf)
            self.assertFalse(r_big["ok"])
            self.assertEqual(r_big["error"], "bad request: line exceeds 1 MiB")
            r_next = _recv_line(s, buf)
            self.assertEqual(r_next, {"id": 9, "ok": True, "pong": True})

    def test_window_bounds_and_negative_clamping(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError):
                c.window(width=32, height=32)
            with self.assertRaises(HarnessError):
                c.window(width=20000, height=720)
            # Negative wait ticks / timeout_ms / log_tail max clamp to 0 without error.
            w = c.wait(ticks=-5, timeout_ms=-10)
            self.assertFalse(w["timed_out"])
            lt = c.log_tail(max=-5)
            self.assertEqual(lt["lines"], [])

    def test_v0115_settings_button_icons_and_fps_limit(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            res = c.request("settings_get")
            keys = res["settings"]
            self.assertEqual(len(keys), 37)
            for expected in (
                "ShowFPS",
                "FPSCounterSize",
                "HideCursor",
                "HUDOpacity",
                "TrophySound",
                "AutoQTE",
                "CheatHealth",
                "CheatMagic",
                "CheatRage",
                "OrbMultiplier",
                "WideScreen",
                "TextureDump",
                "Costume",
                "ExperimentalCameraWarned",
                "RenderHeight",
                "CameraFov",
                "CameraDistance",
                "PhotoMode",
                "ControlPreset",
                "CustomButtons",
                "CustomFlags",
                "VibrationStrength",
                "DLSSModel",
            ):
                self.assertIn(expected, keys)

            # Set and verify values & clamping
            c.request("settings_set", name="RenderHeight", value="1080")
            c.request("settings_set", name="ShowFPS", value="1")
            c.request("settings_set", name="FPSCounterSize", value="Medium")
            c.request("settings_set", name="VibrationStrength", value="Strong")
            c.request("settings_set", name="DLSSModel", value="K")
            c.request("settings_set", name="CameraFov", value="999")
            c.request("settings_set", name="CameraDistance", value="10")
            c.request("settings_set", name="ControlPreset", value="Modern")

            got = c.request("settings_get")["settings"]
            self.assertEqual(got["RenderHeight"], 1080)
            self.assertEqual(got["ShowFPS"], 1)
            self.assertEqual(got["FPSCounterSize"], "Medium")
            self.assertEqual(got["VibrationStrength"], "Strong")
            self.assertEqual(got["DLSSModel"], "K")
            self.assertEqual(got["CameraFov"], 150)
            self.assertEqual(got["CameraDistance"], 80)
            self.assertEqual(got["ControlPreset"], "Modern")

            # button_icons command and fps_limit runtime var
            bi = c.request("button_icons")
            self.assertTrue(bi["ok"])
            self.assertEqual(bi["mode"], "auto")
            self.assertIn(bi["shown"], ("xbox", "ps", "kb"))
            bi2 = c.request("button_icons", mode="ps")
            self.assertEqual(bi2["mode"], "ps")
            self.assertEqual(bi2["shown"], "ps")

            v = c.request("var_set", name="fps_limit", value=120)
            self.assertEqual(v["value"], 120)
            vg = c.request("var_get", name="fps_limit")
            self.assertEqual(vg["value"], 120)


if __name__ == "__main__":
    unittest.main()
