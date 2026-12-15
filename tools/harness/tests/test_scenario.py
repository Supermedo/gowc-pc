"""Unit tests for gowc_harness.scenario (standard library only, no sibling dependencies)."""
from __future__ import annotations

import ast
import json
import os
import re
import shutil
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path
from typing import Any, Callable

# Ensure tools/harness is importable when running unittest from the repo root.
_HARNESS_DIR = Path(__file__).resolve().parents[1]
if str(_HARNESS_DIR) not in sys.path:
    sys.path.insert(0, str(_HARNESS_DIR))

from gowc_harness import paths, scenario  # noqa: E402

_SCENARIOS_DIR = _HARNESS_DIR / "scenarios"


# =============================================================================
# Test Fakes & Real PNG Builders (all 5 PNG filter types)
# =============================================================================


class FakeHarnessError(Exception):
    """Stand-in error raised by FakeClient when a command fails."""


class FakeClient:
    """Scripted fake client implementing only ``.request(cmd, **args)`` and ``.close()``."""

    def __init__(
        self,
        handlers: dict[str, Any] | None = None,
        *,
        port: int = 28771,
        ping_ok: bool = True,
    ) -> None:
        self.port = port
        self.ping_ok = ping_ok
        self.calls: list[tuple[str, dict[str, Any]]] = []
        self.closed_count = 0
        self._handlers: dict[str, Any] = dict(handlers or {})

    def close(self) -> None:
        self.closed_count += 1

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        self.calls.append((cmd, dict(args)))
        if cmd == "ping" and "ping" not in self._handlers:
            if not self.ping_ok:
                raise FakeHarnessError("connection refused")
            return {"ok": True, "pong": True}

        if cmd not in self._handlers:
            raise FakeHarnessError(f"unexpected command: {cmd}")

        handler = self._handlers[cmd]
        if callable(handler):
            res = handler(args)
        elif isinstance(handler, list):
            if not handler:
                raise FakeHarnessError(f"no more scripted replies for {cmd}")
            res = handler.pop(0)
        else:
            res = handler

        if isinstance(res, Exception):
            raise res
        return dict(res)


class FakeRunner:
    """Injected stand-in for gowc_harness.runner."""

    def __init__(self, initially_running: dict[str, Any] | None = None) -> None:
        self._running = initially_running
        self.events: list[tuple[str, dict[str, Any]]] = []

    def running(self, port: int = 28771) -> dict[str, Any] | None:
        self.events.append(("running", {"port": port}))
        return self._running

    def stop(self, port: int = 28771, force: bool = False) -> bool:
        self.events.append(("stop", {"port": port, "force": force}))
        self._running = None
        return True

    def launch(self, **kwargs: Any) -> dict[str, Any]:
        self.events.append(("launch", dict(kwargs)))
        self._running = {
            "pid": 4321,
            "port": kwargs.get("port", 28771),
            "game": kwargs.get("game", "gow1"),
        }
        return self._running


class FakePng:
    """Injected stand-in for gowc_harness.png that copies pre-built PNG bytes."""

    def __init__(self, png_bytes_provider: Callable[[str, str], bytes]) -> None:
        self._provider = png_bytes_provider
        self.calls: list[tuple[str, str | None]] = []

    def bmp_to_png(self, bmp_path: str, png_path: str | None = None) -> str:
        self.calls.append((bmp_path, png_path))
        assert png_path is not None
        Path(png_path).write_bytes(self._provider(bmp_path, png_path))
        return png_path


class FakeSymbolTable:
    def __init__(self, table: dict[str, int]) -> None:
        self._table = table
        self.lookups: list[str] = []

    def lookup(self, name: str) -> int | None:
        self.lookups.append(name)
        return self._table.get(name)


class FakeSymbols:
    _ADDR_OFFSET_RE = re.compile(r"^(.*?)\s*([+-])\s*(0[xX][0-9a-fA-F]+|\d+)$")

    def __init__(self, table: dict[str, int]) -> None:
        self._table = FakeSymbolTable(table)
        self.loaded_paths: list[str] = []

    def load(self, exe_path: str) -> FakeSymbolTable:
        self.loaded_paths.append(exe_path)
        return self._table

    def parse_address_spec(self, spec: Any) -> tuple[int | str, int]:
        if isinstance(spec, bool):
            raise ValueError("address must not be a boolean")
        if isinstance(spec, int):
            if spec < 0:
                raise ValueError(f"address must be non-negative: {spec}")
            return spec, 0
        if not isinstance(spec, str) or not spec.strip():
            raise ValueError(f"invalid address: {spec!r}")
        text = spec.strip()
        base_str, offset = text, 0
        m = self._ADDR_OFFSET_RE.match(text)
        if m and m.group(1).strip():
            base_str = m.group(1).strip()
            offset = (1 if m.group(2) == "+" else -1) * int(m.group(3), 0)
        try:
            if base_str.isascii():
                base_int = int(base_str, 0)
                if base_int + offset < 0:
                    raise ValueError(f"negative resolved address: {spec!r}")
                return base_int, offset
        except ValueError as exc:
            if "negative resolved address" in str(exc):
                raise
        return base_str, offset

    def resolve_address(self, spec: Any, get_table: Callable[[], FakeSymbolTable]) -> int:
        base, offset = self.parse_address_spec(spec)
        if isinstance(base, str):
            resolved = get_table().lookup(base)
            if resolved is None:
                raise LookupError(f"unknown symbol: {base}")
            base = resolved
        addr = base + offset
        if addr < 0:
            raise ValueError(f"negative resolved address: {spec!r}")
        return addr


class FakeClock:
    def __init__(self, start: float = 100.0) -> None:
        self.now = start
        self.sleeps: list[float] = []

    def time(self) -> float:
        return self.now

    def sleep(self, dt: float) -> None:
        self.sleeps.append(dt)
        self.now += dt


def _png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def build_test_png(
    width: int,
    height: int,
    pixels: bytes,
    *,
    color_type: int = 2,
    filter_types: list[int] | None = None,
) -> bytes:
    """Build a valid 8-bit non-interlaced PNG using specified per-row filter types (0..4)."""
    channels = {0: 1, 2: 3, 6: 4}[color_type]
    stride = width * channels
    assert len(pixels) == height * stride
    if filter_types is None:
        filter_types = [0] * height

    raw_scanlines = bytearray()
    prev = bytes(stride)
    for row in range(height):
        ft = filter_types[row % len(filter_types)]
        cur = pixels[row * stride : (row + 1) * stride]
        raw_scanlines.append(ft)
        if ft == 0:
            raw_scanlines.extend(cur)
        elif ft == 1:
            for i in range(stride):
                left = cur[i - channels] if i >= channels else 0
                raw_scanlines.append((cur[i] - left) & 0xFF)
        elif ft == 2:
            for i in range(stride):
                raw_scanlines.append((cur[i] - prev[i]) & 0xFF)
        elif ft == 3:
            for i in range(stride):
                left = cur[i - channels] if i >= channels else 0
                raw_scanlines.append((cur[i] - ((left + prev[i]) >> 1)) & 0xFF)
        elif ft == 4:
            for i in range(stride):
                left = cur[i - channels] if i >= channels else 0
                up = prev[i]
                up_left = prev[i - channels] if i >= channels else 0
                raw_scanlines.append((cur[i] - _paeth(left, up, up_left)) & 0xFF)
        else:
            raise ValueError(f"bad filter {ft}")
        prev = cur

    ihdr = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    idat = zlib.compress(bytes(raw_scanlines))
    return (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", idat)
        + _png_chunk(b"IEND", b"")
    )


# =============================================================================
# Tests
# =============================================================================


