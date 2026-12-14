"""Unit tests for the harness performance benchmark (stats, comparison, verdict, CLI, MCP, MockGame)."""
from __future__ import annotations

from contextlib import contextmanager, redirect_stderr, redirect_stdout
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

_HARNESS_ROOT = Path(__file__).resolve().parents[1]
if str(_HARNESS_ROOT) not in sys.path:
    sys.path.insert(0, str(_HARNESS_ROOT))

from gowc_harness import benchmark, cli, mcp_server
from gowc_harness.client import HarnessClient, HarnessError
from gowc_harness.mock_game import MockGame


def _make_scene_result(
    scene_id: str,
    *,
    median: float,
    p95: float,
    spread_pct: float | None = 1.0,
    game_med: float = 2.0,
    rsx_med: float | None = None,
    gpu_med: float | None = 1.0,
    hitches: int = 0,
    reached_via: str = "level_load",
) -> dict:
    return {
        "id": scene_id,
        "name": scene_id,
        "game": "gow1",
        "reached_via": reached_via,
        "hitches": hitches,
        "fps": round(1000.0 / median, 2) if median > 0 else 0.0,
        "frame_ms": {
            "count": 120,
            "min": round(median * 0.9, 4),
            "mean": median,
            "median": median,
            "p95": p95,
            "p99": round(p95 * 1.05, 4),
            "max": round(p95 * 1.1, 4),
            "spread_pct": spread_pct,
        },
        "game_ms": {"count": 120, "median": game_med, "p95": game_med * 1.1},
        "rsx_ms": {"count": 120, "median": rsx_med if rsx_med is not None else median, "p95": p95},
        "gpu_ms": {"count": 117 if gpu_med is not None else 0, "median": gpu_med, "p95": gpu_med},
    }


def _make_report(scenes: list[dict], *, size: str = "1280x720", gpu: str = "MockGPU", os_name: str = "Linux") -> dict:
    return {
        "ok": True,
        "schema_version": benchmark.SCHEMA_VERSION,
        "suite": "test",
        "elapsed_s": 1.0,
        "env": {
            "timestamp_utc": "2026-12-14T00:00:00Z",
            "git_commit": "abcdef1234567890",
            "git_short": "abcdef12",
            "git_dirty": False,
            "os": os_name,
            "gpu": gpu,
            "display": "headless-gamescope",
            "size": size,
            "conditions": {"repeat": 3},
        },
        "scenes": scenes,
    }


