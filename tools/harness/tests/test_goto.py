"""goto: load a level, wait for the game's ready signal, warp, shoot (gowc_harness/goto.py and gowc_goto)."""
from __future__ import annotations

import base64
import os
import sys
import tempfile
import unittest
from typing import Any

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
if _TESTS_DIR not in sys.path:
    sys.path.insert(0, _TESTS_DIR)

from gowc_harness import goto, paths
from gowc_harness.client import HarnessError
from gowc_harness.mcp_server import HarnessMCPServer
from test_png import decode_png, make_bmp, pattern_pixels


class _FakeGame:
    """A game whose level becomes ready a few game_state polls after level_load, and optionally playable later."""

    def __init__(self, level: str = "R_Shell", flow: str = "menu", polls_to_ready: int = 3,
                 has_ready: bool = True, has_playable: bool = True, extra_polls_to_playable: int = 0) -> None:
        self.level = level
        self.flow = flow
        self.polls_left = 0
        self.playable_polls_left = 0
        self.polls_to_ready = polls_to_ready
        self.extra_polls_to_playable = extra_polls_to_playable
        self.has_ready = has_ready
        self.has_playable = has_playable
        self.log: list[tuple[str, dict[str, Any]]] = []
        self.hero_pos = [0.0, 0.0, 0.0]
        self.paused = False

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        self.log.append((cmd, args))
        if cmd == "game_state":
            if self.polls_left > 0:
                self.polls_left -= 1
                if self.polls_left == 0:
                    self.flow = "playing"
                    self.playable_polls_left = self.extra_polls_to_playable
                else:
                    raise HarnessError("the game thread is not ticking")
            elif self.flow == "playing" and self.playable_polls_left > 0:
                self.playable_polls_left -= 1
            playing = self.flow == "playing"
            playable = playing and self.playable_polls_left == 0
            st: dict[str, Any] = {"ok": True, "level": self.level, "flow_state_name": self.flow,
                                  "hero_present": playing, "movie_playing": False, "hero_pos": self.hero_pos,
                                  "controls_locked": playing and not playable,
                                  "camera_blending": playing and not playable,
                                  "menu_open": not playing, "info_popup": False}
            if self.has_ready:
                st["ready"] = playing
            if self.has_playable:
                st["playable"] = playable
            return st
        if cmd == "level_load":
            self.level = args["name"]
            self.flow = "level_wait"
            self.polls_left = self.polls_to_ready
            self.playable_polls_left = self.extra_polls_to_playable
            return {"ok": True, "level": args["name"], "mode": "menu_bonus"}
        if cmd == "status":
            return {"ok": True, "paused": self.paused}
        if cmd == "hero_warp":
            self.hero_pos = [args["x"], args["y"], args["z"]]
            return {"ok": True, "queued": True}
        if cmd == "wait":
            return {"ok": True, "tick": 1, "frame": 1}
        if cmd == "screenshot":
            with open(paths.to_host_path(args["path"]), "wb") as f:
                f.write(make_bmp(pattern_pixels(8, 4)))
            return {"ok": True, "width": 8, "height": 4, "frame": 7}
        return {"ok": False, "error": f"unknown command {cmd}"}

    def close(self) -> None:
        pass


class TestIsReady(unittest.TestCase):
    def test_game_ready_member_wins(self) -> None:
        self.assertFalse(goto.is_ready({"ready": False, "flow_state_name": "playing", "hero_present": True}))
        self.assertTrue(goto.is_ready({"ready": True}))

    def test_fallback_without_ready_member(self) -> None:
        self.assertTrue(goto.is_ready({"flow_state_name": "playing", "hero_present": True, "movie_playing": False}))
        self.assertFalse(goto.is_ready({"flow_state_name": "playing", "hero_present": True, "movie_playing": True}))
        self.assertFalse(goto.is_ready({"flow_state_name": "menu", "hero_present": False}))

    def test_is_playable_and_is_reached(self) -> None:
        self.assertFalse(goto.is_playable({"ready": True, "playable": False}))
        self.assertTrue(goto.is_playable({"ready": True, "playable": True}))
        # Falls back to is_ready when playable is omitted
        self.assertTrue(goto.is_playable({"ready": True}))
        self.assertFalse(goto.is_playable({"ready": False}))
        self.assertTrue(goto.is_reached({"ready": True, "playable": False}, until="ready"))
        self.assertFalse(goto.is_reached({"ready": True, "playable": False}, until="playable"))
        with self.assertRaises(HarnessError):
            goto.is_reached({"ready": True}, until="bogus")