class TestJsoncLoading(unittest.TestCase):
    def test_comments_and_trailing_commas(self) -> None:
        raw = """
        {
          // line comment with "quotes" and , commas
          "name": "http://not-a-comment // still inside string",
          /* block comment
             spanning lines */
          "steps": [
            { "cmd": "ping", "expect": { "pong": true, }, },
          ],
        }
        """
        data = scenario.parse_jsonc(raw)
        self.assertEqual(data["name"], "http://not-a-comment // still inside string")
        self.assertEqual(len(data["steps"]), 1)
        self.assertTrue(data["steps"][0]["expect"]["pong"])

    def test_unterminated_block_comment_raises(self) -> None:
        with self.assertRaises(ValueError):
            scenario.parse_jsonc('{"name": "x" /* unterminated')


class TestValidation(unittest.TestCase):
    def test_valid_comprehensive_scenario(self) -> None:
        sc = {
            "name": "full feature check",
            "game": "gow1",
            "launch": {
                "level": "athn01a",
                "headless": False,
                "fixed_step": True,
                "env": {"GOWC_GOD": "1"},
                "paused": False,
                "restart": True,
                "timeout": 180,
            },
            "defaults": {"timeout_ms": 30000, "every_ms": 200, "max_diff": 0.02},
            "vars": {"threshold": 10},
            "steps": [
                {"wait": {"frames": 60}},
                {"until": {"cmd": "game_state", "expect": {"hero_present": True}}, "timeout_ms": 5000, "every_ms": 100},
                {"pause": True},
                {"cmd": "game_state", "save": {"start_pos": "hero_pos", "hp": "hero_health"}},
                {"press": ["cross"], "ticks": 6},
                {"tap": ["down", ["cross", "r1"], {"buttons": "circle", "ticks": 5, "gap": 3}]},
                {"pad": "0+120:ls_up", "append": True},
                {"step": 130},
                {"shot": "after_walk", "compare": {"to": "refs/walk.png", "max_diff": 0.02}},
                {"peek": {"addr": "g_0053aaa4+0x5c", "type": "f32"}, "expect": {"values[0]": {">=": 0}}},
                {"poke": {"addr": "0x1053aaa4", "type": "u32", "values": [1]}},
                {"mem": {"addr": "g_0053aaa4", "len": 16}},
                {"mem": {"addr": "0x1053aaa4", "hex": "deadbeef"}},
                {"set": {"VSync": 0}},
                {"var": {"god": 1}},
                {"log": "contains", "text": "[rsx] flip", "since_start": True},
                {"log": "regex", "pattern": "flip \\d+", "since_last": True},
                {"sleep_ms": 50},
                {"repeat": {"times": 2, "as": "i", "steps": [{"step": 1}]}},
                {"if": {"cmd": "status", "expect": {"paused": True}}, "then": [{"resume": True}], "else": [{"comment": "ok"}]},
                {"comment": "done"},
            ],
            "finally": [{"resume": True}],
            "stop": True,
        }
        self.assertEqual(scenario.validate(sc), [])

    def test_invalid_cases(self) -> None:
        bad_cases: list[tuple[str, Any, str]] = [
            ("not_dict", ["steps"], "JSON object"),
            ("missing_steps", {"name": "x"}, "missing required field 'steps'"),
            ("empty_steps", {"steps": []}, "must not be empty"),
            ("unknown_top_key", {"steps": [{"comment": "a"}], "bogus": 1}, "unknown top-level field"),
            ("unknown_step_kind", {"steps": [{"teleport": 1}]}, "unknown or missing step kind"),
            ("ambiguous_step", {"steps": [{"cmd": "ping", "step": 5}]}, "ambiguous step"),
            ("bad_expect_op", {"steps": [{"cmd": "ping", "expect": {"pong": {"gt": 0}}}]}, "unknown expectation operator"),
            ("empty_expect_op", {"steps": [{"cmd": "ping", "expect": {"pong": {}}}]}, "cannot be empty"),
            ("bad_path", {"steps": [{"cmd": "ping", "expect": {"a..b": 1}}]}, "invalid path"),
            ("bad_regex", {"steps": [{"cmd": "info", "expect": {"game": {"matches": "[unclosed"}}}]}, "invalid regex"),
            ("bad_approx", {"steps": [{"cmd": "info", "expect": {"pid": {"approx": [1]}}}]}, "must be [value, tolerance]"),
            ("neg_approx_tol", {"steps": [{"cmd": "info", "expect": {"pid": {"approx": [1, -0.1]}}}]}, "tolerance must be >= 0"),
            ("bad_len", {"steps": [{"cmd": "info", "expect": {"vars": {"len": -1}}}]}, "non-negative int"),
            ("bad_save_name", {"steps": [{"cmd": "info", "save": {"1bad": "pid"}}]}, "invalid variable name"),
            ("wait_two_modes", {"steps": [{"wait": {"ticks": 10, "frames": 5}}]}, "exactly one of"),
            ("step_zero", {"steps": [{"step": 0}]}, "integer >= 1"),
            ("peek_bad_type", {"steps": [{"peek": {"addr": "0x1000", "type": "f128"}}]}, "peek.type"),
            ("mem_both_len_hex", {"steps": [{"mem": {"addr": "0x1000", "len": 4, "hex": "0011"}}]}, "exactly one of 'len'"),
            ("mem_odd_hex", {"steps": [{"mem": {"addr": "0x1000", "hex": "abc"}}]}, "even number of hex"),
            ("log_both_since", {"steps": [{"log": "contains", "text": "x", "since_start": True, "since_last": True}]}, "cannot set both"),
            ("until_no_expect", {"steps": [{"until": {"cmd": "status"}}]}, "requires an 'expect'"),
            ("shot_parent_traversal", {"steps": [{"shot": "../escape"}]}, "without '..'"),
            ("launch_bad_port", {"launch": {"port": 99999}, "steps": [{"comment": "x"}]}, "launch.port"),
            ("if_no_then", {"steps": [{"if": {"cmd": "status"}}]}, "requires a 'then'"),
            ("cmd_reserved_id", {"steps": [{"cmd": "ping", "args": {"id": 99}}]}, "reserved wire field 'id'"),
            ("cmd_reserved_cmd", {"steps": [{"cmd": "ping", "args": {"cmd": "quit"}}]}, "reserved wire field 'cmd'"),
            (
                "until_reserved_id",
                {"steps": [{"until": {"cmd": "status", "args": {"id": 1}, "expect": {"paused": False}}}]},
                "reserved wire field 'id'",
            ),
            (
                "if_reserved_id",
                {"steps": [{"if": {"cmd": "status", "args": {"id": 1}}, "then": [{"comment": "ok"}]}]},
                "reserved wire field 'id'",
            ),
        ]
        for label, bad_sc, expected_substr in bad_cases:
            with self.subTest(label=label):
                errs = scenario.validate(bad_sc)
                self.assertTrue(errs, f"expected errors for {label}")
                joined = "\n".join(errs)
                self.assertIn(expected_substr, joined, f"{label}: got {errs!r}")

    def test_run_refuses_invalid_scenario(self) -> None:
        logs: list[str] = []
        client = FakeClient()
        ok = scenario.run({"steps": [{"unknown": 1}]}, client, log=logs.append)
        self.assertFalse(ok)
        self.assertEqual(client.calls, [])
        self.assertTrue(any("invalid scenario" in line for line in logs))


