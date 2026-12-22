#!/usr/bin/env python3
"""Build, launch, query, and stop gowc-pc instances for the agent harness.

Public API:
    build(targets=("gow1",), jobs=None, verbose=False) -> int
    launch(game="gow1", port=28771, env=None, headless=False, visible=False,
           level=None, paused=False, fixed_step=False, wait=True, timeout=180.0,
           fps=DEFAULT_FPS, audio=False) -> dict
    stop(port=28771, force=False) -> bool
    running(port=28771) -> dict | None
    find_windows_toolchain(env=None) -> dict   (the MSYS2 CLANG64 tools a Windows build uses)

Linux hosts build in a podman container and run the games under Proton inside headless gamescope. Windows hosts
build with MSYS2 CLANG64 (clang++, cmake, ninja) and run the exe directly, in an off-screen window (GOWC_OFFSCREEN).

Python 3.9+, standard library only.
"""
from __future__ import annotations

import argparse
import contextlib
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path
from typing import Any, Iterable, Mapping

try:
    from . import crash as _crash
    from . import paths as harness_paths
except ImportError:
    # Direct script execution: python3 tools/harness/gowc_harness/runner.py ...
    _pkg_parent = str(Path(__file__).resolve().parents[1])
    if _pkg_parent not in sys.path:
        sys.path.insert(0, _pkg_parent)
    from gowc_harness import crash as _crash
    from gowc_harness import paths as harness_paths

# Repo root is three levels above tools/harness/gowc_harness/runner.py.
REPO_ROOT = Path(__file__).resolve().parents[3]
HARNESS_DIR = REPO_ROOT / "tools" / "harness"
BUILD_ROOT = REPO_ROOT / "build" / "harness"
CMAKE_DIR = BUILD_ROOT / "cmake"
LINUX_BUILD_DIR = REPO_ROOT / "build" / "linux"
RUN_ROOT = BUILD_ROOT / "run"
LOGS_DIR = BUILD_ROOT / "logs"
DEFAULT_PREFIX_DIR = BUILD_ROOT / "prefix"
LOCAL_CONFIG_PATH = HARNESS_DIR / "harness.local.json"
BUILD_SCRIPT_PATH = HARNESS_DIR / "build" / "build.sh"
LINUX_BUILD_SCRIPT_PATH = REPO_ROOT / "tools" / "linux" / "build_linux.py"

DEFAULT_PORT = 28771
# Off-screen output (gamescope on Linux, the off-screen window on Windows) and seeded game window size
# (launch(size=...) overrides both).
DEFAULT_SIZE = (1280, 720)
DEFAULT_SETTINGS_INI = (
    "; God of War Collection PC settings\r\n"
    "Fullscreen=0\r\n"
    "WindowWidth=1280\r\n"
    "WindowHeight=720\r\n"
    "VSync=0\r\n"
)

# Keep references to Popen handles spawned by this Python process so we can reap
# exited children instead of leaving zombies during the same process lifetime.
_SPAWNED_PROCS: dict[int, subprocess.Popen[Any]] = {}

_WIN_DRIVE_RE = re.compile(r"^[A-Za-z]:[\\/]")
_WIN_DRIVE_PREFIX_RE = re.compile(r"^[A-Za-z]:")
_WINDOWS_PLATFORMS = ("win32", "cygwin", "msys")
_COMPAT_VISIBLE_ROOTS = ("/home", "/media", "/mnt", "/run/media", "/var/home")

_PORT_LOCKS_GUARD = threading.Lock()
_PORT_LOCKS: dict[int, threading.Lock] = {}

_HARNESS_PROC_NAMES = frozenset({
    "gamescope",
    "gamescope-wl",
    "gamescopereaper",
    "xvfb",
    "xvfb-run",
    "wine",
    "wine64",
    "wine-preloader",
    "wine64-preloader",
    "wineserver",
    "umu-run",
    "umu",
    "proton",
    "pv-bwrap",
    "srt-bwrap",
    "pressure-vessel-wrap",
    "pressure-vessel-adverb",
    "pressure-vessel-launcher",
    "gow1.exe",
    "gow2.exe",
    "gamesel.exe",
    "gow1",
    "gow2",
})

_HARNESS_SCRIPT_NAMES = frozenset({
    "proton",
    "umu-run",
    "xvfb-run",
})


def _is_windows() -> bool:
    return sys.platform in _WINDOWS_PLATFORMS


def _state_path(port: int) -> Path:
    return BUILD_ROOT / f"state-{int(port)}.json"


def _log_path(game: str, port: int) -> Path:
    return LOGS_DIR / f"{game}-{int(port)}.log"


def _run_dir(game: str, port: int = DEFAULT_PORT) -> Path:
    port_i = int(port)
    name = game if port_i == DEFAULT_PORT else f"{game}-{port_i}"
    return RUN_ROOT / name


def _xdg_data_home(env: Mapping[str, str] | None = None) -> Path:
    env_map = os.environ if env is None else env
    xdg = env_map.get("XDG_DATA_HOME", "").strip()
    if xdg:
        return Path(xdg).expanduser()
    return Path.home() / ".local" / "share"


# The gowc.ini of a Windows developer's own build (README: the exes and the game copy choice live in build/).
DEV_GOWC_INI_PATH = REPO_ROOT / "build" / "gowc.ini"


def _launcher_gowc_ini_path(env: Mapping[str, str] | None = None) -> Path:
    env_map = os.environ if env is None else env
    if _is_windows():
        # %LOCALAPPDATA% then %APPDATA% for an installed launcher's gowc.ini.
        for var in ("LOCALAPPDATA", "APPDATA"):
            base = env_map.get(var, "").strip()
            if base:
                cand = Path(base) / "gowc-pc" / "game" / "gowc.ini"
                if cand.is_file():
                    return cand
        for var in ("LOCALAPPDATA", "APPDATA"):
            base = env_map.get(var, "").strip()
            if base:
                return Path(base) / "gowc-pc" / "game" / "gowc.ini"
        return Path.home() / "AppData" / "Local" / "gowc-pc" / "game" / "gowc.ini"
    return _xdg_data_home(env_map) / "gowc-pc" / "game" / "gowc.ini"


def _parse_gowc_ini_disc(ini_path: Path) -> str | None:
    if not ini_path.is_file():
        return None
    try:
        text = ini_path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    for raw_line in text.splitlines():
        line = raw_line.strip()
        if not line or line.startswith(";") or line.startswith("#"):
            continue
        if "=" not in line:
            continue
        key, val = line.split("=", 1)
        if key.strip().lower() == "disc":
            val = val.strip()
            if val:
                return _resolve_ini_disc(val, ini_path.parent)
    return None


def _resolve_ini_disc(val: str, ini_dir: Path) -> str:
    """A gowc.ini disc= path relative to the exe's folder ("disc=GOWC") made absolute; others are kept as written."""
    if _WIN_DRIVE_PREFIX_RE.match(val) or val.startswith(("/", "\\")) or os.path.isabs(val):
        return val
    return str(ini_dir / val)