class TestGoto(unittest.TestCase):
    def test_loads_waits_warps_and_shoots(self) -> None:
        game = _FakeGame()
        with tempfile.TemporaryDirectory() as tmp:
            png_path = os.path.join(tmp, "sub", "a.png")
            out = goto.goto(game, "dest01", pos=[1, 2, 3], settle_frames=5, shot=png_path)
            self.assertTrue(os.path.exists(png_path))
            with open(png_path, "rb") as f:
                w, h, _ = decode_png(f.read())
            self.assertEqual((w, h), (8, 4))
            self.assertFalse(os.path.exists(png_path + ".tmp.bmp"))
        cmds = [c for c, _ in game.log]
        self.assertEqual(cmds.count("level_load"), 1)
        self.assertIn(("hero_warp", {"x": 1.0, "y": 2.0, "z": 3.0}), game.log)
        self.assertIn(("wait", {"frames": 5, "timeout_ms": 10000}), game.log)
        self.assertEqual(out["state"]["level"], "dest01")
        self.assertTrue(out["state"]["ready"])
        self.assertEqual(out["shot"]["frame"], 7)

    def test_same_level_is_not_reloaded(self) -> None:
        game = _FakeGame(level="athn04a", flow="playing")
        goto.goto(game, "ATHN04A")
        self.assertNotIn("level_load", [c for c, _ in game.log])

    def test_from_is_passed(self) -> None:
        game = _FakeGame()
        goto.goto(game, "athn02a", from_level="athn01b")
        self.assertIn(("level_load", {"name": "athn02a", "from": "athn01b"}), game.log)

    def test_timeout_raises_with_last_state(self) -> None:
        game = _FakeGame(polls_to_ready=10**6)
        with self.assertRaises(HarnessError) as cm:
            goto.goto(game, "dest01", timeout=0.3)
        self.assertIn("not playable", str(cm.exception))

    def test_timeout_until_ready_mentions_ready(self) -> None:
        game = _FakeGame(polls_to_ready=10**6)
        with self.assertRaises(HarnessError) as cm:
            goto.goto(game, "dest01", timeout=0.3, until="ready")
        self.assertIn("not ready", str(cm.exception))

    def test_default_waits_for_playable_after_ready(self) -> None:
        game = _FakeGame(polls_to_ready=2, extra_polls_to_playable=3)
        out = goto.goto(game, "rhod10", settle_frames=0)
        self.assertTrue(out["state"]["ready"])
        self.assertTrue(out["state"]["playable"])
        self.assertFalse(out["state"]["controls_locked"])
        self.assertEqual(game.playable_polls_left, 0)

    def test_until_ready_stops_before_playable(self) -> None:
        game = _FakeGame(polls_to_ready=2, extra_polls_to_playable=5)
        out = goto.goto(game, "rhod10", settle_frames=0, until="ready")
        self.assertTrue(out["state"]["ready"])
        self.assertFalse(out["state"]["playable"])
        self.assertGreater(game.playable_polls_left, 0)

    def test_invalid_until_rejected(self) -> None:
        game = _FakeGame()
        with self.assertRaises(HarnessError):
            goto.goto(game, "dest01", until="invalid")

    def test_fallback_when_playable_omitted(self) -> None:
        game = _FakeGame(has_ready=True, has_playable=False)
        out = goto.goto(game, "dest01")
        self.assertTrue(out["state"]["ready"])
        self.assertNotIn("playable", out["state"])

    def test_paused_game_fails_at_once(self) -> None:
        game = _FakeGame()
        game.paused = True
        with self.assertRaises(HarnessError) as cm:
            goto.goto(game, "dest01")
        self.assertIn("paused", str(cm.exception))
        self.assertNotIn("level_load", [c for c, _ in game.log])

    def test_default_settles_three_frames(self) -> None:
        game = _FakeGame()
        goto.goto(game, "dest01")
        self.assertIn(("wait", {"frames": 3, "timeout_ms": 10000}), game.log)

    def test_fallback_ready_without_member(self) -> None:
        game = _FakeGame(has_ready=False)
        out = goto.goto(game, "pega10")
        self.assertEqual(out["state"]["level"], "pega10")


class TestMCPGoto(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.game = _FakeGame()
        self.server = HarnessMCPServer(host="127.0.0.1", port=1, client_factory=lambda h, p: self.game,
                                       repo_root=self.tmp.name)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_goto_returns_summary_and_image(self) -> None:
        result = self.server._tool_goto({"level": "hdes01a", "pos": [4, 5, 6]})
        self.assertEqual(result.content[0]["type"], "text")
        self.assertIn('"hdes01a"', result.content[0]["text"])
        image = next(c for c in result.content if c["type"] == "image")
        w, h, _ = decode_png(base64.b64decode(image["data"]))
        self.assertEqual((w, h), (8, 4))
        self.assertEqual(self.game.hero_pos, [4.0, 5.0, 6.0])

    def test_goto_without_screenshot(self) -> None:
        out = self.server._tool_goto({"level": "olymp01", "screenshot": False})
        self.assertEqual(out["state"]["level"], "olymp01")
        self.assertNotIn("screenshot", [c for c, _ in self.game.log])

    def test_paused_game_fails_at_once(self) -> None:
        from gowc_harness.mcp_server import _ToolError

        self.game.paused = True
        with self.assertRaises(_ToolError):
            self.server._tool_goto({"level": "dest01"})

    def test_bad_pos(self) -> None:
        from gowc_harness.mcp_server import _ToolError

        with self.assertRaises(_ToolError):
            self.server._tool_goto({"pos": [1, 2]})

    def test_goto_until_playable_and_ready(self) -> None:
        from gowc_harness.mcp_server import _ToolError

        self.game = _FakeGame(polls_to_ready=2, extra_polls_to_playable=4)
        self.server = HarnessMCPServer(host="127.0.0.1", port=1, client_factory=lambda h, p: self.game,
                                       repo_root=self.tmp.name)
        out_ready = self.server._tool_goto({"level": "rhod10", "until": "ready", "settle_frames": 0, "screenshot": False})
        self.assertTrue(out_ready["state"]["ready"])
        self.assertFalse(out_ready["state"]["playable"])

        out_play = self.server._tool_goto({"level": "rhod10", "until": "playable", "settle_frames": 0, "screenshot": False})
        self.assertTrue(out_play["state"]["playable"])

        with self.assertRaises(_ToolError):
            self.server._tool_goto({"level": "rhod10", "until": "bogus", "screenshot": False})


if __name__ == "__main__":
    unittest.main()
