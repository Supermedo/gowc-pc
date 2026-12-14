"""Saved game snapshots for the agent harness.

Each snapshot is the game's own full PS3 save-data image (DATA*.BIN format: 80 KiB / magic 0xcafebad1 for
GOW1; 40 KiB / magic 0xcafebad4 for GOW2, including its trailing additive checksum) stored alongside a small
JSON sidecar under ``build/harness/snapshots/<game>/``:

  build/harness/snapshots/<game>/<name>.bin   — raw save-data image
  build/harness/snapshots/<game>/<name>.json  — sidecar (game, level, hero_pos, hero_stats, saved_at, notes)

Saving runs ``snapshot_save`` on the game thread via ``game_save_to`` / ``game_save_to2``. Loading runs
``snapshot_load`` via the game's loaded-save restore path (``g_0053b124 = 1`` in GOW1, ``g_00577e1c = 1`` in
GOW2) directly from either the title menu or mid-play, then waits until the game reports ready.
"""
from __future__ import annotations

import datetime
import json
import os
import re
import time
from pathlib import Path
from typing import Any, Sequence

from . import goto as _goto
from . import paths
from .client import HarnessClient, HarnessError

SCHEMA_VERSION = 1
_NAME_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
_VALID_GAMES = ("gow1", "gow2")


def _repo_root() -> Path:
    return Path(__file__).resolve().parents[3]


def snapshots_root(root: str | os.PathLike[str] | None = None) -> Path:
    """Return the root directory for stored snapshots (default: <repo>/build/harness/snapshots)."""
    if root is not None:
        return Path(os.path.expanduser(str(root))).resolve()
    env = os.environ.get("GOWC_HARNESS_SNAPSHOTS", "").strip()
    if env:
        return Path(os.path.expanduser(env)).resolve()
    return _repo_root() / "build" / "harness" / "snapshots"


def validate_name(name: str) -> str:
    """Validate and return a safe snapshot name (no path separators or traversal)."""
    if not isinstance(name, str) or not name.strip():
        raise HarnessError("snapshot name must be a non-empty string")
    cleaned = name.strip()
    if "/" in cleaned or "\\" in cleaned or ".." in cleaned or not _NAME_RE.match(cleaned):
        raise HarnessError(
            f"invalid snapshot name {name!r}: use 1..64 chars matching [A-Za-z0-9._-] starting with alnum"
        )
    return cleaned


def validate_game(game: str) -> str:
    if not isinstance(game, str) or not game.strip():
        raise HarnessError("game name must be a non-empty string (gow1 or gow2)")
    g = game.strip().lower()
    if g not in _VALID_GAMES:
        raise HarnessError(f"unsupported game for snapshots: {game!r} (expected one of {', '.join(_VALID_GAMES)})")
    return g


def detect_game(client: HarnessClient, game: str | None = None) -> str:
    """Resolve game name from explicit override or live harness info."""
    if game is not None:
        return validate_game(game)
    info = client.request("info")
    detected = info.get("game")
    if not isinstance(detected, str) or not detected.strip():
        raise HarnessError("could not determine game from harness info", info)
    return validate_game(detected)


def snapshot_paths(
    name: str,
    game: str,
    *,
    root: str | os.PathLike[str] | None = None,
) -> tuple[Path, Path]:
    """Return (bin_path, meta_path) for a snapshot."""
    nm = validate_name(name)
    gm = validate_game(game)
    folder = snapshots_root(root) / gm
    return folder / f"{nm}.bin", folder / f"{nm}.json"


def _extract_hero_stats(game: str, state: dict[str, Any]) -> dict[str, Any]:
    """Extract a concise, game-appropriate hero stats dictionary from a game_state reply."""
    stats: dict[str, Any] = {}
    common = (
        ("health", "hero_health"),
        ("health_max", "hero_health_max"),
        ("magic", "hero_magic"),
        ("magic_max", "hero_magic_max"),
        ("red_orbs", "red_orbs"),
        ("rage", "hero_rage"),
        ("gorgon_eyes", "gorgon_eyes"),
        ("phoenix_feathers", "phoenix_feathers"),
    )
    for dst_key, src_key in common:
        if src_key in state:
            stats[dst_key] = state[src_key]

    if game == "gow1":
        for key in (
            "difficulty",
            "health_level",
            "magic_level",
            "blades_level",
            "selected_magic",
            "magic_levels",
            "items_owned",
            "muse_keys",
            "play_time",
            "deaths",
        ):
            if key in state:
                stats[key] = state[key]
    elif game == "gow2":
        for key in (
            "hero_bar3",
            "hero_items",
            "hero_levels",
            "hero_weapon",
            "hero_selected_magic",
            "hero_state_flags",
        ):
            if key in state:
                stats[key] = state[key]
    return stats


