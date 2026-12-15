"""Performance benchmark runner, baseline storage, and regression comparison for the agent harness.

Runs a fixed list of GOW1/GOW2 scenes off-screen under fixed conditions (fixed window size,
frame pacing off so uncapped work is timed, fixed_step on, audio muted, synchronous shaders
during warm-up, warm-up frames discarded), collects per-frame timings via ``frame_stats``
(``frame_ms``, ``game_ms``, ``rsx_ms``, ``gpu_ms`` and hitches), and either saves a baseline
under ``build/harness/benchmarks/<name>.json`` or compares against one with a regression verdict
and repeat-spread noise check.

Python 3.9+, standard library only.
"""
from __future__ import annotations

import argparse
from contextlib import contextmanager
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import statistics
import subprocess
import sys
import time
from typing import Any, Callable, Iterator, Mapping, Sequence

from . import goto as _goto
from . import runner as _runner
from . import snapshot as _snapshot
from .client import HarnessClient, HarnessError, resolve_port

SCHEMA_VERSION = 1
DEFAULT_FRAMES = 120
DEFAULT_WARMUP = 45
DEFAULT_REPEAT = 3
DEFAULT_THRESHOLD_PCT = 5.0
DEFAULT_HITCH_MS = 33.333
DEFAULT_SIZE = "1280x720"

_BASELINE_NAME_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
_SERIES_KEYS = ("frame_ms", "game_ms", "rsx_ms", "gpu_ms")
_VALID_GAMES = ("gow1", "gow2")


def _repo_root() -> Path:
    return Path(__file__).resolve().parents[3]


def default_scenes_path() -> Path:
    return Path(__file__).resolve().parents[1] / "benchmarks" / "default.json"


def baselines_root(root: str | os.PathLike[str] | None = None) -> Path:
    """Return directory for saved baselines (default: <repo>/build/harness/benchmarks)."""
    if root is not None:
        return Path(os.path.expanduser(str(root))).resolve()
    env = os.environ.get("GOWC_HARNESS_BENCHMARKS", "").strip()
    if env:
        return Path(os.path.expanduser(env)).resolve()
    return _repo_root() / "build" / "harness" / "benchmarks"


def validate_baseline_name(name: str) -> str:
    if not isinstance(name, str) or not name.strip():
        raise HarnessError("baseline name must be a non-empty string")
    cleaned = name.strip()
    if "/" in cleaned or "\\" in cleaned or ".." in cleaned or not _BASELINE_NAME_RE.match(cleaned):
        raise HarnessError(
            f"invalid baseline name {name!r}: use 1..64 chars matching [A-Za-z0-9._-] starting with alnum"
        )
    return cleaned


def baseline_path(name: str, *, root: str | os.PathLike[str] | None = None) -> Path:
    return baselines_root(root) / f"{validate_baseline_name(name)}.json"


# ---------------------------------------------------------------------------
# Pure statistics, aggregation, and comparison helpers
# ---------------------------------------------------------------------------


def percentile(sorted_vals: Sequence[float], p: float) -> float:
    """Linear-interpolated percentile over a non-empty ascending sequence (p in [0, 1])."""
    n = len(sorted_vals)
    if n == 0:
        raise ValueError("percentile requires at least one value")
    if n == 1:
        return float(sorted_vals[0])
    pos = max(0.0, min(1.0, float(p))) * (n - 1)
    lo = int(math.floor(pos))
    hi = min(lo + 1, n - 1)
    frac = pos - lo
    return float(sorted_vals[lo]) + (float(sorted_vals[hi]) - float(sorted_vals[lo])) * frac


def summarize_values(values: Sequence[float]) -> dict[str, Any]:
    """Compute count/min/mean/median/p95/p99/max matching the game's frame_stats layout."""
    if not values:
        return {
            "count": 0,
            "min": None,
            "mean": None,
            "median": None,
            "p95": None,
            "p99": None,
            "max": None,
        }
    xs = sorted(float(v) for v in values)
    return {
        "count": len(xs),
        "min": round(xs[0], 4),
        "mean": round(sum(xs) / len(xs), 4),
        "median": round(percentile(xs, 0.50), 4),
        "p95": round(percentile(xs, 0.95), 4),
        "p99": round(percentile(xs, 0.99), 4),
        "max": round(xs[-1], 4),
    }


def _agg_series_across_repeats(runs: Sequence[Mapping[str, Any]], key: str) -> dict[str, Any]:
    """Aggregate one timing series (e.g. 'frame_ms') across R repeat frame_stats replies."""
    valid = [r.get(key) for r in runs if isinstance(r.get(key), Mapping) and int(r.get(key, {}).get("count") or 0) > 0]
    if not valid:
        return {
            "count": 0,
            "min": None,
            "mean": None,
            "median": None,
            "p95": None,
            "p99": None,
            "max": None,
            "repeat_medians": [],
            "repeat_p95s": [],
            "spread_ms": None,
            "spread_pct": None,
            "stdev_ms": None,
        }

    medians = [float(s["median"]) for s in valid if s.get("median") is not None]
    means = [float(s["mean"]) for s in valid if s.get("mean") is not None]
    p95s = [float(s["p95"]) for s in valid if s.get("p95") is not None]
    p99s = [float(s["p99"]) for s in valid if s.get("p99") is not None]
    mins = [float(s["min"]) for s in valid if s.get("min") is not None]
    maxs = [float(s["max"]) for s in valid if s.get("max") is not None]
    total_count = sum(int(s.get("count") or 0) for s in valid)

    agg_med = statistics.median(medians) if medians else None
    agg_mean = statistics.median(means) if means else None
    agg_p95 = statistics.median(p95s) if p95s else None
    agg_p99 = statistics.median(p99s) if p99s else None
    agg_min = min(mins) if mins else None
    agg_max = max(maxs) if maxs else None

    spread_ms: float | None = None
    spread_pct: float | None = None
    stdev_ms: float | None = None
    if len(medians) >= 2 and agg_med is not None:
        spread_ms = max(medians) - min(medians)
        spread_pct = (spread_ms / agg_med * 100.0) if agg_med > 1e-9 else 0.0
        stdev_ms = statistics.stdev(medians)

    return {
        "count": total_count,
        "min": round(agg_min, 4) if agg_min is not None else None,
        "mean": round(agg_mean, 4) if agg_mean is not None else None,
        "median": round(agg_med, 4) if agg_med is not None else None,
        "p95": round(agg_p95, 4) if agg_p95 is not None else None,
        "p99": round(agg_p99, 4) if agg_p99 is not None else None,
        "max": round(agg_max, 4) if agg_max is not None else None,
        "repeat_medians": [round(m, 4) for m in medians],
        "repeat_p95s": [round(p, 4) for p in p95s],
        "spread_ms": round(spread_ms, 4) if spread_ms is not None else None,
        "spread_pct": round(spread_pct, 2) if spread_pct is not None else None,
        "stdev_ms": round(stdev_ms, 4) if stdev_ms is not None else None,
    }