def discover_disc(
    *,
    env: Mapping[str, str] | None = None,
    local_config: Path | None = None,
    launcher_ini: Path | None = None,
    dev_ini: Path | None = None,
) -> str:
    """Discover the player's PS3 game copy path in strict priority order:
    1. $GOWC_HARNESS_DISC
    2. tools/harness/harness.local.json {"disc": "..."}
    3. Windows hosts only: build/gowc.ini, the disc= the developer's own build (README) keeps
    4. Installed launcher's ~/.local/share/gowc-pc/game/gowc.ini (disc=...); on Windows %LOCALAPPDATA%\\gowc-pc
    All of them are only read.
    """
    env_map = os.environ if env is None else env
    cfg_path = LOCAL_CONFIG_PATH if local_config is None else local_config
    ini_path = _launcher_gowc_ini_path(env_map) if launcher_ini is None else launcher_ini
    if dev_ini is None and _is_windows():
        dev_ini = DEV_GOWC_INI_PATH

    from_env = env_map.get("GOWC_HARNESS_DISC", "").strip()
    if from_env:
        return from_env

    if cfg_path.is_file():
        try:
            data = json.loads(cfg_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            raise RuntimeError(f"Failed to read {cfg_path}: {exc}") from exc
        if isinstance(data, dict):
            disc_val = data.get("disc")
            if isinstance(disc_val, str) and disc_val.strip():
                return disc_val.strip()

    if dev_ini is not None:
        from_dev = _parse_gowc_ini_disc(dev_ini)
        if from_dev:
            return from_dev

    from_ini = _parse_gowc_ini_disc(ini_path)
    if from_ini:
        return from_ini

    ini_hint = f"  3. A disc=... entry in {ini_path}"
    if dev_ini is not None:
        ini_hint = f"  3. A disc=... entry in {dev_ini} (your own build's) or {ini_path}"
    raise RuntimeError(
        "Could not locate a God of War Collection PS3 game copy. Configure one via:\n"
        "  1. Environment variable GOWC_HARNESS_DISC=/path/to/BCUS98229\n"
        f"  2. {cfg_path} containing {{\"disc\": \"/path/to/BCUS98229\"}}\n"
        f"{ini_hint}"
    )


def to_game_disc_path(raw_path: str, *, windows_host: bool | None = None) -> str:
    """Convert a discovered disc path into the string written to gowc.ini."""
    win = _is_windows() if windows_host is None else windows_host
    cleaned = raw_path.strip()
    if win:
        return cleaned
    if _WIN_DRIVE_RE.match(cleaned):
        return cleaned.replace("/", "\\")
    if windows_host is None:
        return harness_paths.to_game_path(cleaned)
    return harness_paths._to_game_path(cleaned, windows=False)


def to_host_disc_path(
    raw_path: str,
    *,
    windows_host: bool | None = None,
    prefix: str | None = None,
) -> Path | None:
    """Convert a discovered disc path (POSIX or Wine drive path) to a host Path, if possible."""
    win = _is_windows() if windows_host is None else windows_host
    cleaned = raw_path.strip()
    if win:
        return Path(cleaned)
    if windows_host is None and prefix is None:
        translated = harness_paths.to_host_path(cleaned)
    else:
        translated = harness_paths._to_host_path(cleaned, windows=False, prefix=prefix)
    if _WIN_DRIVE_PREFIX_RE.match(translated):
        return None
    return Path(translated).expanduser()


def _needs_compat_mount(host_path: Path | None) -> Path | None:
    if host_path is None or _is_windows():
        return None
    try:
        resolved = host_path.resolve()
    except OSError:
        resolved = host_path
    target_dir = resolved if resolved.is_dir() else resolved.parent
    s = target_dir.as_posix()
    for root in _COMPAT_VISIBLE_ROOTS:
        if s == root or s.startswith(root + "/"):
            return None
    return target_dir


def _append_compat_mount(env: dict[str, str], mount_dir: Path | None) -> None:
    if mount_dir is None:
        return
    ms = mount_dir.as_posix()
    existing = env.get("STEAM_COMPAT_MOUNTS", "")
    parts = [p for p in existing.split(":") if p]
    if ms not in parts:
        parts.append(ms)
        env["STEAM_COMPAT_MOUNTS"] = ":".join(parts)


def _version_tuple(name: str) -> tuple[int, ...]:
    return tuple(int(m) for m in re.findall(r"\d+", name))


def _proton_rank(path: Path, is_custom: bool) -> tuple[int, tuple[int, ...], str]:
    name = path.name
    low = name.lower()
    if "ge-proton" in low or "proton-ge" in low or "proton_ge" in low:
        tier = 0
    elif "cachyos" in low:
        tier = 1
    elif is_custom:
        tier = 2
    elif "experimental" in low:
        tier = 3
    elif "hotfix" in low or "next" in low:
        tier = 4
    else:
        tier = 5
    # Invert version numbers so newer versions sort first.
    ver = tuple(-n for n in _version_tuple(name))
    return (tier, ver, low)


def detect_proton_builds(home: Path | None = None) -> list[Path]:
    """Discover installed Proton directories, ordered best-first."""
    h = Path.home() if home is None else home
    compat_dirs = [
        h / ".local" / "share" / "Steam" / "compatibilitytools.d",
        h / ".steam" / "root" / "compatibilitytools.d",
        h / ".local" / "share" / "umu" / "compatibilitytools.d",
        Path("/usr/share/steam/compatibilitytools.d"),
        Path("/usr/local/share/steam/compatibilitytools.d"),
    ]
    common_dirs = [
        h / ".local" / "share" / "Steam" / "steamapps" / "common",
        h / ".steam" / "root" / "steamapps" / "common",
    ]

    found: list[tuple[tuple[int, tuple[int, ...], str], Path]] = []
    seen: set[str] = set()

    def _scan(parent: Path, is_custom: bool) -> None:
        if not parent.is_dir():
            return
        try:
            entries = sorted(parent.iterdir())
        except OSError:
            return
        for entry in entries:
            if not entry.is_dir():
                continue
            proton_bin = entry / "proton"
            if not proton_bin.is_file():
                continue
            try:
                real = str(entry.resolve())
            except OSError:
                real = str(entry)
            if real in seen:
                continue
            seen.add(real)
            found.append((_proton_rank(entry, is_custom), Path(real)))

    for d in compat_dirs:
        _scan(d, True)
    for d in common_dirs:
        _scan(d, False)

    found.sort(key=lambda item: item[0])
    return [p for _, p in found]


def select_proton(env: Mapping[str, str] | None = None, home: Path | None = None) -> str:
    """Resolve PROTONPATH from $GOWC_HARNESS_PROTON or installed Proton builds."""
    env_map = os.environ if env is None else env
    override = env_map.get("GOWC_HARNESS_PROTON", "").strip()
    if override:
        if override.lower() == "ge-proton":
            return "GE-Proton"
        p = Path(override).expanduser()
        if p.is_dir():
            return str(p.resolve())
        builds = detect_proton_builds(home=home)
        low = override.lower()
        for b in builds:
            if b.name.lower() == low:
                return str(b)
        for b in builds:
            if low in b.name.lower():
                return str(b)
        return override

    builds = detect_proton_builds(home=home)
    if builds:
        return str(builds[0])
    return "GE-Proton"


def detect_umu_run(env: Mapping[str, str] | None = None) -> Path | None:
    """Locate umu-run binary ($GOWC_HARNESS_UMU, PATH, or synced launcher copy)."""
    env_map = os.environ if env is None else env
    override = env_map.get("GOWC_HARNESS_UMU", "").strip()
    if override:
        p = Path(override).expanduser()
        if p.is_file() and os.access(p, os.X_OK):
            return p

    in_path = shutil.which("umu-run")
    if in_path:
        return Path(in_path)

    xdg = env_map.get("XDG_DATA_HOME", "").strip()
    data_home = Path(xdg).expanduser() if xdg else (Path.home() / ".local" / "share")
    synced = data_home / "gowc-pc" / "umu" / "umu-run"
    if synced.is_file() and os.access(synced, os.X_OK):
        return synced
    return None


def _is_player_prefix(path: Path) -> bool:
    """Return True if path is (or overlaps) the player's installed launcher prefix."""
    try:
        resolved = path.expanduser().resolve()
    except OSError:
        return True
    candidates = {
        (_xdg_data_home() / "gowc-pc" / "prefix").resolve(),
        (Path.home() / ".local" / "share" / "gowc-pc" / "prefix").resolve(),
    }
    for player_pfx in candidates:
        if resolved == player_pfx or player_pfx in resolved.parents or resolved in player_pfx.parents:
            return True
    return False


def _is_allowed_prefix(
    prefix_dir: str | None,
    *,
    env: Mapping[str, str] | None = None,
    allow_from_env_flag: bool = False,
) -> bool:
    """Return True only if prefix_dir is safe for the harness to stop/sweep."""
    if not prefix_dir:
        return False
    try:
        resolved = Path(prefix_dir).expanduser().resolve()
    except OSError:
        return False
    if _is_player_prefix(resolved):
        return False
    try:
        build_root = BUILD_ROOT.resolve()
    except OSError:
        return False
    if build_root in resolved.parents:
        return True
    env_map = os.environ if env is None else env
    override = env_map.get("GOWC_HARNESS_PREFIX", "").strip()
    if override:
        try:
            if Path(override).expanduser().resolve() == resolved:
                return True
        except OSError:
            return False
    if allow_from_env_flag:
        return True
    return False


def resolve_prefix_dir(env: Mapping[str, str] | None = None) -> Path:
    """Resolve the harness-owned Wine/Proton prefix (never the player's prefix)."""
    env_map = os.environ if env is None else env
    override = env_map.get("GOWC_HARNESS_PREFIX", "").strip()
    if override:
        resolved = Path(override).expanduser().resolve()
    else:
        resolved = DEFAULT_PREFIX_DIR.resolve()
    if _is_player_prefix(resolved):
        raise RuntimeError(
            f"Refusing to use player launcher prefix as harness prefix: {resolved}"
        )
    return resolved


# Frames a second a rendered test run shows (GOWC_FPS_LIMIT): a test needs no more, and it halves the GPU work. With
# fixed_step the game steps 2/60 s a frame then, so it keeps its speed. 0: the port's own pacing (60 FPS).
DEFAULT_FPS = 30


def compose_game_env(
    *,
    port: int,
    headless: bool = False,
    level: str | None = None,
    paused: bool = False,
    fixed_step: bool = False,
    fps: int | None = DEFAULT_FPS,
    audio: bool = False,
    extra_env: Mapping[str, str] | None = None,
    base_env: Mapping[str, str] | None = None,
) -> dict[str, str]:
    """Compose environment variables for the game process."""
    env = dict(os.environ if base_env is None else base_env)

    # Strip all inherited GOWC_* variables so caller shell state cannot leak into the game.
    # Runner-only variables (GOWC_HARNESS_DISC/PREFIX/PROTON/UMU) are read separately from the caller env.
    for k in [k for k in env if k.upper().startswith("GOWC_")]:
        env.pop(k, None)

    env["GOWC_HARNESS"] = str(int(port))
    env["GOWC_NO_UPDATE"] = "1"
    if paused:
        env["GOWC_HARNESS_PAUSED"] = "1"
    if fixed_step:
        env["GOWC_FIXED_STEP"] = "1"
    if level is not None and str(level).strip():
        env["GOWC_START_LEVEL"] = str(level).strip()
    if headless:
        env["GOWC_HEADLESS"] = "1"
    # The null renderer of a headless run draws nothing, so it stays unpaced (as fast as it goes).
    if fps and int(fps) > 0 and not headless:
        env["GOWC_FPS_LIMIT"] = str(int(fps))
    # Silent by default (GOWC_MUTE: no sound device is opened; the audio clock keeps its pace, so GOWC_WAVDUMP and
    # GOWC_AUDIOLOG still work). audio=True plays through the speakers.
    if not audio:
        env["GOWC_MUTE"] = "1"

    if extra_env:
        for k, v in extra_env.items():
            if v is None:
                env.pop(k, None)
            else:
                env[str(k)] = str(v)

    return env


def _sync_file(src: Path, dst: Path) -> None:
    if dst.exists():
        st_s = src.stat()
        st_d = dst.stat()
        if st_s.st_size == st_d.st_size and st_s.st_mtime_ns == st_d.st_mtime_ns:
            return
    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_name(dst.name + f".tmp.{os.getpid()}")
    try:
        shutil.copy2(src, tmp)
        os.replace(tmp, dst)
    except BaseException:
        try:
            tmp.unlink()
        except OSError:
            pass
        raise


def parse_size(value: Any) -> tuple[int, int]:
    """Parse a launch size given as "WxH" (e.g. "3440x1440") or a (width, height) pair."""
    if isinstance(value, str):
        parts = re.split(r"[xX*,]", value.strip())
    elif isinstance(value, (list, tuple)):
        parts = list(value)
    else:
        parts = []
    try:
        if len(parts) != 2:
            raise ValueError
        w, h = (int(str(p).strip()) for p in parts)
    except (TypeError, ValueError):
        raise ValueError(f"size must look like WIDTHxHEIGHT (e.g. 3440x1440), got {value!r}") from None
    # Same bounds as the game's `window` command.
    if not (64 <= w <= 16384 and 64 <= h <= 16384):
        raise ValueError(f"size {w}x{h} is out of range (each side 64..16384)")
    return w, h


def window_size_for(size: tuple[int, int] | None, visible: bool) -> tuple[int, int] | None:
    """The window size a launch writes into the run dir's settings.ini (None: leave it as it is).

    Off-screen the game window must match the gamescope output (Linux; on Windows it is the picture size), so a
    plain launch after a --size one goes back to the default size; a visible window keeps whatever settings.ini
    says unless a size is given."""
    if size is not None:
        return size
    return None if visible else DEFAULT_SIZE


def _set_window_size(settings_ini: Path, size: tuple[int, int]) -> None:
    """Set WindowWidth/WindowHeight in settings.ini, keeping every other line as it is."""
    w, h = size
    want = {"windowwidth": f"WindowWidth={w}", "windowheight": f"WindowHeight={h}"}
    lines = settings_ini.read_text(encoding="utf-8").splitlines() if settings_ini.exists() else []
    out: list[str] = []
    for line in lines:
        key = line.split("=", 1)[0].strip().lower() if "=" in line else ""
        if key in want:
            out.append(want.pop(key))  # first occurrence only; later duplicates are dropped
        elif key not in ("windowwidth", "windowheight"):
            out.append(line)
    out.extend(want.values())
    settings_ini.write_text("\r\n".join(out) + "\r\n", encoding="utf-8")


def _use_native_linux(native: bool | None, env: Mapping[str, str] | None = None) -> bool:
    """True when the Linux host should build/launch native ELF binaries (build/linux/<game>)."""
    if _is_windows():
        return False
    if native is not None:
        return bool(native)
    env_map = os.environ if env is None else env
    raw = env_map.get("GOWC_HARNESS_NATIVE", "").strip().lower()
    return raw not in ("", "0", "false", "no", "off")


def _prepare_run_dir(
    game: str,
    disc_raw: str,
    port: int = DEFAULT_PORT,
    size: tuple[int, int] | None = None,
    *,
    native: bool = False,
) -> tuple[Path, Path]:
    if native:
        if game not in ("gow1", "gow2"):
            raise ValueError(f"Native Linux builds support gow1 and gow2 only (not {game!r}).")
        exe_name = game
        built_exe = LINUX_BUILD_DIR / exe_name
        if not built_exe.is_file():
            raise FileNotFoundError(
                f"Built native Linux binary not found: {built_exe}. "
                f"Run build(targets=('{game}',), native=True) or `python3 tools/linux/build_linux.py {game}` first."
            )
    else:
        exe_name = f"{game}.exe"
        built_exe = CMAKE_DIR / exe_name
        if not built_exe.is_file():
            raise FileNotFoundError(
                f"Built executable not found: {built_exe}. "
                f"Run build(targets=('{game}',)) first."
            )

    rdir = _run_dir(game, port)
    rdir.mkdir(parents=True, exist_ok=True)
    (rdir / "userdata").mkdir(parents=True, exist_ok=True)
    # an earlier run's crash report moves to crashes/<time>-pid<pid>/ (with its exe): the folder's current
    # gowc_crash.json, if any, is then always this run's
    _crash.archive_reports(rdir)

    run_exe = rdir / exe_name
    _sync_file(built_exe, run_exe)

    if not native:
        # Copy any upscaler DLLs that CMake placed beside the exe.
        for dll in CMAKE_DIR.glob("*.dll"):
            if dll.is_file():
                _sync_file(dll, rdir / dll.name)

    if native:
        host_disc = to_host_disc_path(disc_raw)
        disc_for_game = str(host_disc) if host_disc is not None else disc_raw.strip()
    else:
        disc_for_game = to_game_disc_path(disc_raw)
    gowc_ini = rdir / "gowc.ini"
    gowc_ini.write_text(
        f"disc={disc_for_game}\r\nupdates=off\r\n",
        encoding="utf-8",
    )

    settings_ini = rdir / "settings.ini"
    if not settings_ini.exists():
        settings_ini.write_text(DEFAULT_SETTINGS_INI, encoding="utf-8")
    if size is not None:
        # An explicit launch size also sets the game window; otherwise earlier edits are kept.
        _set_window_size(settings_ini, size)

    return rdir, run_exe


def _write_state(port: int, state: dict[str, Any]) -> None:
    path = _state_path(port)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + f".tmp.{os.getpid()}")
    try:
        tmp.write_text(json.dumps(state, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        os.replace(tmp, path)
    except BaseException:
        try:
            tmp.unlink()
        except OSError:
            pass
        raise


def _read_state(port: int) -> dict[str, Any] | None:
    path = _state_path(port)
    if not path.is_file():
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None
    return data if isinstance(data, dict) else None


def _remove_state(port: int) -> None:
    try:
        _state_path(port).unlink()
    except FileNotFoundError:
        pass
    except OSError:
        pass


# Windows process access rights and codes (winnt.h / winbase.h)
_PROCESS_TERMINATE = 0x0001
_PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
_SYNCHRONIZE = 0x00100000
_STILL_ACTIVE = 259


def _win_kernel32():
    """Return kernel32 WinDLL with explicit 64-bit-safe argtypes/restype."""
    import ctypes

    if not hasattr(ctypes, "WinDLL"):
        raise RuntimeError(
            f"This Python (sys.platform={sys.platform!r}) has no Windows API: run the harness with a native Windows "
            "Python (python.org, or MSYS2 CLANG64's mingw-w64-clang-x86_64-python), not MSYS's /usr/bin/python."
        )
    from ctypes import wintypes

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel32.OpenProcess.restype = wintypes.HANDLE
    kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    kernel32.GetExitCodeProcess.restype = wintypes.BOOL
    kernel32.GetProcessTimes.argtypes = [
        wintypes.HANDLE,
        ctypes.POINTER(wintypes.FILETIME),
        ctypes.POINTER(wintypes.FILETIME),
        ctypes.POINTER(wintypes.FILETIME),
        ctypes.POINTER(wintypes.FILETIME),
    ]
    kernel32.GetProcessTimes.restype = wintypes.BOOL
    kernel32.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
    kernel32.TerminateProcess.restype = wintypes.BOOL
    kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel32.WaitForSingleObject.restype = wintypes.DWORD
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel32.CloseHandle.restype = wintypes.BOOL
    return kernel32


def _win_live_creation_time(kernel32: Any, handle: Any) -> int | None:
    """The creation time (FILETIME as an int) of the process behind handle, or None once it has exited."""
    import ctypes
    from ctypes import wintypes

    code = wintypes.DWORD(0)
    if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)) or code.value != _STILL_ACTIVE:
        return None
    creation = wintypes.FILETIME()
    exit_t = wintypes.FILETIME()
    kernel_t = wintypes.FILETIME()
    user_t = wintypes.FILETIME()
    if not kernel32.GetProcessTimes(
        handle,
        ctypes.byref(creation),
        ctypes.byref(exit_t),
        ctypes.byref(kernel_t),
        ctypes.byref(user_t),
    ):
        return None
    return (int(creation.dwHighDateTime) << 32) | int(creation.dwLowDateTime)


