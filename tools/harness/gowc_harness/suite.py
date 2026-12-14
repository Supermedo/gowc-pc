"""Parallel scenario suite runner with per-scenario ports and aggregate reports.

Runs one or more scenario files (or directories of scenarios), assigning each
scenario its own port ``base_port + i`` with at most ``parallel`` game
instances alive at once. Stops every port when each scenario ends, when the
suite completes, and on Ctrl-C / SIGTERM. Writes ``report.json`` and
``report.md`` into the suite output directory.

Standard library only; Python 3.9+ compatible.
"""
from __future__ import annotations

from concurrent.futures import Future, ThreadPoolExecutor
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import signal
import sys
import threading
import time
from typing import Any, Callable, Sequence

from . import DEFAULT_PORT
from . import scenario as scenario_mod

_REPO_ROOT = Path(__file__).resolve().parents[3]
_DEFAULT_SCENARIOS_DIR = _REPO_ROOT / "tools" / "harness" / "scenarios"
_DEFAULT_SUITES_DIR = _REPO_ROOT / "build" / "harness" / "suites"


def discover_scenarios(
    inputs: Sequence[str | os.PathLike[str]] | None = None,
    *,
    default_dir: str | os.PathLike[str] | None = None,
    repo_root: str | os.PathLike[str] | None = None,
) -> list[Path]:
    """Expand scenario file and directory arguments into an ordered list of ``Path``s."""
    base_repo = Path(repo_root).resolve() if repo_root is not None else _REPO_ROOT
    raw_items = list(inputs) if inputs else []
    if not raw_items:
        fallback = Path(default_dir).resolve() if default_dir is not None else _DEFAULT_SCENARIOS_DIR
        raw_items = [fallback]

    found: list[Path] = []
    for item in raw_items:
        p = Path(item)
        if not p.exists() and not p.is_absolute():
            alt = base_repo / p
            if alt.exists():
                p = alt
        if not p.exists():
            raise FileNotFoundError(f"scenario path not found: {item}")
        p = p.resolve()
        if p.is_dir():
            for child in sorted(p.glob("*.json")):
                if child.name == "report.json":
                    continue
                if child.is_file():
                    found.append(child.resolve())
        elif p.is_file():
            found.append(p)
        else:
            raise FileNotFoundError(f"scenario path is not a file or directory: {item}")

    if not found:
        raise ValueError("no scenario files found")
    return found


def _default_suite_out_dir() -> Path:
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S_%fZ")
    return (_DEFAULT_SUITES_DIR / f"suite_{stamp}").resolve()


def _peek_scenario_slug(path: Path, var_overrides: dict[str, Any] | None) -> tuple[str, str]:
    """Infer display name and slug before running so duplicate slugs can be disambiguated."""
    name = path.stem
    try:
        data = scenario_mod.load_scenario(path)
        raw_name = data.get("name") or path.stem
        merged_vars = dict(data.get("vars") or {})
        if var_overrides:
            merged_vars.update(var_overrides)
        try:
            name = str(scenario_mod.substitute_vars(raw_name, merged_vars))
        except Exception:
            name = str(raw_name)
    except Exception:
        name = path.stem
    return name, scenario_mod._slugify(name)


def _rel_link(target: str | Path, base_dir: Path) -> str:
    try:
        return Path(os.path.relpath(str(target), str(base_dir))).as_posix()
    except ValueError:
        return Path(target).as_posix()


def _format_duration_s(ms: int) -> str:
    return f"{ms / 1000.0:.2f} s"


