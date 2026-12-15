"""Declarative snapshot library loading and automated rebuild orchestration.

Reads ``tools/harness/snapshots/library.json`` and rebuilds the snapshot library under
``build/harness/snapshots/<game>/<name>.{bin,json}``:

1. Launches the game as needed (via ``runner.launch`` by default, or an injected launcher for tests).
2. For each snapshot entry: loads the target level, waits for ``playable`` with controls unlocked,
   grants items / stats / upgrades / script variables, waits for any item WAD reloads to finish and
   ``playable`` to settle, checks for a non-black frame (retrying if black), verifies expectations,
   and saves the snapshot + sidecar.
3. Verifies every rebuilt snapshot by launching a fresh title screen (``flow_state == "menu"``),
   restoring the snapshot, confirming ``playable``, unlocked controls, expected level/stats/upgrades,
   and a non-black frame, then stops the game cleanly.
"""
from __future__ import annotations

import json
import math
import os
import tempfile
import time
from pathlib import Path
from typing import Any, Callable, Sequence

from . import DEFAULT_PORT
from . import goto as _goto
from . import snapshot as _snapshot
from .client import HarnessClient, HarnessError

LIBRARY_SCHEMA_VERSION = 1
DEFAULT_MIN_LUMA = 5.0
DEFAULT_BLACK_RETRIES = 10
DEFAULT_BLACK_WAIT_FRAMES = 5

GOW1_UPGRADE_KEYS = frozenset({
    "blades",
    "lightning", "poseidon",
    "medusa",
    "thunderbolt", "zeus",
    "raise_dead", "hades",
    "berserk", "artemis",
})
GOW2_UPGRADE_KEYS = frozenset({
    "blades",
    "poseidon", "lightning",
    "cronos", "electric",
    "typhon", "wind",
    "atlas", "earth",
    "medusa", "euryale",
    "spear", "bone",
    "hammer",
    "olympus",
})
GOW1_STAT_KEYS = frozenset({"health", "magic", "red_orbs", "rage"})
GOW2_STAT_KEYS = frozenset({"health", "magic", "red_orbs", "rage", "items_or", "fill_all"})


def _repo_root() -> Path:
    return Path(__file__).resolve().parents[3]


def default_library_path() -> Path:
    """Return the checked-in snapshot library definition path."""
    return _repo_root() / "tools" / "harness" / "snapshots" / "library.json"


def _is_int(v: Any) -> bool:
    return isinstance(v, int) and not isinstance(v, bool)


def _is_finite_number(v: Any) -> bool:
    return isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(float(v))