class TestBenchmarkStats(unittest.TestCase):
    def test_percentile_and_summarize_values(self) -> None:
        self.assertEqual(benchmark.percentile([5.0], 0.5), 5.0)
        self.assertEqual(benchmark.percentile([1.0, 2.0, 3.0, 4.0], 0.5), 2.5)
        self.assertAlmostEqual(benchmark.percentile([10.0, 20.0, 30.0, 40.0, 50.0], 0.95), 48.0)

        empty = benchmark.summarize_values([])
        self.assertEqual(empty["count"], 0)
        self.assertIsNone(empty["median"])

        vals = [float(i) for i in range(1, 101)]
        s = benchmark.summarize_values(vals)
        self.assertEqual(s["count"], 100)
        self.assertEqual(s["min"], 1.0)
        self.assertEqual(s["max"], 100.0)
        self.assertAlmostEqual(s["mean"], 50.5)
        self.assertAlmostEqual(s["median"], 50.5)
        self.assertAlmostEqual(s["p95"], 95.05)
        self.assertAlmostEqual(s["p99"], 99.01)

    def test_aggregate_repeats_computes_spread_and_handles_missing_gpu(self) -> None:
        runs = [
            {
                "count": 100,
                "hitch_ms": 33.333,
                "hitches": 1,
                "fps": 125.0,
                "frame_ms": {"count": 100, "min": 7.0, "mean": 8.0, "median": 8.0, "p95": 9.0, "p99": 9.5, "max": 10.0},
                "game_ms": {"count": 100, "min": 2.0, "mean": 2.5, "median": 2.5, "p95": 3.0, "p99": 3.2, "max": 3.5},
                "rsx_ms": {"count": 100, "min": 7.0, "mean": 8.0, "median": 8.0, "p95": 9.0, "p99": 9.5, "max": 10.0},
                "gpu_ms": {"count": 0, "min": None, "mean": None, "median": None, "p95": None, "p99": None, "max": None},
            },
            {
                "count": 100,
                "hitch_ms": 33.333,
                "hitches": 2,
                "fps": 121.95,
                "frame_ms": {"count": 100, "min": 7.2, "mean": 8.2, "median": 8.2, "p95": 9.2, "p99": 9.7, "max": 10.5},
                "game_ms": {"count": 100, "min": 2.1, "mean": 2.6, "median": 2.6, "p95": 3.1, "p99": 3.3, "max": 3.6},
                "rsx_ms": {"count": 100, "min": 7.2, "mean": 8.2, "median": 8.2, "p95": 9.2, "p99": 9.7, "max": 10.5},
                "gpu_ms": {"count": 0, "min": None, "mean": None, "median": None, "p95": None, "p99": None, "max": None},
            },
            {
                "count": 100,
                "hitch_ms": 33.333,
                "hitches": 0,
                "fps": 119.05,
                "frame_ms": {"count": 100, "min": 7.4, "mean": 8.4, "median": 8.4, "p95": 9.4, "p99": 9.9, "max": 11.0},
                "game_ms": {"count": 100, "min": 2.2, "mean": 2.7, "median": 2.7, "p95": 3.2, "p99": 3.4, "max": 3.7},
                "rsx_ms": {"count": 100, "min": 7.4, "mean": 8.4, "median": 8.4, "p95": 9.4, "p99": 9.9, "max": 11.0},
                "gpu_ms": {"count": 0, "min": None, "mean": None, "median": None, "p95": None, "p99": None, "max": None},
            },
        ]
        agg = benchmark.aggregate_repeats(runs)
        self.assertEqual(agg["repeats"], 3)
        self.assertEqual(agg["hitches"], 3)
        self.assertEqual(agg["frame_ms"]["count"], 300)
        self.assertAlmostEqual(agg["frame_ms"]["median"], 8.2)
        self.assertAlmostEqual(agg["frame_ms"]["p95"], 9.2)
        self.assertAlmostEqual(agg["frame_ms"]["min"], 7.0)
        self.assertAlmostEqual(agg["frame_ms"]["max"], 11.0)
        self.assertAlmostEqual(agg["frame_ms"]["spread_ms"], 0.4)
        self.assertAlmostEqual(agg["frame_ms"]["spread_pct"], round(0.4 / 8.2 * 100.0, 2))
        self.assertEqual(agg["gpu_ms"]["count"], 0)
        self.assertIsNone(agg["gpu_ms"]["median"])