def format_report_md(report: dict[str, Any], out_dir: Path) -> str:
    """Render a human-readable Markdown summary for a suite run."""
    summary = report["summary"]
    if report.get("interrupted"):
        verdict = "INTERRUPTED"
    elif report.get("passed"):
        verdict = "PASS"
    else:
        verdict = "FAIL"

    lines: list[str] = [
        f"# Harness Suite Report - {verdict} ({summary['passed']}/{summary['total']} passed)",
        "",
        f"- **Started:** {report['started_at']}",
        f"- **Duration:** {_format_duration_s(int(report['duration_ms']))}",
        f"- **Parallel:** {report['parallel']}",
        f"- **Base port:** {report['base_port']}",
    ]
    if report.get("vars"):
        var_pairs = ", ".join(f"`{k}={v}`" for k, v in report["vars"].items())
        lines.append(f"- **Vars:** {var_pairs}")
    lines.append("")
    lines.append("## Scenarios")
    lines.append("")
    lines.append("| # | Scenario | Status | Port | Duration | Steps | Shots | Report |")
    lines.append("|---:|---|---|---:|---:|---:|---:|---|")

    for entry in report["scenarios"]:
        idx = entry["index"] + 1
        name = str(entry["name"]).replace("|", "\\|")
        if entry.get("skipped"):
            status = "SKIP"
        else:
            status = "PASS" if entry["passed"] else "FAIL"
        port = entry["port"]
        dur = _format_duration_s(int(entry["duration_ms"]))
        steps_total = int(entry.get("steps_run", 0))
        steps_ok = int(entry.get("steps_passed", 0))
        shots = entry.get("shots") or []
        rep_path = entry.get("report_path")
        if rep_path and Path(rep_path).is_file():
            rep_cell = f"[report.json]({_rel_link(rep_path, out_dir)})"
        else:
            rep_cell = "—"
        lines.append(
            f"| {idx} | {name} | {status} | {port} | {dur} | {steps_ok}/{steps_total} | {len(shots)} | {rep_cell} |"
        )

    failed_entries = [e for e in report["scenarios"] if not e["passed"]]
    if failed_entries:
        lines.extend(["", "## Failures", ""])
        for entry in failed_entries:
            lines.append(f"### {entry['name']} (port {entry['port']})")
            if entry.get("error"):
                lines.append(f"- {entry['error']}")
            for fail in entry.get("failures") or []:
                desc = fail.get("description", "step")
                err = fail.get("error", "")
                lines.append(f"- **{desc}**: {err}")
            lines.append("")

    entries_with_shots = [e for e in report["scenarios"] if e.get("shots")]
    if entries_with_shots:
        lines.extend(["", "## Screenshots", ""])
        for entry in entries_with_shots:
            lines.append(f"### {entry['name']}")
            for shot in entry["shots"]:
                shot_name = shot.get("name") or Path(shot["path"]).stem
                rel = shot.get("rel_path") or _rel_link(shot["path"], out_dir)
                meta_parts: list[str] = []
                if shot.get("width") and shot.get("height"):
                    meta_parts.append(f"{shot['width']}x{shot['height']}")
                if shot.get("frame") is not None:
                    meta_parts.append(f"frame {shot['frame']}")
                if shot.get("brightness") is not None:
                    meta_parts.append(f"luma {shot['brightness']}")
                if isinstance(shot.get("compare"), dict) and "diff" in shot["compare"]:
                    meta_parts.append(f"diff {shot['compare']['diff']}")
                meta = f" ({', '.join(meta_parts)})" if meta_parts else ""
                lines.append(f"- [{shot_name}]({rel}){meta}")
            lines.append("")

    return "\n".join(lines).rstrip() + "\n"


def _stop_port_safe(runner_mod: Any, port: int, *, force: bool = False, log: Callable[[str], Any] | None = None) -> None:
    try:
        runner_mod.stop(port=port, force=force)
    except Exception as exc:
        if log is not None:
            log(f"[suite] WARN failed to stop port {port}: {exc}")


