"""Unit tests for snapshot library parsing, rebuild orchestration (with MockGame),
newcomer hints, and hero_upgrade argument handling (GOW1 + GOW2, CLI + MCP).
"""
from __future__ import annotations

import io
import json
import os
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

from gowc_harness import cli, goto, snapshot, snapshot_library
from gowc_harness.client import HarnessClient, HarnessError
from gowc_harness.mcp_server import HarnessMCPServer, _ToolError
from gowc_harness.mock_game import MockGame


class _MockRunnerHarness:
    """In-process MockGame lifecycle manager mimicking runner.launch / runner.stop."""

    def __init__(self, *, black_shots_per_launch: int = 0) -> None:
        self.black_shots_per_launch = black_shots_per_launch
        self.active: MockGame | None = None
        self.launches: list[tuple[str, bool]] = []
        self.stops: int = 0

    def launch(self, game: str, *, port: int, headless: bool, launch_timeout: float) -> dict[str, Any]:
        self.stop(port=port)
        srv = MockGame(port=0, game=game, headless=headless)
        srv._flow_state = 3
        srv._flow_state_name = "menu"
        srv._level = "R_Shell" if game == "gow1" else ""
        srv._black_shots_left = self.black_shots_per_launch
        srv.start()
        self.active = srv
        self.launches.append((game, headless))
        return {"ok": True, "game": game, "port": srv.port}

    def stop(self, *, port: int) -> bool:
        if self.active is not None:
            self.active.stop()
            self.active = None
            self.stops += 1
            return True
        return False

    def client_factory(self, host: str, port: int) -> HarnessClient:
        assert self.active is not None, "no active MockGame"
        return HarnessClient(host=self.active.host, port=self.active.port)


class TestLibraryParsing(unittest.TestCase):
    def test_checked_in_library_validates_cleanly(self) -> None:
        entries = snapshot_library.load_library()
        names_by_game = {(e["game"], e["name"]) for e in entries}
        for nm in ("aegean_sea", "athens", "desert", "pandoras_temple", "hades", "olympus"):
            self.assertIn(("gow1", nm), names_by_game)
        for nm in ("rhodes", "rhodes_courtyard"):
            self.assertIn(("gow2", nm), names_by_game)
        for e in entries:
            self.assertTrue(e["notes"])
            self.assertIn("faithful", e)
            self.assertIn("accurate", e["faithful"])
            self.assertIn("not_faithful", e["faithful"])

    def test_filter_by_game_and_only(self) -> None:
        gow2 = snapshot_library.load_library(game="gow2")
        self.assertEqual([e["name"] for e in gow2], ["rhodes", "rhodes_courtyard"])

        subset = snapshot_library.load_library(game="gow1", only=["athens", "olympus"])
        self.assertEqual([e["name"] for e in subset], ["athens", "olympus"])

        with self.assertRaises(HarnessError) as cm:
            snapshot_library.load_library(game="gow1", only=["does_not_exist"])
        self.assertIn("unknown snapshot", str(cm.exception))

    def test_rejects_bad_library_documents(self) -> None:
        bad_docs: list[tuple[str, Any]] = [
            ("wrong_schema", {"schema": 99, "snapshots": []}),
            ("empty_snapshots", {"schema": 1, "snapshots": []}),
            (
                "duplicate_name",
                {
                    "schema": 1,
                    "snapshots": [
                        {"game": "gow1", "name": "dup", "level": "athn01b"},
                        {"game": "gow1", "name": "dup", "level": "athn04a"},
                    ],
                },
            ),
            (
                "bad_upgrade_key",
                {
                    "schema": 1,
                    "snapshots": [
                        {"game": "gow1", "name": "x", "level": "athn01b", "upgrades": {"hammer": 1}},
                    ],
                },
            ),
            (
                "bool_upgrade_val",
                {
                    "schema": 1,
                    "snapshots": [
                        {"game": "gow1", "name": "x", "level": "athn01b", "upgrades": {"blades": True}},
                    ],
                },
            ),
            (
                "bad_stat_key",
                {
                    "schema": 1,
                    "snapshots": [
                        {"game": "gow1", "name": "x", "level": "athn01b", "stats": {"fill_all": True}},
                    ],
                },
            ),
            (
                "bad_script_var",
                {
                    "schema": 1,
                    "snapshots": [
                        {"game": "gow1", "name": "x", "level": "athn01b", "script_vars": [{"value": 1}]},
                    ],
                },
            ),
        ]
        with tempfile.TemporaryDirectory() as tmp:
            for label, doc in bad_docs:
                with self.subTest(case=label):
                    p = Path(tmp) / f"{label}.json"
                    p.write_text(json.dumps(doc), encoding="utf-8")
                    with self.assertRaises(HarnessError):
                        snapshot_library.load_library(p)


