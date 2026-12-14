"""Unit tests for raw keyboard and Xbox (XInput) input injection."""
from __future__ import annotations

import contextlib
import io
import json
import os
import sys
import tempfile
import unittest

_HARNESS_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_ROOT not in sys.path:
    sys.path.insert(0, _HARNESS_ROOT)

from gowc_harness import cli, input_inject, mcp_server, scenario
from gowc_harness.client import HarnessClient
from gowc_harness.mock_game import MockGame


def _run_cli(argv: list[str]) -> tuple[int, dict]:
    buf_out = io.StringIO()
    buf_err = io.StringIO()
    with contextlib.redirect_stdout(buf_out), contextlib.redirect_stderr(buf_err):
        rc = cli.main(argv)
    text = buf_out.getvalue().strip()
    return rc, json.loads(text) if text else {}


class TestKeyAndXpadParsing(unittest.TestCase):
    def test_key_names_aliases_and_vk_codes(self) -> None:
        self.assertEqual(input_inject.parse_key_token("F1"), 0x70)
        self.assertEqual(input_inject.parse_key_token("f12"), 0x7B)
        self.assertEqual(input_inject.parse_key_token("Enter"), 0x0D)
        self.assertEqual(input_inject.parse_key_token("return"), 0x0D)
        self.assertEqual(input_inject.parse_key_token("Esc"), 0x1B)
        self.assertEqual(input_inject.parse_key_token("escape"), 0x1B)
        self.assertEqual(input_inject.parse_key_token("Space"), 0x20)
        self.assertEqual(input_inject.parse_key_token("backspace"), 0x08)
        self.assertEqual(input_inject.parse_key_token("LShift"), 0xA0)
        self.assertEqual(input_inject.parse_key_token("left_ctrl"), 0xA2)
        self.assertEqual(input_inject.parse_key_token("comma"), 0xBC)
        self.assertEqual(input_inject.parse_key_token("semicolon"), 0xBA)
        self.assertEqual(input_inject.parse_key_token("w"), ord("W"))
        self.assertEqual(input_inject.parse_key_token("W"), ord("W"))
        # Single digit maps to ASCII digit key ('1' = 0x31), NOT VK 1 (Mouse1).
        self.assertEqual(input_inject.parse_key_token("1"), ord("1"))
        self.assertEqual(input_inject.parse_key_token("3"), ord("3"))
        # Explicit VK codes.
        self.assertEqual(input_inject.parse_key_token("#112"), 112)
        self.assertEqual(input_inject.parse_key_token("#0x70"), 0x70)
        self.assertEqual(input_inject.parse_key_token("0x70"), 0x70)
        self.assertEqual(input_inject.parse_key_token("vk112"), 112)
        self.assertEqual(input_inject.parse_key_token("vk_0x70"), 0x70)
        self.assertEqual(input_inject.parse_key_token("vk:13"), 13)
        self.assertEqual(input_inject.parse_key_token("112"), 112)
        self.assertEqual(input_inject.parse_key_token(0x70), 0x70)
        self.assertEqual(input_inject.parse_key_token("#1"), 1)

    def test_key_invalid_tokens(self) -> None:
        for bad in ("", "   ", "not_a_key", "#0", "#255", "0x0", "0x100", "999", 0, 255, True):
            with self.assertRaises(ValueError, msg=f"expected ValueError for {bad!r}"):
                input_inject.parse_key_token(bad)  # type: ignore[arg-type]

    def test_xpad_tokens(self) -> None:
        p = input_inject.parse_xpad_token("a")
        self.assertEqual(p["buttons"], {"a"})
        p = input_inject.parse_xpad_token("dpad_down")
        self.assertEqual(p["buttons"], {"down"})
        p = input_inject.parse_xpad_token("start")
        self.assertEqual(p["buttons"], {"menu"})
        p = input_inject.parse_xpad_token("back")
        self.assertEqual(p["buttons"], {"view"})
        p = input_inject.parse_xpad_token("lt")
        self.assertEqual(p["triggers"], {"lt": 255})
        p = input_inject.parse_xpad_token("rt=128")
        self.assertEqual(p["triggers"], {"rt": 128})
        p = input_inject.parse_xpad_token("ls_up")
        self.assertEqual(p["axes"], {"ly": 32767})
        p = input_inject.parse_xpad_token("lx=-16000")
        self.assertEqual(p["axes"], {"lx": -16000})

        r = input_inject.parse_xpad_token("lstick", for_release=True)
        self.assertEqual(r["fields"], {"lx", "ly"})

    def test_xpad_invalid_tokens(self) -> None:
        for bad in ("", "cross", "lt=256", "lt=-1", "lx=40000", "ry=-40000", "foo=1"):
            with self.assertRaises(ValueError, msg=f"expected ValueError for {bad!r}"):
                input_inject.parse_xpad_token(bad)

    def test_parse_raw_key_script_with_frames_vk_and_comments(self) -> None:
        script = "0+6:F1 # open menu\nf10+4:#112,Enter;t100+50:0x47,LShift # comment"
        steps = input_inject.parse_raw_script(script, "key")
        self.assertEqual(len(steps), 3)
        self.assertEqual(steps[0], {"unit": "ticks", "from": 0, "count": 6, "vks": [0x70]})
        self.assertEqual(steps[1], {"unit": "frames", "from": 10, "count": 4, "vks": [112, 0x0D]})
        self.assertEqual(steps[2], {"unit": "ms", "from": 100, "count": 50, "vks": [0x47, 0xA0]})

        # Empty script is allowed (clears active script steps).
        self.assertEqual(input_inject.parse_raw_script("", "key"), [])

        for bad in ("0+0:F1", "abc:F1", "0+6:", "0+6:bogus", "f10"):
            with self.assertRaises(ValueError, msg=f"expected ValueError for {bad!r}"):
                input_inject.parse_raw_script(bad, "key")

    def test_parse_raw_xpad_script(self) -> None:
        script = "0+6:a,lb;f10+4:down,lt=200,lx=-12000 # move"
        steps = input_inject.parse_raw_script(script, "xpad")
        self.assertEqual(len(steps), 2)
        self.assertEqual(steps[0]["unit"], "ticks")
        self.assertEqual(steps[0]["buttons"], ["a", "lb"])
        self.assertEqual(steps[1]["unit"], "frames")
        self.assertEqual(steps[1]["buttons"], ["down"])
        self.assertEqual(steps[1]["triggers"], {"lt": 200})
        self.assertEqual(steps[1]["axes"], {"lx": -12000})

        for bad in ("0+0:a", "0+6:cross", "0+6:lt=999"):
            with self.assertRaises(ValueError, msg=f"expected ValueError for {bad!r}"):
                input_inject.parse_raw_script(bad, "xpad")

    def test_compile_raw_sequence_ticks_and_frames(self) -> None:
        script, total = input_inject.compile_raw_sequence(
            ["F1 wait:10 Down:4 Enter"], "key", default_duration=6, use_frames=False
        )
        self.assertEqual(script, "0+6:F1;16+4:Down;20+6:Enter")
        self.assertEqual(total, 26)

        script_f, total_f = input_inject.compile_raw_sequence(
            ["F1", "wait:5", "vk:13"], "key", default_duration=3, use_frames=True
        )
        self.assertEqual(script_f, "f0+3:F1;f8+3:vk:13")
        self.assertEqual(total_f, 11)

        xscript, xtotal = input_inject.compile_raw_sequence(
            ["down wait:4 a,rb:8 lt=200:5"], "xpad", default_duration=6, use_frames=True
        )
        self.assertEqual(xscript, "f0+6:down;f10+8:a,rb;f18+5:lt=200")
        self.assertEqual(xtotal, 23)