def aggregate_repeats(runs: Sequence[Mapping[str, Any]]) -> dict[str, Any]:
    """Combine R repeat ``frame_stats`` replies into a single scene summary with spread."""
    if not runs:
        raise ValueError("aggregate_repeats requires at least one run")
    out: dict[str, Any] = {
        "repeats": len(runs),
        "hitch_ms": runs[0].get("hitch_ms", DEFAULT_HITCH_MS),
        "hitches": sum(int(r.get("hitches") or 0) for r in runs),
    }
    for key in _SERIES_KEYS:
        out[key] = _agg_series_across_repeats(runs, key)

    mean_frame = out["frame_ms"].get("mean")
    out["fps"] = round(1000.0 / mean_frame, 2) if mean_frame and mean_frame > 1e-6 else 0.0
    out["runs"] = [
        {
            "count": int(r.get("count") or 0),
            "hitches": int(r.get("hitches") or 0),
            "fps": round(float(r.get("fps") or 0.0), 2),
            **{k: r.get(k) for k in _SERIES_KEYS if k in r},
        }
        for r in runs
    ]
    return out


def _pct_delta(base: float | None, curr: float | None) -> tuple[float | None, float | None]:
    if base is None or curr is None:
        return None, None
    delta_ms = curr - base
    if abs(base) <= 1e-9:
        return round(delta_ms, 4), None
    return round(delta_ms, 4), round((delta_ms / base) * 100.0, 2)


def compare_results(
    current: Mapping[str, Any],
    baseline: Mapping[str, Any],
    *,
    threshold_pct: float = DEFAULT_THRESHOLD_PCT,
) -> dict[str, Any]:
    """Compare ``current`` benchmark results against ``baseline`` and issue a verdict.

    A scene is flagged ``"regression"`` when its ``frame_ms.median`` increased by strictly more
    than ``threshold_pct`` percent, ``"improved"`` when it decreased by strictly more than
    ``threshold_pct`` percent, and ``"ok"`` otherwise. Repeat-to-repeat spread from both runs is
    carried into ``noise_pct`` and ``noisy`` so a reader can separate noise from real changes.
    """
    if threshold_pct < 0 or not math.isfinite(threshold_pct):
        raise ValueError(f"threshold_pct must be a finite non-negative number, got {threshold_pct!r}")

    base_scenes = {s["id"]: s for s in baseline.get("scenes", []) if isinstance(s, Mapping) and "id" in s}
    curr_scenes = {s["id"]: s for s in current.get("scenes", []) if isinstance(s, Mapping) and "id" in s}

    warnings: list[str] = []
    base_env = baseline.get("env") or {}
    curr_env = current.get("env") or {}
    for field, label in (("size", "window size"), ("gpu", "GPU"), ("os", "OS"), ("display", "display mode")):
        bv = base_env.get(field)
        cv = curr_env.get(field)
        if bv and cv and bv != cv:
            warnings.append(f"{label} differs: baseline={bv!r} vs current={cv!r}")
    for tag, env_dict in (("baseline", base_env), ("current", curr_env)):
        load1 = env_dict.get("load_avg_1m")
        cpus = env_dict.get("cpu_count")
        if isinstance(load1, (int, float)) and isinstance(cpus, int) and cpus > 0 and load1 > max(2.0, cpus * 0.5):
            warnings.append(f"host was busy during {tag} run (1m load avg {load1:.2f} on {cpus} CPUs)")

    comparisons: list[dict[str, Any]] = []
    regressions: list[str] = []
    improvements: list[str] = []
    noisy_scenes: list[str] = []

    for scene in current.get("scenes", []):
        sid = scene["id"]
        if sid not in base_scenes:
            warnings.append(f"scene '{sid}' is not in baseline; skipped in comparison")
            continue
        b = base_scenes[sid]
        if b.get("reached_via") and scene.get("reached_via") and b["reached_via"] != scene["reached_via"]:
            warnings.append(
                f"scene '{sid}' reach method differs: baseline={b['reached_via']} vs current={scene['reached_via']}"
            )

        bf = b.get("frame_ms") or {}
        cf = scene.get("frame_ms") or {}
        b_med, c_med = bf.get("median"), cf.get("median")
        b_p95, c_p95 = bf.get("p95"), cf.get("p95")
        med_dms, med_dpct = _pct_delta(b_med, c_med)
        p95_dms, p95_dpct = _pct_delta(b_p95, c_p95)

        b_spread = bf.get("spread_pct")
        c_spread = cf.get("spread_pct")
        spreads = [x for x in (b_spread, c_spread) if isinstance(x, (int, float))]
        noise_pct = round(max(spreads), 2) if spreads else None

        if med_dpct is None:
            scene_verdict = "unknown"
        elif med_dpct > threshold_pct:
            scene_verdict = "regression"
            regressions.append(sid)
        elif med_dpct < -threshold_pct:
            scene_verdict = "improved"
            improvements.append(sid)
        else:
            scene_verdict = "ok"

        noisy = False
        if noise_pct is not None:
            if noise_pct > threshold_pct:
                noisy = True
            elif med_dpct is not None and abs(med_dpct) > threshold_pct and abs(med_dpct) <= noise_pct:
                noisy = True
        if noisy:
            noisy_scenes.append(sid)

        sub_deltas: dict[str, dict[str, Any]] = {}
        for sub_key in ("game_ms", "rsx_ms", "gpu_ms"):
            bs = (b.get(sub_key) or {}).get("median")
            cs = (scene.get(sub_key) or {}).get("median")
            dms, dpct = _pct_delta(bs, cs)
            sub_deltas[sub_key] = {
                "baseline_median": bs,
                "current_median": cs,
                "delta_ms": dms,
                "delta_pct": dpct,
            }

        comparisons.append(
            {
                "id": sid,
                "name": scene.get("name", sid),
                "game": scene.get("game"),
                "baseline_median_ms": b_med,
                "current_median_ms": c_med,
                "median_delta_ms": med_dms,
                "median_delta_pct": med_dpct,
                "baseline_p95_ms": b_p95,
                "current_p95_ms": c_p95,
                "p95_delta_ms": p95_dms,
                "p95_delta_pct": p95_dpct,
                "baseline_spread_pct": b_spread,
                "current_spread_pct": c_spread,
                "noise_pct": noise_pct,
                "noisy": noisy,
                "baseline_hitches": b.get("hitches", 0),
                "current_hitches": scene.get("hitches", 0),
                "subsystems": sub_deltas,
                "verdict": scene_verdict,
            }
        )

    for sid in base_scenes:
        if sid not in curr_scenes:
            warnings.append(f"baseline scene '{sid}' was not run in current benchmark")

    if noisy_scenes:
        warnings.append(
            f"repeat spread exceeded threshold or delta on: {', '.join(noisy_scenes)} "
            "(consider increasing --repeat or --frames)"
        )

    if regressions:
        overall = "regression"
    elif improvements:
        overall = "improved"
    else:
        overall = "ok"

    return {
        "threshold_pct": threshold_pct,
        "verdict": overall,
        "passed": overall != "regression",
        "regressions": regressions,
        "improvements": improvements,
        "noisy_scenes": noisy_scenes,
        "warnings": warnings,
        "scenes": comparisons,
    }