def validate_library_entry(raw: Any, idx: int) -> dict[str, Any]:
    """Validate and normalize one snapshot definition from library.json."""
    loc = f"snapshots[{idx}]"
    if not isinstance(raw, dict):
        raise HarnessError(f"{loc}: entry must be a JSON object")

    game = _snapshot.validate_game(raw.get("game", ""))
    name = _snapshot.validate_name(raw.get("name", ""))

    level = raw.get("level")
    if not isinstance(level, str) or not level.strip():
        raise HarnessError(f"{loc} ({game}/{name}): level must be a non-empty string")
    level = level.strip()

    from_level = raw.get("from")
    if from_level is not None:
        if not isinstance(from_level, str) or not from_level.strip():
            raise HarnessError(f"{loc} ({game}/{name}): 'from' must be a non-empty string or null")
        from_level = from_level.strip()

    force = bool(raw.get("force", False))

    pos = raw.get("pos")
    if pos is not None:
        if not isinstance(pos, list) or len(pos) != 3 or not all(_is_finite_number(x) for x in pos):
            raise HarnessError(f"{loc} ({game}/{name}): 'pos' must be [x, y, z] of finite numbers or null")
        pos = [float(x) for x in pos]

    items_raw = raw.get("items", [])
    if not isinstance(items_raw, list):
        raise HarnessError(f"{loc} ({game}/{name}): 'items' must be a list")
    items: list[dict[str, Any]] = []
    for j, it in enumerate(items_raw):
        if not isinstance(it, dict) or "item" not in it:
            raise HarnessError(f"{loc}.items[{j}]: must be an object with 'item'")
        item_id = it["item"]
        if not isinstance(item_id, str) and not _is_int(item_id):
            raise HarnessError(f"{loc}.items[{j}].item: must be a string or integer")
        count = it.get("count", 1)
        if not _is_int(count) or count < 1 or count > 100:
            raise HarnessError(f"{loc}.items[{j}].count: must be an integer in 1..100")
        items.append({"item": item_id, "count": int(count)})

    upgrades_raw = raw.get("upgrades", {})
    if not isinstance(upgrades_raw, dict):
        raise HarnessError(f"{loc} ({game}/{name}): 'upgrades' must be an object")
    allowed_upgrades = GOW1_UPGRADE_KEYS if game == "gow1" else GOW2_UPGRADE_KEYS
    upgrades: dict[str, int] = {}
    for k, v in upgrades_raw.items():
        if not isinstance(k, str) or k not in allowed_upgrades:
            raise HarnessError(f"{loc} ({game}/{name}): unknown upgrade key {k!r} for {game}")
        if not _is_int(v):
            raise HarnessError(f"{loc} ({game}/{name}): upgrades.{k} must be an integer")
        upgrades[k] = int(v)

    stats_raw = raw.get("stats", {})
    if not isinstance(stats_raw, dict):
        raise HarnessError(f"{loc} ({game}/{name}): 'stats' must be an object")
    allowed_stats = GOW1_STAT_KEYS if game == "gow1" else GOW2_STAT_KEYS
    stats: dict[str, Any] = {}
    for k, v in stats_raw.items():
        if not isinstance(k, str) or k not in allowed_stats:
            raise HarnessError(f"{loc} ({game}/{name}): unknown stat key {k!r} for {game}")
        if k == "fill_all":
            if not isinstance(v, bool):
                raise HarnessError(f"{loc} ({game}/{name}): stats.fill_all must be a boolean")
            stats[k] = v
        elif k == "items_or":
            if isinstance(v, str):
                try:
                    stats[k] = int(v, 0)
                except ValueError as exc:
                    raise HarnessError(f"{loc} ({game}/{name}): stats.items_or invalid hex/int: {v!r}") from exc
            elif _is_int(v):
                stats[k] = int(v)
            else:
                raise HarnessError(f"{loc} ({game}/{name}): stats.items_or must be an integer or hex string")
        elif k == "red_orbs":
            if not _is_int(v) or v < 0:
                raise HarnessError(f"{loc} ({game}/{name}): stats.red_orbs must be a non-negative integer")
            stats[k] = int(v)
        else:
            if not _is_finite_number(v):
                raise HarnessError(f"{loc} ({game}/{name}): stats.{k} must be a finite number")
            stats[k] = float(v)

    sv_raw = raw.get("script_vars", [])
    if not isinstance(sv_raw, list):
        raise HarnessError(f"{loc} ({game}/{name}): 'script_vars' must be a list")
    script_vars: list[dict[str, Any]] = []
    for j, sv in enumerate(sv_raw):
        if not isinstance(sv, dict) or "value" not in sv:
            raise HarnessError(f"{loc}.script_vars[{j}]: must be an object with 'value'")
        has_name = isinstance(sv.get("name"), str) and bool(sv["name"].strip())
        has_table = _is_int(sv.get("table")) and _is_int(sv.get("index"))
        if not has_name and not has_table:
            raise HarnessError(f"{loc}.script_vars[{j}]: requires 'name' or ('table' and 'index')")
        entry_sv: dict[str, Any] = {"value": sv["value"], "optional": bool(sv.get("optional", False))}
        if has_name:
            entry_sv["name"] = sv["name"].strip()
        else:
            entry_sv["table"] = int(sv["table"])
            entry_sv["index"] = int(sv["index"])
            if "as_float" in sv:
                entry_sv["as_float"] = bool(sv["as_float"])
            if "record" in sv and _is_int(sv["record"]):
                entry_sv["record"] = int(sv["record"])
        script_vars.append(entry_sv)

    expect_raw = raw.get("expect", {})
    if not isinstance(expect_raw, dict):
        raise HarnessError(f"{loc} ({game}/{name}): 'expect' must be an object")

    notes = raw.get("notes", "")
    if not isinstance(notes, str):
        raise HarnessError(f"{loc} ({game}/{name}): 'notes' must be a string")

    faithful = raw.get("faithful")
    if faithful is not None:
        if not isinstance(faithful, dict) or not all(
            isinstance(k, str) and isinstance(v, str) for k, v in faithful.items()
        ):
            raise HarnessError(f"{loc} ({game}/{name}): 'faithful' must be an object of string notes")

    out: dict[str, Any] = {
        "game": game,
        "name": name,
        "level": level,
        "from": from_level,
        "force": force,
        "pos": pos,
        "items": items,
        "upgrades": upgrades,
        "stats": stats,
        "script_vars": script_vars,
        "expect": dict(expect_raw),
        "notes": notes,
    }
    if faithful is not None:
        out["faithful"] = dict(faithful)
    return out