class TestHeroUpgradeMockGame(unittest.TestCase):
    def test_gow1_hero_upgrade_clamping_aliases_and_errors(self) -> None:
        with MockGame(port=0, game="gow1", headless=True) as srv:
            with HarnessClient(port=srv.port) as c:
                # Valid + aliases + clamping
                rep = c.request("hero_upgrade", blades=9, poseidon=5, zeus=-3, hades=1, artemis=2, medusa=1)
                self.assertTrue(rep["clamped"])
                self.assertEqual(rep["blades_level"], 5)
                self.assertEqual(
                    rep["magic_levels"],
                    {"lightning": 2, "medusa": 1, "thunderbolt": 0, "raise_dead": 1, "berserk": 2},
                )
                st = c.request("game_state")
                self.assertEqual(st["blades_level"], 5)
                self.assertEqual(st["magic_levels"]["lightning"], 2)

                # Alias conflict refused
                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade", lightning=1, poseidon=2)

                # Empty call refused
                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade")

                # Non-integer refused
                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade", blades="abc")

                # Unsafe states refused: movie, menu, loading, no hero
                srv._movie_playing = True
                with self.assertRaises(HarnessError) as cm:
                    c.request("hero_upgrade", blades=1)
                self.assertIn("movie", str(cm.exception))
                srv._movie_playing = False

                srv._flow_state = 3
                srv._flow_state_name = "menu"
                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade", blades=1)

                srv._flow_state = 9
                srv._flow_state_name = "level_in"
                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade", blades=1)

                srv._flow_state = 11
                srv._flow_state_name = "playing"
                srv._hero_present = False
                with self.assertRaises(HarnessError) as cm2:
                    c.request("hero_upgrade", blades=1)
                self.assertIn("no hero", str(cm2.exception))

    def test_gow2_hero_upgrade_clamping_and_aliases(self) -> None:
        with MockGame(port=0, game="gow2", headless=True) as srv:
            with HarnessClient(port=srv.port) as c:
                rep = c.request(
                    "hero_upgrade",
                    blades=4,
                    poseidon=0,
                    electric=1,
                    wind=2,
                    earth=1,
                    euryale=2,
                    bone=1,
                    hammer=2,
                    olympus=9,
                )
                self.assertTrue(rep["clamped"])
                self.assertEqual(rep["blades_level"], 4)
                hl = rep["hero_levels"]
                self.assertEqual(hl["blades"], 4)
                self.assertEqual(hl["poseidon"], 2)  # clamped to 2..2 (only r_m_lghtn2 exists)
                self.assertEqual(hl["cronos"], 1)
                self.assertEqual(hl["typhon"], 2)
                self.assertEqual(hl["atlas"], 1)
                self.assertEqual(hl["medusa"], 2)
                self.assertEqual(hl["spear"], 1)
                self.assertEqual(hl["hammer"], 2)
                self.assertEqual(hl["olympus"], 2)

                with self.assertRaises(HarnessError):
                    c.request("hero_upgrade", atlas=1, earth=1)

    def test_cli_and_mcp_hero_upgrade(self) -> None:
        with MockGame(port=0, game="gow1", headless=True) as srv:
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = cli.main(["--port", str(srv.port), "upgrade", "--blades", "3", "--poseidon", "2"])
            self.assertEqual(rc, 0)
            out = json.loads(buf.getvalue())
            self.assertEqual(out["blades_level"], 3)
            self.assertEqual(out["magic_levels"]["lightning"], 2)

            # Usage error when no flags passed
            with redirect_stdout(io.StringIO()):
                rc_bad = cli.main(["--port", str(srv.port), "upgrade"])
            self.assertEqual(rc_bad, 2)

            # MCP gowc_hero_upgrade
            mcp = HarnessMCPServer(host="127.0.0.1", port=srv.port)
            try:
                res = mcp._tool_hero_upgrade({"blades": 4, "medusa": 2})
                self.assertEqual(res["blades_level"], 4)
                self.assertEqual(res["magic_levels"]["medusa"], 2)
                with self.assertRaises(_ToolError):
                    mcp._tool_hero_upgrade({})
            finally:
                mcp.close()


