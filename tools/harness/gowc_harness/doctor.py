"""Cross-platform host setup check (``gowc-harness doctor`` / MCP ``gowc_doctor``).

Inspects everything a contributor needs before building, launching, and testing
God of War Collection PC on Windows or Linux, reporting each check as ``ok``,
``warning``, or ``missing`` with a concrete one-line fix.

Read-only with respect to the player's install, saves, PS3 game copy, and
container images (``--live`` launches and stops ``gow1`` headless inside the
repo's own ``build/harness/`` directory on a spare port).

Python 3.9+, standard library only.
"""
from __future__ import annotations

import argparse
import contextlib
import ctypes
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys
import time
from typing import Any, Callable, Mapping, Sequence

from . import DEFAULT_PORT
from . import runner as _default_runner

_WINDOWS_PLATFORMS = ("win32", "cygwin", "msys")
_EXPECTED_TITLE_ID = "BCUS98229"
_EXPECTED_EXES = ("gow1.exe", "gow2.exe", "gamesel.exe")
_SOURCE_DIRS = ("src", "include", "res")
_SOURCE_EXTS = frozenset({
    ".c",
    ".cc",
    ".cpp",
    ".cxx",
    ".h",
    ".hh",
    ".hpp",
    ".hxx",
    ".inl",
    ".inc",
    ".rc",
    ".cmake",
})
_SKIP_DIRS = frozenset({".git", "build", "__pycache__"})

_MIN_PYTHON = (3, 9)
_MIN_CMAKE = (3, 24)
_MIN_DISK_MISSING_GB = 2.0
_MIN_DISK_WARN_GB = 5.0

_DEFAULT_IMAGE_NAME = "gowc-harness-builder"
_BASE_IMAGE_NAME = "localhost/gowc-cpp-builder"

_WINDOWS_TOOL_PACKAGES = {
    "clang++": "mingw-w64-clang-x86_64-clang",
    "cmake": "mingw-w64-clang-x86_64-cmake",
    "ninja": "mingw-w64-clang-x86_64-ninja",
    "zlib": "mingw-w64-clang-x86_64-zlib",
}


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------


def _normalize_platform(platform_str: str) -> str:
    low = platform_str.lower()
    if low in _WINDOWS_PLATFORMS:
        return "windows"
    if low.startswith("linux"):
        return "linux"
    return low


def _default_run_cmd(cmd: Sequence[str], timeout: float = 5.0) -> tuple[int, str, str]:
    try:
        proc = subprocess.run(
            list(cmd),
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=timeout,
            check=False,
        )
        return int(proc.returncode), proc.stdout or "", proc.stderr or ""
    except FileNotFoundError as exc:
        return 127, "", str(exc)
    except subprocess.TimeoutExpired:
        return 124, "", f"timed out after {timeout:.0f}s"
    except OSError as exc:
        return 1, "", str(exc)


def _check(
    check_id: str,
    name: str,
    status: str,
    detail: str,
    *,
    fix: str | None = None,
    platform: str = "common",
    info: dict[str, Any] | None = None,
) -> dict[str, Any]:
    if status not in ("ok", "warning", "missing"):
        raise ValueError(f"invalid status: {status!r}")
    entry: dict[str, Any] = {
        "id": check_id,
        "name": name,
        "status": status,
        "detail": detail,
        "fix": None if status == "ok" else fix,
        "platform": platform,
    }
    if info:
        entry["info"] = info
    return entry


def _resolve_default_port(env: Mapping[str, str]) -> int:
    raw = env.get("GOWC_HARNESS_PORT", "").strip()
    if raw:
        try:
            port = int(raw)
            if 1 <= port <= 65535:
                return port
        except ValueError:
            pass
    return DEFAULT_PORT


def _pick_spare_port(exclude: int = DEFAULT_PORT) -> int:
    for _ in range(16):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
            sock.bind(("127.0.0.1", 0))
            port = int(sock.getsockname()[1])
        if port != exclude:
            return port
    return port


def _xdg_data_home(env: Mapping[str, str], home: Path) -> Path:
    xdg = env.get("XDG_DATA_HOME", "").strip()
    if xdg:
        return Path(xdg).expanduser()
    return home / ".local" / "share"


def _launcher_gowc_ini_path(
    env: Mapping[str, str],
    *,
    is_windows: bool,
    home: Path,
) -> Path:
    if is_windows:
        for var in ("LOCALAPPDATA", "APPDATA"):
            base = env.get(var, "").strip()
            if base:
                cand = Path(base) / "gowc-pc" / "game" / "gowc.ini"
                if cand.is_file():
                    return cand
        for var in ("LOCALAPPDATA", "APPDATA"):
            base = env.get(var, "").strip()
            if base:
                return Path(base) / "gowc-pc" / "game" / "gowc.ini"
        return home / "AppData" / "Local" / "gowc-pc" / "game" / "gowc.ini"
    return _xdg_data_home(env, home) / "gowc-pc" / "game" / "gowc.ini"


def _first_version(text: str) -> str | None:
    m = re.search(r"\b(\d+\.\d+(?:\.\d+)?)\b", text)
    return m.group(1) if m else None


def _parse_version_tuple(ver: str) -> tuple[int, ...]:
    return tuple(int(p) for p in re.findall(r"\d+", ver))


# ---------------------------------------------------------------------------
# Read-only PS3 game copy inspection (mirrors src/platform/game_copy.cpp)
# ---------------------------------------------------------------------------


def _parse_param_sfo(data: bytes) -> tuple[str, str]:
    """Parse TITLE_ID and TITLE from a PS3 PARAM.SFO blob."""
    if len(data) < 20 or data[:4] != b"\x00PSF":
        return "", ""
    keys_off, data_off, count = struct.unpack_from("<III", data, 8)
    title_id = ""
    title = ""
    for i in range(count):
        entry_off = 20 + i * 16
        if entry_off + 16 > len(data):
            break
        key_rel = struct.unpack_from("<H", data, entry_off)[0]
        val_len = struct.unpack_from("<I", data, entry_off + 4)[0]
        val_rel = struct.unpack_from("<I", data, entry_off + 12)[0]
        ko = keys_off + key_rel
        do = data_off + val_rel
        if ko >= len(data) or do > len(data) or val_len > len(data) - do:
            continue
        kz = data.find(b"\x00", ko)
        key = data[ko : len(data) if kz == -1 else kz].decode("utf-8", errors="replace")
        raw_val = data[do : do + val_len]
        vz = raw_val.find(b"\x00")
        if vz != -1:
            raw_val = raw_val[:vz]
        val = raw_val.decode("utf-8", errors="replace").replace("\r", " ").replace("\n", " ").strip()
        if key == "TITLE_ID":
            title_id = val
        elif key == "TITLE":
            title = val
    return title_id, title


def _gtf_header_decrypted(header: bytes) -> bool:
    """Check the decrypted 1280x720 A8R8G8B8 GTF header (game_copy.cpp:gtf_ok)."""
    if len(header) < 0x2C:
        return False
    width = struct.unpack_from(">H", header, 0x20)[0]
    height = struct.unpack_from(">H", header, 0x22)[0]
    pitch = struct.unpack_from(">I", header, 0x28)[0]
    return header[0x18] == 0xA5 and width == 1280 and height == 720 and pitch == 5120


def _ci_child(parent: Path, name: str) -> Path | None:
    """Look up ``name`` inside ``parent`` (exact first, then case-insensitive)."""
    exact = parent / name
    if exact.exists():
        return exact
    low = name.lower()
    try:
        for entry in parent.iterdir():
            if entry.name.lower() == low:
                return entry
    except OSError:
        return None
    return None


def _ci_resolve(base: Path, rel: str) -> Path | None:
    cur = base
    for part in rel.split("/"):
        if not part:
            continue
        nxt = _ci_child(cur, part)
        if nxt is None:
            return None
        cur = nxt
    return cur


