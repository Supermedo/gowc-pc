"""Unit tests for gowc_harness.suite, CLI 'suite', and MCP 'gowc_suite'."""
from __future__ import annotations

import ast
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

_HARNESS_DIR = Path(__file__).resolve().parents[1]
if str(_HARNESS_DIR) not in sys.path:
    sys.path.insert(0, str(_HARNESS_DIR))

from gowc_harness import cli, suite  # noqa: E402
from gowc_harness.mcp_server import HarnessMCPServer  # noqa: E402
from gowc_harness.mock_game import MockGame  # noqa: E402


class _MockGameRunner:
    """Fake runner that spawns in-process MockGame servers on requested ports."""

    def __init__(self, *, launch_delay_s: float = 0.0) -> None:
        self._lock = threading.Lock()
        self._games: dict[int, MockGame] = {}
        self.launched_ports: list[int] = []
        self.stopped_ports: list[int] = []
        self.max_concurrent = 0
        self.launch_kwargs: dict[int, dict] = {}
        self._launch_delay_s = launch_delay_s

    def running(self, port: int = 28771) -> dict | None:
        with self._lock:
            g = self._games.get(port)
            if g is None or not g.is_running():
                return None
            return {"pid": 1000 + port, "port": port, "game": g.game, "responding": True}

    def launch(self, **kwargs) -> dict:
        port = int(kwargs.get("port", 28771))
        game_name = str(kwargs.get("game", "gow1"))
        headless = bool(kwargs.get("headless", False))
        if self._launch_delay_s > 0:
            time.sleep(self._launch_delay_s)
        g = MockGame(port=port, game=game_name, headless=headless).start()
        with self._lock:
            self._games[port] = g
            self.launched_ports.append(port)
            self.launch_kwargs[port] = dict(kwargs)
            live = len(self._games)
            if live > self.max_concurrent:
                self.max_concurrent = live
        return {"pid": 1000 + port, "port": port, "game": game_name}

    def stop(self, port: int = 28771, force: bool = False) -> bool:
        del force
        with self._lock:
            g = self._games.pop(port, None)
            self.stopped_ports.append(port)
        if g is not None:
            g.stop()
            return True
        return False

    def stop_all(self) -> None:
        with self._lock:
            games = list(self._games.values())
            self._games.clear()
        for g in games:
            g.stop()


def _write_scenario(path: Path, data: dict) -> Path:
    path.write_text(json.dumps(data, indent=2), encoding="utf-8")
    return path