def _read_sidecar(meta_path: Path) -> dict[str, Any] | None:
    if not meta_path.is_file():
        return None
    try:
        data = json.loads(meta_path.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else None
    except (OSError, ValueError):
        return None


def _write_json_atomic(path: Path, payload: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + f".tmp.{os.getpid()}")
    try:
        tmp.write_text(json.dumps(payload, indent=2, sort_keys=False) + "\n", encoding="utf-8")
        os.replace(tmp, path)
    finally:
        if tmp.exists():
            try:
                tmp.unlink()
            except OSError:
                pass


def save_snapshot(
    client: HarnessClient,
    name: str,
    *,
    notes: str = "",
    game: str | None = None,
    root: str | os.PathLike[str] | None = None,
    faithful: dict[str, str] | None = None,
) -> dict[str, Any]:
    """Capture the running game's full save-data snapshot and write its JSON sidecar."""
    nm = validate_name(name)
    gm = detect_game(client, game)
    bin_path, meta_path = snapshot_paths(nm, gm, root=root)
    bin_path.parent.mkdir(parents=True, exist_ok=True)

    state = client.request("game_state")
    save_reply = client.request("snapshot_save", path=paths.to_game_path(str(bin_path)))

    if not bin_path.is_file() or bin_path.stat().st_size == 0:
        raise HarnessError(f"snapshot_save reported ok but file was not written: {bin_path}", save_reply)

    level = str(save_reply.get("level") or state.get("level") or "")
    slots = save_reply.get("slots") if isinstance(save_reply.get("slots"), list) else []
    zone = str(save_reply.get("zone") or state.get("zone") or "")
    saved_at = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    meta: dict[str, Any] = {
        "schema": SCHEMA_VERSION,
        "name": nm,
        "game": gm,
        "level": level,
        "slots": slots,
        "hero_pos": state.get("hero_pos"),
        "hero_stats": _extract_hero_stats(gm, state),
        "bytes": save_reply.get("bytes"),
        "file_bytes": bin_path.stat().st_size,
        "saved_at": saved_at,
        "notes": notes or "",
    }
    if zone:
        meta["zone"] = zone
    if "hero_costume" in save_reply:
        meta["hero_costume"] = save_reply["hero_costume"]
    if "hero_index" in save_reply:
        meta["hero_index"] = save_reply["hero_index"]
    if faithful:
        meta["faithful"] = dict(faithful)

    _write_json_atomic(meta_path, meta)
    return {
        "ok": True,
        "action": "save",
        "name": nm,
        "game": gm,
        "bin_path": str(bin_path),
        "meta_path": str(meta_path),
        "meta": meta,
    }


def load_snapshot(
    client: HarnessClient,
    name: str,
    *,
    game: str | None = None,
    pos: Sequence[float] | None = None,
    settle_frames: int = _goto.DEFAULT_SETTLE_FRAMES,
    shot: str | None = None,
    timeout: float = 120.0,
    root: str | os.PathLike[str] | None = None,
    until: str = _goto.DEFAULT_UNTIL,
) -> dict[str, Any]:
    """Restore a saved snapshot on the running game, wait until ready, optionally warp and shoot."""
    nm = validate_name(name)
    t0 = time.monotonic()

    if client.request("status").get("paused"):
        raise HarnessError("the game is paused: resume it first (a snapshot cannot load while paused)")

    gm = detect_game(client, game)
    bin_path, meta_path = snapshot_paths(nm, gm, root=root)
    if not bin_path.is_file():
        gdir = bin_path.parent
        existing = list(gdir.glob("*.bin")) if gdir.is_dir() else []
        if not existing:
            raise HarnessError(
                f"snapshot not found for {gm}: {nm!r} (snapshot library is empty; "
                f"run `tools/harness/gowc-harness snapshot rebuild --game {gm}` to build it)"
            )
        raise HarnessError(
            f"snapshot not found for {gm}: {nm!r} (expected {bin_path}; "
            f"run `tools/harness/gowc-harness snapshot list --game {gm}` or `snapshot rebuild --game {gm}`)"
        )

    meta = _read_sidecar(meta_path)
    load_reply = client.request("snapshot_load", path=paths.to_game_path(str(bin_path)))

    # snapshot_load runs on kGameThread and transitions flow_state out of 11 (to 6 or 9) before replying,
    # so polling wait_ready(level=None) waits until the restore completes and the game re-enters ready/playable play.
    state = _goto.wait_ready(client, timeout=timeout, level=None, until=until)
    load_s = round(time.monotonic() - t0, 2)

    if pos is not None:
        x, y, z = (float(v) for v in pos)
        client.request("hero_warp", x=x, y=y, z=z)
        client.request("wait", frames=2, timeout_ms=10000)
        state = _goto.wait_ready(client, timeout=timeout, level=None, until=until)

    if settle_frames > 0:
        client.request("wait", frames=int(settle_frames), timeout_ms=max(10000, int(settle_frames) * 200))
        state = client.request("game_state")

    out: dict[str, Any] = {
        "ok": True,
        "action": "load",
        "name": nm,
        "game": gm,
        "bin_path": str(bin_path),
        "load": {k: v for k, v in load_reply.items() if k not in ("id", "ok")},
        "load_s": load_s,
    }
    if meta is not None:
        out["meta"] = meta
    if shot:
        out["shot"] = _goto.take_png(client, shot)
    out["total_s"] = round(time.monotonic() - t0, 2)

    keys = (
        "level",
        "zone",
        "flow_state_name",
        "ready",
        "playable",
        "screen_cover",
        "controls_locked",
        "hero_pos",
        "hero_health",
        "hero_health_max",
        "hero_magic",
        "hero_magic_max",
        "red_orbs",
        "camera_pos",
    )
    out["state"] = {k: state[k] for k in keys if k in state}
    return out


def list_snapshots(
    *,
    game: str | None = None,
    root: str | os.PathLike[str] | None = None,
) -> dict[str, Any]:
    """List saved snapshots on disk (does not require a running game)."""
    base = snapshots_root(root)
    games: list[str]
    if game is not None:
        games = [validate_game(game)]
    elif base.is_dir():
        games = sorted(
            p.name for p in base.iterdir() if p.is_dir() and not p.name.startswith(".")
        )
    else:
        games = []

    entries: list[dict[str, Any]] = []
    for gm in games:
        gdir = base / gm
        if not gdir.is_dir():
            continue
        for bin_path in sorted(gdir.glob("*.bin")):
            nm = bin_path.stem
            meta_path = gdir / f"{nm}.json"
            meta = _read_sidecar(meta_path)
            st = bin_path.stat()
            entry: dict[str, Any] = {
                "name": nm,
                "game": gm,
                "bin_path": str(bin_path),
                "meta_path": str(meta_path) if meta_path.is_file() else None,
                "file_bytes": st.st_size,
            }
            if meta:
                for k in ("level", "zone", "slots", "hero_pos", "hero_stats", "bytes", "saved_at", "notes"):
                    if k in meta:
                        entry[k] = meta[k]
            entries.append(entry)

    out: dict[str, Any] = {
        "ok": True,
        "action": "list",
        "root": str(base),
        "count": len(entries),
        "snapshots": entries,
    }
    if not entries:
        hint_cmd = f"tools/harness/gowc-harness snapshot rebuild --game {game}" if game else "tools/harness/gowc-harness snapshot rebuild"
        out["hint"] = (
            f"No snapshots found. Run `{hint_cmd}` (or MCP gowc_snapshot with action='rebuild') "
            f"to build the snapshot library from tools/harness/snapshots/library.json."
        )
    return out


def delete_snapshot(
    name: str,
    *,
    game: str | None = None,
    root: str | os.PathLike[str] | None = None,
) -> dict[str, Any]:
    """Delete a snapshot (.bin and .json sidecar) from disk."""
    nm = validate_name(name)
    base = snapshots_root(root)
    if game is not None:
        gm = validate_game(game)
    else:
        matches: list[str] = []
        if base.is_dir():
            for p in sorted(base.iterdir()):
                if p.is_dir() and ((p / f"{nm}.bin").exists() or (p / f"{nm}.json").exists()):
                    matches.append(p.name)
        if not matches:
            raise HarnessError(f"snapshot not found: {nm!r} (under {base})")
        if len(matches) > 1:
            raise HarnessError(
                f"snapshot {nm!r} exists for multiple games ({', '.join(matches)}); specify --game"
            )
        gm = matches[0]

    bin_path, meta_path = snapshot_paths(nm, gm, root=root)
    deleted: list[str] = []
    for p in (bin_path, meta_path):
        if p.exists():
            p.unlink()
            deleted.append(str(p))
    if not deleted:
        raise HarnessError(f"snapshot not found for {gm}: {nm!r}")
    return {
        "ok": True,
        "action": "delete",
        "name": nm,
        "game": gm,
        "deleted": deleted,
    }
