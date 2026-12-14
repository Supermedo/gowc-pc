"""Unit tests for saved game snapshots (snapshot.py, goto --snapshot, CLI, MCP, scenarios)."""
from __future__ import annotations

import base64
import io
import json
import os
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from typing import Any
from unittest import mock

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
if _TESTS_DIR not in sys.path:
    sys.path.insert(0, _TESTS_DIR)

from gowc_harness import cli, goto, paths, scenario, snapshot
from gowc_harness.client import HarnessError
from gowc_harness.mcp_server import HarnessMCPServer, _ToolError
from test_png import decode_png, make_bmp, pattern_pixels


def _make_fake_save_bytes(game: str, level: str) -> bytes:
    """Build a minimal fake save buffer with the right size and magic."""
    if game == "gow1":
        buf = bytearray(0x14000)
        struct.pack_into(">Ii", buf, 0, 0xCAFEBAD1, 0)
        raw = level.encode("ascii")[:9]
        buf[8 : 8 + len(raw)] = raw
        buf[18] = 1
        return bytes(buf)
    buf = bytearray(0xA000)
    struct.pack_into(">Ii", buf, 0, 0xCAFEBAD4, 1)
    raw = level.encode("ascii")[:19]
    buf[8 : 8 + len(raw)] = raw
    buf[0x1C] = 1
    return bytes(buf)


class _FakeSnapshotGame:
    """Fake game client supporting snapshot_save, snapshot_load, game_state, status, info, wait, warp, shot."""

    def __init__(
        self,
        game: str = "gow1",
        level: str = "Athn04A",
        flow: str = "playing",
        polls_to_ready: int = 2,
    ) -> None:
        self.game = game
        self.level = level
        self.zone = "Rhod10" if game == "gow2" else ""
        self.flow = flow
        self.polls_left = 0
        self.polls_to_ready = polls_to_ready
        self.paused = False
        self.hero_pos = [100.0, 20.0, -30.0]
        self.hero_health = 100.0
        self.hero_magic = 75.0
        self.red_orbs = 1234
        self.log: list[tuple[str, dict[str, Any]]] = []
        self._saved_state: dict[str, dict[str, Any]] = {}

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        self.log.append((cmd, args))
        if cmd == "ping":
            return {"ok": True, "pong": True}
        if cmd == "info":
            return {"ok": True, "game": self.game, "pid": 42, "port": 28803}
        if cmd == "status":
            return {"ok": True, "paused": self.paused, "tick": 100, "frame": 50}
        if cmd == "game_state":
            if self.polls_left > 0:
                self.polls_left -= 1
                if self.polls_left == 0:
                    self.flow = "playing"
                else:
                    return {
                        "ok": True,
                        "game": self.game,
                        "level": self.level,
                        "flow_state_name": "level_in",
                        "ready": False,
                        "hero_present": False,
                        "movie_playing": False,
                    }
            playing = self.flow == "playing"
            st: dict[str, Any] = {
                "ok": True,
                "game": self.game,
                "level": self.level,
                "flow_state_name": self.flow,
                "hero_present": playing,
                "movie_playing": False,
                "hero_pos": list(self.hero_pos),
                "hero_health": self.hero_health,
                "hero_health_max": 100.0,
                "hero_magic": self.hero_magic,
                "hero_magic_max": 100.0,
                "red_orbs": self.red_orbs,
                "hero_rage": 50.0,
                "camera_pos": [10.0, 5.0, 0.0],
            }
            if self.game == "gow1":
                st["ready"] = playing
                st["difficulty"] = 1
                st["blades_level"] = 2
                st["magic_levels"] = {"lightning": 1, "medusa": 0, "thunderbolt": 0, "raise_dead": 0, "berserk": 0}
                st["items_owned"] = "0x00000001"
            else:
                st["zone"] = self.zone
                st["hero_items"] = "0x00000003"
                st["hero_levels"] = {"health": 0, "magic": 0, "blades": 1}
            return st
        if cmd == "snapshot_save":
            host_path = paths.to_host_path(args["path"])
            data = _make_fake_save_bytes(self.game, self.level)
            with open(host_path, "wb") as f:
                f.write(data)
            self._saved_state[host_path] = {
                "level": self.level,
                "zone": self.zone,
                "hero_pos": list(self.hero_pos),
                "hero_health": self.hero_health,
                "hero_magic": self.hero_magic,
                "red_orbs": self.red_orbs,
            }
            rep: dict[str, Any] = {
                "ok": True,
                "path": args["path"],
                "bytes": 4096,
                "file_bytes": len(data),
                "level": self.level,
                "slots": [self.level, ""],
            }
            if self.game == "gow2":
                rep["zone"] = self.zone
                rep["hero_index"] = 1
            else:
                rep["hero_costume"] = 0
            return rep
        if cmd == "snapshot_load":
            host_path = paths.to_host_path(args["path"])
            if not os.path.isfile(host_path):
                raise HarnessError(f"snapshot_load could not open file: {args['path']}")
            saved = self._saved_state.get(host_path)
            if saved:
                self.level = saved["level"]
                self.zone = saved["zone"]
                self.hero_pos = list(saved["hero_pos"])
                self.hero_health = saved["hero_health"]
                self.hero_magic = saved["hero_magic"]
                self.red_orbs = saved["red_orbs"]
            else:
                raw = Path(host_path).read_bytes()
                self.level = raw[8:18].split(b"\0", 1)[0].decode("ascii") or "Athn01B"
            mode = "menu_load" if self.flow == "menu" else "playing_load"
            self.flow = "fade_out" if mode == "menu_load" else "level_in"
            self.polls_left = self.polls_to_ready
            return {
                "ok": True,
                "loading": True,
                "mode": mode,
                "from_flow_state": 3 if mode == "menu_load" else 11,
                "level": self.level,
                "slots": [self.level, ""],
            }
        if cmd == "hero_warp":
            self.hero_pos = [args["x"], args["y"], args["z"]]
            return {"ok": True, "queued": True}
        if cmd == "wait":
            return {"ok": True, "tick": 105, "frame": 53}
        if cmd == "screenshot":
            with open(paths.to_host_path(args["path"]), "wb") as f:
                f.write(make_bmp(pattern_pixels(8, 4)))
            return {"ok": True, "width": 8, "height": 4, "frame": 55}
        raise HarnessError(f"unknown command: {cmd}")

    def close(self) -> None:
        pass

    def __enter__(self) -> "_FakeSnapshotGame":
        return self

    def __exit__(self, *exc: Any) -> None:
        self.close()