class TestSuite(unittest.TestCase):
    def test_discover_scenarios_files_and_dir(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            a = _write_scenario(d / "a.json", {"steps": [{"comment": "a"}]})
            b = _write_scenario(d / "b.json", {"steps": [{"comment": "b"}]})
            _write_scenario(d / "report.json", {"passed": True})  # ignored in dir scan

            self.assertEqual(suite.discover_scenarios([d]), [a.resolve(), b.resolve()])
            self.assertEqual(suite.discover_scenarios([b, a]), [b.resolve(), a.resolve()])
            with self.assertRaises(FileNotFoundError):
                suite.discover_scenarios([d / "missing.json"])

    def test_parallel_suite_ports_concurrency_reports_and_cleanup(self) -> None:
        runner = _MockGameRunner(launch_delay_s=0.05)
        try:
            with tempfile.TemporaryDirectory() as tmp:
                base = Path(tmp)
                scen_dir = base / "scens"
                scen_dir.mkdir()
                out_dir = base / "out"

                s1 = _write_scenario(
                    scen_dir / "s1.json",
                    {
                        "name": "s1 ${tag}",
                        "vars": {"tag": "default"},
                        "launch": {"game": "gow1", "headless": False, "restart": True},
                        "steps": [
                            {"cmd": "ping", "expect": {"pong": True}},
                            {"shot": "s1_frame", "not_black": True},
                        ],
                        # Deliberately omit "stop": true to verify suite stops everything.
                    },
                )
                s2 = _write_scenario(
                    scen_dir / "s2.json",
                    {
                        "name": "s2 ${tag}",
                        "vars": {"tag": "default"},
                        "launch": {"game": "gow2", "headless": True, "restart": True},
                        "steps": [
                            {"cmd": "info", "expect": {"game": "gow2"}},
                            {"sleep_ms": 80},
                        ],
                        "stop": True,
                    },
                )
                s3 = _write_scenario(
                    scen_dir / "s3.json",
                    {
                        "name": "s3 ${tag}",
                        "vars": {"tag": "default"},
                        "launch": {"game": "gow1", "headless": False, "restart": True},
                        "steps": [
                            {"shot": "s3_frame", "not_black": True},
                        ],
                    },
                )

                base_port = 39410
                report = suite.run_suite(
                    [s1, s2, s3],
                    parallel=2,
                    base_port=base_port,
                    vars={"tag": "run1"},
                    out_dir=out_dir,
                    runner=runner,
                    log=lambda _m: None,
                )

                self.assertTrue(report["passed"])
                self.assertEqual(report["summary"], {"total": 3, "passed": 3, "failed": 0})
                self.assertEqual([e["port"] for e in report["scenarios"]], [base_port, base_port + 1, base_port + 2])
                self.assertLessEqual(runner.max_concurrent, 2)
                # All ports stopped and no live mock games remain.
                self.assertEqual(runner._games, {})

                # Aggregate JSON and Markdown reports written with links to shots.
                rep_json = Path(report["report_json"])
                rep_md = Path(report["report_md"])
                self.assertTrue(rep_json.is_file())
                self.assertTrue(rep_md.is_file())
                md_text = rep_md.read_text(encoding="utf-8")
                self.assertIn("PASS (3/3 passed)", md_text)
                self.assertIn("s1_frame", md_text)
                self.assertIn("s3_frame", md_text)
                self.assertIn("s1_run1/s1_frame.png", md_text)
                self.assertIn("s3_run1/s3_frame.png", md_text)
        finally:
            runner.stop_all()

    def test_suite_failure_nonzero_cli_and_cleanup(self) -> None:
        runner = _MockGameRunner()
        try:
            with tempfile.TemporaryDirectory() as tmp:
                base = Path(tmp)
                good = _write_scenario(
                    base / "good.json",
                    {
                        "name": "good",
                        "launch": {"game": "gow1", "headless": True},
                        "steps": [{"cmd": "ping", "expect": {"pong": True}}],
                    },
                )
                bad = _write_scenario(
                    base / "bad.json",
                    {
                        "name": "bad",
                        "launch": {"game": "gow1", "headless": True},
                        "steps": [{"cmd": "info", "expect": {"game": "nonexistent"}}],
                    },
                )
                out_dir = base / "suite_out"

                out_buf = io.StringIO()
                err_buf = io.StringIO()
                with mock.patch("gowc_harness.runner.launch", runner.launch), mock.patch(
                    "gowc_harness.runner.stop", runner.stop
                ), mock.patch("gowc_harness.runner.running", runner.running):
                    with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
                        rc = cli.main(
                            [
                                "suite",
                                str(good),
                                str(bad),
                                "--parallel",
                                "2",
                                "--base-port",
                                "39420",
                                "--out-dir",
                                str(out_dir),
                            ]
                        )

                self.assertEqual(rc, 1)
                payload = json.loads(out_buf.getvalue())
                self.assertFalse(payload["passed"])
                self.assertEqual(payload["summary"], {"total": 2, "passed": 1, "failed": 1})
                self.assertEqual(runner._games, {})
                md_text = (out_dir / "report.md").read_text(encoding="utf-8")
                self.assertIn("## Failures", md_text)
                self.assertIn("FAIL (1/2 passed)", md_text)
        finally:
            runner.stop_all()

    def test_suite_interrupt_stops_active_ports(self) -> None:
        runner = _MockGameRunner()
        try:
            with tempfile.TemporaryDirectory() as tmp:
                base = Path(tmp)
                s1 = _write_scenario(
                    base / "s1.json",
                    {
                        "name": "s1",
                        "launch": {"game": "gow1", "headless": True},
                        "steps": [{"cmd": "ping"}],
                    },
                )
                s2 = _write_scenario(
                    base / "s2.json",
                    {
                        "name": "s2",
                        "launch": {"game": "gow1", "headless": True},
                        "steps": [{"cmd": "ping"}],
                    },
                )

                orig_run_file = suite.scenario_mod.run_file
                calls = [0]

                def _interrupt_on_second(*args, **kwargs):
                    calls[0] += 1
                    if calls[0] == 2:
                        raise KeyboardInterrupt()
                    return orig_run_file(*args, **kwargs)

                with mock.patch.object(suite.scenario_mod, "run_file", side_effect=_interrupt_on_second):
                    report = suite.run_suite(
                        [s1, s2],
                        parallel=1,
                        base_port=39430,
                        out_dir=base / "out",
                        runner=runner,
                        log=lambda _m: None,
                    )

                self.assertTrue(report["interrupted"])
                self.assertFalse(report["passed"])
                self.assertEqual(runner._games, {})
                self.assertIn(39430, runner.stopped_ports)
                self.assertIn(39431, runner.stopped_ports)
        finally:
            runner.stop_all()

    def test_mcp_gowc_suite(self) -> None:
        runner = _MockGameRunner()
        try:
            with tempfile.TemporaryDirectory() as tmp:
                base = Path(tmp)
                s1 = _write_scenario(
                    base / "s1.json",
                    {
                        "name": "mcp_suite_s1",
                        "launch": {"game": "gow1", "headless": True},
                        "steps": [{"cmd": "ping", "expect": {"pong": True}}],
                    },
                )
                server = HarnessMCPServer(port=39440, runner_module=runner)
                try:
                    res = server.call_tool(
                        "gowc_suite",
                        {
                            "paths": [str(s1)],
                            "parallel": 1,
                            "base_port": 39440,
                            "out_dir": str(base / "out"),
                        },
                    )
                    self.assertFalse(res["isError"], res)
                    payload = json.loads(res["content"][0]["text"])
                    self.assertTrue(payload["passed"])
                    self.assertTrue(Path(payload["report_md"]).is_file())
                    self.assertEqual(runner._games, {})
                finally:
                    server.close()
        finally:
            runner.stop_all()

    def test_python39_ast_compatibility(self) -> None:
        src_path = _HARNESS_DIR / "gowc_harness" / "suite.py"
        ast.parse(src_path.read_text(encoding="utf-8"), filename=str(src_path), feature_version=(3, 9))


if __name__ == "__main__":
    unittest.main()