def load_library(
    path: str | os.PathLike[str] | None = None,
    *,
    game: str | None = None,
    only: Sequence[str] | None = None,
) -> list[dict[str, Any]]:
    """Load, validate, and optionally filter snapshot definitions from library.json."""
    lib_path = Path(path) if path is not None else default_library_path()
    if not lib_path.is_file():
        raise HarnessError(f"snapshot library file not found: {lib_path}")
    try:
        doc = json.loads(lib_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise HarnessError(f"failed to parse snapshot library {lib_path}: {exc}") from exc

    if not isinstance(doc, dict):
        raise HarnessError(f"snapshot library {lib_path} must be a JSON object")
    schema = doc.get("schema")
    if schema != LIBRARY_SCHEMA_VERSION:
        raise HarnessError(
            f"unsupported snapshot library schema {schema!r} in {lib_path} (expected {LIBRARY_SCHEMA_VERSION})"
        )
    raw_list = doc.get("snapshots")
    if not isinstance(raw_list, list) or not raw_list:
        raise HarnessError(f"snapshot library {lib_path} must contain a non-empty 'snapshots' list")

    entries: list[dict[str, Any]] = []
    seen: set[tuple[str, str]] = set()
    for idx, raw in enumerate(raw_list):
        entry = validate_library_entry(raw, idx)
        key = (entry["game"], entry["name"])
        if key in seen:
            raise HarnessError(f"duplicate snapshot entry in {lib_path}: {entry['game']}/{entry['name']}")
        seen.add(key)
        entries.append(entry)

    if game is not None:
        gm = _snapshot.validate_game(game)
        entries = [e for e in entries if e["game"] == gm]

    if only is not None:
        want = [str(n).strip() for n in only if str(n).strip()]
        if not want:
            raise HarnessError("--only requires at least one snapshot name")
        want_set = set(want)
        filtered = [e for e in entries if e["name"] in want_set]
        found_names = {e["name"] for e in filtered}
        missing = [n for n in want if n not in found_names]
        if missing:
            scope = f" for {game}" if game else ""
            raise HarnessError(f"unknown snapshot name(s){scope}: {', '.join(missing)}")
        entries = filtered

    if not entries:
        raise HarnessError("no matching snapshots found in library")
    return entries


def _png_mean_luma(png_path: str | os.PathLike[str]) -> float:
    from . import scenario as _scenario

    return float(_scenario.png_mean_luma(png_path))


def _state_is_clean_playable(state: dict[str, Any], *, level: str | None = None) -> bool:
    if level is not None and str(state.get("level", "")).lower() != level.lower():
        return False
    if not _goto.is_playable(state):
        return False
    if state.get("controls_locked"):
        return False
    if state.get("hero_ctl_locked"):
        return False
    if state.get("info_popup"):
        return False
    if int(state.get("level_queue_count", 0) or 0) != 0:
        return False
    if int(state.get("level_queue_cmd", 0) or 0) != 0:
        return False
    if int(state.get("level_command", 0) or 0) != 0:
        return False
    return True


def _wait_clean_playable(
    client: HarnessClient,
    *,
    level: str | None = None,
    timeout: float = 120.0,
    poll: float = 0.1,
) -> dict[str, Any]:
    """Wait until the game is playable, controls are unlocked, no info popup, and level queue is idle."""
    deadline = time.monotonic() + timeout
    last: dict[str, Any] = {}
    popup_since: float | None = None
    while True:
        try:
            last = client.request("game_state")
            if _state_is_clean_playable(last, level=level):
                return last
            # Fallback: if an unexpected info_popup lingers while otherwise ready, tap cross to dismiss.
            if last.get("info_popup") and last.get("ready"):
                now = time.monotonic()
                if popup_since is None:
                    popup_since = now
                elif now - popup_since >= 1.5:
                    try:
                        client.request("pad", script="0+4:cross")
                    except HarnessError:
                        pass
                    popup_since = now
            else:
                popup_since = None
        except HarnessError as exc:
            last = {"error": str(exc)}
        if time.monotonic() >= deadline:
            raise HarnessError(f"not playable with unlocked controls within {timeout:g} s", last)
        time.sleep(poll)


def _wait_title_menu(
    client: HarnessClient,
    *,
    timeout: float = 90.0,
    poll: float = 0.2,
) -> dict[str, Any]:
    """Wait until a freshly launched game reaches the title screen (flow_state_name == 'menu')."""
    deadline = time.monotonic() + timeout
    last: dict[str, Any] = {}
    while True:
        try:
            last = client.request("game_state")
            if last.get("flow_state_name") == "menu":
                return last
        except HarnessError as exc:
            last = {"error": str(exc)}
        if time.monotonic() >= deadline:
            raise HarnessError(f"did not reach title menu within {timeout:g} s", last)
        time.sleep(poll)


def _capture_non_black(
    client: HarnessClient,
    *,
    out_path: str | None = None,
    min_luma: float = DEFAULT_MIN_LUMA,
    max_attempts: int = DEFAULT_BLACK_RETRIES,
    wait_frames: int = DEFAULT_BLACK_WAIT_FRAMES,
) -> dict[str, Any]:
    """Capture a screenshot and retry on black frames; skips cleanly when headless (can_shoot=false)."""
    status = client.request("status")
    if not status.get("can_shoot", True):
        return {"checked": False, "reason": "headless"}

    keep_file = out_path is not None
    tmp_path: str | None = None
    if out_path is None:
        fd, tmp_path = tempfile.mkstemp(prefix="gowc_snap_chk_", suffix=".png")
        os.close(fd)
        target = tmp_path
    else:
        target = os.path.abspath(out_path)

    last_luma = 0.0
    last_shot: dict[str, Any] = {}
    try:
        for attempt in range(1, max_attempts + 1):
            last_shot = _goto.take_png(client, target)
            last_luma = _png_mean_luma(target)
            if last_luma > min_luma:
                res: dict[str, Any] = {
                    "checked": True,
                    "brightness": round(last_luma, 3),
                    "attempts": attempt,
                    "width": last_shot.get("width"),
                    "height": last_shot.get("height"),
                    "frame": last_shot.get("frame"),
                }
                if keep_file:
                    res["path"] = target
                return res
            if attempt < max_attempts:
                client.request("wait", frames=wait_frames, timeout_ms=max(10000, wait_frames * 500))
        raise HarnessError(
            f"frame remained black after {max_attempts} attempts (mean luma {last_luma:.3f} <= {min_luma:g})"
        )
    finally:
        if tmp_path and os.path.exists(tmp_path):
            try:
                os.remove(tmp_path)
            except OSError:
                pass


def _verify_expected_state(entry: dict[str, Any], state: dict[str, Any]) -> list[str]:
    """Check game_state against entry['expect'] and playability invariants. Returns failure messages."""
    errs: list[str] = []
    if "playable" in state and not state["playable"]:
        errs.append(f"playable is {state.get('playable')!r}, expected True")
    if state.get("controls_locked"):
        errs.append("controls_locked is True")
    if state.get("hero_ctl_locked"):
        errs.append("hero_ctl_locked is True")

    expect = entry.get("expect") or {}
    exp_level = expect.get("level") or entry["level"]
    got_level = str(state.get("level", ""))
    if got_level.lower() != str(exp_level).lower():
        errs.append(f"level={got_level!r}, expected {exp_level!r}")

    for key in ("hero_health_max", "hero_magic_max", "red_orbs", "blades_level"):
        if key in expect:
            got = state.get(key)
            want = expect[key]
            if got is None or abs(float(got) - float(want)) > 1e-3:
                errs.append(f"{key}={got!r}, expected {want!r}")

    if "magic_levels" in expect and isinstance(expect["magic_levels"], dict):
        got_ml = state.get("magic_levels")
        if not isinstance(got_ml, dict):
            errs.append(f"magic_levels missing in game_state (expected {expect['magic_levels']!r})")
        else:
            for mk, mv in expect["magic_levels"].items():
                if got_ml.get(mk) != mv:
                    errs.append(f"magic_levels.{mk}={got_ml.get(mk)!r}, expected {mv!r}")

    if "hero_levels" in expect and isinstance(expect["hero_levels"], dict):
        got_hl = state.get("hero_levels")
        if not isinstance(got_hl, dict):
            errs.append(f"hero_levels missing in game_state (expected {expect['hero_levels']!r})")
        else:
            for hk, hv in expect["hero_levels"].items():
                if got_hl.get(hk) != hv:
                    errs.append(f"hero_levels.{hk}={got_hl.get(hk)!r}, expected {hv!r}")

    return errs


def _apply_entry(
    client: HarnessClient,
    entry: dict[str, Any],
    *,
    timeout: float = 120.0,
) -> tuple[dict[str, Any], list[str]]:
    """Load the level, apply items/upgrades/stats/script_vars, and wait for clean playable state."""
    warnings: list[str] = []
    game = entry["game"]
    level = entry["level"]

    # 1. Load level
    cur_state = client.request("game_state")
    cur_level = str(cur_state.get("level", ""))
    if cur_level.lower() != level.lower() or cur_state.get("flow_state_name") != "playing":
        load_args: dict[str, Any] = {"name": level}
        if entry.get("from"):
            load_args["from"] = entry["from"]
        if game == "gow2" and entry.get("force"):
            load_args["force"] = True
        client.request("level_load", **load_args)

    _wait_clean_playable(client, level=level, timeout=timeout)

    # Optional warp before granting gear
    if entry.get("pos") is not None:
        x, y, z = entry["pos"]
        client.request("hero_warp", x=x, y=y, z=z)
        client.request("wait", frames=2, timeout_ms=10000)
        _wait_clean_playable(client, level=level, timeout=timeout)

    # 2. Grant items (GOW1 give_item with quiet=True so held pickup banners never lock controls)
    for item_spec in entry.get("items", []):
        client.request("give_item", item=item_spec["item"], count=item_spec["count"], quiet=True)

    # 3. For GOW2, apply fill_all / items_or BEFORE hero_upgrade so upgrades override fill_all cleanly
    stats = dict(entry.get("stats", {}))
    if game == "gow2" and ("fill_all" in stats or "items_or" in stats):
        pre_args: dict[str, Any] = {}
        if stats.get("fill_all"):
            pre_args["fill_all"] = True
        if "items_or" in stats:
            pre_args["items_or"] = stats["items_or"]
        if pre_args:
            client.request("hero_set", **pre_args)

    # 4. Apply weapon/magic upgrades via hero_upgrade (triggers blade/magic WAD sync)
    upgrades = entry.get("upgrades") or {}
    if upgrades:
        client.request("hero_upgrade", **upgrades)
        # Let player_items_frame / hero_items_frame2 queue and complete any WAD reloads
        client.request("wait", frames=4, timeout_ms=10000)
        _wait_clean_playable(client, level=level, timeout=timeout)

    # 5. Apply remaining hero stats (health, magic, red_orbs, rage)
    post_stats = {k: v for k, v in stats.items() if k in ("health", "magic", "red_orbs", "rage")}
    if post_stats:
        client.request("hero_set", **post_stats)

    # 6. Apply story script variables
    for sv in entry.get("script_vars", []):
        sv_args: dict[str, Any] = {"value": sv["value"]}
        if "name" in sv:
            sv_args["name"] = sv["name"]
        else:
            sv_args["table"] = sv["table"]
            sv_args["index"] = sv["index"]
            if "as_float" in sv:
                sv_args["as_float"] = sv["as_float"]
            if "record" in sv:
                sv_args["record"] = sv["record"]
        try:
            client.request("script_var_set", **sv_args)
        except HarnessError as exc:
            if sv.get("optional"):
                warnings.append(f"optional script_var {sv.get('name', sv.get('index'))} skipped: {exc}")
            else:
                raise

    # 7. Let state/HUD settle and confirm playable + unlocked before returning
    client.request("wait", frames=6, timeout_ms=15000)
    state = _wait_clean_playable(client, level=level, timeout=timeout)
    return state, warnings


def _default_launcher(
    game: str,
    *,
    port: int,
    headless: bool,
    launch_timeout: float,
) -> dict[str, Any]:
    from . import runner as _runner

    env: dict[str, str] = {}
    if game == "gow2":
        env["GOWC_MOVIE_SKIP"] = "1"
    return _runner.launch(
        game,
        port=port,
        fixed_step=True,
        headless=headless,
        env=env or None,
        timeout=launch_timeout,
    )


def _default_stopper(*, port: int) -> bool:
    from . import runner as _runner

    return bool(_runner.stop(port=port))


def _default_client_factory(host: str, port: int) -> HarnessClient:
    return HarnessClient(host=host, port=port)


def rebuild_library(
    *,
    game: str | None = None,
    only: Sequence[str] | None = None,
    library_path: str | os.PathLike[str] | None = None,
    root: str | os.PathLike[str] | None = None,
    host: str = "127.0.0.1",
    port: int = DEFAULT_PORT,
    timeout: float = 120.0,
    launch_timeout: float = 180.0,
    headless: bool = False,
    shots_dir: str | os.PathLike[str] | None = None,
    launcher: Callable[..., Any] | None = None,
    stopper: Callable[..., Any] | None = None,
    client_factory: Callable[[str, int], HarnessClient] | None = None,
) -> dict[str, Any]:
    """Build and verify snapshots defined in library.json.

    Launches the game as needed, builds each snapshot (waiting for playable + unlocked controls +
    non-black frame before saving), then verifies every rebuilt snapshot by loading it from a
    fresh title screen and checking playable, level, stats, upgrades, and a non-black frame.
    Always stops the launched game before returning.
    """
    entries = load_library(library_path, game=game, only=only)
    t_total = time.monotonic()

    launch_fn = launcher or _default_launcher
    stop_fn = stopper or _default_stopper
    make_client = client_factory or _default_client_factory

    snap_root = _snapshot.snapshots_root(root)
    shots_root = Path(shots_dir).resolve() if shots_dir is not None else None
    if shots_root is not None:
        shots_root.mkdir(parents=True, exist_ok=True)

    # Group by game preserving definition order
    by_game: dict[str, list[dict[str, Any]]] = {}
    for entry in entries:
        by_game.setdefault(entry["game"], []).append(entry)

    reports: list[dict[str, Any]] = []
    launched = False

    def _ensure_stopped() -> None:
        nonlocal launched
        try:
            stop_fn(port=port)
        finally:
            launched = False

    def _start_fresh(gm: str) -> None:
        nonlocal launched
        _ensure_stopped()
        launch_fn(gm, port=port, headless=headless, launch_timeout=launch_timeout)
        launched = True
        with make_client(host, port) as client:
            try:
                client.request("input_mode", script_only=True)
            except HarnessError:
                pass
            _wait_title_menu(client, timeout=min(90.0, timeout))

    try:
        for gm, gm_entries in by_game.items():
            # Phase 1: build each snapshot from a fresh title screen so hero stats, items,
            # and visited-level records never leak from one chapter snapshot into the next.
            built_info: dict[str, dict[str, Any]] = {}

            for entry in gm_entries:
                nm = entry["name"]
                t0 = time.monotonic()
                _start_fresh(gm)

                with make_client(host, port) as client:
                    state, warnings = _apply_entry(client, entry, timeout=timeout)
                    pre_errs = _verify_expected_state(entry, state)
                    if pre_errs:
                        raise HarnessError(
                            f"pre-save check failed for {gm}/{nm}: {'; '.join(pre_errs)}",
                            state,
                        )
                    frame_chk = _capture_non_black(client)
                    # Final safety check right before snapshot_save: never save with controls locked
                    final_st = client.request("game_state")
                    if not _state_is_clean_playable(final_st, level=entry["level"]):
                        raise HarnessError(
                            f"refusing to save {gm}/{nm}: game not cleanly playable "
                            f"(playable={final_st.get('playable')}, controls_locked={final_st.get('controls_locked')}, "
                            f"hero_ctl_locked={final_st.get('hero_ctl_locked')}, info_popup={final_st.get('info_popup')})",
                            final_st,
                        )
                    saved = _snapshot.save_snapshot(
                        client,
                        nm,
                        notes=entry.get("notes", ""),
                        game=gm,
                        root=snap_root,
                        faithful=entry.get("faithful"),
                    )
                built_info[nm] = {
                    "build_s": round(time.monotonic() - t0, 2),
                    "build_frame": frame_chk,
                    "bin_path": saved["bin_path"],
                    "meta_path": saved["meta_path"],
                    "warnings": warnings,
                }

            # Phase 2: verify EVERY snapshot from a fresh title screen.
            for entry in gm_entries:
                nm = entry["name"]
                t0 = time.monotonic()
                _start_fresh(gm)
                shot_out = str(shots_root / f"{gm}_{nm}.png") if shots_root is not None else None

                with make_client(host, port) as client:
                    loaded = _snapshot.load_snapshot(
                        client,
                        nm,
                        game=gm,
                        root=snap_root,
                        timeout=timeout,
                        until="playable",
                    )
                    st = _wait_clean_playable(client, level=entry["level"], timeout=timeout)
                    verify_errs = _verify_expected_state(entry, st)
                    if verify_errs:
                        raise HarnessError(
                            f"fresh-title verify failed for {gm}/{nm}: {'; '.join(verify_errs)}",
                            st,
                        )
                    verify_frame = _capture_non_black(client, out_path=shot_out)

                bi = built_info[nm]
                summary: dict[str, Any] = {
                    "game": gm,
                    "name": nm,
                    "level": st.get("level"),
                    "ok": True,
                    "playable": bool(st.get("playable", True)),
                    "controls_locked": bool(st.get("controls_locked", False)),
                    "load_mode": loaded.get("load", {}).get("mode"),
                    "build_s": bi["build_s"],
                    "verify_s": round(time.monotonic() - t0, 2),
                    "load_s": loaded.get("load_s"),
                    "bin_path": bi["bin_path"],
                    "meta_path": bi["meta_path"],
                    "verify_frame": verify_frame,
                    "hero_stats": _snapshot._extract_hero_stats(gm, st),
                }
                if bi["warnings"]:
                    summary["warnings"] = bi["warnings"]
                reports.append(summary)
    finally:
        if launched:
            _ensure_stopped()

    return {
        "ok": True,
        "action": "rebuild",
        "root": str(snap_root),
        "library": str(Path(library_path) if library_path is not None else default_library_path()),
        "count": len(reports),
        "total_s": round(time.monotonic() - t_total, 2),
        "snapshots": reports,
    }