class _IsoReader:
    """Minimal read-only ISO 9660 / Joliet inspector (mirrors src/sdk/iso_image.cpp)."""

    _SECTOR = 2048

    def __init__(self, path: Path) -> None:
        self._path = path
        self._fp = open(path, "rb")
        self._block = 2048
        self._joliet = False
        self._root_extent = (0, 0)
        self._dir_cache: dict[tuple[int, int], dict[str, tuple[bool, int, int]]] = {}
        try:
            self._parse_volume_descriptors()
        except Exception:
            self.close()
            raise

    def close(self) -> None:
        try:
            self._fp.close()
        except OSError:
            pass

    def __enter__(self) -> "_IsoReader":
        return self

    def __exit__(self, *_exc: Any) -> None:
        self.close()

    def _read_at(self, offset: int, size: int) -> bytes:
        self._fp.seek(offset)
        return self._fp.read(size)

    def _parse_volume_descriptors(self) -> None:
        pvd_root: bytes | None = None
        jol_root: bytes | None = None
        for sector in range(16, 80):
            vd = self._read_at(sector * self._SECTOR, self._SECTOR)
            if len(vd) < self._SECTOR or vd[1:6] != b"CD001" or vd[0] == 255:
                break
            if vd[0] == 1 and pvd_root is None:
                pvd_root = vd[156:190]
                blk = struct.unpack_from("<H", vd, 128)[0]
                if 512 <= blk <= self._SECTOR:
                    self._block = blk
            elif (
                vd[0] == 2
                and jol_root is None
                and vd[88] == 0x25
                and vd[89] == 0x2F
                and vd[90] in (0x40, 0x43, 0x45)
            ):
                jol_root = vd[156:190]
        rr = jol_root if jol_root is not None else pvd_root
        if rr is None:
            raise ValueError("not a valid ISO 9660 disc image (no volume descriptor)")
        self._joliet = jol_root is not None
        lba = struct.unpack_from("<I", rr, 2)[0]
        size = struct.unpack_from("<I", rr, 10)[0]
        self._root_extent = (lba * self._block, size)

    def _list_dir(self, extent: tuple[int, int]) -> dict[str, tuple[bool, int, int]]:
        cached = self._dir_cache.get(extent)
        if cached is not None:
            return cached
        offset, size = extent
        if size > (64 << 20):
            raise ValueError("damaged ISO directory (excessive size)")
        buf = self._read_at(offset, size)
        entries: dict[str, tuple[bool, int, int]] = {}
        pos = 0
        while pos < len(buf):
            rec_len = buf[pos]
            if rec_len == 0:
                pos = (pos // self._SECTOR + 1) * self._SECTOR
                continue
            if rec_len < 34 or pos + rec_len > len(buf):
                break
            name_len = buf[pos + 32]
            if 33 + name_len > rec_len:
                break
            raw_name = buf[pos + 33 : pos + 33 + name_len]
            if raw_name not in (b"\x00", b"\x01"):
                if self._joliet:
                    name = raw_name.decode("utf-16-be", errors="replace")
                else:
                    name = raw_name.decode("latin-1", errors="replace")
                semi = name.find(";")
                if semi != -1:
                    name = name[:semi]
                if name.endswith("."):
                    name = name[:-1]
                is_dir = bool(buf[pos + 25] & 0x02)
                e_lba = struct.unpack_from("<I", buf, pos + 2)[0]
                e_size = struct.unpack_from("<I", buf, pos + 10)[0]
                key = name.lower()
                if key not in entries:
                    entries[key] = (is_dir, e_lba * self._block, e_size)
            pos += rec_len
        self._dir_cache[extent] = entries
        return entries

    def find(self, rel: str) -> tuple[bool, int, int] | None:
        cur_extent = self._root_extent
        parts = [p for p in rel.split("/") if p]
        if not parts:
            return (True, cur_extent[0], cur_extent[1])
        for idx, part in enumerate(parts):
            listing = self._list_dir(cur_extent)
            entry = listing.get(part.lower())
            if entry is None:
                return None
            is_dir, off, size = entry
            if idx + 1 < len(parts):
                if not is_dir:
                    return None
                cur_extent = (off, size)
            else:
                return entry
        return None

    def is_dir(self, rel: str) -> bool:
        entry = self.find(rel)
        return entry is not None and entry[0]

    def has_file(self, rel: str) -> bool:
        entry = self.find(rel)
        return entry is not None and not entry[0]

    def read_file(self, rel: str, max_bytes: int) -> bytes | None:
        entry = self.find(rel)
        if entry is None or entry[0]:
            return None
        _, off, size = entry
        return self._read_at(off, min(size, max_bytes))


def _inspect_disc_copy(host_path: Path) -> dict[str, Any]:
    """Validate a PS3 God of War Collection folder or .iso (strictly read-only)."""
    if host_path.is_file() and host_path.suffix.lower() == ".iso":
        try:
            with _IsoReader(host_path) as iso:
                missing: list[str] = []
                if not iso.is_dir("PS3_GAME"):
                    return {
                        "valid": False,
                        "kind": "iso",
                        "problem": "ISO has no PS3_GAME folder",
                        "missing": ["PS3_GAME"],
                    }
                sfo_bytes = iso.read_file("PS3_GAME/PARAM.SFO", 1 << 16)
                title_id, title = _parse_param_sfo(sfo_bytes) if sfo_bytes else ("", "")
                if sfo_bytes is None:
                    missing.append("PS3_GAME/PARAM.SFO")
                if not iso.is_dir("PS3_GAME/USRDIR"):
                    missing.append("PS3_GAME/USRDIR")
                gtf = iso.read_file("PS3_GAME/USRDIR/data/gow_i1080.gtf", 0x30)
                if gtf is not None and not _gtf_header_decrypted(gtf):
                    return {
                        "valid": False,
                        "kind": "iso",
                        "encrypted": True,
                        "title_id": title_id,
                        "title": title,
                        "problem": "ISO game files are encrypted (gow_i1080.gtf failed decryption check)",
                    }
                for rel_dir in ("PS3_GAME/USRDIR/GOW1", "PS3_GAME/USRDIR/GOW2"):
                    if not iso.is_dir(rel_dir):
                        missing.append(rel_dir)
                for rel_arc in (
                    "PS3_GAME/USRDIR/GOW1/exec/gow1.psarc",
                    "PS3_GAME/USRDIR/GOW2/exec/gow2.psarc",
                ):
                    if not iso.has_file(rel_arc):
                        missing.append(rel_arc)
                if missing:
                    return {
                        "valid": False,
                        "kind": "iso",
                        "title_id": title_id,
                        "title": title,
                        "missing": missing,
                        "problem": f"missing required disc files: {', '.join(missing)}",
                    }
                return {
                    "valid": True,
                    "kind": "iso",
                    "title_id": title_id,
                    "title": title,
                }
        except (OSError, ValueError) as exc:
            return {"valid": False, "kind": "iso", "problem": str(exc)}

    if not host_path.is_dir():
        return {
            "valid": False,
            "kind": "unknown",
            "problem": "path is neither a directory nor an .iso file",
        }

    # Resolve PS3_GAME folder like src/platform/game_copy.cpp:copy_root()
    ps3_game = _ci_child(host_path, "PS3_GAME")
    if ps3_game is not None and ps3_game.is_dir():
        root_dir = ps3_game
    elif host_path.name.lower() == "ps3_game":
        root_dir = host_path
    else:
        usrdir_flat = _ci_child(host_path, "USRDIR")
        sfo_flat = _ci_child(host_path, "PARAM.SFO")
        if (
            usrdir_flat is not None
            and usrdir_flat.is_dir()
            and sfo_flat is not None
            and sfo_flat.is_file()
        ):
            root_dir = host_path
        else:
            return {
                "valid": False,
                "kind": "folder",
                "missing": ["PS3_GAME"],
                "problem": "no PS3_GAME folder found",
            }

    missing = []
    sfo_path = _ci_resolve(root_dir, "PARAM.SFO")
    title_id = ""
    title = ""
    if sfo_path is not None and sfo_path.is_file():
        try:
            with open(sfo_path, "rb") as fp:
                title_id, title = _parse_param_sfo(fp.read(1 << 16))
        except OSError:
            missing.append("PS3_GAME/PARAM.SFO")
    else:
        missing.append("PS3_GAME/PARAM.SFO")

    usrdir = _ci_resolve(root_dir, "USRDIR")
    if usrdir is None or not usrdir.is_dir():
        missing.append("PS3_GAME/USRDIR")

    gtf_path = _ci_resolve(root_dir, "USRDIR/data/gow_i1080.gtf")
    if gtf_path is not None and gtf_path.is_file():
        try:
            with open(gtf_path, "rb") as fp:
                gtf_head = fp.read(0x30)
            if not _gtf_header_decrypted(gtf_head):
                return {
                    "valid": False,
                    "kind": "folder",
                    "encrypted": True,
                    "title_id": title_id,
                    "title": title,
                    "problem": "game files appear encrypted (gow_i1080.gtf failed decryption check)",
                }
        except OSError:
            pass

    for rel_dir in ("USRDIR/GOW1", "USRDIR/GOW2"):
        p = _ci_resolve(root_dir, rel_dir)
        if p is None or not p.is_dir():
            missing.append(f"PS3_GAME/{rel_dir}")

    split_archives: list[str] = []
    for rel_arc in ("USRDIR/GOW1/exec/gow1.psarc", "USRDIR/GOW2/exec/gow2.psarc"):
        p = _ci_resolve(root_dir, rel_arc)
        if p is not None and p.is_file():
            continue
        p_split = _ci_resolve(root_dir, rel_arc + ".66600")
        if p_split is not None and p_split.is_file():
            split_archives.append(rel_arc)
            continue
        missing.append(f"PS3_GAME/{rel_arc}")

    if missing:
        return {
            "valid": False,
            "kind": "folder",
            "title_id": title_id,
            "title": title,
            "missing": missing,
            "problem": f"missing required disc files: {', '.join(missing)}",
        }

    result: dict[str, Any] = {
        "valid": True,
        "kind": "folder",
        "title_id": title_id,
        "title": title,
    }
    if split_archives:
        result["split_fat32"] = True
    return result


# ---------------------------------------------------------------------------
# Windows toolchain detection. find_windows_toolchain() below explains what is
# missing in detail (shell, packages, CMake version, static zlib); on a real
# Windows host _windows_checks() then takes the tools the build itself will use
# from runner.find_windows_toolchain(), so the doctor and `build` never disagree.
# ---------------------------------------------------------------------------


def _find_tool_in_dir(bin_dir: Path | None, tool: str) -> Path | None:
    if bin_dir is None or not bin_dir.is_dir():
        return None
    for name in (f"{tool}.exe", tool):
        cand = bin_dir / name
        if cand.is_file():
            return cand
    return None


def find_windows_toolchain(
    *,
    env: Mapping[str, str] | None = None,
    which: Callable[[str], str | None] = shutil.which,
    candidate_roots: Sequence[Path] | None = None,
) -> dict[str, Any]:
    """Detect MSYS2 CLANG64, clang++, cmake, ninja, and mingw zlib on Windows.

    Kept behind this single helper so it can be swapped over to
    ``runner.find_windows_toolchain()`` once Windows runner support lands.
    """
    env_map = os.environ if env is None else env
    msystem = env_map.get("MSYSTEM", "").strip()
    in_clang64_shell = msystem.upper() == "CLANG64"

    roots: list[Path] = []
    seen_roots: set[str] = set()

    def _add_root(p: Path | str | None) -> None:
        if not p:
            return
        s = str(p).strip()
        if not s:
            return
        key = s.lower().rstrip("\\/")
        if key not in seen_roots:
            seen_roots.add(key)
            roots.append(Path(s))

    for var in ("GOWC_HARNESS_MSYS2", "MSYS2_ROOT"):
        _add_root(env_map.get(var))

    if candidate_roots is not None:
        for r in candidate_roots:
            _add_root(r)
    else:
        mingw_prefix = env_map.get("MINGW_PREFIX", "").strip()
        if mingw_prefix:
            mp = Path(mingw_prefix)
            if mp.is_dir():
                _add_root(mp.parent)
        sys_drive = env_map.get("SYSTEMDRIVE", "C:").strip() or "C:"
        if not sys_drive.endswith(":"):
            sys_drive += ":"
        _add_root(f"{sys_drive}\\msys64")
        _add_root("C:\\msys64")
        _add_root("C:\\msys2")
        for var in ("LOCALAPPDATA", "USERPROFILE"):
            base = env_map.get(var, "").strip()
            if base:
                _add_root(Path(base) / "msys64")

    # Also infer MSYS2 root from clang++ or pacman on PATH.
    for probe_bin in ("clang++", "pacman"):
        found = which(probe_bin)
        if found:
            fp = Path(found)
            parent = fp.parent
            grand = parent.parent
            if parent.name.lower() == "bin":
                if grand.name.lower() in ("clang64", "usr"):
                    _add_root(grand.parent)

    msys2_root: Path | None = None
    clang64_dir: Path | None = None

    for root in roots:
        if not root.is_dir():
            continue
        has_msys_marker = (
            (root / "usr" / "bin" / "pacman.exe").is_file()
            or (root / "usr" / "bin" / "pacman").is_file()
            or (root / "msys2_shell.cmd").is_file()
            or (root / "clang64").is_dir()
        )
        if not has_msys_marker:
            continue
        msys2_root = root
        c64 = root / "clang64"
        if c64.is_dir():
            clang64_dir = c64
            break

    # Direct MINGW_PREFIX=/clang64 fallback when running inside MSYS2 Python.
    if clang64_dir is None:
        mingw_prefix = env_map.get("MINGW_PREFIX", "").strip()
        if mingw_prefix and mingw_prefix.rstrip("/\\").lower().endswith("clang64"):
            mp = Path(mingw_prefix)
            if mp.is_dir():
                clang64_dir = mp
                if msys2_root is None:
                    msys2_root = mp.parent

    clang64_bin: Path | None = None
    if clang64_dir is not None and (clang64_dir / "bin").is_dir():
        clang64_bin = clang64_dir / "bin"

    tools: dict[str, str | None] = {}
    tool_sources: dict[str, str] = {}
    for tool in ("clang++", "cmake", "ninja"):
        in_c64 = _find_tool_in_dir(clang64_bin, tool)
        if in_c64 is not None:
            tools[tool] = str(in_c64)
            tool_sources[tool] = "clang64"
        else:
            on_path = which(tool)
            tools[tool] = on_path
            if on_path:
                tool_sources[tool] = "path"

    zlib_header: Path | None = None
    zlib_lib: Path | None = None
    zlib_static = False
    if clang64_dir is not None:
        hdr = clang64_dir / "include" / "zlib.h"
        if hdr.is_file():
            zlib_header = hdr
        static_lib = clang64_dir / "lib" / "libz.a"
        import_lib = clang64_dir / "lib" / "libz.dll.a"
        if static_lib.is_file():
            zlib_lib = static_lib
            zlib_static = True
        elif import_lib.is_file():
            zlib_lib = import_lib

    return {
        "msys2_root": str(msys2_root) if msys2_root is not None else None,
        "clang64_dir": str(clang64_dir) if clang64_dir is not None else None,
        "clang64_bin": str(clang64_bin) if clang64_bin is not None else None,
        "msystem": msystem or None,
        "in_clang64_shell": in_clang64_shell,
        "tools": tools,
        "tool_sources": tool_sources,
        "zlib": {
            "found": bool(zlib_header is not None and zlib_lib is not None),
            "static": zlib_static,
            "header": str(zlib_header) if zlib_header is not None else None,
            "lib": str(zlib_lib) if zlib_lib is not None else None,
        },
    }


def _probe_d3d12_windows() -> dict[str, Any] | None:
    """Cheaply probe D3D12 hardware support via D3D12CreateDevice(..., ppDevice=NULL)."""
    if sys.platform != "win32" or not hasattr(ctypes, "WinDLL"):
        return None

    class _GUID(ctypes.Structure):
        _fields_ = [
            ("Data1", ctypes.c_uint32),
            ("Data2", ctypes.c_uint16),
            ("Data3", ctypes.c_uint16),
            ("Data4", ctypes.c_ubyte * 8),
        ]

    # IID_ID3D12Device = {189819f1-1db6-4b57-be54-1821339b85f7}
    iid_d3d12_device = _GUID(
        0x189819F1,
        0x1DB6,
        0x4B57,
        (ctypes.c_ubyte * 8)(0xBE, 0x54, 0x18, 0x21, 0x33, 0x9B, 0x85, 0xF7),
    )

    try:
        d3d12 = ctypes.WinDLL("d3d12")
    except OSError as exc:
        return {"available": False, "dll": False, "error": str(exc)}

    try:
        create_fn = d3d12.D3D12CreateDevice
        create_fn.argtypes = [
            ctypes.c_void_p,
            ctypes.c_uint32,
            ctypes.POINTER(_GUID),
            ctypes.c_void_p,
        ]
        create_fn.restype = ctypes.c_long
    except AttributeError as exc:
        return {"available": False, "dll": True, "error": str(exc)}

    last_hr = 0
    for fl_name, fl_val in (("12_0", 0xC000), ("11_0", 0xB000)):
        hr = int(create_fn(None, fl_val, ctypes.byref(iid_d3d12_device), None))
        last_hr = hr
        # With ppDevice=NULL, D3D12CreateDevice returns S_FALSE (1) when supported.
        if hr >= 0:
            return {"available": True, "dll": True, "feature_level": fl_name, "hresult": hr}

    return {"available": False, "dll": True, "hresult": last_hr}


# ---------------------------------------------------------------------------
# Individual checks
# ---------------------------------------------------------------------------


def _check_python(python_version: tuple[int, int, int]) -> dict[str, Any]:
    ver_str = ".".join(str(x) for x in python_version[:3])
    if python_version[:2] >= _MIN_PYTHON:
        return _check(
            "python",
            "Python version",
            "ok",
            f"Python {ver_str} (3.9+ required)",
            info={"version": ver_str},
        )
    return _check(
        "python",
        "Python version",
        "missing",
        f"Python {ver_str} is too old (3.9+ required)",
        fix="Install Python 3.9 or newer (https://www.python.org/downloads/).",
        info={"version": ver_str},
    )


def _check_repo_layout(repo_root: Path) -> dict[str, Any]:
    expected = (
        ("CMakeLists.txt", "file"),
        ("src/engine", "dir"),
        ("src/platform", "dir"),
        ("src/gow1", "dir"),
        ("src/gow2", "dir"),
        ("tools/harness/gowc-harness", "file"),
    )
    missing: list[str] = []
    for rel, kind in expected:
        p = repo_root / rel
        if kind == "file" and not p.is_file():
            missing.append(rel)
        elif kind == "dir" and not p.is_dir():
            missing.append(rel)
    if not missing:
        return _check(
            "repo_layout",
            "Repository layout",
            "ok",
            f"found at {repo_root}",
            info={"repo_root": str(repo_root)},
        )
    return _check(
        "repo_layout",
        "Repository layout",
        "missing",
        f"missing expected paths under {repo_root}: {', '.join(missing)}",
        fix="Run gowc-harness doctor from a complete God of War Collection PC git checkout.",
        info={"repo_root": str(repo_root), "missing": missing},
    )


def _discover_disc_with_source(
    *,
    repo_root: Path,
    env: Mapping[str, str],
    is_windows: bool,
    home: Path,
    runner_mod: Any,
) -> tuple[str | None, str | None, str | None]:
    """Return (raw_disc, source_label, error_message) using runner.discover_disc."""
    local_cfg = repo_root / "tools" / "harness" / "harness.local.json"
    launcher_ini = _launcher_gowc_ini_path(env, is_windows=is_windows, home=home)

    source: str | None = None
    if env.get("GOWC_HARNESS_DISC", "").strip():
        source = "GOWC_HARNESS_DISC"
    elif local_cfg.is_file():
        try:
            data = json.loads(local_cfg.read_text(encoding="utf-8"))
            if isinstance(data, dict) and isinstance(data.get("disc"), str) and data["disc"].strip():
                source = "tools/harness/harness.local.json"
        except (OSError, json.JSONDecodeError):
            source = "tools/harness/harness.local.json"
    if source is None:
        source = str(launcher_ini)

    try:
        raw = runner_mod.discover_disc(
            env=env,
            local_config=local_cfg,
            launcher_ini=launcher_ini,
        )
        return raw, source, None
    except Exception as exc:
        return None, source, str(exc)


def _check_game_copy(
    *,
    repo_root: Path,
    env: Mapping[str, str],
    is_windows: bool,
    home: Path,
    runner_mod: Any,
) -> dict[str, Any]:
    if is_windows:
        not_found_fix = (
            'Set GOWC_HARNESS_DISC=C:\\path\\to\\BCUS98229 or write '
            '{"disc": "C:/path/to/BCUS98229"} to tools/harness/harness.local.json.'
        )
    else:
        not_found_fix = (
            "Set GOWC_HARNESS_DISC=/path/to/BCUS98229 or run: "
            "printf '{\"disc\": \"/path/to/BCUS98229\"}\\n' > tools/harness/harness.local.json"
        )

    raw_disc, source, err = _discover_disc_with_source(
        repo_root=repo_root,
        env=env,
        is_windows=is_windows,
        home=home,
        runner_mod=runner_mod,
    )
    if raw_disc is None:
        detail = (
            f"failed to read {source}: {err}"
            if err and "Failed to read" in err
            else "not configured (checked GOWC_HARNESS_DISC, tools/harness/harness.local.json, gowc.ini)"
        )
        return _check(
            "game_copy",
            "PS3 game copy",
            "missing",
            detail,
            fix=not_found_fix,
        )

    prefix_override = env.get("GOWC_HARNESS_PREFIX", "").strip() or None
    host_path = runner_mod.to_host_disc_path(
        raw_disc,
        windows_host=is_windows,
        prefix=prefix_override,
    )
    if host_path is None:
        return _check(
            "game_copy",
            "PS3 game copy",
            "warning",
            f"configured via {source} ({raw_disc}), but Wine drive path cannot be resolved on host yet",
            fix="Point GOWC_HARNESS_DISC or tools/harness/harness.local.json at a host path so doctor can verify it.",
            info={"raw": raw_disc, "source": source},
        )

    if not host_path.exists():
        return _check(
            "game_copy",
            "PS3 game copy",
            "missing",
            f"configured via {source}, but path does not exist: {host_path}",
            fix=not_found_fix,
            info={"path": str(host_path), "source": source},
        )

    insp = _inspect_disc_copy(host_path)
    info: dict[str, Any] = {
        "path": str(host_path),
        "source": source,
        "kind": insp.get("kind"),
    }
    if insp.get("title_id"):
        info["title_id"] = insp["title_id"]
    if insp.get("title"):
        info["title"] = insp["title"]

    if not insp.get("valid"):
        if insp.get("encrypted"):
            fix = "Use a decrypted PS3 dump (folder with PS3_GAME or decrypted .iso; see docs/GAME_COPY.md)."
        elif insp.get("missing"):
            fix = "Re-copy the missing files from your decrypted PS3 God of War Collection (BCUS98229) dump."
        else:
            fix = not_found_fix
        return _check(
            "game_copy",
            "PS3 game copy",
            "missing",
            f"{host_path} (via {source}): {insp.get('problem', 'invalid game copy')}",
            fix=fix,
            info=info,
        )

    title_id = insp.get("title_id", "")
    kind_label = "ISO" if insp.get("kind") == "iso" else ("folder, FAT32 split" if insp.get("split_fat32") else "folder")
    if title_id and title_id.upper() != _EXPECTED_TITLE_ID:
        return _check(
            "game_copy",
            "PS3 game copy",
            "warning",
            f"{host_path} ({title_id}, {kind_label}, via {source}; US disc {_EXPECTED_TITLE_ID} is recommended)",
            fix=f"Use the US PS3 disc ({_EXPECTED_TITLE_ID}) if you hit region-specific issues.",
            info=info,
        )

    id_part = title_id or "valid"
    return _check(
        "game_copy",
        "PS3 game copy",
        "ok",
        f"{host_path} ({id_part}, {kind_label}, via {source})",
        info=info,
    )


def _newest_source_mtime(repo_root: Path) -> tuple[float, str | None]:
    newest_mtime = 0.0
    newest_rel: str | None = None

    cmake_lists = repo_root / "CMakeLists.txt"
    try:
        if cmake_lists.is_file():
            mt = cmake_lists.stat().st_mtime
            if mt > newest_mtime:
                newest_mtime = mt
                newest_rel = "CMakeLists.txt"
    except OSError:
        pass

    for top_name in _SOURCE_DIRS:
        top = repo_root / top_name
        if not top.is_dir():
            continue
        stack = [top]
        while stack:
            cur = stack.pop()
            try:
                with os.scandir(cur) as it:
                    for entry in it:
                        name = entry.name
                        if entry.is_dir(follow_symlinks=False):
                            if name not in _SKIP_DIRS and not name.startswith("."):
                                stack.append(Path(entry.path))
                        elif entry.is_file(follow_symlinks=False):
                            _, ext = os.path.splitext(name)
                            if ext.lower() in _SOURCE_EXTS or name == "CMakeLists.txt":
                                try:
                                    mt = entry.stat(follow_symlinks=False).st_mtime
                                except OSError:
                                    continue
                                if mt > newest_mtime:
                                    newest_mtime = mt
                                    newest_rel = os.path.relpath(entry.path, repo_root).replace("\\", "/")
            except OSError:
                continue

    return newest_mtime, newest_rel


def _check_built_exes(repo_root: Path, *, is_windows: bool) -> dict[str, Any]:
    cmake_dir = repo_root / "build" / "harness" / "cmake"
    newest_src_mtime, newest_src_rel = _newest_source_mtime(repo_root)

    present: list[str] = []
    missing_exes: list[str] = []
    stale: list[str] = []

    for exe_name in _EXPECTED_EXES:
        exe_path = cmake_dir / exe_name
        if not exe_path.is_file():
            missing_exes.append(exe_name)
            continue
        present.append(exe_name)
        try:
            exe_mtime = exe_path.stat().st_mtime
        except OSError:
            continue
        if newest_src_mtime > 0 and exe_mtime < newest_src_mtime:
            stale.append(exe_name)

    cmd_prefix = "tools\\harness\\gowc-harness.cmd" if is_windows else "tools/harness/gowc-harness"
    info = {
        "cmake_dir": str(cmake_dir),
        "present": present,
        "missing": missing_exes,
        "stale": stale,
        "newest_source": newest_src_rel,
    }

    if not present:
        return _check(
            "built_exes",
            "Built executables",
            "warning",
            f"none built yet under {cmake_dir}",
            fix=f"Run '{cmd_prefix} build gow1 gow2 gamesel' to build all targets.",
            info=info,
        )

    if not missing_exes and not stale:
        return _check(
            "built_exes",
            "Built executables",
            "ok",
            f"{', '.join(present)} present and newer than sources",
            info=info,
        )

    parts: list[str] = []
    fresh = [e for e in present if e not in stale]
    if fresh:
        parts.append(f"up to date: {', '.join(fresh)}")
    if stale:
        src_note = f" (older than {newest_src_rel})" if newest_src_rel else " (older than sources)"
        parts.append(f"stale: {', '.join(stale)}{src_note}")
    if missing_exes:
        parts.append(f"not built: {', '.join(missing_exes)}")

    rebuild_targets = [e[:-4] for e in (*stale, *missing_exes)]
    return _check(
        "built_exes",
        "Built executables",
        "warning",
        "; ".join(parts),
        fix=f"Run '{cmd_prefix} build {' '.join(rebuild_targets)}' to build/update them.",
        info=info,
    )


def _check_disk_space(
    repo_root: Path,
    disk_usage_fn: Callable[[Path], Any],
) -> dict[str, Any]:
    build_root = repo_root / "build" / "harness"
    target = build_root if build_root.exists() else repo_root
    try:
        usage = disk_usage_fn(target)
        free_bytes = int(usage.free)
    except OSError as exc:
        return _check(
            "disk_space",
            "Free disk space",
            "warning",
            f"could not inspect free space at {target}: {exc}",
            fix="Ensure at least 5 GB of free disk space is available on the repository volume.",
        )

    free_gb = free_bytes / float(1024 ** 3)
    info = {"path": str(target), "free_gb": round(free_gb, 2)}
    if free_gb < _MIN_DISK_MISSING_GB:
        return _check(
            "disk_space",
            "Free disk space",
            "missing",
            f"{free_gb:.2f} GB free at {target} (need at least {_MIN_DISK_MISSING_GB:.0f} GB)",
            fix="Free at least 5 GB of disk space on the repository volume before building.",
            info=info,
        )
    if free_gb < _MIN_DISK_WARN_GB:
        return _check(
            "disk_space",
            "Free disk space",
            "warning",
            f"{free_gb:.1f} GB free at {target} (5+ GB recommended for builds and recordings)",
            fix="Free additional disk space on the repository volume to avoid running out mid-build.",
            info=info,
        )
    return _check(
        "disk_space",
        "Free disk space",
        "ok",
        f"{free_gb:.1f} GB free",
        info=info,
    )


def _check_default_port(
    port: int,
    *,
    is_port_listening_fn: Callable[[int], bool],
    runner_mod: Any,
    check_running_state: bool = True,
) -> dict[str, Any]:
    if not is_port_listening_fn(port):
        return _check(
            "default_port",
            "Default harness port",
            "ok",
            f"127.0.0.1:{port} is free",
            info={"port": port, "free": True},
        )

    tracked = None
    if check_running_state:
        try:
            tracked = runner_mod.running(port=port)
        except Exception:
            tracked = None

    if isinstance(tracked, dict) and tracked.get("alive"):
        game = tracked.get("game", "game")
        pid = tracked.get("pid")
        return _check(
            "default_port",
            "Default harness port",
            "warning",
            f"127.0.0.1:{port} is in use by harness {game} (pid {pid})",
            fix=f"Run 'gowc-harness --port {port} stop' or pass '--port <other>'.",
            info={"port": port, "free": False, "tracked": True, "game": game, "pid": pid},
        )

    return _check(
        "default_port",
        "Default harness port",
        "warning",
        f"127.0.0.1:{port} is already in use by another process",
        fix=f"Stop the process using 127.0.0.1:{port} or set GOWC_HARNESS_PORT=<other>.",
        info={"port": port, "free": False, "tracked": False},
    )


def _check_ffmpeg(
    *,
    is_windows: bool,
    which: Callable[[str], str | None],
    run_cmd: Callable[[Sequence[str], float], tuple[int, str, str]],
) -> dict[str, Any]:
    path = which("ffmpeg")
    if not path:
        fix = (
            "Install ffmpeg (e.g. 'winget install Gyan.FFmpeg' or 'pacman -S mingw-w64-clang-x86_64-ffmpeg') for 'record --mp4'."
            if is_windows
            else "Install ffmpeg via your package manager (e.g. 'sudo dnf install ffmpeg' or 'sudo apt install ffmpeg') for 'record --mp4'."
        )
        return _check(
            "ffmpeg",
            "ffmpeg (optional)",
            "warning",
            "not found on PATH (optional; only needed for 'record --mp4')",
            fix=fix,
        )

    rc, out, _ = run_cmd([path, "-version"], 3.0)
    first_line = out.splitlines()[0].strip() if rc == 0 and out else ""
    ver = _first_version(first_line)
    detail = f"ffmpeg {ver} ({path})" if ver else path
    return _check(
        "ffmpeg",
        "ffmpeg (optional)",
        "ok",
        detail,
        info={"path": path, "version": ver},
    )


def _check_mcp_config(repo_root: Path) -> dict[str, Any]:
    mcp_path = repo_root / ".mcp.json"
    if not mcp_path.is_file():
        return _check(
            "mcp_config",
            "MCP config (.mcp.json)",
            "warning",
            f"not found at {mcp_path}",
            fix="Restore .mcp.json from git ('git checkout -- .mcp.json') so MCP clients discover gowc-harness.",
        )
    try:
        data = json.loads(mcp_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return _check(
            "mcp_config",
            "MCP config (.mcp.json)",
            "warning",
            f"invalid JSON in {mcp_path}: {exc}",
            fix="Fix or restore .mcp.json ('git checkout -- .mcp.json').",
        )
    servers = data.get("mcpServers") if isinstance(data, dict) else None
    if not isinstance(servers, dict) or "gowc-harness" not in servers:
        return _check(
            "mcp_config",
            "MCP config (.mcp.json)",
            "warning",
            f"{mcp_path} exists but has no 'gowc-harness' entry in mcpServers",
            fix="Restore .mcp.json from git ('git checkout -- .mcp.json') to register the gowc-harness MCP server.",
        )
    cmd = servers["gowc-harness"].get("command") if isinstance(servers["gowc-harness"], dict) else None
    return _check(
        "mcp_config",
        "MCP config (.mcp.json)",
        "ok",
        f".mcp.json configures gowc-harness ({cmd or 'present'})",
        info={"path": str(mcp_path), "command": cmd},
    )


# ---------------------------------------------------------------------------
# Windows-only checks
# ---------------------------------------------------------------------------


def _windows_checks(
    *,
    env: Mapping[str, str],
    which: Callable[[str], str | None],
    run_cmd: Callable[[Sequence[str], float], tuple[int, str, str]],
    probe_d3d12: Callable[[], dict[str, Any] | None] | None,
    windows_msys2_roots: Sequence[Path] | None = None,
) -> list[dict[str, Any]]:
    checks: list[dict[str, Any]] = []
    tc = find_windows_toolchain(env=env, which=which, candidate_roots=windows_msys2_roots)
    # On a real Windows host (no test-injected roots), report the exact clang++ / cmake / ninja that `build` will run.
    if windows_msys2_roots is None and os.name == "nt":
        try:
            from . import runner as _runner

            build_tc = _runner.find_windows_toolchain(env=dict(env))
        except Exception:
            build_tc = None
        if build_tc and build_tc.get("bin_dir"):
            for tool in ("clang++", "cmake", "ninja"):
                if (build_tc.get("tools") or {}).get(tool):
                    tc["tools"][tool] = build_tc["tools"][tool]

    # 1. MSYS2 + CLANG64 environment
    msys2_root = tc["msys2_root"]
    clang64_dir = tc["clang64_dir"]
    msystem = tc["msystem"]
    if msys2_root and clang64_dir:
        if msystem and msystem.upper() != "CLANG64":
            checks.append(
                _check(
                    "msys2_clang64",
                    "MSYS2 CLANG64",
                    "warning",
                    f"CLANG64 found at {clang64_dir}, but current shell is MSYSTEM={msystem}",
                    fix="Open the 'MSYS2 CLANG64' shell (not MINGW64/UCRT64/MSYS) to build.",
                    platform="windows",
                    info={"msys2_root": msys2_root, "clang64_dir": clang64_dir, "msystem": msystem},
                )
            )
        else:
            shell_note = " (active CLANG64 shell)" if tc["in_clang64_shell"] else ""
            checks.append(
                _check(
                    "msys2_clang64",
                    "MSYS2 CLANG64",
                    "ok",
                    f"found at {clang64_dir}{shell_note}",
                    platform="windows",
                    info={"msys2_root": msys2_root, "clang64_dir": clang64_dir, "msystem": msystem},
                )
            )
    elif msys2_root:
        checks.append(
            _check(
                "msys2_clang64",
                "MSYS2 CLANG64",
                "missing",
                f"MSYS2 found at {msys2_root}, but clang64 environment is missing",
                fix=(
                    "Open the MSYS2 CLANG64 shell and run: "
                    "pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake "
                    "mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-zlib"
                ),
                platform="windows",
                info={"msys2_root": msys2_root},
            )
        )
    else:
        checks.append(
            _check(
                "msys2_clang64",
                "MSYS2 CLANG64",
                "missing",
                "MSYS2 installation not found (checked GOWC_HARNESS_MSYS2, C:\\msys64, PATH)",
                fix="Install MSYS2 from https://www.msys2.org/ and use its CLANG64 shell.",
                platform="windows",
            )
        )

    # 2. clang++, cmake, ninja, mingw zlib
    tools = tc["tools"]
    zlib = tc["zlib"]
    missing_items: list[str] = []
    found_parts: list[str] = []
    cmake_too_old: str | None = None

    for tool in ("clang++", "cmake", "ninja"):
        tpath = tools.get(tool)
        if not tpath:
            missing_items.append(tool)
            continue
        rc, out, err = run_cmd([tpath, "--version"], 3.0)
        ver = _first_version(out or err) if rc == 0 else None
        found_parts.append(f"{tool} {ver}" if ver else tool)
        if tool == "cmake" and ver and _parse_version_tuple(ver)[:2] < _MIN_CMAKE:
            cmake_too_old = ver

    if not zlib["found"]:
        missing_items.append("zlib")
    else:
        found_parts.append("zlib (libz.a)" if zlib["static"] else "zlib (libz.dll.a)")

    if missing_items:
        pkgs = " ".join(_WINDOWS_TOOL_PACKAGES[m] for m in missing_items)
        found_note = f" (found: {', '.join(found_parts)})" if found_parts else ""
        checks.append(
            _check(
                "windows_toolchain",
                "CLANG64 build toolchain",
                "missing",
                f"missing: {', '.join(missing_items)}{found_note}",
                fix=f"In the MSYS2 CLANG64 shell run: pacman -S {pkgs}",
                platform="windows",
                info={"tools": tools, "zlib": zlib, "missing": missing_items},
            )
        )
    elif cmake_too_old is not None:
        checks.append(
            _check(
                "windows_toolchain",
                "CLANG64 build toolchain",
                "warning",
                f"{', '.join(found_parts)} (CMake 3.24+ required, found {cmake_too_old})",
                fix="In the MSYS2 CLANG64 shell run: pacman -Syu mingw-w64-clang-x86_64-cmake",
                platform="windows",
                info={"tools": tools, "zlib": zlib},
            )
        )
    elif not zlib["static"]:
        checks.append(
            _check(
                "windows_toolchain",
                "CLANG64 build toolchain",
                "warning",
                f"{', '.join(found_parts)} (static libz.a not found; builds link with -static)",
                fix="In the MSYS2 CLANG64 shell run: pacman -S mingw-w64-clang-x86_64-zlib",
                platform="windows",
                info={"tools": tools, "zlib": zlib},
            )
        )
    else:
        checks.append(
            _check(
                "windows_toolchain",
                "CLANG64 build toolchain",
                "ok",
                ", ".join(found_parts),
                platform="windows",
                info={"tools": tools, "zlib": zlib},
            )
        )

    # 3. Direct3D 12 GPU/driver (cheap probe; skip if unavailable)
    if probe_d3d12 is not None:
        try:
            d3d = probe_d3d12()
        except Exception:
            d3d = None
        if isinstance(d3d, dict):
            if d3d.get("available"):
                fl = d3d.get("feature_level", "12_0")
                checks.append(
                    _check(
                        "d3d12_gpu",
                        "Direct3D 12 GPU/driver",
                        "ok",
                        f"Direct3D 12 hardware device available (feature level {fl})",
                        platform="windows",
                        info=d3d,
                    )
                )
            elif d3d.get("dll") is False:
                checks.append(
                    _check(
                        "d3d12_gpu",
                        "Direct3D 12 GPU/driver",
                        "missing",
                        "d3d12.dll could not be loaded (Windows 10/11 64-bit with Direct3D 12 required)",
                        fix="Run on 64-bit Windows 10 or 11 with a Direct3D 12-capable GPU and driver.",
                        platform="windows",
                        info=d3d,
                    )
                )
            else:
                hr = d3d.get("hresult")
                hr_str = f" (HRESULT 0x{hr & 0xFFFFFFFF:08x})" if isinstance(hr, int) else ""
                checks.append(
                    _check(
                        "d3d12_gpu",
                        "Direct3D 12 GPU/driver",
                        "warning",
                        f"d3d12.dll loaded, but no hardware D3D12 device answered{hr_str}",
                        fix="Install or update Direct3D 12 GPU drivers (rendered mode needs D3D12; --headless uses the null renderer).",
                        platform="windows",
                        info=d3d,
                    )
                )

    return checks


# ---------------------------------------------------------------------------
# Linux-only checks
# ---------------------------------------------------------------------------


def _detect_umu_for_doctor(
    *,
    env: Mapping[str, str],
    home: Path,
    which: Callable[[str], str | None],
    runner_mod: Any,
    use_runner_direct: bool,
) -> Path | None:
    if use_runner_direct:
        return runner_mod.detect_umu_run(env=env)
    override = env.get("GOWC_HARNESS_UMU", "").strip()
    if override:
        p = Path(override).expanduser()
        if p.is_file() and os.access(p, os.X_OK):
            return p
    in_path = which("umu-run")
    if in_path:
        return Path(in_path)
    synced = _xdg_data_home(env, home) / "gowc-pc" / "umu" / "umu-run"
    if synced.is_file() and os.access(synced, os.X_OK):
        return synced
    return None


def _is_player_prefix(path: Path, *, env: Mapping[str, str], home: Path) -> bool:
    try:
        resolved = path.expanduser().resolve()
    except OSError:
        return True
    candidates = {
        (_xdg_data_home(env, home) / "gowc-pc" / "prefix").resolve(),
        (home / ".local" / "share" / "gowc-pc" / "prefix").resolve(),
    }
    for player_pfx in candidates:
        if resolved == player_pfx or player_pfx in resolved.parents or resolved in player_pfx.parents:
            return True
    return False


def _linux_checks(
    *,
    repo_root: Path,
    env: Mapping[str, str],
    home: Path,
    which: Callable[[str], str | None],
    run_cmd: Callable[[Sequence[str], float], tuple[int, str, str]],
    runner_mod: Any,
    use_runner_direct: bool,
) -> list[dict[str, Any]]:
    checks: list[dict[str, Any]] = []

    # 1. podman + build container image (read-only; never deletes, builds, or retags)
    podman = which("podman")
    image_name = env.get("GOWC_HARNESS_IMAGE", "").strip() or _DEFAULT_IMAGE_NAME
    if not podman:
        checks.append(
            _check(
                "podman",
                "Podman & build image",
                "missing",
                "podman not found on PATH",
                fix="Install podman (e.g. 'sudo dnf install podman' or 'sudo apt install podman') to cross-compile Windows exes.",
                platform="linux",
            )
        )
    else:
        rc, _, err = run_cmd([podman, "image", "exists", image_name], 5.0)
        if rc == 0:
            checks.append(
                _check(
                    "podman",
                    "Podman & build image",
                    "ok",
                    f"podman ready; build image '{image_name}' present",
                    platform="linux",
                    info={"podman": podman, "image": image_name, "image_present": True},
                )
            )
        elif rc == 1:
            base_rc, _, _ = run_cmd([podman, "image", "exists", _BASE_IMAGE_NAME], 5.0)
            if base_rc == 0:
                detail = (
                    f"podman ready; base image '{_BASE_IMAGE_NAME}' present, "
                    f"'{image_name}' not built yet"
                )
            else:
                detail = f"podman ready; build image '{image_name}' not built yet"
            checks.append(
                _check(
                    "podman",
                    "Podman & build image",
                    "warning",
                    detail,
                    fix="Run 'tools/harness/build/build.sh --build-image' (or 'gowc-harness build' builds it automatically).",
                    platform="linux",
                    info={
                        "podman": podman,
                        "image": image_name,
                        "image_present": False,
                        "base_image_present": base_rc == 0,
                    },
                )
            )
        else:
            err_line = (err.strip().splitlines() or [f"exit code {rc}"])[0]
            checks.append(
                _check(
                    "podman",
                    "Podman & build image",
                    "warning",
                    f"podman found at {podman}, but 'podman image exists' failed: {err_line}",
                    fix="Verify rootless podman works ('podman info') before building.",
                    platform="linux",
                    info={"podman": podman, "image": image_name, "error": err_line},
                )
            )

    # 2. gamescope (or xvfb-run)
    gamescope = which("gamescope")
    xvfb_run = which("xvfb-run")
    if gamescope:
        extra = " (xvfb-run also available)" if xvfb_run else ""
        checks.append(
            _check(
                "gamescope",
                "Off-screen display",
                "ok",
                f"gamescope at {gamescope}{extra}",
                platform="linux",
                info={"gamescope": gamescope, "xvfb_run": xvfb_run},
            )
        )
    elif xvfb_run:
        checks.append(
            _check(
                "gamescope",
                "Off-screen display",
                "warning",
                f"gamescope not found; xvfb-run at {xvfb_run} (headless only; rendered launches open a visible window)",
                fix="Install gamescope (e.g. 'sudo dnf install gamescope' or 'sudo apt install gamescope') for off-screen screenshots.",
                platform="linux",
                info={"gamescope": None, "xvfb_run": xvfb_run},
            )
        )
    else:
        checks.append(
            _check(
                "gamescope",
                "Off-screen display",
                "warning",
                "neither gamescope nor xvfb-run found on PATH (off-screen screenshots unavailable; headless may hang without DISPLAY)",
                fix="Install gamescope (recommended) or xvfb-run via your distro package manager.",
                platform="linux",
                info={"gamescope": None, "xvfb_run": None},
            )
        )

    # 3. umu-run & Proton (matching runner.py discovery)
    umu_path = _detect_umu_for_doctor(
        env=env,
        home=home,
        which=which,
        runner_mod=runner_mod,
        use_runner_direct=use_runner_direct,
    )
    proton_selected = runner_mod.select_proton(env=env, home=home)
    proton_dir = Path(proton_selected)
    proton_local = (proton_dir / "proton").is_file()
    proton_name = proton_dir.name if proton_local else proton_selected

    if umu_path is not None and proton_local:
        checks.append(
            _check(
                "umu_proton",
                "umu-run & Proton",
                "ok",
                f"umu-run at {umu_path}; Proton: {proton_name}",
                platform="linux",
                info={"umu_run": str(umu_path), "proton": str(proton_dir), "proton_local": True},
            )
        )
    elif umu_path is not None:
        checks.append(
            _check(
                "umu_proton",
                "umu-run & Proton",
                "warning",
                f"umu-run at {umu_path}; no local Proton found (will request '{proton_selected}' on first launch)",
                fix="Install GE-Proton into ~/.local/share/Steam/compatibilitytools.d/ or set GOWC_HARNESS_PROTON=/path/to/Proton.",
                platform="linux",
                info={"umu_run": str(umu_path), "proton": proton_selected, "proton_local": False},
            )
        )
    elif proton_local:
        checks.append(
            _check(
                "umu_proton",
                "umu-run & Proton",
                "warning",
                f"umu-run not found; will fall back to direct Proton ({proton_name})",
                fix="Install umu-run (recommended) or set GOWC_HARNESS_UMU=/path/to/umu-run.",
                platform="linux",
                info={"umu_run": None, "proton": str(proton_dir), "proton_local": True},
            )
        )
    else:
        checks.append(
            _check(
                "umu_proton",
                "umu-run & Proton",
                "missing",
                "neither umu-run nor a local Proton build was found",
                fix="Install umu-run and GE-Proton (into ~/.local/share/Steam/compatibilitytools.d/) or set GOWC_HARNESS_PROTON=/path/to/Proton.",
                platform="linux",
                info={"umu_run": None, "proton": proton_selected, "proton_local": False},
            )
        )

    # 4. Harness Wine prefix state (read-only)
    override_pfx = env.get("GOWC_HARNESS_PREFIX", "").strip()
    prefix_path = (
        Path(override_pfx).expanduser().resolve()
        if override_pfx
        else (repo_root / "build" / "harness" / "prefix").resolve()
    )
    if _is_player_prefix(prefix_path, env=env, home=home):
        checks.append(
            _check(
                "wine_prefix",
                "Harness Wine prefix",
                "missing",
                f"GOWC_HARNESS_PREFIX points to the player's install prefix ({prefix_path}), which the harness refuses to touch",
                fix="Unset GOWC_HARNESS_PREFIX or point it outside ~/.local/share/gowc-pc/prefix.",
                platform="linux",
                info={"prefix": str(prefix_path), "initialized": False},
            )
        )
    else:
        initialized = any(
            (cand / "system.reg").is_file() or (cand / "drive_c").is_dir()
            for cand in (prefix_path, prefix_path / "pfx")
        )
        if initialized:
            checks.append(
                _check(
                    "wine_prefix",
                    "Harness Wine prefix",
                    "ok",
                    f"initialized at {prefix_path}",
                    platform="linux",
                    info={"prefix": str(prefix_path), "initialized": True},
                )
            )
        else:
            checks.append(
                _check(
                    "wine_prefix",
                    "Harness Wine prefix",
                    "warning",
                    f"not initialized yet ({prefix_path}; first launch creates it and takes ~1 min)",
                    fix="Run 'tools/harness/gowc-harness launch gow1 --headless' (or 'doctor --live') to initialize it.",
                    platform="linux",
                    info={"prefix": str(prefix_path), "initialized": False},
                )
            )

    return checks


# ---------------------------------------------------------------------------
# Optional --live smoke check
# ---------------------------------------------------------------------------


def _check_live_launch(
    *,
    repo_root: Path,
    is_windows: bool,
    runner_mod: Any,
    live_port: int | None,
    live_timeout: float,
    env: Mapping[str, str] | None = None,
) -> dict[str, Any]:
    env_map = os.environ if env is None else env
    use_native = (not is_windows) and env_map.get("GOWC_HARNESS_NATIVE", "").strip().lower() not in (
        "",
        "0",
        "false",
        "no",
        "off",
    )
    if use_native:
        built_exe = repo_root / "build" / "linux" / "gow1"
        if not built_exe.is_file():
            return _check(
                "live_launch",
                "Live headless launch",
                "missing",
                f"native gow1 not found at {built_exe} (--live does not build)",
                fix="Build native gow1 first with 'tools/harness/gowc-harness build --native gow1', then re-run doctor --live.",
                info={"exe": str(built_exe), "native": True},
            )
    else:
        built_exe = repo_root / "build" / "harness" / "cmake" / "gow1.exe"
        cmd_prefix = "tools\\harness\\gowc-harness.cmd" if is_windows else "tools/harness/gowc-harness"
        if not built_exe.is_file():
            return _check(
                "live_launch",
                "Live headless launch",
                "missing",
                f"gow1.exe not found at {built_exe} (--live does not build)",
                fix=f"Build gow1 first with '{cmd_prefix} build gow1', then re-run doctor --live.",
                info={"exe": str(built_exe)},
            )

    port = int(live_port) if live_port is not None else _pick_spare_port()
    t0 = time.monotonic()
    launched = False
    try:
        with contextlib.redirect_stdout(sys.stderr):
            runner_mod.launch(
                game="gow1",
                port=port,
                headless=True,
                wait=True,
                timeout=float(live_timeout),
            )
        launched = True
        launch_s = time.monotonic() - t0
    except Exception as exc:
        elapsed_s = time.monotonic() - t0
        first_line = (str(exc).strip().splitlines() or [type(exc).__name__])[0]
        try:
            with contextlib.redirect_stdout(sys.stderr):
                runner_mod.stop(port=port, force=True)
        except Exception:
            pass
        return _check(
            "live_launch",
            "Live headless launch",
            "missing",
            f"gow1 headless failed on port {port} after {elapsed_s:.2f}s: {first_line}",
            fix=f"Check build/harness/logs/gow1-{port}.log and build/harness/run/gow1-{port}/gowc.log.",
            info={"port": port, "elapsed_s": round(elapsed_s, 3), "error": first_line},
        )
    finally:
        if launched:
            try:
                with contextlib.redirect_stdout(sys.stderr):
                    stopped = bool(runner_mod.stop(port=port, force=False))
                    if not stopped:
                        runner_mod.stop(port=port, force=True)
            except Exception:
                try:
                    with contextlib.redirect_stdout(sys.stderr):
                        runner_mod.stop(port=port, force=True)
                except Exception:
                    pass

    total_s = time.monotonic() - t0
    return _check(
        "live_launch",
        "Live headless launch",
        "ok",
        f"gow1 headless answered on port {port} in {launch_s:.2f}s and stopped cleanly (total {total_s:.2f}s)",
        info={
            "port": port,
            "launch_s": round(launch_s, 3),
            "total_s": round(total_s, 3),
        },
    )


# ---------------------------------------------------------------------------
# Public API
# ---------------------------------------------------------------------------


def run_doctor(
    *,
    live: bool = False,
    live_port: int | None = None,
    live_timeout: float = 180.0,
    platform: str | None = None,
    python_version: tuple[int, int, int] | None = None,
    repo_root: Path | str | None = None,
    env: Mapping[str, str] | None = None,
    home: Path | str | None = None,
    which: Callable[[str], str | None] | None = None,
    disk_usage: Callable[[Path], Any] | None = None,
    run_cmd: Callable[[Sequence[str], float], tuple[int, str, str]] | None = None,
    is_port_listening: Callable[[int], bool] | None = None,
    probe_d3d12: Callable[[], dict[str, Any] | None] | None = None,
    runner_mod: Any | None = None,
    windows_msys2_roots: Sequence[Path] | None = None,
) -> dict[str, Any]:
    """Run host setup checks and return a structured report dictionary."""
    raw_platform = sys.platform if platform is None else platform
    plat = _normalize_platform(raw_platform)
    is_windows = plat == "windows"
    is_linux = plat == "linux"

    py_ver = (
        (sys.version_info[0], sys.version_info[1], sys.version_info[2])
        if python_version is None
        else python_version
    )
    eff_runner = _default_runner if runner_mod is None else runner_mod
    eff_root = Path(repo_root).resolve() if repo_root is not None else eff_runner.REPO_ROOT
    eff_env = os.environ if env is None else env
    eff_home = Path(home).resolve() if home is not None else Path.home()
    eff_which = shutil.which if which is None else which
    eff_disk = shutil.disk_usage if disk_usage is None else disk_usage
    eff_run_cmd = _default_run_cmd if run_cmd is None else run_cmd
    eff_port_listen = eff_runner._is_port_listening if is_port_listening is None else is_port_listening
    eff_d3d12 = (_probe_d3d12_windows if (is_windows and platform is None) else None) if probe_d3d12 is None else probe_d3d12
    use_runner_direct = (
        which is None
        and home is None
        and repo_root is None
        and platform is None
        and runner_mod is None
    )

    checks: list[dict[str, Any]] = []
    checks.append(_check_python(py_ver))
    checks.append(_check_repo_layout(eff_root))

    if is_windows:
        checks.extend(
            _windows_checks(
                env=eff_env,
                which=eff_which,
                run_cmd=eff_run_cmd,
                probe_d3d12=eff_d3d12,
                windows_msys2_roots=windows_msys2_roots,
            )
        )
    elif is_linux:
        checks.extend(
            _linux_checks(
                repo_root=eff_root,
                env=eff_env,
                home=eff_home,
                which=eff_which,
                run_cmd=eff_run_cmd,
                runner_mod=eff_runner,
                use_runner_direct=use_runner_direct,
            )
        )

    checks.append(
        _check_game_copy(
            repo_root=eff_root,
            env=eff_env,
            is_windows=is_windows,
            home=eff_home,
            runner_mod=eff_runner,
        )
    )
    checks.append(_check_built_exes(eff_root, is_windows=is_windows))
    checks.append(_check_disk_space(eff_root, eff_disk))
    checks.append(
        _check_default_port(
            _resolve_default_port(eff_env),
            is_port_listening_fn=eff_port_listen,
            runner_mod=eff_runner,
            check_running_state=(repo_root is None or runner_mod is not None),
        )
    )
    checks.append(_check_ffmpeg(is_windows=is_windows, which=eff_which, run_cmd=eff_run_cmd))
    checks.append(_check_mcp_config(eff_root))

    if live:
        checks.append(
            _check_live_launch(
                repo_root=eff_root,
                is_windows=is_windows,
                runner_mod=eff_runner,
                live_port=live_port,
                live_timeout=live_timeout,
                env=eff_env,
            )
        )

    counts = {"ok": 0, "warning": 0, "missing": 0}
    for c in checks:
        counts[c["status"]] += 1

    return {
        "ok": counts["missing"] == 0,
        "platform": plat,
        "summary": {
            "ok": counts["ok"],
            "warning": counts["warning"],
            "missing": counts["missing"],
            "total": len(checks),
        },
        "checks": checks,
    }


def format_report(report: Mapping[str, Any]) -> str:
    """Format a doctor report dict as a readable plain-text summary."""
    plat = report.get("platform", "unknown")
    checks = report.get("checks", [])
    summary = report.get("summary", {})

    lines = [f"gowc-harness doctor ({plat})", ""]
    name_width = max((len(str(c.get("name", ""))) for c in checks), default=20)
    name_width = max(name_width, 20)

    for c in checks:
        tag = f"[{c.get('status', '?')}]"
        name = str(c.get("name", ""))
        detail = str(c.get("detail", ""))
        lines.append(f"  {tag:<9} {name:<{name_width}}  {detail}")
        fix = c.get("fix")
        if fix:
            lines.append(f"            fix: {fix}")

    lines.append("")
    ok_n = summary.get("ok", 0)
    warn_n = summary.get("warning", 0)
    miss_n = summary.get("missing", 0)
    verdict = "ready" if report.get("ok") else "action required"
    lines.append(f"Summary: {ok_n} ok, {warn_n} warning, {miss_n} missing ({verdict})")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# CLI integration (gowc-harness doctor)
# ---------------------------------------------------------------------------


def add_cli_arguments(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "--json",
        dest="as_json",
        action="store_true",
        help="print machine-readable JSON instead of the text report",
    )
    sub.add_argument(
        "--live",
        action="store_true",
        help="launch gow1 headless on a spare port, wait for harness ping, and stop it (builds nothing)",
    )
    sub.add_argument(
        "--live-port",
        type=int,
        default=None,
        metavar="PORT",
        help="TCP port to use for --live (default: --port if set, else a spare ephemeral port)",
    )
    sub.add_argument(
        "--live-timeout",
        type=float,
        default=180.0,
        metavar="S",
        help="seconds to wait for --live launch to answer (default: 180)",
    )


def cli_command(args: argparse.Namespace) -> None:
    from .cli import _UsageError

    live_port = args.live_port if args.live_port is not None else args.port
    if live_port is not None and not (1 <= int(live_port) <= 65535):
        raise _UsageError(f"--live-port must be in 1..65535, got {live_port}")
    if args.live_timeout <= 0:
        raise _UsageError(f"--live-timeout must be > 0, got {args.live_timeout}")

    report = run_doctor(
        live=bool(args.live),
        live_port=live_port,
        live_timeout=float(args.live_timeout),
    )

    if args.as_json:
        if getattr(args, "pretty", False):
            print(json.dumps(report, indent=2, ensure_ascii=False))
        else:
            print(json.dumps(report, separators=(",", ":"), ensure_ascii=False))
    else:
        print(format_report(report))

    if not report["ok"]:
        raise SystemExit(1)