class TestCLIRawInput(unittest.TestCase):
    def setUp(self) -> None:
        self.mock = MockGame(port=0, game="gow1").start()
        self.port_args = ["--port", str(self.mock.port)]

    def tearDown(self) -> None:
        self.mock.stop()

    def test_cli_key_hold_release_press_script_tap(self) -> None:
        rc, out = _run_cli(self.port_args + ["key", "hold", "W", "LShift"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["held"], ["W", "LShift"])

        rc, out = _run_cli(self.port_args + ["key", "release", "W"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["held"], ["LShift"])

        rc, out = _run_cli(self.port_args + ["key", "release"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["held"], [])

        rc, out = _run_cli(self.port_args + ["key", "press", "F1", "--ticks", "4", "--wait"])
        self.assertEqual(rc, 0, out)
        self.assertIn("tick", out)

        rc, out = _run_cli(self.port_args + ["key", "press", "Enter", "--frames", "2", "--wait"])
        self.assertEqual(rc, 0, out)
        self.assertIn("frame", out)

        rc, out = _run_cli(self.port_args + ["key", "script", "0+4:F1;f5+3:Down"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["queued_steps"], 2)

        rc, out = _run_cli(self.port_args + ["key", "tap", "F1 wait:2 Enter", "--default-frames", "2", "--wait"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["script"], "f0+2:F1;f4+2:Enter")
        self.assertEqual(out["total_frames"], 6)

        # Invalid key fails with usage error exit code 2.
        rc, out = _run_cli(self.port_args + ["key", "press", "bogus_key"])
        self.assertEqual(rc, 2)
        self.assertFalse(out["ok"])

    def test_cli_xpad_hold_set_release_press_script_tap(self) -> None:
        rc, out = _run_cli(self.port_args + ["xpad", "hold", "a", "--lt", "200", "--lx", "-16000"])
        self.assertEqual(rc, 0, out)
        self.assertTrue(out["held"]["active"])
        self.assertEqual(out["held"]["buttons"], ["a"])
        self.assertEqual(out["held"]["lt"], 200)
        self.assertEqual(out["held"]["lx"], -16000)

        rc, out = _run_cli(self.port_args + ["xpad", "release", "a", "lt"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["held"]["buttons"], [])
        self.assertEqual(out["held"]["lt"], 0)
        self.assertEqual(out["held"]["lx"], -16000)

        rc, out = _run_cli(self.port_args + ["xpad", "set", "b", "--ry", "32767"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["held"]["buttons"], ["b"])
        self.assertEqual(out["held"]["lx"], 0)
        self.assertEqual(out["held"]["ry"], 32767)

        rc, out = _run_cli(self.port_args + ["xpad", "clear"])
        self.assertEqual(rc, 0, out)
        self.assertFalse(out["held"]["active"])

        rc, out = _run_cli(self.port_args + ["xpad", "press", "a", "--frames", "2", "--wait"])
        self.assertEqual(rc, 0, out)
        self.assertIn("frame", out)

        rc, out = _run_cli(self.port_args + ["xpad", "script", "0+4:down;f5+3:a,rt=255"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["queued_steps"], 2)

        rc, out = _run_cli(self.port_args + ["xpad", "tap", "down wait:2 a", "--default-ticks", "2", "--wait"])
        self.assertEqual(rc, 0, out)
        self.assertEqual(out["script"], "0+2:down;4+2:a")
        self.assertEqual(out["total_ticks"], 6)


class TestMCPRawInput(unittest.TestCase):
    def setUp(self) -> None:
        self.mock = MockGame(port=0, game="gow1").start()
        self.server = mcp_server.HarnessMCPServer(host="127.0.0.1", port=self.mock.port)

    def tearDown(self) -> None:
        self.server.close()
        self.mock.stop()

    def test_mcp_key_and_xpad_tools(self) -> None:
        tool_names = {t["name"] for t in self.server.list_tools()}
        self.assertIn("gowc_key", tool_names)
        self.assertIn("gowc_xpad", tool_names)

        res = self.server.call_tool("gowc_key", {"action": "hold", "keys": ["F1", "0x57"]})
        self.assertFalse(res["isError"], res)
        body = json.loads(res["content"][0]["text"])
        self.assertEqual(body["held"], ["W", "F1"])

        res = self.server.call_tool("gowc_key", {"action": "press", "keys": ["Enter"], "frames": 2, "wait": True})
        self.assertFalse(res["isError"], res)
        body = json.loads(res["content"][0]["text"])
        self.assertIn("frame", body)

        res = self.server.call_tool("gowc_key", {"action": "clear"})
        self.assertFalse(res["isError"], res)

        res = self.server.call_tool("gowc_xpad", {"action": "set", "buttons": ["a", "rb"], "lt": 180, "ly": 32767})
        self.assertFalse(res["isError"], res)
        body = json.loads(res["content"][0]["text"])
        self.assertEqual(body["held"]["buttons"], ["a", "rb"])
        self.assertEqual(body["held"]["lt"], 180)
        self.assertEqual(body["held"]["ly"], 32767)

        res = self.server.call_tool("gowc_xpad", {"script": "0+4:down;f4+2:a"})
        self.assertFalse(res["isError"], res)
        body = json.loads(res["content"][0]["text"])
        self.assertEqual(body["queued_steps"], 2)

        res = self.server.call_tool("gowc_xpad", {"action": "clear"})
        self.assertFalse(res["isError"], res)

        # Validation error returns isError=True.
        res = self.server.call_tool("gowc_key", {"keys": ["F1"], "ticks": 4, "frames": 2})
        self.assertTrue(res["isError"])


class TestScenarioRawInput(unittest.TestCase):
    def test_validate_key_and_xpad_steps(self) -> None:
        good = {
            "name": "raw_input_valid",
            "steps": [
                {"key": "F1", "ticks": 4, "wait": True},
                {"key": ["W", "LShift"], "frames": 2, "wait": True},
                {"key": {"action": "hold", "keys": ["W"]}},
                {"key": {"action": "release", "keys": ["W"]}},
                {"key": {"action": "clear"}},
                {"key": {"script": "0+4:F1;f6+3:Enter"}},
                {"key": {"tap": ["F1", "wait:4", "Down"], "frames": 2, "wait": True}},
                {"xpad": "a", "ticks": 4, "wait": True},
                {"xpad": ["down", "lt=200"], "frames": 2, "wait": True},
                {"xpad": {"action": "hold", "buttons": ["a"], "lx": -12000}},
                {"xpad": {"action": "set", "rt": 255, "ly": 32767}},
                {"xpad": {"action": "release", "buttons": ["a", "lstick"]}},
                {"xpad": {"script": "0+4:down;f5+3:a"}},
                {"xpad": {"tap": ["down", "wait:4", "a"], "ticks": 2, "wait": True}},
            ],
        }
        self.assertEqual(scenario.validate(good), [])

        bad = {
            "name": "raw_input_invalid",
            "steps": [
                {"key": "bogus_key"},
                {"key": "F1", "ticks": 4, "frames": 2},
                {"key": {"script": "0+0:F1"}},
                {"xpad": "cross"},
                {"xpad": {"action": "hold", "lt": 300}},
                {"xpad": {"action": "press"}},
            ],
        }
        errs = scenario.validate(bad)
        self.assertGreaterEqual(len(errs), 6, errs)

    def test_run_key_and_xpad_scenario_against_mock(self) -> None:
        scen = {
            "name": "raw_input_run",
            "steps": [
                {"key": {"action": "hold", "keys": ["W", "LShift"]}, "expect": {"held": ["W", "LShift"]}},
                {"key": {"action": "release", "keys": ["W"]}, "expect": {"held": ["LShift"]}},
                {"key": {"action": "clear"}, "expect": {"held": [], "steps": 0}},
                {"key": "F1", "ticks": 2, "wait": True},
                {"key": "Enter", "frames": 2, "wait": True},
                {"key": {"script": "0+2:Down;f3+2:Enter"}, "expect": {"queued_steps": 2}},
                {"key": {"tap": ["F1", "wait:2", "Esc"], "ticks": 2, "wait": True}},
                {"xpad": {"action": "hold", "buttons": ["a"], "lt": 200, "lx": 16000},
                 "expect": {"held.active": True, "held.lt": 200, "held.lx": 16000}},
                {"xpad": {"action": "release"}, "expect": {"held.active": False}},
                {"xpad": "down", "frames": 2, "wait": True},
                {"xpad": {"script": "0+2:up;f3+2:a"}, "expect": {"queued_steps": 2}},
                {"xpad": {"tap": ["down", "wait:2", "a"], "frames": 2, "wait": True}},
            ],
        }
        with MockGame(port=0, game="gow1") as mock, tempfile.TemporaryDirectory() as tmp:
            with HarnessClient("127.0.0.1", mock.port) as client:
                ok = scenario.run(scen, client, out_dir=tmp, log=lambda *a, **kw: None)
                self.assertTrue(ok)
                self.assertGreaterEqual(len(mock.key_events), 6)
                self.assertGreaterEqual(len(mock.xpad_events), 5)


if __name__ == "__main__":
    unittest.main()