class TestExpectationsAndVars(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.mkdtemp(prefix="gowc_scen_test_")

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_all_expect_operators_and_paths(self) -> None:
        reply = {
            "ok": True,
            "game": "gow1",
            "level": "athn02a",
            "hero_present": True,
            "hero_health": 75.5,
            "hero_pos": [10.0, 2.5, -40.25],
            "vars": [{"name": "fixed_step", "value": 1}, {"name": "god", "value": 0}],
            "matrix": [[1, 2], [3, 4]],
            "tag": "$literal",
        }
        client = FakeClient({"game_state": reply})
        sc = {
            "name": "expect ops",
            "vars": {"ref_z": -40.25, "tol": 0.5},
            "steps": [
                {
                    "cmd": "game_state",
                    "expect": {
                        "game": "gow1",
                        "hero_present": {"==": True, "!=": 1},  # bool != int
                        "hero_health": {">": 0, ">=": 75.5, "<": 100, "<=": 75.5},
                        "level": {"in": ["athn01a", "athn02a"], "contains": "02a", "matches": r"^athn\d+[a-z]$"},
                        "hero_pos[2]": {"approx": ["$ref_z", "$tol"]},
                        "hero_pos[-1]": -40.25,
                        "vars[0].name": "fixed_step",
                        "vars": {"len": 2},
                        "hero_pos": {"len": {">=": 3, "<": 5}, "contains": 2.5},
                        "matrix[1][0]": 3,
                        "tag": "$$literal",
                    },
                    "save": {
                        "saved_pos": "hero_pos",
                        "saved_var0": "vars[0]",
                    },
                }
            ],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp)
        self.assertTrue(ok, "\n".join(logs))

    def test_failed_expectation_logs_path_actual_and_expectation(self) -> None:
        client = FakeClient({"game_state": {"ok": True, "hero_health": 0}})
        sc = {
            "name": "fail msg",
            "steps": [{"cmd": "game_state", "expect": {"hero_health": {">": 10}}}],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp)
        self.assertFalse(ok)
        fail_line = next(line for line in logs if "FAIL" in line)
        self.assertIn("hero_health", fail_line)
        self.assertIn("0", fail_line)
        self.assertIn("10", fail_line)

    def test_save_and_typed_substitution_and_escaping(self) -> None:
        received: list[dict[str, Any]] = []

        def handle_warp(args: dict[str, Any]) -> dict[str, Any]:
            received.append(args)
            return {"ok": True, "hero_pos": [args["x"], args["y"], args["z"]]}

        client = FakeClient(
            {
                "game_state": [
                    {"ok": True, "hero_pos": [1.5, 2.5, 3.5], "hero_health": 100},
                    {"ok": True, "hero_pos": [1.5, 2.5, 9.5], "hero_health": 100},
                ],
                "hero_warp": handle_warp,
                "echo": lambda args: {"ok": True, "got": args},
            }
        )
        sc = {
            "name": "vars and sub",
            "steps": [
                {"cmd": "game_state", "save": {"pos": "hero_pos", "hp": "hero_health"}},
                {
                    "cmd": "hero_warp",
                    "args": {"x": "$pos[0]", "y": "$pos[1]", "z": 9.5},
                },
                {
                    "cmd": "echo",
                    "args": {"raw_pos": "$pos", "escaped": "$$pos", "hp_val": "$hp"},
                    "expect": {
                        "got.escaped": "$$pos",
                        "got.hp_val": 100,
                        "got.raw_pos[2]": 3.5,
                    },
                },
                {
                    "cmd": "game_state",
                    "expect": {"hero_pos[2]": {"!=": "$pos[2]"}},
                },
            ],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp)
        self.assertTrue(ok, "\n".join(logs))
        # Ensure whole-string "$pos[0]" preserved float type rather than becoming str.
        self.assertIsInstance(received[0]["x"], float)
        self.assertEqual(received[0]["x"], 1.5)


class TestStepBehaviors(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.mkdtemp(prefix="gowc_scen_steps_")

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_until_succeeds_and_times_out_with_fake_clock(self) -> None:
        # Succeeds on 3rd attempt.
        clock = FakeClock(start=10.0)
        client = FakeClient(
            {
                "game_state": [
                    {"ok": True, "hero_present": False, "level": "boot"},
                    {"ok": True, "hero_present": False, "level": "load"},
                    {"ok": True, "hero_present": True, "level": "athn01a"},
                ]
            }
        )
        sc = {
            "name": "until ok",
            "steps": [
                {
                    "until": {"cmd": "game_state", "expect": {"hero_present": True}},
                    "timeout_ms": 5000,
                    "every_ms": 250,
                    "save": {"lvl": "level"},
                }
            ],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp, clock=clock.time, sleep=clock.sleep)
        self.assertTrue(ok, "\n".join(logs))
        self.assertEqual(clock.sleeps, [0.25, 0.25])

        report = json.loads((Path(self.tmp) / "until_ok" / "report.json").read_text(encoding="utf-8"))
        self.assertEqual(report["vars"]["lvl"], "athn01a")

        # Times out cleanly with last reason.
        clock2 = FakeClock(start=0.0)
        client2 = FakeClient({"game_state": lambda _a: {"ok": True, "hero_present": False}})
        sc2 = {
            "name": "until timeout",
            "steps": [
                {
                    "until": {"cmd": "game_state", "expect": {"hero_present": True}},
                    "timeout_ms": 600,
                    "every_ms": 250,
                }
            ],
        }
        logs2: list[str] = []
        ok2 = scenario.run(sc2, client2, log=logs2.append, out_dir=self.tmp, clock=clock2.time, sleep=clock2.sleep)
        self.assertFalse(ok2)
        self.assertAlmostEqual(clock2.now, 0.6, places=6)
        self.assertTrue(any("timed out" in line and "hero_present" in line for line in logs2))

    def test_until_allow_error_retries_transient_error(self) -> None:
        clock = FakeClock()
        client = FakeClient(
            {
                "game_state": [
                    FakeHarnessError("the game thread is not ticking"),
                    {"ok": True, "hero_present": True},
                ]
            }
        )
        sc = {
            "name": "until allow err",
            "steps": [
                {
                    "until": {
                        "cmd": "game_state",
                        "expect": {"hero_present": True},
                        "allow_error": True,
                    },
                    "timeout_ms": 2000,
                    "every_ms": 100,
                }
            ],
        }
        ok = scenario.run(sc, client, log=lambda _s: None, out_dir=self.tmp, clock=clock.time, sleep=clock.sleep)
        self.assertTrue(ok)
        self.assertEqual(clock.sleeps, [0.1])

    def test_press_paused_vs_running_and_tap(self) -> None:
        # Paused: press calls pad -> status -> step(ticks + 2).
        paused_client = FakeClient(
            {
                "pad": {"ok": True},
                "status": {"ok": True, "paused": True, "tick": 100},
                "step": {"ok": True, "tick": 108, "parked": True},
            }
        )
        sc_paused = {
            "name": "press paused",
            "steps": [{"press": ["cross"], "ticks": 6, "expect": {"tick": 108}}],
        }
        self.assertTrue(scenario.run(sc_paused, paused_client, log=lambda _s: None, out_dir=self.tmp))
        cmds = [(c, a) for c, a in paused_client.calls if c != "ping"]
        self.assertEqual(cmds[0], ("pad", {"script": "0+6:cross", "append": True}))
        self.assertEqual(cmds[1][0], "status")
        self.assertEqual(cmds[2], ("step", {"ticks": 8}))

        # Running: press calls pad(append=True by default) -> status -> wait(ticks + 2).
        running_client = FakeClient(
            {
                "pad": {"ok": True},
                "status": {"ok": True, "paused": False, "tick": 200},
                "wait": {"ok": True, "tick": 212, "frame": 212, "timed_out": False},
            }
        )
        sc_running = {
            "name": "press running",
            "steps": [
                {"press": ["ls_up", "r1"], "ticks": 10, "expect": {"tick": 212}},
                {"press": "circle", "ticks": 4, "wait": False, "append": False},
                {"tap": ["down", "cross"], "ticks": 4, "gap": 6},
            ],
        }
        self.assertTrue(scenario.run(sc_running, running_client, log=lambda _s: None, out_dir=self.tmp))
        non_ping = [(c, a) for c, a in running_client.calls if c != "ping"]
        self.assertEqual(non_ping[0], ("pad", {"script": "0+10:ls_up,r1", "append": True}))
        self.assertEqual(non_ping[2], ("wait", {"ticks": 12}))
        # Second press had wait=False and append=False -> only pad.
        self.assertEqual(non_ping[3], ("pad", {"script": "0+4:circle", "append": False}))
        # Tap compiled "0+4:down;10+4:cross" -> total 14 ticks + 2 = 16 ticks.
        self.assertEqual(non_ping[4], ("pad", {"script": "0+4:down;10+4:cross"}))
        self.assertEqual(non_ping[6], ("wait", {"ticks": 16}))

    def test_peek_poke_mem_with_symbol_resolution(self) -> None:
        fake_syms = FakeSymbols({"g_0053aaa4": 0x1053AAA4})
        game_exe = paths.to_game_path("/opt/gowc/gow1.exe")
        client = FakeClient(
            {
                "info": {"ok": True, "game": "gow1", "exe": game_exe},
                "peek": {"ok": True, "values": [42.0]},
                "poke": {"ok": True, "addr": "0x1053ab00", "len": 4},
                "mem_read": {"ok": True, "addr": "0x1053aaa4", "hex": "01020304"},
                "mem_write": {"ok": True, "addr": "0x1053aaa4", "len": 2},
            }
        )
        sc = {
            "name": "mem symbols",
            "steps": [
                {"peek": {"addr": "g_0053aaa4+0x5c", "type": "f32"}, "expect": {"values[0]": 42.0}},
                {"poke": {"addr": "g_0053aaa4+0x5c", "type": "f32", "values": [100.0]}},
                {"mem": {"addr": "g_0053aaa4", "len": 4}, "expect": {"hex": "01020304"}},
                {"mem": {"addr": "0x1053aaa4", "hex": "cafe"}},
            ],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, symbols=fake_syms, out_dir=self.tmp)
        self.assertTrue(ok, "\n".join(logs))
        # Symbol table was loaded once and cached across multiple steps.
        self.assertEqual(len(fake_syms.loaded_paths), 1)
        self.assertEqual(fake_syms.loaded_paths[0], paths.to_host_path(game_exe))
        peek_call = next(a for c, a in client.calls if c == "peek")
        self.assertEqual(peek_call["addr"], "0x1053ab00")

    def test_log_cursor_tracking_and_modes(self) -> None:
        client = FakeClient(
            {
                "log_tail": [
                    {
                        "ok": True,
                        "lines": [
                            {"seq": 1, "text": "[rsx] init"},
                            {"seq": 2, "text": "[rsx] flip frame=1"},
                        ],
                        "next": 3,
                    },
                    {
                        "ok": True,
                        "lines": [{"seq": 3, "text": "[game] level athn01a loaded"}],
                        "next": 4,
                    },
                    {
                        "ok": True,
                        "lines": [{"seq": 4, "text": "[game] tick ok"}],
                        "next": 5,
                    },
                ]
            }
        )
        sc = {
            "name": "log tracking",
            "steps": [
                {"log": "contains", "text": "[rsx] flip", "since_start": True},
                {"log": "regex", "pattern": r"level\s+athn\d+", "since_last": True},
                {"log": "not_contains", "text": "CRASH", "since_last": True},
            ],
        }
        ok = scenario.run(sc, client, log=lambda _s: None, out_dir=self.tmp)
        self.assertTrue(ok)
        tail_calls = [a for c, a in client.calls if c == "log_tail"]
        self.assertEqual(tail_calls[0], {"since": 0, "max": 2000})  # since_start sends since=0
        self.assertEqual(tail_calls[1], {"since": 3})
        self.assertEqual(tail_calls[2], {"since": 4})

    def test_set_var_allow_error_expect_error_repeat_if(self) -> None:
        client = FakeClient(
            {
                "settings_set": {"ok": True, "name": "VSync", "value": 0},
                "var_set": {"ok": True, "name": "god", "value": 1},
                "bad_cmd": [
                    FakeHarnessError("not supported in gow2"),
                    FakeHarnessError("transient oops"),
                ],
                "step": lambda a: {"ok": True, "tick": a["ticks"], "parked": True},
                "status": {"ok": True, "paused": True},
                "resume": {"ok": True, "paused": False},
            }
        )
        clock = FakeClock()
        sc = {
            "name": "control flow",
            "steps": [
                {"set": {"VSync": 0}, "expect": {"value": 0}},
                {"var": {"god": 1}, "expect": {"value": 1}},
                {"cmd": "bad_cmd", "expect_error": "not supported"},
                {"cmd": "bad_cmd", "allow_error": True, "expect": {"ok": False}},
                {"sleep_ms": 25},
                {"repeat": {"times": 2, "as": "idx", "steps": [{"step": 5}]}},
                {
                    "if": {"cmd": "status", "expect": {"paused": True}},
                    "then": [{"resume": True}],
                    "else": [{"cmd": "never_called"}],
                },
            ],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp, clock=clock.time, sleep=clock.sleep)
        self.assertTrue(ok, "\n".join(logs))
        self.assertEqual(clock.sleeps, [0.025])
        step_calls = [a for c, a in client.calls if c == "step"]
        self.assertEqual(len(step_calls), 2)
        self.assertTrue(any(c == "resume" for c, _ in client.calls))

    def test_wait_timeout_and_if_var_else_branch(self) -> None:
        client = FakeClient(
            {
                "wait": [
                    {"ok": True, "tick": 10, "frame": 10, "timed_out": True},
                    {"ok": True, "tick": 10, "frame": 10, "timed_out": True},
                ],
                "ping": {"ok": True, "pong": True},
            }
        )
        # Timed out wait fails by default.
        ok1 = scenario.run(
            {"name": "wait fail", "steps": [{"wait": {"frames": 60}}]},
            client,
            log=lambda _s: None,
            out_dir=self.tmp,
        )
        self.assertFalse(ok1)

        # Timed out wait passes with allow_timeout=True; if on saved var takes else branch.
        sc2 = {
            "name": "wait allow and if else",
            "vars": {"flag": 0},
            "steps": [
                {"wait": {"frames": 60}, "allow_timeout": True, "expect": {"timed_out": True}},
                {
                    "if": {"expect": {"flag": 1}},
                    "then": [{"cmd": "never_called"}],
                    "else": [{"cmd": "ping", "expect": {"pong": True}}],
                },
            ],
        }
        ok2 = scenario.run(sc2, client, log=lambda _s: None, out_dir=self.tmp)
        self.assertTrue(ok2)

    def test_peek_missing_symbol_fails_clearly(self) -> None:
        fake_syms = FakeSymbols({})
        client = FakeClient({"info": {"ok": True, "exe": paths.to_game_path("/opt/gow1.exe")}})
        logs: list[str] = []
        ok = scenario.run(
            {"name": "missing sym", "steps": [{"peek": {"addr": "no_such_sym+0x4", "type": "u32"}}]},
            client,
            log=logs.append,
            symbols=fake_syms,
            out_dir=self.tmp,
        )
        self.assertFalse(ok)
        self.assertTrue(any("no_such_sym" in line for line in logs))


class TestPngDecoderAndShots(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.mkdtemp(prefix="gowc_scen_png_")

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_decode_all_five_png_filter_types(self) -> None:
        # 5x5 RGB image with varied gradients so every filter type (0..4) does real math.
        w, h = 5, 5
        pixels = bytearray()
        for y in range(h):
            for x in range(w):
                pixels.extend([(x * 53 + y * 19) & 0xFF, (x * 11 + y * 67) & 0xFF, (x * 37 + y * 41 + 9) & 0xFF])
        expected_bytes = bytes(pixels)

        # Test each individual filter type AND a mixed-filter PNG.
        for label, ftypes in [
            ("none_0", [0]),
            ("sub_1", [1]),
            ("up_2", [2]),
            ("avg_3", [3]),
            ("paeth_4", [4]),
            ("mixed_0_to_4", [0, 1, 2, 3, 4]),
        ]:
            with self.subTest(filter=label):
                png_path = Path(self.tmp) / f"{label}.png"
                png_path.write_bytes(build_test_png(w, h, expected_bytes, color_type=2, filter_types=ftypes))
                dw, dh, ch, decoded = scenario.decode_png(png_path)
                self.assertEqual((dw, dh, ch), (w, h, 3))
                self.assertEqual(decoded, expected_bytes)

    def test_png_crc_and_dimension_mismatch_errors(self) -> None:
        px_a = bytes([10, 20, 30] * 4)
        px_b = bytes([10, 20, 30] * 9)
        p_a = Path(self.tmp) / "a.png"
        p_b = Path(self.tmp) / "b.png"
        p_bad = Path(self.tmp) / "bad.png"
        good_bytes = build_test_png(2, 2, px_a)
        p_a.write_bytes(good_bytes)
        p_b.write_bytes(build_test_png(3, 3, px_b))
        # Flip one byte inside the IDAT CRC to force CRC mismatch.
        corrupt = bytearray(good_bytes)
        corrupt[-13] ^= 0xFF
        p_bad.write_bytes(bytes(corrupt))

        with self.assertRaises(scenario.ScenarioError):
            scenario.compare_pngs(p_a, p_b)
        with self.assertRaises(scenario.ScenarioError):
            scenario.decode_png(p_bad)

    def test_shot_compare_pass_fail_and_update(self) -> None:
        w, h = 4, 4
        # Base image: all RGB(100, 100, 100)
        base_px = bytes([100, 100, 100] * (w * h))
        # Slightly shifted: all RGB(105, 100, 100) -> mean abs diff = (5/3)/255 ~= 0.006536
        near_px = bytes([105, 100, 100] * (w * h))
        # Very different: all RGB(255, 0, 0) -> mean abs diff = (155+100+100)/(3*255) ~= 0.464
        far_px = bytes([255, 0, 0] * (w * h))

        ref_dir = Path(self.tmp) / "refs"
        ref_dir.mkdir()
        ref_path = ref_dir / "title.png"
        # Encode reference with Paeth filter (4), captured shot with Average filter (3)
        ref_path.write_bytes(build_test_png(w, h, base_px, filter_types=[4]))

        def run_shot(captured_png_bytes: bytes, compare_cfg: dict[str, Any]) -> tuple[bool, list[str]]:
            fake_png = FakePng(lambda _b, _p: captured_png_bytes)
            client = FakeClient(
                {"screenshot": {"ok": True, "path": "Z:\\tmp\\x.bmp", "width": w, "height": h, "frame": 12}}
            )
            sc = {
                "name": "shot test",
                "steps": [{"shot": "title", "compare": compare_cfg}],
            }
            logs: list[str] = []
            ok = scenario.run(
                sc,
                client,
                log=logs.append,
                png=fake_png,
                base_dir=self.tmp,
                out_dir=Path(self.tmp) / "out",
            )
            return ok, logs

        # 1. Within max_diff -> PASS
        ok, logs = run_shot(
            build_test_png(w, h, near_px, filter_types=[3]),
            {"to": "refs/title.png", "max_diff": 0.01},
        )
        self.assertTrue(ok, "\n".join(logs))

        # 2. Exceeds max_diff -> FAIL
        ok, logs = run_shot(
            build_test_png(w, h, far_px, filter_types=[1]),
            {"to": "refs/title.png", "max_diff": 0.02},
        )
        self.assertFalse(ok)
        self.assertTrue(any("differs from" in line for line in logs))

        # 3. Missing reference without update -> FAIL
        ok, logs = run_shot(
            build_test_png(w, h, base_px, filter_types=[2]),
            {"to": "refs/new_ref.png", "max_diff": 0.01},
        )
        self.assertFalse(ok)
        self.assertTrue(any("reference screenshot missing" in line for line in logs))
        self.assertFalse((ref_dir / "new_ref.png").exists())

        # 4. Missing reference with update=True -> writes reference & PASS
        ok, logs = run_shot(
            build_test_png(w, h, base_px, filter_types=[2]),
            {"to": "refs/new_ref.png", "max_diff": 0.01, "update": True},
        )
        self.assertTrue(ok, "\n".join(logs))
        self.assertTrue((ref_dir / "new_ref.png").exists())

        # 5. Missing reference with env GOWC_SCENARIO_UPDATE=1 -> writes reference & PASS
        old_env = os.environ.get("GOWC_SCENARIO_UPDATE")
        os.environ["GOWC_SCENARIO_UPDATE"] = "1"
        try:
            ok, logs = run_shot(
                build_test_png(w, h, base_px, filter_types=[0]),
                {"to": "refs/env_ref.png", "max_diff": 0.01},
            )
            self.assertTrue(ok, "\n".join(logs))
            self.assertTrue((ref_dir / "env_ref.png").exists())
        finally:
            if old_env is None:
                os.environ.pop("GOWC_SCENARIO_UPDATE", None)
            else:
                os.environ["GOWC_SCENARIO_UPDATE"] = old_env


class TestLifecycleLaunchFinallyStop(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.mkdtemp(prefix="gowc_scen_life_")

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_launch_restart_and_stop(self) -> None:
        runner = FakeRunner(initially_running={"pid": 999, "port": 28771})
        client = FakeClient({"status": {"ok": True, "tick": 5}})
        sc = {
            "name": "launch restart",
            "game": "gow1",
            "launch": {
                "level": "athn01a",
                "headless": True,
                "fixed_step": True,
                "env": {"GOWC_GOD": "1"},
                "paused": False,
                "restart": True,
                "timeout": 90,
                "size": "3440x1440",
            },
            "steps": [{"cmd": "status", "expect": {"tick": 5}}],
            "stop": True,
        }
        ok = scenario.run(sc, client, log=lambda _s: None, runner=runner, out_dir=self.tmp)
        self.assertTrue(ok)
        self.assertEqual(client.closed_count, 1)
        event_names = [e[0] for e in runner.events]
        self.assertEqual(event_names, ["stop", "launch", "stop"])
        launch_args = runner.events[1][1]
        self.assertEqual(launch_args["game"], "gow1")
        self.assertEqual(launch_args["level"], "athn01a")
        self.assertEqual(launch_args["env"], {"GOWC_GOD": "1"})
        self.assertTrue(launch_args["headless"])
        self.assertTrue(launch_args["fixed_step"])
        self.assertEqual(launch_args["timeout"], 90.0)
        self.assertEqual(launch_args["size"], "3440x1440")

    def test_launch_reuses_running_when_not_restart(self) -> None:
        runner = FakeRunner(initially_running={"pid": 111, "port": 28771, "game": "gow1", "responding": True})
        client = FakeClient({"ping": {"ok": True, "pong": True}})
        sc = {
            "name": "reuse running",
            "launch": {"game": "gow1", "restart": False},
            "steps": [{"cmd": "ping", "expect": {"pong": True}}],
        }
        ok = scenario.run(sc, client, log=lambda _s: None, runner=runner, out_dir=self.tmp)
        self.assertTrue(ok)
        self.assertEqual([e[0] for e in runner.events], ["running"])

    def test_attach_fails_clearly_when_no_game_answers(self) -> None:
        client = FakeClient(ping_ok=False)
        sc = {
            "name": "attach fail",
            "steps": [{"cmd": "status"}],
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, out_dir=self.tmp)
        self.assertFalse(ok)
        self.assertTrue(any("no running game answered" in line for line in logs))
        self.assertEqual([c for c, _ in client.calls], ["ping"])

    def test_finally_and_stop_run_on_failure_and_finally_errors_nonfatal(self) -> None:
        runner = FakeRunner()
        client = FakeClient(
            {
                "status": {"ok": True, "tick": 1},
                "resume": FakeHarnessError("already exiting"),
                "pad_clear": {"ok": True},
            }
        )
        sc = {
            "name": "fail cleanup",
            "launch": {"game": "gow1", "headless": True},
            "steps": [
                {"cmd": "status", "expect": {"tick": 999}},  # fails here
                {"cmd": "never_reached"},
            ],
            "finally": [
                {"cmd": "resume"},  # errors, logged as WARN, not fatal
                {"cmd": "pad_clear"},  # still runs after resume error
            ],
            "stop": True,
        }
        logs: list[str] = []
        ok = scenario.run(sc, client, log=logs.append, runner=runner, out_dir=self.tmp)
        self.assertFalse(ok)
        called_cmds = [c for c, _ in client.calls]
        self.assertEqual(called_cmds, ["status", "resume", "pad_clear"])
        self.assertEqual(runner.events[-1][0], "stop")
        self.assertTrue(any("WARN" in line and "resume" in line for line in logs))

        report = json.loads((Path(self.tmp) / "fail_cleanup" / "report.json").read_text(encoding="utf-8"))
        self.assertFalse(report["passed"])
        self.assertEqual(len(report["failures"]), 1)
        self.assertEqual(len(report["finally"]), 2)
        self.assertFalse(report["finally"][0]["ok"])
        self.assertTrue(report["finally"][1]["ok"])

    def test_continue_on_fail_runs_remaining_steps_but_returns_false(self) -> None:
        client = FakeClient(
            {
                "status": [
                    {"ok": True, "tick": 1},
                    {"ok": True, "tick": 2},
                ]
            }
        )
        sc = {
            "name": "continue fail",
            "steps": [
                {"cmd": "status", "expect": {"tick": 999}, "continue_on_fail": True},
                {"cmd": "status", "expect": {"tick": 2}},
            ],
        }
        ok = scenario.run(sc, client, log=lambda _s: None, out_dir=self.tmp)
        self.assertFalse(ok)
        self.assertEqual([c for c, _ in client.calls if c == "status"], ["status", "status"])

    def test_run_file_jsonc_and_cli_validate_only(self) -> None:
        sc_file = Path(self.tmp) / "sample.json"
        sc_file.write_text(
            """
            {
              // hand-written scenario
              "steps": [
                { "cmd": "ping", "expect": { "pong": true, }, },
              ],
            }
            """,
            encoding="utf-8",
        )
        client = FakeClient()
        ok = scenario.run_file(str(sc_file), client, log=lambda _s: None, out_dir=self.tmp)
        self.assertTrue(ok)
        self.assertTrue((Path(self.tmp) / "sample" / "report.json").exists())

        # CLI --validate-only
        self.assertEqual(scenario.main(["--validate-only", str(sc_file)]), 0)
        bad_file = Path(self.tmp) / "bad.json"
        bad_file.write_text('{"steps": [{"nope": 1}]}', encoding="utf-8")
        self.assertEqual(scenario.main(["--validate-only", str(bad_file)]), 1)


class TestReviewFindingRegressions(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.mkdtemp(prefix="gowc_scen_reg_")

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    # Finding #4: Python 3.9 compatibility of every module-level / runtime expression.
    def test_python39_ast_and_no_runtime_pep604_or_builtin_generics(self) -> None:
        src_path = Path(scenario.__file__).resolve()
        tree = ast.parse(src_path.read_text(encoding="utf-8"), filename=str(src_path), feature_version=(3, 9))

        runtime_generic_subscripts: list[str] = []
        runtime_type_unions: list[str] = []

        def walk(node: ast.AST, in_ann: bool = False) -> None:
            if not in_ann:
                if (
                    isinstance(node, ast.Subscript)
                    and isinstance(node.value, ast.Name)
                    and node.value.id in ("list", "dict", "tuple", "set", "frozenset", "type")
                ):
                    runtime_generic_subscripts.append(f"L{node.lineno}")
                if isinstance(node, ast.BinOp) and isinstance(node.op, ast.BitOr):
                    # Set unions are valid in 3.9; reject None or typing/type names in |.
                    sides = (node.left, node.right)
                    if any(
                        (isinstance(s, ast.Constant) and s.value is None)
                        or isinstance(s, ast.Subscript)
                        for s in sides
                    ):
                        runtime_type_unions.append(f"L{node.lineno}")
            for field, value in ast.iter_fields(node):
                child_ann = in_ann or field in ("annotation", "returns")
                if isinstance(value, list):
                    for item in value:
                        if isinstance(item, ast.AST):
                            walk(item, child_ann)
                elif isinstance(value, ast.AST):
                    walk(value, child_ann)

        walk(tree)
        self.assertEqual(runtime_generic_subscripts, [])
        self.assertEqual(runtime_type_unions, [])

    # Finding #6: $var+0xoffset resolution, symbols.parse_address_spec/resolve_address, negative address rejection.
    def test_resolve_addr_vars_offsets_and_negative_rejection(self) -> None:
        fake_syms = FakeSymbols({"g_0053aaa4": 0x1053AAA4, "g_low": 0x10})
        game_exe = paths.to_game_path("/opt/gowc/gow1.exe")
        client = FakeClient({"info": {"ok": True, "exe": game_exe}})
        ctx = scenario._RunContext(
            {
                "name": "addr test",
                "vars": {
                    "base": "0x10000000",
                    "int_base": 0x20000000,
                    "sym_base": "g_0053aaa4",
                    "small": "0x10",
                    "ptrs": ["0x10001000"],
                },
                "steps": [{"comment": "ok"}],
            },
            client,
            log=lambda _s: None,
            symbols=fake_syms,
            out_dir=self.tmp,
        )

        # Exact reproduction from report: "$base+0x10" with vars={"base": "0x10000000"}.
        self.assertEqual(ctx.resolve_addr("$base+0x10"), "0x10000010")
        self.assertEqual(ctx.resolve_addr("$int_base+0x20"), "0x20000020")
        self.assertEqual(ctx.resolve_addr("$ptrs[0]+0x10"), "0x10001010")
        self.assertEqual(ctx.resolve_addr("0x10000000+0x10"), "0x10000010")
        self.assertEqual(ctx.resolve_addr("1234"), "0x000004d2")
        self.assertEqual(ctx.resolve_addr(0x1053AAA4), "0x1053aaa4")
        # Numeric and numeric-$var lookups must not touch info/symbols.load.
        self.assertEqual(fake_syms.loaded_paths, [])

        # Symbol via $var and direct symbol+/-offset.
        self.assertEqual(ctx.resolve_addr("$sym_base+0x5c"), "0x1053ab00")
        self.assertEqual(ctx.resolve_addr("g_0053aaa4-4"), "0x1053aaa0")
        self.assertEqual(len(fake_syms.loaded_paths), 1)

        # Negative and malformed addresses must raise ScenarioError, never produce "0x-...".
        for bad in ("0x10-0x20", "$small-0x20", "g_low-0x20", -4, True, "", "²"):
            with self.subTest(bad=bad):
                with self.assertRaises(scenario.ScenarioError):
                    ctx.resolve_addr(bad)

    # Finding #14: launch.port retargets client; no reuse of wrong-game or unresponsive instances.
    def test_launch_port_retargets_client_and_guards_reuse(self) -> None:
        class SpyClient:
            def __init__(self, port: int) -> None:
                self.port = port
                self.closed_count = 0
                self.requests: list[tuple[int, str, dict[str, Any]]] = []

            def close(self) -> None:
                self.closed_count += 1

            def request(self, cmd: str, **args: Any) -> dict[str, Any]:
                self.requests.append((self.port, cmd, dict(args)))
                if cmd == "ping":
                    return {"ok": True, "pong": True}
                raise FakeHarnessError(f"unexpected: {cmd}")

        # 1. Exact reproduction from report: launch.port=28799 with SpyClient(28771), restart=True.
        spy = SpyClient(28771)
        runner = FakeRunner()
        ok = scenario.run(
            {
                "name": "port_test",
                "launch": {"game": "gow1", "port": 28799, "restart": True},
                "steps": [{"cmd": "ping", "expect": {"pong": True}}],
            },
            spy,
            log=lambda _s: None,
            runner=runner,
            out_dir=self.tmp,
        )
        self.assertTrue(ok)
        self.assertEqual(spy.port, 28799)
        self.assertGreaterEqual(spy.closed_count, 1)
        self.assertEqual(spy.requests, [(28799, "ping", {})])
        launch_ev = next(a for name, a in runner.events if name == "launch")
        self.assertEqual(launch_ev["port"], 28799)

        # 2. Reuse path also retargets client.port to launch.port.
        spy2 = SpyClient(28771)
        runner2 = FakeRunner(
            initially_running={"pid": 222, "port": 28799, "game": "gow1", "responding": True}
        )
        ok2 = scenario.run(
            {
                "name": "port_reuse",
                "launch": {"game": "gow1", "port": 28799, "restart": False},
                "steps": [{"cmd": "ping"}],
            },
            spy2,
            log=lambda _s: None,
            runner=runner2,
            out_dir=self.tmp,
        )
        self.assertTrue(ok2)
        self.assertEqual(spy2.port, 28799)
        self.assertEqual(spy2.closed_count, 1)
        self.assertEqual(spy2.requests, [(28799, "ping", {})])
        self.assertEqual([e[0] for e in runner2.events], ["running"])

        # 3. Fake client without a 'port' attribute is left alone.
        class PortlessClient:
            def __init__(self) -> None:
                self.calls: list[str] = []

            def request(self, cmd: str, **args: Any) -> dict[str, Any]:
                del args
                self.calls.append(cmd)
                return {"ok": True, "pong": True}

        portless = PortlessClient()
        runner3 = FakeRunner()
        ok3 = scenario.run(
            {
                "name": "portless",
                "launch": {"game": "gow1", "port": 28799, "restart": True},
                "steps": [{"cmd": "ping"}],
            },
            portless,
            log=lambda _s: None,
            runner=runner3,
            out_dir=self.tmp,
        )
        self.assertTrue(ok3)
        self.assertFalse(hasattr(portless, "port"))
        self.assertEqual(portless.calls, ["ping"])

        # 4. restart=False does NOT reuse wrong game.
        runner_wrong = FakeRunner(
            initially_running={"pid": 333, "port": 28771, "game": "gow1", "responding": True}
        )
        ok4 = scenario.run(
            {
                "name": "wrong_game",
                "launch": {"game": "gow2", "restart": False},
                "steps": [{"cmd": "ping"}],
            },
            FakeClient(),
            log=lambda _s: None,
            runner=runner_wrong,
            out_dir=self.tmp,
        )
        self.assertTrue(ok4)
        self.assertEqual([e[0] for e in runner_wrong.events], ["running", "stop", "launch"])
        self.assertEqual(runner_wrong.events[2][1]["game"], "gow2")

        # 5. restart=False does NOT reuse unresponsive instance.
        runner_hung = FakeRunner(
            initially_running={"pid": 444, "port": 28771, "game": "gow1", "responding": False}
        )
        ok5 = scenario.run(
            {
                "name": "unresponsive",
                "launch": {"game": "gow1", "restart": False},
                "steps": [{"cmd": "ping"}],
            },
            FakeClient(),
            log=lambda _s: None,
            runner=runner_hung,
            out_dir=self.tmp,
        )
        self.assertTrue(ok5)
        self.assertEqual([e[0] for e in runner_hung.events], ["running", "stop", "launch"])

    # Finding #17: temporary .bmp cleaned up on conversion error.
    def test_shot_removes_temp_bmp_on_conversion_failure(self) -> None:
        class FailingPng:
            def bmp_to_png(self, bmp_path: str, png_path: str | None = None) -> str:
                del bmp_path, png_path
                raise ValueError("corrupt BMP")

        created_bmps: list[Path] = []

        def handle_shot(args: dict[str, Any]) -> dict[str, Any]:
            host_bmp = Path(paths.to_host_path(args["path"]))
            host_bmp.write_bytes(b"BMcorrupt")
            created_bmps.append(host_bmp)
            return {"ok": True, "path": args["path"], "width": 4, "height": 4, "frame": 1}

        client = FakeClient({"screenshot": handle_shot})
        ok = scenario.run(
            {"name": "shot fail cleanup", "steps": [{"shot": "broken"}]},
            client,
            log=lambda _s: None,
            png=FailingPng(),
            out_dir=self.tmp,
        )
        self.assertFalse(ok)
        self.assertEqual(len(created_bmps), 1)
        self.assertFalse(created_bmps[0].exists(), f"leaked temp BMP: {created_bmps[0]}")

        # keep_bmp=True preserves the BMP even when conversion fails.
        ok_keep = scenario.run(
            {"name": "shot fail keep", "steps": [{"shot": "kept", "keep_bmp": True}]},
            client,
            log=lambda _s: None,
            png=FailingPng(),
            out_dir=self.tmp,
        )
        self.assertFalse(ok_keep)
        self.assertEqual(len(created_bmps), 2)
        self.assertTrue(created_bmps[1].exists())

    # Finding #20: NaN fails approx; log since_start sends since=0; reserved wire keys rejected.
    def test_nan_fails_approx(self) -> None:
        # Exact reproduction from report.
        errs = scenario.check_expect({"x": {"approx": [10.0, 1.0]}}, {"x": float("nan")}, {})
        self.assertTrue(errs)
        # NaN target or NaN tolerance must also fail.
        self.assertTrue(scenario.check_expect({"x": {"approx": [float("nan"), 1.0]}}, {"x": 10.0}, {}))
        self.assertTrue(scenario.check_expect({"x": {"approx": [10.0, float("nan")]}}, {"x": 10.0}, {}))
        # Valid approx still passes.
        self.assertEqual(scenario.check_expect({"x": {"approx": [10.0, 1.0]}}, {"x": 10.5}, {}), [])

    def test_log_since_start_respects_explicit_max(self) -> None:
        client = FakeClient(
            {
                "log_tail": {
                    "ok": True,
                    "lines": [{"seq": 0, "text": "boot ok"}],
                    "next": 1,
                }
            }
        )
        ok = scenario.run(
            {
                "name": "log since_start max",
                "steps": [{"log": "contains", "text": "boot ok", "since_start": True, "max": 500}],
            },
            client,
            log=lambda _s: None,
            out_dir=self.tmp,
        )
        self.assertTrue(ok)
        tail_calls = [a for c, a in client.calls if c == "log_tail"]
        self.assertEqual(tail_calls, [{"since": 0, "max": 500}])

    def test_runtime_cmd_rejects_reserved_wire_keys(self) -> None:
        client = FakeClient({"ping": {"ok": True, "pong": True}})
        ctx = scenario._RunContext(
            {"name": "reserved", "steps": [{"comment": "ok"}]},
            client,
            log=lambda _s: None,
            out_dir=self.tmp,
        )
        with self.assertRaises(scenario.ScenarioError):
            scenario._step_cmd(ctx, {"cmd": "ping", "args": {"id": 99}})
        with self.assertRaises(scenario.ScenarioError):
            scenario._step_cmd(ctx, {"cmd": "ping", "args": {"cmd": "quit"}})


class TestExampleScenarios(unittest.TestCase):
    def test_all_example_scenarios_exist_and_validate(self) -> None:
        self.assertTrue(_SCENARIOS_DIR.is_dir(), f"missing {_SCENARIOS_DIR}")
        files = sorted(_SCENARIOS_DIR.glob("*.json"))
        self.assertGreaterEqual(len(files), 7, "expected at least 7 example scenarios")
        for f in files:
            with self.subTest(file=f.name):
                data = scenario.load_scenario(f)
                errs = scenario.validate(data)
                self.assertEqual(errs, [], f"{f.name} validation errors: {errs}")

    # Finding #9: screenshot_title.json handles can_shoot starting False after launch.
    def test_screenshot_title_example_waits_for_can_shoot(self) -> None:
        tmp = tempfile.mkdtemp(prefix="gowc_scen_shot_")
        try:
            clock = FakeClock()
            runner = FakeRunner()
            fake_png = FakePng(lambda _b, _p: build_test_png(2, 2, bytes([10, 20, 30] * 4)))
            client = FakeClient(
                {
                    "info": {"ok": True, "game": "gow1", "headless": False},
                    "status": [
                        {"ok": True, "can_shoot": False, "frame": 0},
                        {"ok": True, "can_shoot": False, "frame": 0},
                        {"ok": True, "can_shoot": True, "frame": 1},
                    ],
                    "wait": {"ok": True, "tick": 181, "frame": 181, "timed_out": False},
                    "screenshot": {"ok": True, "path": "Z:\\tmp\\title.bmp", "width": 1280, "height": 720, "frame": 182},
                }
            )
            logs: list[str] = []
            ok = scenario.run_file(
                _SCENARIOS_DIR / "screenshot_title.json",
                client,
                log=logs.append,
                runner=runner,
                png=fake_png,
                out_dir=tmp,
                clock=clock.time,
                sleep=clock.sleep,
            )
            self.assertTrue(ok, "\n".join(logs))
            status_calls = [c for c, _ in client.calls if c == "status"]
            self.assertEqual(len(status_calls), 3)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_gow1_new_game_example_runs_against_fake_client(self) -> None:
        tmp = tempfile.mkdtemp(prefix="gowc_scen_ng_")
        try:
            clock = FakeClock()
            runner = FakeRunner()
            fake_png = FakePng(lambda _b, _p: build_test_png(2, 2, bytes([50, 60, 70] * 4)))
            state = {
                "frame": 0,
                "tick": 0,
                "can_shoot_polls": 0,
                "flow": "boot",
                "level": "",
                "cross_count": 0,
                "movie_skips": 0,
                "start_pressed_while_playing": False,
            }

            def handle_status(_a: dict[str, Any]) -> dict[str, Any]:
                state["can_shoot_polls"] += 1
                return {
                    "ok": True,
                    "tick": state["tick"],
                    "frame": state["frame"],
                    "paused": False,
                    "can_shoot": state["can_shoot_polls"] >= 2,
                }

            def handle_game_state(_a: dict[str, Any]) -> dict[str, Any]:
                if state["flow"] == "boot":
                    state["flow"] = "menu"
                    state["level"] = "R_Shell"
                playing = state["flow"] == "playing"
                return {
                    "ok": True,
                    "game": "gow1",
                    "flow_state_name": state["flow"],
                    "level": state["level"],
                    "hero_present": playing,
                    "hero_health": 100.0 if playing else 0.0,
                    "hero_pos": [1.0, 2.0, 3.0] if playing else [0.0, 0.0, 0.0],
                }

            def handle_pad(a: dict[str, Any]) -> dict[str, Any]:
                script = a.get("script", "")
                if state["flow"] == "playing" and "start" in script:
                    state["start_pressed_while_playing"] = True
                if "cross" in script and state["flow"] == "menu":
                    state["cross_count"] += 1
                    if state["cross_count"] >= 2:
                        state["flow"] = "new_game"
                elif state["flow"] == "new_game" and ("start" in script or "cross" in script):
                    state["movie_skips"] += 1
                    if state["movie_skips"] >= 3:
                        state["flow"] = "playing"
                        state["level"] = "Athn01B"
                return {"ok": True}

            def handle_wait(a: dict[str, Any]) -> dict[str, Any]:
                state["frame"] += int(a.get("frames", 0))
                state["tick"] += int(a.get("ticks", a.get("frames", 0)))
                return {"ok": True, "tick": state["tick"], "frame": state["frame"], "timed_out": False}

            client = FakeClient(
                {
                    "input_mode": lambda a: {"ok": True, "script_only": a["script_only"]},
                    "status": handle_status,
                    "game_state": handle_game_state,
                    "pad": handle_pad,
                    "wait": handle_wait,
                    "screenshot": lambda _a: {
                        "ok": True,
                        "path": "Z:\\tmp\\ng.bmp",
                        "width": 1280,
                        "height": 720,
                        "frame": state["frame"] + 1,
                    },
                }
            )
            logs: list[str] = []
            ok = scenario.run_file(
                _SCENARIOS_DIR / "gow1_new_game.json",
                client,
                log=logs.append,
                runner=runner,
                png=fake_png,
                out_dir=tmp,
                clock=clock.time,
                sleep=clock.sleep,
            )
            self.assertTrue(ok, "\n".join(logs))
            self.assertFalse(state["start_pressed_while_playing"])
            self.assertEqual(runner.events[-1][0], "stop")
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_gow1_step_walk_example_runs_against_fake_client(self) -> None:
        tmp = tempfile.mkdtemp(prefix="gowc_scen_walk_")
        try:
            state = {"tick": 500, "paused": False, "pos": [10.0, 0.0, -5.0], "walking": False}

            def handle_pause(_a: dict[str, Any]) -> dict[str, Any]:
                state["paused"] = True
                return {"ok": True, "paused": True, "parked": True, "tick": state["tick"], "frame": 500}

            def handle_pad(a: dict[str, Any]) -> dict[str, Any]:
                if "ls_up" in a.get("script", ""):
                    state["walking"] = True
                return {"ok": True}

            def handle_step(a: dict[str, Any]) -> dict[str, Any]:
                ticks = int(a.get("ticks", 1))
                state["tick"] += ticks
                if state["walking"]:
                    state["pos"] = [state["pos"][0], state["pos"][1], state["pos"][2] + ticks * 0.1]
                return {"ok": True, "tick": state["tick"], "frame": 500 + ticks, "parked": True}

            def handle_resume(_a: dict[str, Any]) -> dict[str, Any]:
                state["paused"] = False
                return {"ok": True, "paused": False, "tick": state["tick"], "frame": state["tick"]}

            client = FakeClient(
                {
                    "input_mode": lambda a: {"ok": True, "script_only": a["script_only"]},
                    "pause": handle_pause,
                    "pad": handle_pad,
                    "pad_clear": {"ok": True},
                    "step": handle_step,
                    "resume": handle_resume,
                    "game_state": lambda _a: {
                        "ok": True,
                        "game": "gow1",
                        "flow_state_name": "playing",
                        "hero_present": True,
                        "hero_pos": list(state["pos"]),
                        "hero_health": 100.0,
                    },
                }
            )
            logs: list[str] = []
            ok = scenario.run_file(
                _SCENARIOS_DIR / "gow1_step_walk.json",
                client,
                log=logs.append,
                out_dir=tmp,
            )
            self.assertTrue(ok, "\n".join(logs))
            self.assertFalse(state["paused"])
            self.assertNotEqual(state["pos"], [10.0, 0.0, -5.0])
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_input_pause_step_example_runs_against_fake_client(self) -> None:
        tmp = tempfile.mkdtemp(prefix="gowc_scen_ex_")
        try:
            state = {"tick": 100, "paused": False}

            def handle_pause(_a: dict[str, Any]) -> dict[str, Any]:
                state["paused"] = True
                return {"ok": True, "paused": True, "parked": True, "tick": state["tick"], "frame": 50}

            def handle_step(a: dict[str, Any]) -> dict[str, Any]:
                state["paused"] = True
                state["tick"] += int(a.get("ticks", 1))
                return {"ok": True, "tick": state["tick"], "frame": 50, "parked": True}

            client = FakeClient(
                {
                    "input_mode": lambda a: {"ok": True, "script_only": a["script_only"]},
                    "pause": handle_pause,
                    "step": handle_step,
                    "pad": {"ok": True},
                    "pad_clear": {"ok": True},
                    "resume": lambda _a: {"ok": True, "paused": False, "tick": state["tick"], "frame": 50},
                    "status": lambda _a: {
                        "ok": True,
                        "tick": state["tick"],
                        "frame": 50,
                        "paused": state["paused"],
                        "parked": state["paused"],
                    },
                }
            )
            logs: list[str] = []
            ok = scenario.run_file(
                _SCENARIOS_DIR / "input_pause_step.json",
                client,
                log=logs.append,
                out_dir=tmp,
            )
            self.assertTrue(ok, "\n".join(logs))
            # 100 + 10 (step) + 8 (press 6+2) + 1 (step) = 119
            self.assertEqual(state["tick"], 119)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