def _win_terminate_verified(pid: int, expected_starttime: int, timeout: float = 5.0) -> bool:
    """End pid only while it is still the process the harness started (same creation time).

    One handle serves the check, the TerminateProcess and the wait, so a PID Windows has given to another process
    in between is never touched. Returns True if the process was ended. Child processes are left alone."""
    kernel32 = _win_kernel32()
    handle = kernel32.OpenProcess(
        _PROCESS_TERMINATE | _PROCESS_QUERY_LIMITED_INFORMATION | _SYNCHRONIZE, False, int(pid)
    )
    if not handle:
        return False
    try:
        if _win_live_creation_time(kernel32, handle) != expected_starttime:
            return False
        if not kernel32.TerminateProcess(handle, 1):
            return False
        kernel32.WaitForSingleObject(handle, max(0, int(timeout * 1000)))
        return True
    finally:
        kernel32.CloseHandle(handle)


def _read_proc_stat(pid: int) -> tuple[str, int, int, int] | None:
    """Read Linux /proc/<pid>/stat and return (state, ppid, pgrp, starttime_field22)."""
    if _is_windows() or not isinstance(pid, int) or isinstance(pid, bool) or pid <= 0:
        return None
    stat_path = Path(f"/proc/{pid}/stat")
    try:
        stat_txt = stat_path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    rparen = stat_txt.rfind(")")
    if rparen == -1:
        return None
    fields = stat_txt[rparen + 1 :].split()
    # fields[0] = field 3 (state), fields[1] = field 4 (ppid), fields[2] = field 5 (pgrp),
    # fields[19] = field 22 (starttime in clock ticks since boot).
    if len(fields) < 20:
        return None
    try:
        return (fields[0], int(fields[1]), int(fields[2]), int(fields[19]))
    except ValueError:
        return None