class TestBenchmarkCompareAndVerdict(unittest.TestCase):
    def test_compare_ok_within_threshold(self) -> None:
        base = _make_report([_make_scene_result("s1", median=10.0, p95=11.0, spread_pct=1.0)])
        curr = _make_report([_make_scene_result("s1", median=10.3, p95=11.4, spread_pct=1.2)])
        cmp = benchmark.compare_results(curr, base, threshold_pct=5.0)
        self.assertTrue(cmp["passed"])
        self.assertEqual(cmp["verdict"], "ok")
        self.assertEqual(cmp["regressions"], [])
        self.assertEqual(cmp["scenes"][0]["median_delta_pct"], 3.0)
        self.assertFalse(cmp["scenes"][0]["noisy"])

    def test_compare_regression_fails_verdict(self) -> None:
        base = _make_report([
            _make_scene_result("s1", median=10.0, p95=11.0, spread_pct=1.0),
            _make_scene_result("s2", median=8.0, p95=9.0, spread_pct=1.5),
        ])
        curr = _make_report([
            _make_scene_result("s1", median=10.1, p95=11.1, spread_pct=1.0),
            _make_scene_result("s2", median=9.2, p95=10.4, spread_pct=1.2, rsx_med=9.2),
        ])
        cmp = benchmark.compare_results(curr, base, threshold_pct=5.0)
        self.assertFalse(cmp["passed"])
        self.assertEqual(cmp["verdict"], "regression")
        self.assertEqual(cmp["regressions"], ["s2"])
        s2_row = cmp["scenes"][1]
        self.assertEqual(s2_row["verdict"], "regression")
        self.assertEqual(s2_row["median_delta_pct"], 15.0)
        self.assertEqual(s2_row["subsystems"]["rsx_ms"]["delta_pct"], 15.0)
        table = benchmark.format_compare_table(cmp, baseline_name="main", current=curr, baseline=base)
        self.assertIn("REGRESSION", table)
        self.assertIn("+15.0%", table)

    def test_compare_improved_passes(self) -> None:
        base = _make_report([_make_scene_result("s1", median=10.0, p95=12.0, spread_pct=1.0)])
        curr = _make_report([_make_scene_result("s1", median=8.5, p95=10.0, spread_pct=1.0)])
        cmp = benchmark.compare_results(curr, base, threshold_pct=5.0)
        self.assertTrue(cmp["passed"])
        self.assertEqual(cmp["verdict"], "improved")
        self.assertEqual(cmp["improvements"], ["s1"])

    def test_compare_noise_check_and_env_warnings(self) -> None:
        base = _make_report(
            [_make_scene_result("s1", median=10.0, p95=12.0, spread_pct=8.5, reached_via="snapshot")],
            size="1280x720",
            gpu="GPU-A",
        )
        curr = _make_report(
            [_make_scene_result("s1", median=10.7, p95=12.9, spread_pct=7.0, reached_via="level_load")],
            size="1920x1080",
            gpu="GPU-B",
        )
        cmp = benchmark.compare_results(curr, base, threshold_pct=5.0)
        self.assertFalse(cmp["passed"])
        self.assertTrue(cmp["scenes"][0]["noisy"])
        self.assertEqual(cmp["noisy_scenes"], ["s1"])
        joined_warnings = "\n".join(cmp["warnings"])
        self.assertIn("window size differs", joined_warnings)
        self.assertIn("GPU differs", joined_warnings)
        self.assertIn("reach method differs", joined_warnings)
        table = benchmark.format_compare_table(cmp, baseline_name="b", current=curr, baseline=base)
        self.assertIn("REGRESSION (noisy)", table)

        # Busy-host load warning
        busy_curr = _make_report([_make_scene_result("s1", median=10.0, p95=11.0, spread_pct=1.0)])
        busy_curr["env"]["cpu_count"] = 8
        busy_curr["env"]["load_avg_1m"] = 9.5
        cmp_busy = benchmark.compare_results(busy_curr, _make_report([_make_scene_result("s1", median=10.0, p95=11.0, spread_pct=1.0)]))
        self.assertTrue(any("host was busy" in w for w in cmp_busy["warnings"]))