def run_suite(
    paths: Sequence[str | os.PathLike[str]] | None = None,
    *,
    parallel: int = 1,
    base_port: int = DEFAULT_PORT,
    vars: dict[str, Any] | None = None,
    out_dir: str | os.PathLike[str] | None = None,
    host: str = "127.0.0.1",
    timeout: float = 30.0,
    log: Callable[[str], Any] | None = None,
    runner: Any = None,
    client_factory: Callable[[str, int, float], Any] | None = None,
    png: Any = None,
    symbols: Any = None,
    default_dir: str | os.PathLike[str] | None = None,
    repo_root: str | os.PathLike[str] | None = None,
) -> dict[str, Any]:
    """Run a suite of scenarios with bounded parallelism and write aggregate reports."""
    if isinstance(parallel, bool) or not isinstance(parallel, int) or parallel < 1:
        raise ValueError(f"parallel must be an integer >= 1, got {parallel!r}")
    if isinstance(base_port, bool) or not isinstance(base_port, int) or not (1 <= base_port <= 65535):
        raise ValueError(f"base_port must be an integer in 1..65535, got {base_port!r}")

    scenario_paths = discover_scenarios(paths, default_dir=default_dir, repo_root=repo_root)
    max_port = base_port + len(scenario_paths) - 1
    if max_port > 65535:
        raise ValueError(
            f"port range {base_port}..{max_port} for {len(scenario_paths)} scenarios exceeds 65535"
        )

    eff_log = log if log is not None else (lambda msg: print(msg, file=sys.stderr, flush=True))
    log_lock = threading.Lock()

    def _safe_log(msg: str) -> None:
        with log_lock:
            eff_log(msg)

    if runner is not None:
        eff_runner = runner
    else:
        from . import runner as _runner_mod

        eff_runner = _runner_mod

    if client_factory is not None:
        eff_client_factory = client_factory
    else:
        from .client import HarnessClient

        def _default_factory(h: str, p: int, t: float) -> Any:
            return HarnessClient(host=h, port=p, timeout=t)

        eff_client_factory = _default_factory

    suite_out = Path(out_dir).resolve() if out_dir is not None else _default_suite_out_dir()
    suite_out.mkdir(parents=True, exist_ok=True)

    # Pre-assign ports and unique slugs in input order.
    used_slugs: dict[str, int] = {}
    jobs: list[tuple[int, Path, int, str, str]] = []
    for idx, sp in enumerate(scenario_paths):
        disp_name, base_slug = _peek_scenario_slug(sp, vars)
        count = used_slugs.get(base_slug, 0) + 1
        used_slugs[base_slug] = count
        unique_slug = base_slug if count == 1 else f"{base_slug}_{count}"
        jobs.append((idx, sp, base_port + idx, disp_name, unique_slug))

    started_iso = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    t_suite_start = time.monotonic()

    ports_lock = threading.Lock()
    active_ports: set[int] = set()
    all_touched_ports: set[int] = set()
    cancel_event = threading.Event()
    interrupted = [False]
    interrupt_count = [0]

    def _stop_active(force: bool = False) -> None:
        with ports_lock:
            ports = sorted(active_ports)
        for p in ports:
            _stop_port_safe(eff_runner, p, force=force, log=_safe_log)

    def _on_signal(signum: int, _frame: Any) -> None:
        interrupt_count[0] += 1
        interrupted[0] = True
        cancel_event.set()
        force = interrupt_count[0] >= 2
        _safe_log(f"[suite] signal {signum} received; stopping active instances (force={force})...")
        _stop_active(force=force)
        raise KeyboardInterrupt()

    prev_sigint = None
    prev_sigterm = None
    in_main_thread = threading.current_thread() is threading.main_thread()
    if in_main_thread:
        prev_sigint = signal.getsignal(signal.SIGINT)
        signal.signal(signal.SIGINT, _on_signal)
        if hasattr(signal, "SIGTERM"):
            prev_sigterm = signal.getsignal(signal.SIGTERM)
            signal.signal(signal.SIGTERM, _on_signal)

    def _run_one(job: tuple[int, Path, int, str, str]) -> dict[str, Any]:
        idx, sp, port, disp_name, unique_slug = job
        if cancel_event.is_set():
            return {
                "index": idx,
                "path": str(sp),
                "name": disp_name,
                "slug": unique_slug,
                "port": port,
                "passed": False,
                "skipped": True,
                "duration_ms": 0,
                "steps_run": 0,
                "steps_passed": 0,
                "report_path": None,
                "failures": [],
                "shots": [],
                "error": "cancelled before start",
            }

        with ports_lock:
            active_ports.add(port)
            all_touched_ports.add(port)

        t0 = time.monotonic()
        client = eff_client_factory(host, port, timeout)
        prefix = f"[{idx + 1}/{len(jobs)} :{port} {unique_slug}]"

        def _scen_log(*parts: Any, **kwargs: Any) -> None:
            sep = str(kwargs.get("sep", " "))
            _safe_log(f"{prefix} {sep.join(str(x) for x in parts)}")

        passed = False
        err_msg: str | None = None
        try:
            passed = bool(
                scenario_mod.run_file(
                    sp,
                    client,
                    log=_scen_log,
                    runner=eff_runner,
                    png=png,
                    symbols=symbols,
                    out_dir=suite_out,
                    vars=vars,
                    port_override=port,
                    slug_override=unique_slug,
                )
            )
        except Exception as exc:
            passed = False
            err_msg = str(exc)
            _safe_log(f"{prefix} FAIL exception: {err_msg}")
        finally:
            try:
                if hasattr(client, "close"):
                    client.close()
            except Exception:
                pass
            _stop_port_safe(eff_runner, port, force=False, log=_safe_log)
            with ports_lock:
                active_ports.discard(port)

        dur_ms = int(round((time.monotonic() - t0) * 1000))
        rep_path = suite_out / unique_slug / "report.json"
        scen_report: dict[str, Any] = {}
        if rep_path.is_file():
            try:
                scen_report = json.loads(rep_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                scen_report = {}

        steps = scen_report.get("steps") or []
        steps_passed = sum(1 for st in steps if isinstance(st, dict) and st.get("ok"))
        shots_out: list[dict[str, Any]] = []
        for s in scen_report.get("shots") or []:
            if not isinstance(s, dict) or not s.get("path"):
                continue
            s_copy = dict(s)
            s_copy["rel_path"] = _rel_link(s["path"], suite_out)
            shots_out.append(s_copy)

        return {
            "index": idx,
            "path": str(sp),
            "name": scen_report.get("name") or disp_name,
            "slug": unique_slug,
            "port": port,
            "passed": passed,
            "skipped": False,
            "duration_ms": scen_report.get("duration_ms", dur_ms),
            "steps_run": len(steps),
            "steps_passed": steps_passed,
            "report_path": str(rep_path) if rep_path.is_file() else None,
            "failures": scen_report.get("failures") or [],
            "shots": shots_out,
            "error": err_msg,
        }

    results_by_idx: dict[int, dict[str, Any]] = {}
    workers = min(parallel, len(jobs))
    _safe_log(
        f"=== suite: {len(jobs)} scenario(s), parallel={workers}, "
        f"ports={base_port}..{max_port}, out={suite_out} ==="
    )

    try:
        if workers == 1:
            for job in jobs:
                results_by_idx[job[0]] = _run_one(job)
        else:
            with ThreadPoolExecutor(max_workers=workers, thread_name_prefix="gowc-suite") as pool:
                fut_map: dict[Future[dict[str, Any]], tuple[int, Path, int, str, str]] = {
                    pool.submit(_run_one, job): job for job in jobs
                }
                try:
                    for fut, job in fut_map.items():
                        while True:
                            try:
                                results_by_idx[job[0]] = fut.result(timeout=0.25)
                                break
                            except TimeoutError:
                                continue
                except KeyboardInterrupt:
                    interrupted[0] = True
                    cancel_event.set()
                    for fut in fut_map:
                        fut.cancel()
                    _stop_active(force=False)
                    # Collect any already-finished results.
                    for fut, job in fut_map.items():
                        if job[0] not in results_by_idx and fut.done() and not fut.cancelled():
                            try:
                                results_by_idx[job[0]] = fut.result(timeout=0)
                            except Exception:
                                pass
    except KeyboardInterrupt:
        interrupted[0] = True
        cancel_event.set()
        _stop_active(force=False)
    finally:
        # Guarantee nothing is left running on any port we touched.
        with ports_lock:
            sweep_ports = sorted(active_ports | all_touched_ports)
        for p in sweep_ports:
            _stop_port_safe(eff_runner, p, force=interrupted[0], log=_safe_log)
        if in_main_thread:
            if prev_sigint is not None:
                signal.signal(signal.SIGINT, prev_sigint)
            if prev_sigterm is not None and hasattr(signal, "SIGTERM"):
                signal.signal(signal.SIGTERM, prev_sigterm)

    ordered_results: list[dict[str, Any]] = []
    for job in jobs:
        idx, sp, port, disp_name, unique_slug = job
        if idx in results_by_idx:
            ordered_results.append(results_by_idx[idx])
        else:
            ordered_results.append(
                {
                    "index": idx,
                    "path": str(sp),
                    "name": disp_name,
                    "slug": unique_slug,
                    "port": port,
                    "passed": False,
                    "skipped": True,
                    "duration_ms": 0,
                    "steps_run": 0,
                    "steps_passed": 0,
                    "report_path": None,
                    "failures": [],
                    "shots": [],
                    "error": "interrupted",
                }
            )

    total_ms = int(round((time.monotonic() - t_suite_start) * 1000))
    passed_count = sum(1 for r in ordered_results if r["passed"])
    failed_count = len(ordered_results) - passed_count
    all_passed = (failed_count == 0) and (not interrupted[0])

    report_json_path = suite_out / "report.json"
    report_md_path = suite_out / "report.md"

    report: dict[str, Any] = {
        "ok": all_passed,
        "passed": all_passed,
        "interrupted": interrupted[0],
        "started_at": started_iso,
        "duration_ms": total_ms,
        "out_dir": str(suite_out),
        "report_json": str(report_json_path),
        "report_md": str(report_md_path),
        "parallel": workers,
        "base_port": base_port,
        "vars": dict(vars) if vars else {},
        "summary": {
            "total": len(ordered_results),
            "passed": passed_count,
            "failed": failed_count,
        },
        "scenarios": ordered_results,
    }

    report_json_path.write_text(
        json.dumps(report, indent=2, default=str) + "\n",
        encoding="utf-8",
    )
    report_md_path.write_text(
        format_report_md(report, suite_out),
        encoding="utf-8",
    )

    verdict = "INTERRUPTED" if interrupted[0] else ("PASS" if all_passed else "FAIL")
    _safe_log(
        f"--- suite {verdict}: {passed_count}/{len(ordered_results)} passed "
        f"({_format_duration_s(total_ms)}) report: {report_md_path}"
    )
    return report