def _get_proc_starttime(pid: int) -> int | None:
    """Return an OS-specific process creation/start timestamp for PID identity verification."""
    if not isinstance(pid, int) or isinstance(pid, bool) or pid <= 0:
        return None

    if _is_windows():
        kernel32 = _win_kernel32()
        handle = kernel32.OpenProcess(_PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
        if not handle:
            return None
        try:
            return _win_live_creation_time(kernel32, handle)
        finally:
            kernel32.CloseHandle(handle)

    info = _read_proc_stat(pid)
    if info is None or info[0] == "Z":
        return None
    return info[3]


def _is_pid_alive(pid: int) -> bool:
    if not isinstance(pid, int) or isinstance(pid, bool) or pid <= 0:
        return False

    # Reap if spawned in this Python process.
    proc = _SPAWNED_PROCS.get(pid)
    if proc is not None:
        if proc.poll() is not None:
            _SPAWNED_PROCS.pop(pid, None)
            return False
        return True

    if _is_windows():
        import ctypes
        from ctypes import wintypes

        kernel32 = _win_kernel32()
        handle = kernel32.OpenProcess(_PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
        if not handle:
            return False
        try:
            code = wintypes.DWORD(0)
            if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
                return False
            return code.value == _STILL_ACTIVE
        finally:
            kernel32.CloseHandle(handle)

    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True

    # On Linux, treat zombie processes as exited.
    info = _read_proc_stat(pid)
    if info is not None and info[0] == "Z":
        return False
    return True


def _is_state_alive(state: Mapping[str, Any] | None) -> bool:
    """Return True only if state refers to a live process provably matching pid + proc_starttime."""
    if not isinstance(state, Mapping):
        return False
    pid = state.get("pid")
    if not isinstance(pid, int) or isinstance(pid, bool) or pid <= 0:
        return False
    expected_st = state.get("proc_starttime")
    if not isinstance(expected_st, int) or isinstance(expected_st, bool):
        return False
    if not _is_pid_alive(pid):
        return False
    actual_st = _get_proc_starttime(pid)
    if actual_st is None or actual_st != expected_st:
        return False
    return True


def _is_port_listening(port: int, timeout: float = 0.2) -> bool:
    """Return True if anything accepts TCP connections on 127.0.0.1:<port>."""
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=timeout):
            return True
    except OSError:
        return False


@contextlib.contextmanager
def _port_lock(port: int):
    """Advisory per-port lock serializing check/spawn/write-state across threads and processes."""
    port_i = int(port)
    with _PORT_LOCKS_GUARD:
        tlock = _PORT_LOCKS.get(port_i)
        if tlock is None:
            tlock = threading.Lock()
            _PORT_LOCKS[port_i] = tlock

    with tlock:
        BUILD_ROOT.mkdir(parents=True, exist_ok=True)
        lock_path = BUILD_ROOT / f"launch-{port_i}.lock"
        fp = open(lock_path, "a+b")
        try:
            if _is_windows():
                # msvcrt byte-range lock on the first byte (blocking up to 60 s, like flock on Linux)
                import errno
                import msvcrt

                fp.seek(0, os.SEEK_END)
                if fp.tell() == 0:
                    fp.write(b"\x00")
                    fp.flush()
                deadline = time.monotonic() + 60.0
                while True:
                    fp.seek(0)
                    try:
                        msvcrt.locking(fp.fileno(), msvcrt.LK_NBLCK, 1)
                        break
                    except OSError as exc:
                        if exc.errno not in (errno.EACCES, errno.EDEADLK) or time.monotonic() >= deadline:
                            raise
                        time.sleep(0.05)
                try:
                    yield
                finally:
                    try:
                        fp.seek(0)
                        msvcrt.locking(fp.fileno(), msvcrt.LK_UNLCK, 1)
                    except OSError:
                        pass
            else:
                import fcntl

                fcntl.flock(fp.fileno(), fcntl.LOCK_EX)
                try:
                    yield
                finally:
                    try:
                        fcntl.flock(fp.fileno(), fcntl.LOCK_UN)
                    except OSError:
                        pass
        finally:
            fp.close()


def _tcp_json_request(port: int, payload: dict[str, Any], timeout: float = 1.0) -> dict[str, Any] | None:
    """Send one JSON-line request to 127.0.0.1:<port> and parse one JSON-line reply."""
    data = (json.dumps(payload, separators=(",", ":")) + "\n").encode("utf-8")
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=timeout) as sock:
            sock.settimeout(timeout)
            sock.sendall(data)
            buf = bytearray()
            while len(buf) < 65536:
                chunk = sock.recv(4096)
                if not chunk:
                    break
                buf.extend(chunk)
                nl = buf.find(b"\n")
                if nl != -1:
                    line = bytes(buf[:nl]).decode("utf-8", errors="replace").strip()
                    if not line:
                        return None
                    parsed = json.loads(line)
                    return parsed if isinstance(parsed, dict) else None
            if buf:
                parsed = json.loads(buf.decode("utf-8", errors="replace").strip())
                return parsed if isinstance(parsed, dict) else None
    except (OSError, json.JSONDecodeError, ValueError):
        return None
    return None


def _ping_harness(port: int, timeout: float = 1.0) -> bool:
    resp = _tcp_json_request(port, {"id": 1, "cmd": "ping"}, timeout=timeout)
    return bool(resp and resp.get("ok") is True and resp.get("pong") is True)


def _send_tcp_quit(port: int, timeout: float = 1.0) -> bool:
    """Send {"cmd":"quit"} over TCP; returns True if the request was delivered."""
    data = b'{"cmd":"quit"}\n'
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=timeout) as sock:
            sock.settimeout(timeout)
            sock.sendall(data)
            try:
                sock.recv(1024)
            except OSError:
                pass
            return True
    except OSError:
        return False


def _read_log_tail(log_path: Path, max_lines: int = 40, max_bytes: int = 8192) -> str:
    if not log_path.is_file():
        return "(no log output)"
    try:
        raw = log_path.read_bytes()
    except OSError:
        return "(unable to read log)"
    if len(raw) > max_bytes:
        raw = raw[-max_bytes:]
    lines = raw.decode("utf-8", errors="replace").splitlines()
    return "\n".join(lines[-max_lines:]) if lines else "(empty log)"


def _wait_for_harness(
    proc: subprocess.Popen[Any],
    *,
    game: str,
    port: int,
    log_path: Path,
    run_dir: Path,
    timeout: float,
    poll_interval: float = 0.2,
) -> None:
    deadline = time.monotonic() + float(timeout)
    while True:
        rc = proc.poll()
        if rc is not None:
            _SPAWNED_PROCS.pop(proc.pid, None)
            _remove_state(port)
            tail = _read_log_tail(log_path)
            gowc_log = run_dir / "gowc.log"
            extra = ""
            if gowc_log.is_file():
                extra = f"\n--- gowc.log tail ---\n{_read_log_tail(gowc_log, max_lines=25)}"
            raise RuntimeError(
                f"{game} exited with code {rc} before harness answered on 127.0.0.1:{port}.\n"
                f"--- {log_path} tail ---\n{tail}{extra}"
            )

        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError(
                f"Timed out after {timeout:.1f}s waiting for {game} harness on 127.0.0.1:{port}. "
                f"Log: {log_path}"
            )

        if _ping_harness(port, timeout=min(1.0, remaining)):
            return

        remaining = deadline - time.monotonic()
        if remaining <= 0:
            continue
        time.sleep(min(poll_interval, remaining))


def _find_wineserver(proton_path: str | None) -> Path | None:
    if not proton_path:
        return None
    base = Path(proton_path)
    for rel in ("files/bin/wineserver", "dist/bin/wineserver", "bin/wineserver"):
        cand = base / rel
        if cand.is_file() and os.access(cand, os.X_OK):
            return cand
    return None


def _ancestor_pids(pid: int | None = None) -> set[int]:
    """Return pid and all of its Linux ancestor PIDs (excluding PID 1)."""
    if _is_windows():
        return set()
    cur = os.getpid() if pid is None else pid
    ancestors: set[int] = set()
    while isinstance(cur, int) and cur > 1 and cur not in ancestors:
        ancestors.add(cur)
        info = _read_proc_stat(cur)
        if info is None:
            break
        ppid = info[1]
        if ppid <= 1 or ppid == cur:
            break
        cur = ppid
    return ancestors


def _looks_like_harness_process(comm: str, cmdline: list[str]) -> bool:
    """Return True only if comm/cmdline looks like Wine, Proton, gamescope, Xvfb, or a Windows .exe."""
    comm_low = comm.strip().lower()
    if comm_low in _HARNESS_PROC_NAMES or comm_low.endswith(".exe"):
        return True
    if comm_low.startswith(("wine64-preload", "wine-preloader", "pressure-vessel")):
        return True
    if not cmdline:
        return False
    argv0_base = os.path.basename(cmdline[0].replace("\\", "/")).lower()
    if argv0_base in _HARNESS_PROC_NAMES or argv0_base.endswith(".exe"):
        return True
    if argv0_base.startswith(("wine64-preload", "wine-preloader", "pressure-vessel")):
        return True
    # Wrapper interpreters executing proton, umu-run, or xvfb-run directly (e.g. python3 /path/to/proton ...).
    if argv0_base.startswith("python") or argv0_base in ("sh", "bash", "dash", "env"):
        for arg in cmdline[1:]:
            if not arg or arg == "--":
                continue
            if argv0_base == "env" and "=" in arg and not arg.startswith("-"):
                continue
            if arg.startswith("-"):
                if arg in ("-c", "-m"):
                    break
                continue
            base = os.path.basename(arg.replace("\\", "/")).lower()
            if base in _HARNESS_SCRIPT_NAMES or base.endswith(".exe"):
                return True
            break
    return False


def _pids_for_prefix(prefix_dir: str) -> list[int]:
    """Return Linux PIDs owned by current user matching prefix_dir that look like Wine/Proton/gamescope/game
    and are not self or any ancestor."""
    if _is_windows() or not prefix_dir:
        return []
    proc_root = Path("/proc")
    if not proc_root.is_dir():
        return []
    my_uid = os.getuid()
    excluded = _ancestor_pids()
    raw_norm = os.path.normpath(prefix_dir)
    real_norm = os.path.realpath(prefix_dir)
    wine_targets = {
        raw_norm,
        os.path.normpath(os.path.join(raw_norm, "pfx")),
        real_norm,
        os.path.normpath(os.path.join(real_norm, "pfx")),
    }
    compat_targets = {raw_norm, real_norm}
    matched: list[int] = []
    for entry in proc_root.iterdir():
        if not entry.name.isdigit():
            continue
        pid = int(entry.name)
        if pid <= 1 or pid in excluded:
            continue
        try:
            if entry.stat().st_uid != my_uid:
                continue
            env_bytes = (entry / "environ").read_bytes()
        except OSError:
            continue
        has_prefix = False
        for part in env_bytes.split(b"\x00"):
            if b"=" not in part:
                continue
            k, v = part.split(b"=", 1)
            if k == b"WINEPREFIX":
                val = v.decode("utf-8", errors="surrogateescape")
                if val and (os.path.normpath(val) in wine_targets or os.path.realpath(val) in wine_targets):
                    has_prefix = True
                    break
            elif k == b"STEAM_COMPAT_DATA_PATH":
                val = v.decode("utf-8", errors="surrogateescape")
                if val and (os.path.normpath(val) in compat_targets or os.path.realpath(val) in compat_targets):
                    has_prefix = True
                    break
        if not has_prefix:
            continue
        stat_info = _read_proc_stat(pid)
        if stat_info is None or stat_info[0] == "Z":
            continue
        try:
            comm = (entry / "comm").read_text(encoding="utf-8", errors="replace").strip()
            raw_cmd = (entry / "cmdline").read_bytes()
        except OSError:
            continue
        cmdline = [c.decode("utf-8", errors="replace") for c in raw_cmd.split(b"\x00") if c]
        if _looks_like_harness_process(comm, cmdline):
            matched.append(pid)
    return matched