class TestBenchmarkBaselinesAndScenes(unittest.TestCase):
    def test_default_scenes_file_valid(self) -> None:
        suite_name, defaults, scenes = benchmark.load_scenes()
        self.assertEqual(suite_name, "default")
        self.assertGreaterEqual(len(scenes), 5)
        ids = {s["id"] for s in scenes}
        self.assertIn("gow1_athens", ids)
        self.assertIn("gow1_desert", ids)
        self.assertIn("gow1_pandora", ids)
        self.assertIn("gow1_hades", ids)
        self.assertIn("gow1_poseidon_rage", ids)
        self.assertIn("gow2_rhodes", ids)

        _, _, subset = benchmark.load_scenes(only=["gow1_athens,gow2_rhodes"])
        self.assertEqual([s["id"] for s in subset], ["gow1_athens", "gow2_rhodes"])

        with self.assertRaises(HarnessError):
            benchmark.load_scenes(only=["does_not_exist"])

    def test_baseline_save_load_list_and_validation(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            rep = _make_report([_make_scene_result("s1", median=8.0, p95=9.0)])
            saved = benchmark.save_baseline("main", rep, root=tmp)
            self.assertTrue(saved.is_file())
            loaded = benchmark.load_baseline("main", root=tmp)
            self.assertEqual(loaded["scenes"][0]["id"], "s1")
            listed = benchmark.list_baselines(root=tmp)
            self.assertEqual([b["name"] for b in listed], ["main"])

            with self.assertRaises(HarnessError):
                benchmark.validate_baseline_name("../escape")
            with self.assertRaises(HarnessError):
                benchmark.load_baseline("missing_name", root=tmp)


class TestBenchmarkEndToEndWithMockGame(unittest.TestCase):
    def _mock_session_factory(self, *, base_ms: float = 8.0, jitter_ms: float = 0.2):
        @contextmanager
        def _factory(game: str, *, port: int, size: str, extra_env=None):
            mg = MockGame(port=0, game=game, tick_hz=500.0, mock_frame_ms=base_ms)
            mg.set_mock_timings(frame_ms=base_ms, game_ms=2.5, rsx_ms=base_ms, gpu_ms=1.1, jitter_ms=jitter_ms)
            mg.start()
            client = HarnessClient(port=mg.port, timeout=10.0)
            try:
                yield client, {"display": "mock-headless", "proton": "/mock/GE-Proton9-20", "gpu": "Mock RTX"}
            finally:
                client.close()
                mg.stop()

        return _factory

    def test_mock_game_frame_stats_and_spin_regression(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            # 1. Run baseline on default scenes subset (gow1_athens, gow1_poseidon_rage, gow2_rhodes)
            rep_base = benchmark.run_benchmark(
                only=["gow1_athens", "gow1_poseidon_rage", "gow2_rhodes"],
                frames=20,
                warmup=5,
                repeat=2,
                snapshots_root=tmp,
                session_factory=self._mock_session_factory(base_ms=8.0),
            )
            self.assertTrue(rep_base["ok"])
            self.assertEqual(len(rep_base["scenes"]), 3)
            # Snapshots are absent in tmp -> fell back to level_load with a note
            for sc in rep_base["scenes"]:
                self.assertEqual(sc["reached_via"], "level_load")
                self.assertIn("fell back to level_load", sc.get("note", ""))
                self.assertAlmostEqual(sc["frame_ms"]["median"], 8.0, delta=0.5)
                self.assertAlmostEqual(sc["gpu_ms"]["median"], 1.1, delta=0.1)

            benchmark.save_baseline("main", rep_base, root=tmp)

            # 2. Re-run with same build -> OK
            rep_same = benchmark.run_benchmark(
                only=["gow1_athens", "gow1_poseidon_rage", "gow2_rhodes"],
                frames=20,
                warmup=5,
                repeat=2,
                snapshots_root=tmp,
                session_factory=self._mock_session_factory(base_ms=8.0),
            )
            cmp_ok = benchmark.compare_results(rep_same, benchmark.load_baseline("main", root=tmp), threshold_pct=5.0)
            self.assertTrue(cmp_ok["passed"])
            self.assertEqual(cmp_ok["verdict"], "ok")

            # 3. Re-run with deliberate slowdown via bench_spin_us=2500 (+2.5 ms -> +31.25%) -> REGRESSION
            rep_slow = benchmark.run_benchmark(
                only=["gow1_athens", "gow1_poseidon_rage", "gow2_rhodes"],
                frames=20,
                warmup=5,
                repeat=2,
                spin_us=2500,
                snapshots_root=tmp,
                session_factory=self._mock_session_factory(base_ms=8.0),
            )
            cmp_reg = benchmark.compare_results(rep_slow, benchmark.load_baseline("main", root=tmp), threshold_pct=5.0)
            self.assertFalse(cmp_reg["passed"])
            self.assertEqual(cmp_reg["verdict"], "regression")
            self.assertEqual(len(cmp_reg["regressions"]), 3)

    def test_cli_benchmark_save_compare_and_exit_codes(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            factory = self._mock_session_factory(base_ms=10.0, jitter_ms=0.1)
            with mock.patch.dict(os.environ, {"GOWC_HARNESS_BENCHMARKS": tmp, "GOWC_HARNESS_SNAPSHOTS": tmp}):
                with mock.patch.object(benchmark, "_default_game_session", side_effect=factory):
                    # Save baseline (table output)
                    out_buf = io.StringIO()
                    err_buf = io.StringIO()
                    with redirect_stdout(out_buf), redirect_stderr(err_buf):
                        rc = cli.main([
                            "benchmark",
                            "--scene", "gow1_athens",
                            "--frames", "15",
                            "--warmup", "3",
                            "--repeat", "2",
                            "--save-baseline", "base",
                        ])
                    self.assertEqual(rc, 0, err_buf.getvalue())
                    self.assertIn("gow1_athens", out_buf.getvalue())
                    self.assertIn("Saved baseline 'base'", out_buf.getvalue())

                    # Compare with no slowdown -> exit 0, JSON output
                    out_buf = io.StringIO()
                    err_buf = io.StringIO()
                    with redirect_stdout(out_buf), redirect_stderr(err_buf):
                        rc = cli.main([
                            "benchmark",
                            "--scene", "gow1_athens",
                            "--frames", "15",
                            "--warmup", "3",
                            "--repeat", "2",
                            "--compare", "base",
                            "--json",
                        ])
                    self.assertEqual(rc, 0, err_buf.getvalue())
                    payload = json.loads(out_buf.getvalue())
                    self.assertTrue(payload["passed"])
                    self.assertEqual(payload["comparison"]["verdict"], "ok")

                    # Compare with +3ms spin -> exit 1 (regression caught!)
                    out_buf = io.StringIO()
                    err_buf = io.StringIO()
                    with redirect_stdout(out_buf), redirect_stderr(err_buf):
                        rc = cli.main([
                            "benchmark",
                            "--scene", "gow1_athens",
                            "--frames", "15",
                            "--warmup", "3",
                            "--repeat", "2",
                            "--compare", "base",
                            "--spin-us", "3000",
                        ])
                    self.assertEqual(rc, 1)
                    self.assertIn("REGRESSION", out_buf.getvalue())

    def test_mcp_benchmark_tool(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            factory = self._mock_session_factory(base_ms=10.0, jitter_ms=0.1)
            server = mcp_server.HarnessMCPServer()
            with mock.patch.dict(os.environ, {"GOWC_HARNESS_BENCHMARKS": tmp, "GOWC_HARNESS_SNAPSHOTS": tmp}):
                with mock.patch.object(benchmark, "_default_game_session", side_effect=factory):
                    res_save = server._tool_benchmark({
                        "only": ["gow1_athens"],
                        "frames": 15,
                        "warmup": 3,
                        "repeat": 2,
                        "save_baseline": "mcp_base",
                    })
                    self.assertTrue(res_save["ok"])
                    self.assertIn("summary", res_save)
                    self.assertEqual(res_save["baseline_name"], "mcp_base")

                    res_list = server._tool_benchmark({"list_baselines": True})
                    self.assertEqual([b["name"] for b in res_list["baselines"]], ["mcp_base"])

                    res_reg = server._tool_benchmark({
                        "only": ["gow1_athens"],
                        "frames": 15,
                        "warmup": 3,
                        "repeat": 2,
                        "compare": "mcp_base",
                        "spin_us": 3000,
                    })
                    self.assertFalse(res_reg["passed"])
                    self.assertEqual(res_reg["comparison"]["verdict"], "regression")


if __name__ == "__main__":
    unittest.main()