class TestRebuildOrchestrationAndHints(unittest.TestCase):
    def test_full_rebuild_with_mock_game_and_fresh_title_verify(self) -> None:
        harness = _MockRunnerHarness()
        with tempfile.TemporaryDirectory() as tmp:
            snap_root = Path(tmp) / "snapshots"
            shots_dir = Path(tmp) / "shots"
            res = snapshot_library.rebuild_library(
                root=snap_root,
                shots_dir=shots_dir,
                launcher=harness.launch,
                stopper=harness.stop,
                client_factory=harness.client_factory,
            )
            self.assertTrue(res["ok"])
            self.assertEqual(res["count"], 8)
            self.assertIsNone(harness.active)  # game stopped cleanly

            by_key = {(s["game"], s["name"]): s for s in res["snapshots"]}
            self.assertEqual(by_key[("gow1", "aegean_sea")]["hero_stats"]["blades_level"], 0)
            self.assertEqual(by_key[("gow1", "athens")]["hero_stats"]["blades_level"], 1)
            self.assertEqual(by_key[("gow1", "desert")]["hero_stats"]["magic_levels"]["lightning"], 1)
            self.assertEqual(by_key[("gow1", "olympus")]["hero_stats"]["blades_level"], 5)
            self.assertEqual(by_key[("gow2", "rhodes")]["hero_stats"]["hero_levels"]["blades"], 5)
            self.assertEqual(by_key[("gow2", "rhodes_courtyard")]["hero_stats"]["hero_levels"]["blades"], 4)

            for s in res["snapshots"]:
                self.assertTrue(s["playable"])
                self.assertFalse(s["controls_locked"])
                self.assertEqual(s["load_mode"], "menu_load")
                self.assertTrue(os.path.isfile(s["bin_path"]))
                self.assertTrue(os.path.isfile(s["meta_path"]))
                self.assertTrue(os.path.isfile(s["verify_frame"]["path"]))
                meta = json.loads(Path(s["meta_path"]).read_text(encoding="utf-8"))
                self.assertIn("faithful", meta)

    def test_rebuild_retries_on_black_frame_and_fails_if_always_black(self) -> None:
        # 2 black frames then bright frame -> succeeds on attempt 3
        harness = _MockRunnerHarness(black_shots_per_launch=2)
        with tempfile.TemporaryDirectory() as tmp:
            res = snapshot_library.rebuild_library(
                game="gow1",
                only=["aegean_sea"],
                root=tmp,
                launcher=harness.launch,
                stopper=harness.stop,
                client_factory=harness.client_factory,
            )
            self.assertEqual(res["count"], 1)
            self.assertEqual(res["snapshots"][0]["verify_frame"]["attempts"], 3)
            self.assertIsNone(harness.active)

        # Always black -> raises HarnessError and still stops the game
        harness_bad = _MockRunnerHarness(black_shots_per_launch=50)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(HarnessError) as cm:
                snapshot_library.rebuild_library(
                    game="gow1",
                    only=["aegean_sea"],
                    root=tmp,
                    launcher=harness_bad.launch,
                    stopper=harness_bad.stop,
                    client_factory=harness_bad.client_factory,
                )
            self.assertIn("black", str(cm.exception))
            self.assertIsNone(harness_bad.active)

    def test_rebuild_only_athens_handles_optional_hydra_dead(self) -> None:
        harness = _MockRunnerHarness()
        with tempfile.TemporaryDirectory() as tmp:
            res = snapshot_library.rebuild_library(
                game="gow1",
                only=["athens"],
                root=tmp,
                launcher=harness.launch,
                stopper=harness.stop,
                client_factory=harness.client_factory,
            )
            self.assertEqual(res["count"], 1)
            self.assertIn("warnings", res["snapshots"][0])
            self.assertIn("HydraDead", res["snapshots"][0]["warnings"][0])
            self.assertIsNone(harness.active)

    def test_newcomer_hints_on_empty_library(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            listed = snapshot.list_snapshots(root=tmp)
            self.assertEqual(listed["count"], 0)
            self.assertIn("snapshot rebuild", listed["hint"])

            with MockGame(port=0, game="gow1", headless=True) as srv:
                with HarnessClient(port=srv.port) as c:
                    with self.assertRaises(HarnessError) as cm:
                        goto.goto(c, snapshot="athens", snapshots_root=tmp)
                    self.assertIn("snapshot rebuild", str(cm.exception))

    def test_cli_and_mcp_snapshot_rebuild_wiring(self) -> None:
        fake_reply = {"ok": True, "action": "rebuild", "count": 1, "snapshots": []}
        with mock.patch.object(snapshot_library, "rebuild_library", return_value=fake_reply) as m_reb:
            with mock.patch.dict(os.environ, {"GOWC_HARNESS_PORT": "28813"}):
                buf = io.StringIO()
                with redirect_stdout(buf):
                    rc = cli.main(["snapshot", "rebuild", "--game", "gow1", "--only", "athens"])
                self.assertEqual(rc, 0)
                self.assertEqual(json.loads(buf.getvalue())["action"], "rebuild")
                self.assertEqual(m_reb.call_args.kwargs["game"], "gow1")
                self.assertEqual(m_reb.call_args.kwargs["only"], ["athens"])
                self.assertEqual(m_reb.call_args.kwargs["port"], 28813)

            mcp = HarnessMCPServer(host="127.0.0.1", port=28813)
            res = mcp._tool_snapshot({"action": "rebuild", "game": "gow2", "only": ["rhodes"]})
            self.assertEqual(res["action"], "rebuild")
            self.assertEqual(m_reb.call_args.kwargs["game"], "gow2")
            self.assertEqual(m_reb.call_args.kwargs["only"], ["rhodes"])


if __name__ == "__main__":
    unittest.main()