class TestSnapshotValidation(unittest.TestCase):
    def test_validate_name_accepts_good_names(self) -> None:
        self.assertEqual(snapshot.validate_name("athn04a_athens"), "athn04a_athens")
        self.assertEqual(snapshot.validate_name("01-aegean.sea"), "01-aegean.sea")

    def test_validate_name_rejects_traversal_and_bad_chars(self) -> None:
        for bad in ("", "  ", "../evil", "a/b", "a\\b", ".hidden", "has space", "a" * 65):
            with self.subTest(bad=bad):
                with self.assertRaises(HarnessError):
                    snapshot.validate_name(bad)

    def test_validate_game(self) -> None:
        self.assertEqual(snapshot.validate_game("GOW1"), "gow1")
        self.assertEqual(snapshot.validate_game("gow2"), "gow2")
        with self.assertRaises(HarnessError):
            snapshot.validate_game("gamesel")


class TestSnapshotModule(unittest.TestCase):
    def test_save_list_load_delete_gow1(self) -> None:
        game = _FakeSnapshotGame(game="gow1", level="Athn04A")
        with tempfile.TemporaryDirectory() as tmp:
            saved = snapshot.save_snapshot(game, "athens", notes="After Cyclops", root=tmp)
            self.assertTrue(saved["ok"])
            self.assertTrue(os.path.isfile(saved["bin_path"]))
            self.assertTrue(os.path.isfile(saved["meta_path"]))
            self.assertEqual(saved["meta"]["level"], "Athn04A")
            self.assertEqual(saved["meta"]["notes"], "After Cyclops")
            self.assertEqual(saved["meta"]["hero_stats"]["red_orbs"], 1234)
            self.assertEqual(saved["meta"]["hero_stats"]["blades_level"], 2)

            listed = snapshot.list_snapshots(root=tmp)
            self.assertEqual(listed["count"], 1)
            self.assertEqual(listed["snapshots"][0]["name"], "athens")
            self.assertEqual(listed["snapshots"][0]["level"], "Athn04A")

            # Mutate game to menu state and restore
            game.flow = "menu"
            game.level = "R_Shell"
            game.red_orbs = 0
            png_path = os.path.join(tmp, "restored.png")
            loaded = snapshot.load_snapshot(game, "athens", shot=png_path, root=tmp)
            self.assertTrue(loaded["ok"])
            self.assertEqual(loaded["load"]["mode"], "menu_load")
            self.assertEqual(loaded["state"]["level"], "Athn04A")
            self.assertEqual(loaded["state"]["red_orbs"], 1234)
            self.assertTrue(os.path.isfile(png_path))

            # Restore again from mid-play
            loaded2 = snapshot.load_snapshot(game, "athens", root=tmp)
            self.assertEqual(loaded2["load"]["mode"], "playing_load")
            self.assertEqual(loaded2["state"]["level"], "Athn04A")

            # Delete
            deleted = snapshot.delete_snapshot("athens", root=tmp)
            self.assertTrue(deleted["ok"])
            self.assertEqual(deleted["game"], "gow1")
            self.assertEqual(snapshot.list_snapshots(root=tmp)["count"], 0)

    def test_save_and_load_gow2(self) -> None:
        game = _FakeSnapshotGame(game="gow2", level="Rhod10")
        with tempfile.TemporaryDirectory() as tmp:
            saved = snapshot.save_snapshot(game, "rhodes", notes="Colossus", root=tmp)
            self.assertEqual(saved["game"], "gow2")
            self.assertEqual(saved["meta"]["zone"], "Rhod10")
            self.assertEqual(saved["meta"]["hero_stats"]["hero_items"], "0x00000003")

            game.flow = "menu"
            game.level = ""
            loaded = snapshot.load_snapshot(game, "rhodes", root=tmp)
            self.assertEqual(loaded["state"]["level"], "Rhod10")

    def test_load_raw_bin_without_sidecar(self) -> None:
        game = _FakeSnapshotGame(game="gow1", level="R_Shell", flow="menu")
        with tempfile.TemporaryDirectory() as tmp:
            gdir = Path(tmp) / "gow1"
            gdir.mkdir(parents=True)
            (gdir / "raw_slot.bin").write_bytes(_make_fake_save_bytes("gow1", "Dest01"))
            out = snapshot.load_snapshot(game, "raw_slot", root=tmp)
            self.assertEqual(out["state"]["level"], "Dest01")
            self.assertNotIn("meta", out)

    def test_load_rejects_paused_and_missing(self) -> None:
        game = _FakeSnapshotGame(game="gow1")
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(HarnessError) as cm:
                snapshot.load_snapshot(game, "nope", root=tmp)
            self.assertIn("not found", str(cm.exception))

            game.paused = True
            with self.assertRaises(HarnessError) as cm2:
                snapshot.load_snapshot(game, "nope", root=tmp)
            self.assertIn("paused", str(cm2.exception))

    def test_delete_requires_game_when_ambiguous(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            for g in ("gow1", "gow2"):
                d = Path(tmp) / g
                d.mkdir(parents=True)
                (d / "shared.bin").write_bytes(b"x")
            with self.assertRaises(HarnessError) as cm:
                snapshot.delete_snapshot("shared", root=tmp)
            self.assertIn("multiple games", str(cm.exception))
            res = snapshot.delete_snapshot("shared", game="gow2", root=tmp)
            self.assertEqual(res["game"], "gow2")
            self.assertEqual(snapshot.list_snapshots(root=tmp)["count"], 1)


class TestGotoWithSnapshot(unittest.TestCase):
    def test_goto_snapshot_and_warp(self) -> None:
        game = _FakeSnapshotGame(game="gow1", level="Dest01")
        with tempfile.TemporaryDirectory() as tmp:
            snapshot.save_snapshot(game, "desert", root=tmp)
            game.flow = "menu"
            game.level = "R_Shell"
            out = goto.goto(game, snapshot="desert", pos=[1, 2, 3], snapshots_root=tmp)
            self.assertEqual(out["state"]["level"], "Dest01")
            self.assertEqual(out["state"]["hero_pos"], [1.0, 2.0, 3.0])

    def test_goto_rejects_level_and_snapshot_together(self) -> None:
        game = _FakeSnapshotGame(game="gow1")
        with self.assertRaises(HarnessError):
            goto.goto(game, "dest01", snapshot="desert")


class TestCLISnapshot(unittest.TestCase):
    def test_cli_snapshot_save_list_load_delete_and_goto(self) -> None:
        game = _FakeSnapshotGame(game="gow1", level="Pand01A")
        with tempfile.TemporaryDirectory() as tmp:
            with mock.patch.dict(os.environ, {"GOWC_HARNESS_SNAPSHOTS": tmp}):
                with mock.patch.object(cli, "_make_client", return_value=game):
                    buf = io.StringIO()
                    with redirect_stdout(buf):
                        rc = cli.main(["snapshot", "save", "pandora", "--notes", "Temple"])
                    self.assertEqual(rc, 0)
                    self.assertEqual(json.loads(buf.getvalue())["meta"]["level"], "Pand01A")

                    buf = io.StringIO()
                    with redirect_stdout(buf):
                        rc = cli.main(["snapshot", "list"])
                    self.assertEqual(rc, 0)
                    self.assertEqual(json.loads(buf.getvalue())["count"], 1)

                    game.flow = "menu"
                    game.level = "R_Shell"
                    buf = io.StringIO()
                    with redirect_stdout(buf):
                        rc = cli.main(["goto", "--snapshot", "pandora"])
                    self.assertEqual(rc, 0)
                    self.assertEqual(json.loads(buf.getvalue())["state"]["level"], "Pand01A")

                    buf = io.StringIO()
                    with redirect_stdout(buf):
                        rc = cli.main(["snapshot", "delete", "pandora"])
                    self.assertEqual(rc, 0)
                    self.assertEqual(json.loads(buf.getvalue())["action"], "delete")


class TestMCPSnapshot(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.game = _FakeSnapshotGame(game="gow1", level="Hdes01A")
        self.server = HarnessMCPServer(
            host="127.0.0.1",
            port=1,
            client_factory=lambda h, p: self.game,
            repo_root=self.tmp.name,
        )

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_mcp_snapshot_roundtrip_and_goto(self) -> None:
        saved = self.server._tool_snapshot({"action": "save", "name": "hades", "notes": "Underworld"})
        self.assertTrue(saved["ok"])
        self.assertEqual(saved["meta"]["level"], "Hdes01A")

        listed = self.server._tool_snapshot({"action": "list"})
        self.assertEqual(listed["count"], 1)

        self.game.flow = "menu"
        self.game.level = "R_Shell"
        res = self.server._tool_snapshot({"action": "load", "name": "hades", "screenshot": True})
        self.assertEqual(res.content[0]["type"], "text")
        self.assertIn('"Hdes01A"', res.content[0]["text"])
        image = next(c for c in res.content if c["type"] == "image")
        w, h, _ = decode_png(base64.b64decode(image["data"]))
        self.assertEqual((w, h), (8, 4))

        # gowc_goto with snapshot
        self.game.flow = "menu"
        self.game.level = "R_Shell"
        res2 = self.server._tool_goto({"snapshot": "hades", "screenshot": False})
        self.assertEqual(res2["state"]["level"], "Hdes01A")

        deleted = self.server._tool_snapshot({"action": "delete", "name": "hades"})
        self.assertTrue(deleted["ok"])

    def test_mcp_goto_rejects_level_and_snapshot(self) -> None:
        with self.assertRaises(_ToolError):
            self.server._tool_goto({"level": "dest01", "snapshot": "hades"})


class TestScenarioSnapshotStep(unittest.TestCase):
    def test_validate_snapshot_step(self) -> None:
        good = {
            "name": "snap_test",
            "steps": [
                {"snapshot": {"load": "athens"}},
                {"snapshot": {"save": "after_fight", "notes": "done"}, "expect": {"ok": True}},
            ],
        }
        self.assertEqual(scenario.validate(good), [])

        bad_cases = [
            {"snapshot": {}},
            {"snapshot": {"load": "a", "save": "b"}},
            {"snapshot": {"load": ""}},
            {"snapshot": {"load": "a", "game": "gamesel"}},
            {"snapshot": {"load": "a", "settle_frames": -1}},
            {"snapshot": {"load": "a", "extra": 1}},
        ]
        for step in bad_cases:
            with self.subTest(step=step):
                errs = scenario.validate({"name": "bad", "steps": [step]})
                self.assertTrue(errs)

    def test_run_scenario_snapshot_step(self) -> None:
        game = _FakeSnapshotGame(game="gow1", level="Olymp01")
        with tempfile.TemporaryDirectory() as tmp:
            snap_root = os.path.join(tmp, "snaps")
            out_dir = os.path.join(tmp, "out")
            doc = {
                "name": "snapshot_scenario",
                "steps": [
                    {"snapshot": {"save": "olympus", "notes": "Summit", "root": snap_root}},
                    {
                        "snapshot": {"load": "olympus", "root": snap_root},
                        "expect": {"ok": True, "state.level": "Olymp01"},
                        "save": {"loaded_level": "state.level"},
                    },
                ],
            }
            ok = scenario.run(doc, client=game, out_dir=out_dir)
            self.assertTrue(ok)
            report_path = Path(out_dir) / "snapshot_scenario" / "report.json"
            self.assertTrue(report_path.is_file())
            report = json.loads(report_path.read_text(encoding="utf-8"))
            self.assertTrue(report["passed"])
            self.assertEqual(report["vars"]["loaded_level"], "Olymp01")
            self.assertEqual(report["steps"][1]["description"], "snapshot load olympus")


if __name__ == "__main__":
    unittest.main()