def _other_live_instances_on_prefix(prefix_dir: str | None, exclude_port: int) -> bool:
    """Return True if another live harness state-*.json uses the same Wine prefix."""
    if not prefix_dir or not BUILD_ROOT.is_dir():
        return False
    target_real = os.path.realpath(prefix_dir)
    exclude_path = _state_path(exclude_port)
    for p in BUILD_ROOT.glob("state-*.json"):
        if p == exclude_path:
            continue
        try:
            st = json.loads(p.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if not isinstance(st, dict) or st.get("port") == exclude_port:
            continue
        other_pfx = st.get("prefix")
        if not isinstance(other_pfx, str) or not other_pfx:
            continue
        if os.path.realpath(other_pfx) != target_real:
            continue
        if _is_state_alive(st):
            return True
    return False


def _stop_wine_prefix(
    prefix_dir: str | None,
    proton_path: str | None,
    *,
    force: bool,
    exclude_port: int | None = None,
    allow_from_env_flag: bool = False,
) -> None:
    if _is_windows() or not prefix_dir:
        return
    if not _is_allowed_prefix(prefix_dir, allow_from_env_flag=allow_from_env_flag):
        return
    if exclude_port is not None and _other_live_instances_on_prefix(prefix_dir, exclude_port):
        return

    wineserver = _find_wineserver(proton_path)
    if wineserver is not None:
        ws_env = dict(os.environ)
        # umu-run puts the wine prefix directly at WINEPREFIX (or <prefix>/pfx when using proton directly).
        for cand_prefix in (Path(prefix_dir), Path(prefix_dir) / "pfx"):
            if (cand_prefix / "system.reg").is_file() or (cand_prefix / "drive_c").is_dir():
                ws_env["WINEPREFIX"] = str(cand_prefix)
                flag = "-k9" if force else "-k"
                try:
                    subprocess.run(
                        [str(wineserver), flag],
                        env=ws_env,
                        stdin=subprocess.DEVNULL,
                        stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL,
                        timeout=5.0,
                        check=False,
                    )
                except (OSError, subprocess.SubprocessError):
                    pass

    sig = signal.SIGKILL if force else signal.SIGTERM
    for pid in _pids_for_prefix(prefix_dir):
        try:
            os.kill(pid, sig)
        except OSError:
            pass


def _build_native_linux_launch_cmd(
    *,
    run_exe: Path,
    headless: bool,
    visible: bool,
    game_env: dict[str, str],
    size: tuple[int, int] | None = None,
) -> tuple[list[str], dict[str, str], dict[str, Any]]:
    """Build command and environment for launching a native Linux ELF binary directly (no Wine/Proton)."""
    env = dict(game_env)
    inner_cmd = [str(run_exe)]
    meta: dict[str, Any] = {"native": True}

    if headless:
        meta["display"] = "none"
        return inner_cmd, env, meta

    if visible:
        meta["display"] = "visible"
        return inner_cmd, env, meta

    vko = env.get("GOWC_VK_OFFSCREEN", "").strip()
    if vko and vko != "0":
        meta["display"] = "vk-offscreen"
        return inner_cmd, env, meta

    gamescope = shutil.which("gamescope")
    if gamescope:
        out_w, out_h = size or DEFAULT_SIZE
        cmd = [
            gamescope,
            "--backend",
            "headless",
            "-W",
            str(out_w),
            "-H",
            str(out_h),
            "-w",
            str(out_w),
            "-h",
            str(out_h),
            "--",
            *inner_cmd,
        ]
        meta["display"] = "headless-gamescope"
        return cmd, env, meta

    env["GOWC_VK_OFFSCREEN"] = "1"
    meta["display"] = "vk-offscreen"
    return inner_cmd, env, meta


def _build_linux_launch_cmd(
    *,
    run_exe: Path,
    run_dir: Path,
    disc_host: Path | None,
    headless: bool,
    visible: bool,
    game_env: dict[str, str],
    runner_env: Mapping[str, str] | None = None,
    size: tuple[int, int] | None = None,
) -> tuple[list[str], dict[str, str], dict[str, Any]]:
    config_env = {**os.environ, **game_env} if runner_env is None else runner_env
    prefix_from_env = bool(config_env.get("GOWC_HARNESS_PREFIX", "").strip())
    prefix_dir = resolve_prefix_dir(config_env)
    prefix_dir.mkdir(parents=True, exist_ok=True)

    proton = select_proton(config_env)
    umu_run = detect_umu_run(config_env)

    env = dict(game_env)
    _append_compat_mount(env, _needs_compat_mount(disc_host))
    build_mount = _needs_compat_mount(BUILD_ROOT)
    _append_compat_mount(env, build_mount)
    run_mount = _needs_compat_mount(run_dir)
    if run_mount is not None and (
        build_mount is None or (run_mount != build_mount and build_mount not in run_mount.parents)
    ):
        _append_compat_mount(env, run_mount)

    if (run_dir / "gowc_ngx.dll").is_file() and (run_dir / "nvngx_dlss.dll").is_file():
        env.setdefault("PROTON_ENABLE_NVAPI", "1")

    if umu_run is not None:
        inner_cmd = [str(umu_run), str(run_exe)]
        env["WINEPREFIX"] = str(prefix_dir)
        env["PROTONPATH"] = proton
        env.setdefault("GAMEID", "umu-default")
    else:
        proton_script = Path(proton) / "proton"
        if not proton_script.is_file():
            raise RuntimeError(
                "Neither umu-run nor a local Proton installation was found. "
                "Install umu-run or set GOWC_HARNESS_PROTON=/path/to/Proton."
            )
        inner_cmd = [str(proton_script), "waitforexitandrun", str(run_exe)]
        env["STEAM_COMPAT_DATA_PATH"] = str(prefix_dir)
        env.setdefault("STEAM_COMPAT_CLIENT_INSTALL_PATH", str(Path.home() / ".local" / "share" / "Steam"))
        env.setdefault("SteamAppId", "0")
        env.setdefault("STEAM_COMPAT_APP_ID", "0")

    meta: dict[str, Any] = {
        "prefix": str(prefix_dir),
        "prefix_from_env": prefix_from_env,
        "proton": proton,
    }

    if headless:
        # Wine/Proton (umu.exe / explorer.exe) hangs during startup if DISPLAY is completely absent.
        # Use gamescope's headless backend (or xvfb-run) to supply an isolated off-screen X server so
        # Wine boots cleanly while guaranteeing zero windows on the user's desktop; GOWC_HEADLESS=1
        # keeps the game itself on the null RSX backend with no window or D3D12 rendering.
        meta["display"] = "none"
        gamescope = shutil.which("gamescope")
        if gamescope:
            env.pop("PROTON_ENABLE_WAYLAND", None)
            cmd = [
                gamescope,
                "--backend",
                "headless",
                "-W",
                "640",
                "-H",
                "480",
                "--",
                *inner_cmd,
            ]
            return cmd, env, meta
        xvfb_run = shutil.which("xvfb-run")
        if xvfb_run:
            env.pop("WAYLAND_DISPLAY", None)
            env.pop("PROTON_ENABLE_WAYLAND", None)
            return [xvfb_run, "-a", *inner_cmd], env, meta
        meta["warning"] = (
            "neither gamescope nor xvfb-run found on PATH; running headless without a virtual display "
            "(Wine/Proton may hang if DISPLAY is unset)"
        )
        return inner_cmd, env, meta

    if visible:
        meta["display"] = "visible"
        return inner_cmd, env, meta

    # Default off-screen rendering mode: real D3D12 via Vulkan/vkd3d-proton inside headless gamescope.
    gamescope = shutil.which("gamescope")
    if gamescope:
        # Keep Proton inside gamescope's isolated headless Xwayland server.
        env.pop("PROTON_ENABLE_WAYLAND", None)
        out_w, out_h = size or DEFAULT_SIZE
        cmd = [
            gamescope,
            "--backend",
            "headless",
            "-W",
            str(out_w),
            "-H",
            str(out_h),
            "-w",
            str(out_w),
            "-h",
            str(out_h),
            "--",
            *inner_cmd,
        ]
        meta["display"] = "headless-gamescope"
        return cmd, env, meta

    meta["display"] = "visible"
    meta["warning"] = "gamescope not found on PATH; falling back to visible desktop display"
    return inner_cmd, env, meta


# ---------------------------------------------------------------- Windows host: the MSYS2 CLANG64 toolchain

# The folder holding clang++.exe (C:\msys64\clang64\bin), the clang64 folder, or the MSYS2 root (C:\msys64).
WINDOWS_TOOLCHAIN_VAR = "GOWC_HARNESS_TOOLCHAIN"
# What a Windows build needs (README: Building) and the MSYS2 CLANG64 package each comes from.
_WINDOWS_TOOL_PACKAGES = {
    "clang++": "mingw-w64-clang-x86_64-clang",
    "cmake": "mingw-w64-clang-x86_64-cmake",
    "ninja": "mingw-w64-clang-x86_64-ninja",
    "zlib": "mingw-w64-clang-x86_64-zlib",
}
_MSYS2_INSTALL_HINT = (
    "Install MSYS2 (https://www.msys2.org/) and, in its CLANG64 shell, run: pacman -S "
    + " ".join(_WINDOWS_TOOL_PACKAGES.values())
    + f". If MSYS2 lives somewhere else, set {WINDOWS_TOOLCHAIN_VAR} to the folder holding clang++.exe "
    "(e.g. C:\\msys64\\clang64\\bin)."
)


def _msys2_roots(env: Mapping[str, str]) -> list[str]:
    """Where MSYS2 is usually installed: the installer's C:\\msys64, Chocolatey's C:\\tools\\msys64, Scoop's."""
    roots = ["C:\\msys64"]
    drive = env.get("SystemDrive", env.get("SYSTEMDRIVE", "")).strip()
    if drive and drive.upper() != "C:":
        roots.append(drive + "\\msys64")
    roots.append("C:\\tools\\msys64")
    profile = env.get("USERPROFILE", "").strip()
    if profile:
        roots.append(os.path.join(profile, "scoop", "apps", "msys2", "current"))
    return roots


def _exe_in(folder: str, name: str) -> str | None:
    for cand in (name + ".exe", name):
        path = os.path.join(folder, cand)
        if os.path.isfile(path):
            return path
    return None


def _clang_target(clang: str) -> str | None:
    """The target triple a clang++ builds for (clang++ -dumpmachine), or None when it does not run."""
    try:
        res = subprocess.run(
            [clang, "-dumpmachine"],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=30,
            check=False,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if res.returncode != 0:
        return None
    return res.stdout.decode("utf-8", errors="replace").strip() or None


def _is_mingw_target(target: str | None) -> bool:
    low = (target or "").lower()
    return "windows-gnu" in low or "mingw" in low


def _find_zlib(bin_dir: str) -> str | None:
    """libz.a beside a toolchain's bin folder (MSYS2: clang64/lib; llvm-mingw: <triple>/lib)."""
    prefix = os.path.dirname(os.path.normpath(bin_dir))
    for rel in (("lib",), ("x86_64-w64-mingw32", "lib")):
        for name in ("libz.a", "libz.dll.a"):
            path = os.path.join(prefix, *rel, name)
            if os.path.isfile(path):
                return path
    return None


def find_windows_toolchain(env: Mapping[str, str] | None = None) -> dict[str, Any]:
    """Find the MSYS2 CLANG64 toolchain a Windows build uses: clang++, cmake, ninja and zlib (windres optional).

    Looks, in order, in ${GOWC_HARNESS_TOOLCHAIN} (and nowhere else when it is set), at the clang++ on PATH when
    it builds for MinGW (x86_64-w64-windows-gnu; an MSVC-target LLVM clang++ is skipped), then in the usual
    MSYS2 installs (C:\\msys64, C:\\tools\\msys64, Scoop). cmake and ninja come from the same folder, else PATH.

    Returns {"ok": bool, "source": "GOWC_HARNESS_TOOLCHAIN" | "PATH" | "msys2" | None, "bin_dir": str | None,
    "tools": {"clang++", "cmake", "ninja", "windres", "zlib": path or None}, "target": triple or None,
    "missing": [names], "searched": [folders], "notes": [str], "error": str or None (what to install or set)}.
    Only looks at files; runs nothing but clang++ -dumpmachine. Works on any host (tests, gowc-harness doctor).
    """
    env_map = os.environ if env is None else env
    path_var = env_map.get("PATH", env_map.get("Path", ""))
    searched: list[str] = []
    notes: list[str] = []

    def _which(name: str) -> str | None:
        return shutil.which(name, path=path_var) if path_var else None

    def _found(source: str, bin_dir: str, clang: str, target: str | None) -> dict[str, Any]:
        tools: dict[str, str | None] = {
            "clang++": clang,
            "cmake": _exe_in(bin_dir, "cmake") or _which("cmake"),
            "ninja": _exe_in(bin_dir, "ninja") or _which("ninja"),
            "windres": _exe_in(bin_dir, "windres") or _exe_in(bin_dir, "llvm-windres"),
            "zlib": _find_zlib(bin_dir),
        }
        missing = [name for name in _WINDOWS_TOOL_PACKAGES if not tools.get(name)]
        error = None
        if target is None:
            notes.append(f"{clang} -dumpmachine did not answer; assuming it builds for MinGW")
        elif not _is_mingw_target(target):
            error = (
                f"{clang} builds for {target}, not MinGW (x86_64-w64-windows-gnu): use MSYS2 CLANG64's clang++. "
                + _MSYS2_INSTALL_HINT
            )
        if missing and error is None:
            pkgs = " ".join(_WINDOWS_TOOL_PACKAGES[m] for m in missing)
            error = (
                f"Found clang++ in {bin_dir}, but not {', '.join(missing)}. "
                f"In the MSYS2 CLANG64 shell, run: pacman -S {pkgs}"
            )
        return {
            "ok": error is None,
            "source": source,
            "bin_dir": bin_dir,
            "tools": tools,
            "target": target,
            "missing": missing,
            "searched": searched,
            "notes": notes,
            "error": error,
        }

    override = env_map.get(WINDOWS_TOOLCHAIN_VAR, "").strip()
    if override:
        base = os.path.expanduser(override)
        for cand in (base, os.path.join(base, "bin"), os.path.join(base, "clang64", "bin")):
            searched.append(cand)
            clang = _exe_in(cand, "clang++")
            if clang:
                return _found(WINDOWS_TOOLCHAIN_VAR, cand, clang, _clang_target(clang))
        return {
            "ok": False,
            "source": None,
            "bin_dir": None,
            "tools": {name: None for name in (*_WINDOWS_TOOL_PACKAGES, "windres")},
            "target": None,
            "missing": list(_WINDOWS_TOOL_PACKAGES),
            "searched": searched,
            "notes": notes,
            "error": f"{WINDOWS_TOOLCHAIN_VAR}={override} has no clang++.exe (looked in {', '.join(searched)}). "
            + _MSYS2_INSTALL_HINT,
        }

    on_path = _which("clang++")
    if on_path:
        searched.append(os.path.dirname(on_path))
        target = _clang_target(on_path)
        if target is None or _is_mingw_target(target):
            return _found("PATH", os.path.dirname(on_path), on_path, target)
        notes.append(f"skipped {on_path} on PATH: it builds for {target}, not MinGW")

    for root in _msys2_roots(env_map):
        cand = os.path.join(root, "clang64", "bin")
        searched.append(cand)
        clang = _exe_in(cand, "clang++")
        if clang:
            return _found("msys2", cand, clang, _clang_target(clang))

    return {
        "ok": False,
        "source": None,
        "bin_dir": None,
        "tools": {name: None for name in (*_WINDOWS_TOOL_PACKAGES, "windres")},
        "target": None,
        "missing": list(_WINDOWS_TOOL_PACKAGES),
        "searched": searched,
        "notes": notes,
        "error": "No MSYS2 CLANG64 clang++ found (looked on PATH and in " + ", ".join(searched) + "). "
        + _MSYS2_INSTALL_HINT,
    }


def _cmake_path(path: str) -> str:
    """A path for a CMake -D value: forward slashes (CMake reads backslashes as escapes in places)."""
    return path.replace("\\", "/")


def _cmake_cache_value(cache: Path, key: str) -> str | None:
    try:
        text = cache.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    for line in text.splitlines():
        if line.startswith(key + ":"):
            return line.split("=", 1)[1].strip() if "=" in line else None
    return None


def _same_dir(a: str, b: str) -> bool:
    return os.path.normcase(os.path.normpath(a.replace("/", os.sep))) == os.path.normcase(
        os.path.normpath(b.replace("/", os.sep))
    )


def windows_build_commands(
    toolchain: Mapping[str, Any],
    targets: Iterable[str],
    jobs: int | None = None,
    verbose: bool = False,
    build_type: str = "RelWithDebInfo",
) -> tuple[list[str] | None, list[str], dict[str, str]]:
    """The (configure or None, build, env) a Windows build runs for a found toolchain.

    configure is None once build/harness/cmake/build.ninja exists. env puts the toolchain's bin folder first on
    PATH, so CMake finds the RC compiler and zlib of the same MSYS2 CLANG64 install."""
    tools = toolchain["tools"]
    cmake = str(tools["cmake"])
    env = dict(os.environ)
    path_key = next((k for k in env if k.upper() == "PATH"), "PATH")
    bin_dir = str(toolchain["bin_dir"])
    env[path_key] = bin_dir + os.pathsep + env.get(path_key, "") if env.get(path_key) else bin_dir

    configure: list[str] | None = None
    if not (CMAKE_DIR / "build.ninja").is_file():
        configure = [
            cmake,
            "-S",
            str(REPO_ROOT),
            "-B",
            str(CMAKE_DIR),
            "-G",
            "Ninja",
            f"-DCMAKE_CXX_COMPILER={_cmake_path(str(tools['clang++']))}",
            f"-DCMAKE_MAKE_PROGRAM={_cmake_path(str(tools['ninja']))}",
            f"-DCMAKE_BUILD_TYPE={build_type}",
        ]
        if tools.get("windres"):
            configure.append(f"-DCMAKE_RC_COMPILER={_cmake_path(str(tools['windres']))}")

    build_cmd = [cmake, "--build", str(CMAKE_DIR), "--target", *targets]
    if jobs is not None:
        build_cmd.extend(["-j", str(int(jobs))])
    if verbose:
        build_cmd.append("--verbose")
    return configure, build_cmd, env


def _windows_build(target_list: list[str], jobs: int | None, verbose: bool, out_target: Any) -> int:
    toolchain = find_windows_toolchain()
    if not toolchain["ok"]:
        print(f"[gowc-harness] cannot build: {toolchain['error']}", file=sys.stderr)
        return 2
    # A tree configured elsewhere (the Linux podman build writes /src paths) cannot be reused: say so plainly.
    home = _cmake_cache_value(CMAKE_DIR / "CMakeCache.txt", "CMAKE_HOME_DIRECTORY")
    if home is not None and not _same_dir(home, str(REPO_ROOT)):
        print(
            f"[gowc-harness] cannot build: {CMAKE_DIR} was configured for the source folder {home} "
            f"(not {REPO_ROOT}). Delete {CMAKE_DIR} and build again.",
            file=sys.stderr,
        )
        return 2
    CMAKE_DIR.mkdir(parents=True, exist_ok=True)
    configure, build_cmd, env = windows_build_commands(toolchain, target_list, jobs=jobs, verbose=verbose)
    print(f"[gowc-harness] Windows build with {toolchain['bin_dir']} ({toolchain['source']})", file=sys.stderr)
    try:
        if configure is not None:
            cfg = subprocess.run(configure, cwd=str(REPO_ROOT), env=env, stdout=out_target, check=False)
            if cfg.returncode != 0:
                return int(cfg.returncode)
        res = subprocess.run(build_cmd, cwd=str(REPO_ROOT), env=env, stdout=out_target, check=False)
    except OSError as exc:
        print(f"[gowc-harness] cannot run {build_cmd[0]}: {exc}", file=sys.stderr)
        return 2
    return int(res.returncode)


# Windows: a console-subsystem game exe started without a console of its own (its output goes to the log file),
# in its own process group so a Ctrl+C in the developer's terminal does not reach it (stop() ends it).
_CREATE_NEW_PROCESS_GROUP = 0x00000200
_CREATE_NO_WINDOW = 0x08000000


def windows_creationflags() -> int:
    """The CreateProcess flags a Windows launch uses."""
    return int(getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", _CREATE_NEW_PROCESS_GROUP)) | int(
        getattr(subprocess, "CREATE_NO_WINDOW", _CREATE_NO_WINDOW)
    )


def _build_windows_launch_cmd(
    *,
    run_exe: Path,
    headless: bool,
    visible: bool,
    game_env: Mapping[str, str],
) -> tuple[list[str], dict[str, str], dict[str, Any]]:
    """The exe is run directly. There is no gamescope on Windows: a rendered run that is not --visible gets
    GOWC_OFFSCREEN=1 (the game's window is shown right of every monitor, without a taskbar button, never
    active, so it takes no keyboard input; Direct3D 12 presents and screenshots work as usual).
    GOWC_OFFSCREEN=0 passed with --env keeps the window where Windows puts it."""
    env = dict(game_env)
    meta: dict[str, Any] = {}
    if headless:
        meta["display"] = "none"
    elif visible:
        meta["display"] = "visible"
    else:
        env.setdefault("GOWC_OFFSCREEN", "1")
        meta["display"] = "offscreen-window" if env["GOWC_OFFSCREEN"].strip() not in ("", "0") else "visible"
    return [str(run_exe)], env, meta


def _build_stdout_target() -> Any:
    """Redirect build subprocess stdout to stderr so fd 1 stays clean for CLI/MCP JSON streams."""
    try:
        sys.stderr.fileno()
        return sys.stderr
    except (AttributeError, OSError, ValueError):
        return 2


def _native_linux_build(target_list: list[str], jobs: int | None, out_target: Any) -> int:
    invalid = [t for t in target_list if t not in ("gow1", "gow2")]
    if invalid:
        print(
            f"[gowc-harness] cannot build native Linux targets {', '.join(invalid)}: "
            "native Linux builds support gow1 and gow2 only (gamesel is Windows-only).",
            file=sys.stderr,
        )
        return 2
    cmd = [sys.executable, str(LINUX_BUILD_SCRIPT_PATH)]
    if jobs is not None:
        cmd.extend(["-j", str(int(jobs))])
    cmd.extend(target_list)
    res = subprocess.run(cmd, cwd=str(REPO_ROOT), stdout=out_target, check=False)
    return int(res.returncode)


def build(
    targets: Iterable[str] | str = ("gow1",),
    jobs: int | None = None,
    verbose: bool = False,
    native: bool | None = None,
) -> int:
    """Build one or more game targets (default: ('gow1',)). Returns 0 on success."""
    target_list = [targets] if isinstance(targets, str) else list(targets)
    if not target_list:
        target_list = ["gow1"]
    out_target = _build_stdout_target()

    if _is_windows():
        return _windows_build(target_list, jobs, verbose, out_target)

    if _use_native_linux(native):
        return _native_linux_build(target_list, jobs, out_target)

    cmd = [str(BUILD_SCRIPT_PATH)]
    if jobs is not None:
        cmd.extend(["-j", str(int(jobs))])
    if verbose:
        cmd.append("--verbose")
    cmd.append("--")
    cmd.extend(target_list)
    res = subprocess.run(cmd, cwd=str(REPO_ROOT), stdout=out_target, check=False)
    return int(res.returncode)


def _crash_of(state: Mapping[str, Any]) -> Path | None:
    """The crash report the instance in ``state`` wrote (gowc_crash.json in its run folder, newer than its start)."""
    run_dir = state.get("run_dir")
    started = state.get("started")
    if not isinstance(run_dir, str) or not isinstance(started, (int, float)):
        return None
    return _crash.current_report(run_dir, started)


def running(port: int = DEFAULT_PORT) -> dict[str, Any] | None:
    """Return state dict with 'alive' and 'responding' if an instance is running on port, else None.

    An instance that crashed (it wrote gowc_crash.json) is reported with 'alive': False, 'crashed': True and
    'crash_report' (its path) until the next stop() or launch(); one that crashed but still hangs keeps
    'alive': True with 'crashed': True.
    """
    state = _read_state(port)
    if state is None:
        return None
    if state.get("crashed") and not _is_state_alive(state):
        report = _crash_of(state)
        if report is None:
            _remove_state(port)
            return None
        return {**state, "alive": False, "responding": False, **_crash.brief(report)}
    if not _is_state_alive(state):
        report = _crash_of(state)
        if report is None:
            _remove_state(port)
            return None
        # PC harness: keep the state (marked crashed) so running/status can point at the report
        crashed = {**state, "crashed": True, "crash_report": str(report)}
        _write_state(port, crashed)
        return {**crashed, "alive": False, "responding": False, **_crash.brief(report)}
    result = dict(state)
    result["alive"] = True
    result["responding"] = _ping_harness(int(port), timeout=0.5)
    if not result["responding"]:
        report = _crash_of(state)
        if report is not None:
            result.update({"crashed": True, **_crash.brief(report)})
    return result


def launch(
    game: str = "gow1",
    port: int = DEFAULT_PORT,
    env: Mapping[str, str] | None = None,
    headless: bool = False,
    visible: bool = False,
    level: str | None = None,
    paused: bool = False,
    fixed_step: bool = False,
    wait: bool = True,
    timeout: float = 180.0,
    fps: int | None = DEFAULT_FPS,
    audio: bool = False,
    size: tuple[int, int] | str | None = None,
    native: bool | None = None,
) -> dict[str, Any]:
    """Launch a built gowc-pc game with harness env enabled and return instance metadata.

    ``fps``: frames shown a second at most (default 30; 0 or None: the port's own 60 FPS pacing). Ignored when
    headless. ``audio``: play sound through the speakers (default False: GOWC_MUTE=1).
    ``size`` ("WxH" or (w, h)) sets the off-screen output (gamescope on Linux, the off-screen window on
    Windows) and the game's seeded WindowWidth/WindowHeight; None: the 1280x720 output, and off-screen the window
    goes back to 1280x720 too.
    """
    port = int(port)
    size = parse_size(size) if size is not None else None

    runner_env = dict(os.environ)
    if env:
        for k, v in env.items():
            if v is None:
                runner_env.pop(k, None)
            else:
                runner_env[str(k)] = str(v)

    with _port_lock(port):
        existing = running(port)
        if existing is not None and existing.get("alive", True):
            raise RuntimeError(
                f"An instance is already running on port {port} "
                f"(pid={existing.get('pid')}, game={existing.get('game')}). "
                f"Call stop(port={port}) first."
            )

        if _is_port_listening(port, timeout=0.2):
            raise RuntimeError(
                f"Port {port} on 127.0.0.1 is already in use by an untracked process. "
                f"Stop that process or choose a different port."
            )

        disc_raw = discover_disc(env=runner_env)
        prefix_override = runner_env.get("GOWC_HARNESS_PREFIX", "").strip() or None
        disc_host = to_host_disc_path(disc_raw, prefix=prefix_override)
        if disc_host is not None and not disc_host.exists():
            raise RuntimeError(f"Configured game copy path does not exist: {disc_host}")

        use_native = _use_native_linux(native, runner_env)
        window_size = window_size_for(size, visible)
        prep_kwargs: dict[str, Any] = {"port": port, "size": window_size}
        if use_native:
            prep_kwargs["native"] = True
        run_dir, run_exe = _prepare_run_dir(game, disc_raw, **prep_kwargs)

        game_env = compose_game_env(
            port=port,
            headless=headless,
            level=level,
            paused=paused,
            fixed_step=fixed_step,
            fps=fps,
            audio=audio,
            extra_env=env,
        )

        extra_meta: dict[str, Any] = {}
        if _is_windows():
            cmd, launch_env, extra_meta = _build_windows_launch_cmd(
                run_exe=run_exe, headless=headless, visible=visible, game_env=game_env
            )
        elif use_native:
            cmd, launch_env, extra_meta = _build_native_linux_launch_cmd(
                run_exe=run_exe,
                headless=headless,
                visible=visible,
                game_env=game_env,
                size=size,
            )
        else:
            cmd, launch_env, extra_meta = _build_linux_launch_cmd(
                run_exe=run_exe,
                run_dir=run_dir,
                disc_host=disc_host,
                headless=headless,
                visible=visible,
                game_env=game_env,
                runner_env=runner_env,
                size=size,
            )

        LOGS_DIR.mkdir(parents=True, exist_ok=True)
        log_path = _log_path(game, port)
        log_fp = open(log_path, "wb")
        try:
            popen_kwargs: dict[str, Any] = {
                "cwd": str(run_dir),
                "env": launch_env,
                "stdin": subprocess.DEVNULL,
                "stdout": log_fp,
                "stderr": subprocess.STDOUT,
                "close_fds": True,
            }
            if _is_windows():
                popen_kwargs["creationflags"] = windows_creationflags()
            else:
                popen_kwargs["start_new_session"] = True

            proc = subprocess.Popen(cmd, **popen_kwargs)
        finally:
            log_fp.close()

        _SPAWNED_PROCS[proc.pid] = proc
        proc_starttime = _get_proc_starttime(proc.pid)

        state: dict[str, Any] = {
            "pid": proc.pid,
            "port": port,
            "game": game,
            "run_dir": str(run_dir),
            "log": str(log_path),
            "started": time.time(),
            "display": extra_meta.get("display", "visible"),
        }
        if proc_starttime is not None:
            state["proc_starttime"] = proc_starttime
        if not _is_windows():
            state["pgid"] = proc.pid
        if "prefix" in extra_meta:
            state["prefix"] = extra_meta["prefix"]
        if extra_meta.get("prefix_from_env"):
            state["prefix_from_env"] = True
        if "proton" in extra_meta:
            state["proton"] = extra_meta["proton"]
        if extra_meta.get("native"):
            state["native"] = True
        if "warning" in extra_meta:
            state["warning"] = extra_meta["warning"]

        _write_state(port, state)

    if wait:
        _wait_for_harness(
            proc,
            game=game,
            port=port,
            log_path=log_path,
            run_dir=run_dir,
            timeout=timeout,
        )

    result: dict[str, Any] = {
        "pid": proc.pid,
        "port": port,
        "run_dir": str(run_dir),
        "log": str(log_path),
        "game": game,
        "display": state["display"],
    }
    if size is not None:
        result["size"] = f"{size[0]}x{size[1]}"
    if state.get("native"):
        result["native"] = True
    if "warning" in state:
        result["warning"] = state["warning"]
    return result


def _wait_pid_exit(pid: int, timeout: float, *, expected_starttime: int | None = None) -> bool:
    def _exited() -> bool:
        if not _is_pid_alive(pid):
            return True
        if expected_starttime is not None:
            cur_st = _get_proc_starttime(pid)
            if cur_st is None or cur_st != expected_starttime:
                return True
        return False

    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if _exited():
            return True
        time.sleep(0.1)
    return _exited()


def _signal_verified_process(pid: int, pgid: Any, expected_starttime: int, sig: int) -> None:
    """Signal pid (and its process group if verified to match) only when process identity still matches."""
    info = _read_proc_stat(pid)
    if info is None or info[0] == "Z" or info[3] != expected_starttime:
        return
    actual_pgrp = info[2]
    ancestors = _ancestor_pids()
    if pid in ancestors:
        return
    ancestor_pgids = {os.getpgrp()}
    for anc in ancestors:
        anc_info = _read_proc_stat(anc)
        if anc_info is not None:
            ancestor_pgids.add(anc_info[2])

    target_pgid = pgid if isinstance(pgid, int) and not isinstance(pgid, bool) and pgid > 1 else None
    if target_pgid is not None and target_pgid == actual_pgrp and target_pgid not in ancestor_pgids:
        try:
            os.killpg(target_pgid, sig)
            return
        except ProcessLookupError:
            return
        except PermissionError:
            pass
    try:
        os.kill(pid, sig)
    except OSError:
        pass


def _stop_unlocked(port: int, *, force: bool) -> bool:
    state = _read_state(port)
    if state is None:
        return False

    if not _is_state_alive(state):
        _remove_state(port)
        return False

    pid = state["pid"]
    expected_st = state["proc_starttime"]
    pgid = state.get("pgid")
    prefix = state.get("prefix")
    proton = state.get("proton")
    prefix_from_env = bool(state.get("prefix_from_env"))

    # 1. Try graceful TCP quit first (unless force=True).
    if not force and _send_tcp_quit(port, timeout=1.0):
        if _wait_pid_exit(pid, 5.0, expected_starttime=expected_st):
            _stop_wine_prefix(
                prefix,
                proton,
                force=False,
                exclude_port=port,
                allow_from_env_flag=prefix_from_env,
            )
            _SPAWNED_PROCS.pop(pid, None)
            _remove_state(port)
            return True

    # 2. Terminate process group and harness-only Wine prefix processes.
    if _is_windows():
        # TerminateProcess through a handle verified against the recorded creation time: only this process ends.
        _win_terminate_verified(pid, expected_st, timeout=5.0)
        _wait_pid_exit(pid, 2.0, expected_starttime=expected_st)
    else:
        sig = signal.SIGKILL if force else signal.SIGTERM
        _signal_verified_process(pid, pgid, expected_st, sig)
        _stop_wine_prefix(
            prefix,
            proton,
            force=force,
            exclude_port=port,
            allow_from_env_flag=prefix_from_env,
        )

        if not _wait_pid_exit(pid, 5.0 if not force else 2.0, expected_starttime=expected_st):
            # Escalate to SIGKILL (re-verifying identity first).
            _signal_verified_process(pid, pgid, expected_st, signal.SIGKILL)
            _stop_wine_prefix(
                prefix,
                proton,
                force=True,
                exclude_port=port,
                allow_from_env_flag=prefix_from_env,
            )
            _wait_pid_exit(pid, 2.0, expected_starttime=expected_st)

    _SPAWNED_PROCS.pop(pid, None)
    _remove_state(port)
    return True


def stop(port: int = DEFAULT_PORT, force: bool = False) -> bool:
    """Stop the running game instance recorded for port. Returns True if stopped."""
    port = int(port)
    with _port_lock(port):
        return _stop_unlocked(port, force=force)


def _parse_env_pairs(pairs: list[str] | None) -> dict[str, str]:
    out: dict[str, str] = {}
    for item in pairs or []:
        if "=" not in item:
            raise argparse.ArgumentTypeError(f"Expected KEY=VALUE, got: {item!r}")
        k, v = item.split("=", 1)
        out[k] = v
    return out


def _cli_main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="gowc-pc agent harness runner")
    sub = parser.add_subparsers(dest="command", required=True)

    p_build = sub.add_parser("build", help="Build game target(s)")
    p_build.add_argument("targets", nargs="*", default=["gow1"], help="CMake targets (default: gow1)")
    p_build.add_argument("-j", "--jobs", type=int, default=None, help="Parallel build jobs")
    p_build.add_argument("-v", "--verbose", action="store_true", help="Verbose build output")
    p_build.add_argument("--native", action="store_true", help="Build native Linux ELF binaries via tools/linux/build_linux.py")

    p_launch = sub.add_parser("launch", help="Launch a game instance")
    p_launch.add_argument("--game", default="gow1", help="Game exe stem (default: gow1)")
    p_launch.add_argument("--port", type=int, default=DEFAULT_PORT, help=f"Harness TCP port (default: {DEFAULT_PORT})")
    p_launch.add_argument("--headless", action="store_true", help="Run with GOWC_HEADLESS=1 (no renderer)")
    p_launch.add_argument("--visible", action="store_true", help="Open a visible window on desktop")
    p_launch.add_argument("--native", action="store_true", help="Launch native Linux ELF binary directly (no Proton/Wine)")
    p_launch.add_argument("--level", default=None, help="Set GOWC_START_LEVEL")
    p_launch.add_argument("--paused", action="store_true", help="Set GOWC_HARNESS_PAUSED=1")
    p_launch.add_argument("--fixed-step", action="store_true", help="Set GOWC_FIXED_STEP=1")
    p_launch.add_argument(
        "--fps", type=int, default=DEFAULT_FPS, help=f"Frame rate limit (default {DEFAULT_FPS}; 0: the game's 60)"
    )
    p_launch.add_argument("--audio", action="store_true", help="Play sound (default: muted, GOWC_MUTE=1)")
    p_launch.add_argument("--size", default=None, metavar="WxH", help="Off-screen output and window size (default 1280x720)")
    p_launch.add_argument("--no-wait", action="store_true", help="Do not wait for harness TCP ping")
    p_launch.add_argument("--timeout", type=float, default=180.0, help="Wait timeout in seconds")
    p_launch.add_argument("--env", action="append", default=[], metavar="KEY=VAL", help="Extra environment variable")

    p_stop = sub.add_parser("stop", help="Stop a running game instance")
    p_stop.add_argument("--port", type=int, default=DEFAULT_PORT, help=f"Harness TCP port (default: {DEFAULT_PORT})")
    p_stop.add_argument("--force", action="store_true", help="Force kill immediately without TCP quit")

    p_run = sub.add_parser("running", help="Check whether an instance is running")
    p_run.add_argument("--port", type=int, default=DEFAULT_PORT, help=f"Harness TCP port (default: {DEFAULT_PORT})")

    args = parser.parse_args(argv)

    if args.command == "build":
        build_kwargs: dict[str, Any] = {"targets": tuple(args.targets), "jobs": args.jobs, "verbose": args.verbose}
        if args.native:
            build_kwargs["native"] = True
        rc = build(**build_kwargs)
        print(json.dumps({"rc": rc, "ok": rc == 0, "targets": args.targets}))
        return rc

    if args.command == "launch":
        extra_env = _parse_env_pairs(args.env)
        launch_kwargs: dict[str, Any] = {
            "game": args.game,
            "port": args.port,
            "env": extra_env or None,
            "headless": args.headless,
            "visible": args.visible,
            "level": args.level,
            "paused": args.paused,
            "fixed_step": args.fixed_step,
            "wait": not args.no_wait,
            "timeout": args.timeout,
            "fps": args.fps,
            "audio": args.audio,
            "size": args.size,
        }
        if args.native:
            launch_kwargs["native"] = True
        info = launch(**launch_kwargs)
        print(json.dumps(info))
        return 0

    if args.command == "stop":
        stopped = stop(port=args.port, force=args.force)
        print(json.dumps({"stopped": stopped, "port": args.port}))
        return 0

    if args.command == "running":
        info = running(port=args.port)
        print(json.dumps(info))
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(_cli_main())