# ---------------------------------------------------------------------------
# Environment & baseline persistence
# ---------------------------------------------------------------------------


def _sha256_file(path: Path) -> str | None:
    if not path.is_file():
        return None
    h = hashlib.sha256()
    with path.open("rb") as fp:
        while True:
            chunk = fp.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def _run_short_cmd(cmd: Sequence[str], *, cwd: Path | None = None, timeout: float = 3.0) -> str | None:
    try:
        res = subprocess.run(
            list(cmd),
            cwd=str(cwd) if cwd else None,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            timeout=timeout,
            check=False,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if res.returncode != 0:
        return None
    return res.stdout.strip()


def _detect_cpu_model() -> str:
    if sys.platform.startswith("linux"):
        try:
            for line in Path("/proc/cpuinfo").read_text(encoding="utf-8", errors="replace").splitlines():
                if line.lower().startswith("model name") and ":" in line:
                    return line.split(":", 1)[1].strip()
        except OSError:
            pass
    return platform.processor() or platform.machine() or "unknown"


def _detect_gpu_driver_linux() -> tuple[str | None, str | None]:
    """Best-effort GPU & Vulkan driver detection on Linux (fast, optional)."""
    if not sys.platform.startswith("linux"):
        return None, None
    out = _run_short_cmd(["vulkaninfo", "--summary"], timeout=4.0)
    if not out:
        return None, None
    gpu: str | None = None
    driver: str | None = None
    driver_info: str | None = None
    for line in out.splitlines():
        s = line.strip()
        if s.startswith("deviceName") and "=" in s and gpu is None:
            cand = s.split("=", 1)[1].strip()
            if "llvmpipe" not in cand.lower():
                gpu = cand
        elif s.startswith("driverName") and "=" in s and driver is None:
            driver = s.split("=", 1)[1].strip()
        elif s.startswith("driverInfo") and "=" in s and driver_info is None:
            driver_info = s.split("=", 1)[1].strip()
    if driver and driver_info:
        return gpu, f"{driver} ({driver_info})"
    return gpu, driver or driver_info


def _extract_gpu_from_logs(lines: Sequence[Mapping[str, Any]]) -> str | None:
    for entry in lines:
        text = str(entry.get("text", ""))
        if "[d3d12] adapter:" in text:
            return text.split("[d3d12] adapter:", 1)[1].strip()
    return None


def collect_environment(
    *,
    games: Sequence[str],
    size: str,
    display: str | None = None,
    proton: str | None = None,
    gpu_from_log: str | None = None,
    conditions: Mapping[str, Any] | None = None,
    cmake_dir: Path | None = None,
) -> dict[str, Any]:
    """Gather reproducible environment metadata for a benchmark report."""
    repo = _repo_root()
    commit = _run_short_cmd(["git", "rev-parse", "HEAD"], cwd=repo)
    short_commit = commit[:8] if commit else None
    dirty_out = _run_short_cmd(["git", "status", "--porcelain"], cwd=repo)
    git_dirty = bool(dirty_out) if dirty_out is not None else None

    vk_gpu, gpu_driver = _detect_gpu_driver_linux()
    gpu = gpu_from_log or vk_gpu or "unknown"

    cdir = cmake_dir if cmake_dir is not None else _runner.CMAKE_DIR
    exe_hashes: dict[str, str | None] = {}
    for g in sorted(set(games)):
        exe_hashes[g] = _sha256_file(cdir / f"{g}.exe")

    proton_name = Path(proton).name if proton else None
    load_avg_1m: float | None = None
    if hasattr(os, "getloadavg"):
        try:
            load_avg_1m = round(float(os.getloadavg()[0]), 2)
        except OSError:
            pass

    return {
        "timestamp_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "git_commit": commit,
        "git_short": short_commit,
        "git_dirty": git_dirty,
        "os": platform.platform(),
        "platform": sys.platform,
        "machine": platform.machine(),
        "cpu": _detect_cpu_model(),
        "cpu_count": os.cpu_count(),
        "load_avg_1m": load_avg_1m,
        "gpu": gpu,
        "gpu_driver": gpu_driver,
        "proton": proton_name,
        "proton_path": proton,
        "display": display,
        "size": size,
        "exe_hashes": exe_hashes,
        "conditions": dict(conditions or {}),
    }


def save_baseline(
    name: str,
    report: Mapping[str, Any],
    *,
    root: str | os.PathLike[str] | None = None,
) -> Path:
    path = baseline_path(name, root=root)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + f".tmp.{os.getpid()}")
    payload = dict(report)
    payload["baseline_name"] = validate_baseline_name(name)
    tmp.write_text(json.dumps(payload, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    os.replace(tmp, path)
    return path


def load_baseline(
    name: str,
    *,
    root: str | os.PathLike[str] | None = None,
) -> dict[str, Any]:
    path = baseline_path(name, root=root)
    if not path.is_file():
        avail = [b["name"] for b in list_baselines(root=root)]
        hint = f" (available: {', '.join(avail)})" if avail else " (no baselines saved yet)"
        raise HarnessError(f"baseline {name!r} not found at {path}{hint}")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise HarnessError(f"failed to load baseline {name!r}: {exc}") from exc
    if not isinstance(data, dict) or not isinstance(data.get("scenes"), list):
        raise HarnessError(f"invalid baseline file: {path}")
    return data


def list_baselines(*, root: str | os.PathLike[str] | None = None) -> list[dict[str, Any]]:
    folder = baselines_root(root)
    if not folder.is_dir():
        return []
    out: list[dict[str, Any]] = []
    for p in sorted(folder.glob("*.json")):
        entry: dict[str, Any] = {"name": p.stem, "path": str(p)}
        try:
            data = json.loads(p.read_text(encoding="utf-8"))
            env = data.get("env") or {}
            entry["timestamp_utc"] = env.get("timestamp_utc")
            entry["git_short"] = env.get("git_short")
            entry["size"] = env.get("size")
            entry["scenes"] = len(data.get("scenes", []))
        except (OSError, json.JSONDecodeError, TypeError):
            pass
        out.append(entry)
    return out


# ---------------------------------------------------------------------------
# Scene list loading
# ---------------------------------------------------------------------------


def load_scenes(
    path: str | os.PathLike[str] | None = None,
    *,
    only: Sequence[str] | None = None,
) -> tuple[str, dict[str, Any], list[dict[str, Any]]]:
    """Load and validate a benchmark scene list JSON file.

    Returns ``(suite_name, defaults_dict, scenes_list)``.
    """
    src = Path(path).expanduser().resolve() if path else default_scenes_path()
    if not src.is_file():
        raise HarnessError(f"benchmark scenes file not found: {src}")
    try:
        raw = json.loads(src.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise HarnessError(f"failed to read scenes file {src}: {exc}") from exc

    if not isinstance(raw, dict) or not isinstance(raw.get("scenes"), list) or not raw["scenes"]:
        raise HarnessError(f"scenes file {src} must be a JSON object with a non-empty 'scenes' list")

    suite_name = str(raw.get("name") or src.stem)
    defaults = dict(raw.get("defaults") or {})
    scenes: list[dict[str, Any]] = []
    seen: set[str] = set()
    for i, item in enumerate(raw["scenes"]):
        if not isinstance(item, dict):
            raise HarnessError(f"scenes[{i}] must be a JSON object")
        sid = str(item.get("id") or "").strip()
        if not sid:
            raise HarnessError(f"scenes[{i}] is missing 'id'")
        if sid in seen:
            raise HarnessError(f"duplicate scene id {sid!r}")
        seen.add(sid)
        game = str(item.get("game") or "").strip().lower()
        if game not in _VALID_GAMES:
            raise HarnessError(f"scene {sid!r}: unsupported game {game!r} (expected one of {_VALID_GAMES})")
        if not item.get("level") and not item.get("snapshot"):
            raise HarnessError(f"scene {sid!r}: must specify 'level' and/or 'snapshot'")
        scenes.append(dict(item, id=sid, game=game))

    if only:
        want: list[str] = []
        for entry in only:
            for part in str(entry).split(","):
                p = part.strip()
                if p:
                    want.append(p)
        unknown = [w for w in want if w not in seen]
        if unknown:
            raise HarnessError(f"unknown scene id(s): {', '.join(unknown)} (available: {', '.join(seen)})")
        want_set = set(want)
        scenes = [s for s in scenes if s["id"] in want_set]

    return suite_name, defaults, scenes


# ---------------------------------------------------------------------------
# Live scene measurement & runner orchestration
# ---------------------------------------------------------------------------


def _wait_for_menu_or_play(client: HarnessClient, timeout: float = 90.0) -> dict[str, Any]:
    deadline = time.monotonic() + timeout
    last: dict[str, Any] = {}
    while True:
        try:
            st = client.request("game_state")
            last = st
            if st.get("flow_state_name") in ("menu", "playing"):
                return st
        except HarnessError as exc:
            last = {"error": str(exc)}
        if time.monotonic() >= deadline:
            raise HarnessError(f"game did not reach menu or playing within {timeout:g} s", last)
        time.sleep(0.1)


def _run_scene_commands(client: HarnessClient, commands: Sequence[Mapping[str, Any]], *, allow_error: bool = False) -> None:
    for entry in commands:
        cmd = str(entry.get("cmd") or "").strip()
        if not cmd:
            continue
        args = dict(entry.get("args") or {})
        try:
            client.request(cmd, **args)
        except HarnessError:
            if not allow_error:
                raise


def _reach_scene(
    client: HarnessClient,
    scene: Mapping[str, Any],
    *,
    snapshots_root: str | os.PathLike[str] | None = None,
    timeout: float = 120.0,
) -> tuple[str, str | None]:
    """Reach ``scene`` via snapshot if present, else fall back to ``level_load``."""
    game = str(scene["game"])
    snap = scene.get("snapshot")
    level = scene.get("level")
    pos = scene.get("pos")
    from_level = scene.get("from_level")
    until = str(scene.get("until") or _goto.DEFAULT_UNTIL)

    if snap:
        bin_path, _ = _snapshot.snapshot_paths(str(snap), game, root=snapshots_root)
        if bin_path.is_file():
            _goto.goto(
                client,
                snapshot=str(snap),
                game=game,
                pos=pos,
                settle_frames=3,
                timeout=timeout,
                snapshots_root=str(snapshots_root) if snapshots_root is not None else None,
                until=until,
            )
            return "snapshot", None
        if not level:
            raise HarnessError(f"scene {scene['id']!r}: snapshot {snap!r} not found and no fallback 'level' configured")
        _goto.goto(
            client,
            level=str(level),
            pos=pos,
            from_level=str(from_level) if from_level else None,
            settle_frames=3,
            timeout=timeout,
            until=until,
        )
        return "level_load", f"snapshot '{snap}' not found; fell back to level_load '{level}'"

    _goto.goto(
        client,
        level=str(level),
        pos=pos,
        from_level=str(from_level) if from_level else None,
        settle_frames=3,
        timeout=timeout,
        until=until,
    )
    return "level_load", None


def measure_scene(
    client: HarnessClient,
    scene: Mapping[str, Any],
    *,
    frames: int,
    warmup_frames: int,
    repeat: int,
    hitch_ms: float = DEFAULT_HITCH_MS,
    snapshots_root: str | os.PathLike[str] | None = None,
    timeout: float = 120.0,
) -> dict[str, Any]:
    """Navigate to one scene, warm up, and measure ``repeat`` windows of ``frames`` shown frames."""
    if frames < 1:
        raise ValueError("frames must be >= 1")
    if repeat < 1:
        raise ValueError("repeat must be >= 1")
    if warmup_frames < 0:
        raise ValueError("warmup_frames must be >= 0")

    t0 = time.monotonic()
    reached_via, fallback_note = _reach_scene(client, scene, snapshots_root=snapshots_root, timeout=timeout)
    setup_cmds = scene.get("setup") or []
    teardown_cmds = scene.get("teardown") or []
    pad_script = scene.get("pad_script")

    try:
        if setup_cmds:
            _run_scene_commands(client, setup_cmds)

        # Warm-up window: ignored from measurements so shader/PSO caches and streaming settle.
        if warmup_frames > 0:
            client.request("wait", frames=int(warmup_frames), timeout_ms=max(30000, int(warmup_frames) * 250))

        runs: list[dict[str, Any]] = []
        wait_timeout_ms = max(30000, int(frames + 5) * 250)
        for rep_idx in range(repeat):
            if rep_idx > 0:
                # Brief settle between repeats (especially after pad_script effects).
                client.request("wait", frames=15, timeout_ms=15000)
            client.request("frame_stats", reset=True)
            if pad_script:
                client.request("pad", script=str(pad_script), append=False)
            # Wait frames + 1 flips because the first flip after reset establishes prev_flip_t.
            client.request("wait", frames=int(frames) + 1, timeout_ms=wait_timeout_ms)
            stats = client.request("frame_stats", frames=int(frames), hitch_ms=float(hitch_ms))
            runs.append(stats)
            if pad_script:
                client.request("pad_clear")
    finally:
        if teardown_cmds:
            _run_scene_commands(client, teardown_cmds, allow_error=True)

    agg = aggregate_repeats(runs)
    result: dict[str, Any] = {
        "id": scene["id"],
        "name": scene.get("name", scene["id"]),
        "game": scene["game"],
        "level": scene.get("level"),
        "snapshot": scene.get("snapshot"),
        "reached_via": reached_via,
        "frames_requested": int(frames),
        "warmup_frames": int(warmup_frames),
        "elapsed_s": round(time.monotonic() - t0, 2),
        **agg,
    }
    if fallback_note:
        result["note"] = fallback_note
    return result


@contextmanager
def _default_game_session(
    game: str,
    *,
    port: int,
    size: str,
    extra_env: Mapping[str, str] | None = None,
    timeout: float = 180.0,
) -> Iterator[tuple[HarnessClient, dict[str, Any]]]:
    """Launch ``game`` off-screen under fixed benchmark conditions and always stop it on exit."""
    bench_env: dict[str, str] = {
        "GOWC_NO_VSYNC": "1",
        "GOWC_FPS_CAP": "0",
        "GOWC_SYNC_SHADERS": "1",
        "GOWC_SCRIPT_ONLY": "1",
        "GOWC_NO_CHECKPOINT": "1",
        "GOWC_NO_LOAD": "1",
    }
    if extra_env:
        bench_env.update(extra_env)

    launch_meta = _runner.launch(
        game=game,
        port=port,
        env=bench_env,
        headless=False,
        visible=False,
        fixed_step=True,
        fps=0,
        audio=False,
        size=size,
        wait=True,
        timeout=timeout,
    )
    state_meta = _runner.running(port=port) or {}
    session_meta = {
        "display": launch_meta.get("display") or state_meta.get("display"),
        "proton": state_meta.get("proton"),
        "run_dir": launch_meta.get("run_dir"),
        "log": launch_meta.get("log"),
    }
    client = HarnessClient(port=port, timeout=30.0)
    try:
        # Ensure benchmark-clean display settings (no DXGI VSync, no software MaxFPS throttle).
        try:
            client.request("settings_set", name="VSync", value=0)
            client.request("settings_set", name="UnlockedFPS", value=0)
            client.request("input_mode", script_only=True)
        except HarnessError:
            pass
        _wait_for_menu_or_play(client, timeout=min(90.0, timeout))
        try:
            log_reply = client.request("log_tail", max=200)
            gpu_name = _extract_gpu_from_logs(log_reply.get("lines") or [])
            if gpu_name:
                session_meta["gpu"] = gpu_name
        except HarnessError:
            pass
        yield client, session_meta
    finally:
        try:
            client.request("quit", code=0)
        except Exception:
            pass
        client.close()
        try:
            _runner.stop(port=port)
        except Exception:
            pass


def run_benchmark(
    *,
    scenes_file: str | os.PathLike[str] | None = None,
    only: Sequence[str] | None = None,
    frames: int | None = None,
    warmup: int | None = None,
    repeat: int = DEFAULT_REPEAT,
    size: str = DEFAULT_SIZE,
    hitch_ms: float = DEFAULT_HITCH_MS,
    port: int | None = None,
    extra_env: Mapping[str, str] | None = None,
    spin_us: int | None = None,
    snapshots_root: str | os.PathLike[str] | None = None,
    cmake_dir: Path | None = None,
    session_factory: Callable[..., Any] | None = None,
    progress_cb: Callable[[str], None] | None = None,
) -> dict[str, Any]:
    """Run all selected benchmark scenes grouped by game and return the structured report."""
    # Validate size early using runner.parse_size.
    w, h = _runner.parse_size(size)
    norm_size = f"{w}x{h}"

    suite_name, defaults, scenes = load_scenes(scenes_file, only=only)
    if repeat < 1:
        raise HarnessError("repeat must be >= 1")
    if frames is not None and frames < 1:
        raise HarnessError("frames must be >= 1")
    if warmup is not None and warmup < 0:
        raise HarnessError("warmup must be >= 0")

    eff_port = resolve_port(port)
    factory = session_factory or _default_game_session

    # Group scenes by game while preserving first-appearance game order and per-game scene order.
    games_order: list[str] = []
    by_game: dict[str, list[dict[str, Any]]] = {}
    for sc in scenes:
        g = sc["game"]
        if g not in by_game:
            games_order.append(g)
            by_game[g] = []
        by_game[g].append(sc)

    results_by_id: dict[str, dict[str, Any]] = {}
    display_used: str | None = None
    proton_used: str | None = None
    gpu_used: str | None = None
    t_start = time.monotonic()

    for game in games_order:
        if progress_cb:
            progress_cb(f"[benchmark] launching {game} ({norm_size}, port {eff_port})...")
        with factory(game, port=eff_port, size=norm_size, extra_env=extra_env) as (client, meta):
            if isinstance(meta, Mapping):
                display_used = display_used or meta.get("display")
                proton_used = proton_used or meta.get("proton")
                gpu_used = gpu_used or meta.get("gpu")
            if spin_us is not None and spin_us > 0:
                client.request("var_set", name="bench_spin_us", value=int(spin_us))
            for sc in by_game[game]:
                sc_frames = int(frames if frames is not None else sc.get("frames", defaults.get("frames", DEFAULT_FRAMES)))
                sc_warmup = int(
                    warmup if warmup is not None else sc.get("warmup_frames", defaults.get("warmup_frames", DEFAULT_WARMUP))
                )
                sc_hitch = float(hitch_ms if hitch_ms is not None else defaults.get("hitch_ms", DEFAULT_HITCH_MS))
                if progress_cb:
                    progress_cb(f"[benchmark] measuring {sc['id']} ({sc_frames}f x {repeat}, warmup {sc_warmup}f)...")
                res = measure_scene(
                    client,
                    sc,
                    frames=sc_frames,
                    warmup_frames=sc_warmup,
                    repeat=repeat,
                    hitch_ms=sc_hitch,
                    snapshots_root=snapshots_root,
                )
                results_by_id[sc["id"]] = res

    ordered_results = [results_by_id[sc["id"]] for sc in scenes]
    conditions: dict[str, Any] = {
        "fixed_step": True,
        "fps_limit": 0,
        "no_vsync": True,
        "fps_cap": 0,
        "vsync": 0,
        "audio_muted": True,
        "sync_shaders": True,
        "script_only": True,
        "size": norm_size,
        "repeat": int(repeat),
        "frames_override": frames,
        "warmup_override": warmup,
        "hitch_ms": float(hitch_ms),
    }
    if spin_us is not None and spin_us > 0:
        conditions["bench_spin_us"] = int(spin_us)

    env = collect_environment(
        games=games_order,
        size=norm_size,
        display=display_used,
        proton=proton_used,
        gpu_from_log=gpu_used,
        conditions=conditions,
        cmake_dir=cmake_dir,
    )

    return {
        "ok": True,
        "schema_version": SCHEMA_VERSION,
        "suite": suite_name,
        "elapsed_s": round(time.monotonic() - t_start, 2),
        "env": env,
        "scenes": ordered_results,
    }


# ---------------------------------------------------------------------------
# Human-readable table formatting
# ---------------------------------------------------------------------------


def _fmt_ms(v: Any, width: int = 7) -> str:
    if v is None:
        return "-".rjust(width)
    return f"{float(v):.2f}".rjust(width)


def _fmt_pct(v: Any, width: int = 7, signed: bool = False) -> str:
    if v is None:
        return "-".rjust(width)
    val = float(v)
    if signed:
        return f"{val:+.1f}%".rjust(width)
    return f"{val:.1f}%".rjust(width)


def format_run_table(report: Mapping[str, Any]) -> str:
    env = report.get("env") or {}
    cond = env.get("conditions") or {}
    lines: list[str] = []
    commit = env.get("git_short") or "unknown"
    if env.get("git_dirty"):
        commit += "-dirty"
    lines.append(
        f"Benchmark: {report.get('suite', 'default')} "
        f"({env.get('size', '?')}, repeat={cond.get('repeat', '?')}, uncapped + fixed_step, {report.get('elapsed_s', 0):.1f}s)"
    )
    meta_parts = [f"commit={commit}", f"gpu={env.get('gpu', 'unknown')}"]
    if env.get("proton"):
        meta_parts.append(f"proton={env['proton']}")
    if env.get("display"):
        meta_parts.append(f"display={env['display']}")
    lines.append("  " + "  ".join(meta_parts))
    lines.append("")

    header = (
        f"{'Scene':<20} {'Reach':<10} {'Med(ms)':>7} {'p95(ms)':>7} "
        f"{'Game':>7} {'RSX':>7} {'GPU':>7} {'FPS':>6} {'Spread':>7} {'Hitch':>5}"
    )
    lines.append(header)
    lines.append("-" * len(header))
    notes: list[str] = []
    for sc in report.get("scenes", []):
        fm = sc.get("frame_ms") or {}
        gm = sc.get("game_ms") or {}
        rm = sc.get("rsx_ms") or {}
        gp = sc.get("gpu_ms") or {}
        fps_str = f"{float(sc.get('fps') or 0.0):.1f}".rjust(6)
        lines.append(
            f"{str(sc.get('id', '')):<20} {str(sc.get('reached_via', '')):<10} "
            f"{_fmt_ms(fm.get('median'))} {_fmt_ms(fm.get('p95'))} "
            f"{_fmt_ms(gm.get('median'))} {_fmt_ms(rm.get('median'))} {_fmt_ms(gp.get('median'))} "
            f"{fps_str} {_fmt_pct(fm.get('spread_pct'))} {int(sc.get('hitches') or 0):>5}"
        )
        if sc.get("note"):
            notes.append(f"  note ({sc['id']}): {sc['note']}")
    if notes:
        lines.append("")
        lines.extend(notes)
    return "\n".join(lines)


def format_compare_table(
    comparison: Mapping[str, Any],
    *,
    baseline_name: str,
    current: Mapping[str, Any] | None = None,
    baseline: Mapping[str, Any] | None = None,
) -> str:
    lines: list[str] = []
    thresh = float(comparison.get("threshold_pct", DEFAULT_THRESHOLD_PCT))
    b_commit = ((baseline or {}).get("env") or {}).get("git_short") or "?"
    c_commit = ((current or {}).get("env") or {}).get("git_short") or "?"
    lines.append(
        f"Compare vs baseline '{baseline_name}' "
        f"(base={b_commit} -> curr={c_commit}, threshold=+{thresh:.1f}% median)"
    )
    for w in comparison.get("warnings") or []:
        lines.append(f"  warning: {w}")
    lines.append("")

    header = (
        f"{'Scene':<20} {'BaseMed':>7} {'CurrMed':>7} {'Delta':>7} "
        f"{'BaseP95':>7} {'CurrP95':>7} {'p95 Δ':>7} {'Spread(B/C)':>13} {'Verdict':<18}"
    )
    lines.append(header)
    lines.append("-" * len(header))
    for row in comparison.get("scenes", []):
        bs = _fmt_pct(row.get("baseline_spread_pct"), width=5).strip()
        cs = _fmt_pct(row.get("current_spread_pct"), width=5).strip()
        spread_col = f"{bs}/{cs}".rjust(13)
        verdict = str(row.get("verdict", "ok")).upper()
        if row.get("noisy"):
            verdict += " (noisy)"
        lines.append(
            f"{str(row.get('id', '')):<20} "
            f"{_fmt_ms(row.get('baseline_median_ms'))} {_fmt_ms(row.get('current_median_ms'))} "
            f"{_fmt_pct(row.get('median_delta_pct'), signed=True)} "
            f"{_fmt_ms(row.get('baseline_p95_ms'))} {_fmt_ms(row.get('current_p95_ms'))} "
            f"{_fmt_pct(row.get('p95_delta_pct'), signed=True)} "
            f"{spread_col} {verdict:<18}"
        )

    lines.append("")
    total = len(comparison.get("scenes", []))
    n_reg = len(comparison.get("regressions", []))
    n_imp = len(comparison.get("improvements", []))
    overall = str(comparison.get("verdict", "ok")).upper()
    if overall == "REGRESSION":
        lines.append(f"Verdict: REGRESSION ({n_reg} of {total} scenes exceeded +{thresh:.1f}% median threshold)")
    elif overall == "IMPROVED":
        lines.append(f"Verdict: IMPROVED ({n_imp} of {total} scenes faster by >{thresh:.1f}%, 0 regressions)")
    else:
        lines.append(f"Verdict: OK (0 of {total} scenes exceeded +{thresh:.1f}% median threshold)")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# CLI integration (mirrors crash.py's add_cli_arguments / cli_command pattern)
# ---------------------------------------------------------------------------


def add_cli_arguments(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "--scenes",
        default=None,
        metavar="FILE",
        help="path to benchmark scenes JSON (default: tools/harness/benchmarks/default.json)",
    )
    sub.add_argument(
        "--scene",
        action="append",
        default=None,
        metavar="ID",
        help="run only specific scene id(s) (repeatable or comma-separated)",
    )
    sub.add_argument(
        "--frames",
        type=int,
        default=None,
        metavar="N",
        help=f"measured frames per repeat (default: scene file or {DEFAULT_FRAMES})",
    )
    sub.add_argument(
        "--warmup",
        type=int,
        default=None,
        metavar="N",
        help=f"warm-up frames discarded before measuring (default: scene file or {DEFAULT_WARMUP})",
    )
    sub.add_argument(
        "--repeat",
        type=int,
        default=DEFAULT_REPEAT,
        metavar="R",
        help=f"repeat windows per scene for noise estimation (default: {DEFAULT_REPEAT})",
    )
    mode = sub.add_mutually_exclusive_group()
    mode.add_argument(
        "--save-baseline",
        default=None,
        metavar="NAME",
        help="save results as baseline build/harness/benchmarks/<NAME>.json",
    )
    mode.add_argument(
        "--compare",
        default=None,
        metavar="NAME",
        help="compare results against saved baseline <NAME> (exits non-zero on regression)",
    )
    mode.add_argument(
        "--list-baselines",
        action="store_true",
        help="list saved baselines in build/harness/benchmarks/ and exit",
    )
    sub.add_argument(
        "--threshold",
        type=float,
        default=DEFAULT_THRESHOLD_PCT,
        metavar="PCT",
        help=f"median frame-time regression threshold in percent (default: {DEFAULT_THRESHOLD_PCT:g})",
    )
    sub.add_argument(
        "--size",
        default=DEFAULT_SIZE,
        metavar="WxH",
        help=f"off-screen render size (default: {DEFAULT_SIZE})",
    )
    sub.add_argument(
        "--hitch-ms",
        type=float,
        default=DEFAULT_HITCH_MS,
        metavar="MS",
        help=f"hitch threshold in milliseconds (default: {DEFAULT_HITCH_MS:g})",
    )
    sub.add_argument(
        "--spin-us",
        type=int,
        default=None,
        metavar="US",
        help="self-test: inject US microseconds busy-wait per frame via bench_spin_us var",
    )
    sub.add_argument(
        "--out",
        default=None,
        metavar="FILE",
        help="optional path to write full JSON benchmark report",
    )
    sub.add_argument(
        "--json",
        dest="json_output",
        action="store_true",
        help="emit full JSON output instead of the human-readable table",
    )


def cli_command(args: argparse.Namespace) -> dict[str, Any] | None:
    if getattr(args, "list_baselines", False):
        items = list_baselines()
        if args.json_output:
            return {"ok": True, "baselines": items}
        if not items:
            print(f"No baselines saved in {baselines_root()}")
            return None
        for b in items:
            print(
                f"{b['name']:<24} commit={b.get('git_short') or '?':<10} "
                f"size={b.get('size') or '?':<10} scenes={b.get('scenes', '?')}  {b.get('timestamp_utc') or ''}"
            )
        return None

    baseline: dict[str, Any] | None = None
    if args.compare:
        baseline = load_baseline(args.compare)
    if args.save_baseline:
        validate_baseline_name(args.save_baseline)

    def _log(msg: str) -> None:
        print(msg, file=sys.stderr, flush=True)

    report = run_benchmark(
        scenes_file=args.scenes,
        only=args.scene,
        frames=args.frames,
        warmup=args.warmup,
        repeat=args.repeat,
        size=args.size,
        hitch_ms=args.hitch_ms,
        port=args.port,
        spin_us=args.spin_us,
        progress_cb=_log,
    )

    if args.save_baseline:
        saved = save_baseline(args.save_baseline, report)
        report["baseline_saved"] = str(saved)
        report["baseline_name"] = args.save_baseline

    comparison: dict[str, Any] | None = None
    if args.compare and baseline is not None:
        comparison = compare_results(report, baseline, threshold_pct=args.threshold)
        report["baseline_name"] = args.compare
        report["comparison"] = comparison
        report["passed"] = comparison["passed"]

    if args.out:
        out_path = Path(args.out).expanduser().resolve()
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        report["report_path"] = str(out_path)

    regressed = comparison is not None and not comparison["passed"]

    if args.json_output:
        pretty = bool(getattr(args, "pretty", False))
        if pretty:
            print(json.dumps(report, indent=2, ensure_ascii=False))
        else:
            print(json.dumps(report, separators=(",", ":"), ensure_ascii=False))
        if regressed:
            raise SystemExit(1)
        return None

    print(format_run_table(report))
    if args.save_baseline:
        print(f"\nSaved baseline '{args.save_baseline}' -> {report['baseline_saved']}")
    if comparison is not None:
        print()
        print(
            format_compare_table(
                comparison,
                baseline_name=args.compare,
                current=report,
                baseline=baseline,
            )
        )
    if regressed:
        raise SystemExit(1)
    return None
