"""Unit tests for gowc_harness.doctor (mocked Windows & Linux environments, CLI, and MCP)."""
from __future__ import annotations

import contextlib
import io
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import types
import unittest
from unittest import mock

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import cli, doctor
from gowc_harness.mcp_server import HarnessMCPServer


# ---------------------------------------------------------------------------
# Fixtures & synthetic builders
# ---------------------------------------------------------------------------


def _make_param_sfo(title_id: str = "BCUS98229", title: str = "God of War Collection") -> bytes:
    """Build a minimal valid PS3 PARAM.SFO binary blob."""
    entries = [("TITLE", title), ("TITLE_ID", title_id)]
    key_table = bytearray()
    data_table = bytearray()
    index_entries = bytearray()
    for key, val in entries:
        k_off = len(key_table)
        key_table.extend(key.encode("utf-8") + b"\x00")
        d_off = len(data_table)
        val_bytes = val.encode("utf-8") + b"\x00"
        data_table.extend(val_bytes)
        index_entries.extend(struct.pack("<HHIII", k_off, 0x0204, len(val_bytes), len(val_bytes), d_off))
    keys_off = 20 + len(index_entries)
    data_off = keys_off + len(key_table)
    header = struct.pack("<4sIIII", b"\x00PSF", 0x00000101, keys_off, data_off, len(entries))
    return bytes(header + index_entries + key_table + data_table)


def _make_decrypted_gtf() -> bytes:
    """Build a 48-byte GTF header matching src/platform/game_copy.cpp:gtf_ok."""
    buf = bytearray(0x30)
    buf[0x18] = 0xA5
    struct.pack_into(">H", buf, 0x20, 1280)
    struct.pack_into(">H", buf, 0x22, 720)
    struct.pack_into(">I", buf, 0x28, 5120)
    return bytes(buf)


def _make_fake_repo(root: Path, *, with_exes: bool = True, stale_exe: bool = False) -> None:
    root.mkdir(parents=True, exist_ok=True)
    (root / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 3.24)\n", encoding="utf-8")
    for rel in ("src/engine", "src/platform", "src/gow1", "src/gow2", "tools/harness"):
        (root / rel).mkdir(parents=True, exist_ok=True)
    (root / "tools" / "harness" / "gowc-harness").write_text("#!/usr/bin/env python3\n", encoding="utf-8")
    src_file = root / "src" / "gow1" / "main.cpp"
    src_file.write_text("int main() { return 0; }\n", encoding="utf-8")
    (root / ".mcp.json").write_text(
        json.dumps({"mcpServers": {"gowc-harness": {"command": "tools/harness/gowc-harness-mcp", "args": []}}}),
        encoding="utf-8",
    )
    if with_exes:
        cmake_dir = root / "build" / "harness" / "cmake"
        cmake_dir.mkdir(parents=True, exist_ok=True)
        src_mtime = src_file.stat().st_mtime
        exe_mtime = src_mtime - 60.0 if stale_exe else src_mtime + 60.0
        for name in ("gow1.exe", "gow2.exe", "gamesel.exe"):
            p = cmake_dir / name
            p.write_bytes(b"MZ")
            os.utime(p, (exe_mtime, exe_mtime))


def _make_fake_disc(
    disc_dir: Path,
    *,
    title_id: str = "BCUS98229",
    encrypted: bool = False,
    split_fat32: bool = False,
    omit_gow2_psarc: bool = False,
) -> None:
    ps3 = disc_dir / "PS3_GAME"
    (ps3 / "USRDIR" / "data").mkdir(parents=True, exist_ok=True)
    (ps3 / "USRDIR" / "GOW1" / "exec").mkdir(parents=True, exist_ok=True)
    (ps3 / "USRDIR" / "GOW2" / "exec").mkdir(parents=True, exist_ok=True)
    (ps3 / "PARAM.SFO").write_bytes(_make_param_sfo(title_id=title_id))
    (ps3 / "USRDIR" / "data" / "gow_i1080.gtf").write_bytes(
        b"\x00" * 0x30 if encrypted else _make_decrypted_gtf()
    )
    ext = ".66600" if split_fat32 else ""
    (ps3 / "USRDIR" / "GOW1" / "exec" / f"gow1.psarc{ext}").write_bytes(b"PSAR")
    if not omit_gow2_psarc:
        (ps3 / "USRDIR" / "GOW2" / "exec" / f"gow2.psarc{ext}").write_bytes(b"PSAR")


def _iso_dir_record(name: bytes, lba: int, size: int, is_dir: bool) -> bytes:
    rec_len = 33 + len(name)
    if rec_len % 2:
        rec_len += 1
    buf = bytearray(rec_len)
    buf[0] = rec_len
    struct.pack_into("<I", buf, 2, lba)
    struct.pack_into(">I", buf, 6, lba)
    struct.pack_into("<I", buf, 10, size)
    struct.pack_into(">I", buf, 14, size)
    buf[25] = 0x02 if is_dir else 0x00
    buf[32] = len(name)
    buf[33 : 33 + len(name)] = name
    return bytes(buf)


def _make_fake_iso(iso_path: Path, *, title_id: str = "BCUS98229", encrypted: bool = False) -> None:
    """Construct a tiny, valid ISO 9660 image with the required PS3_GAME tree."""
    sector = 2048
    # Layout sectors:
    # 16: PVD, 17: Terminator
    # 18: root dir -> PS3_GAME (19)
    # 19: PS3_GAME -> PARAM.SFO (26), USRDIR (20)
    # 20: USRDIR -> data (21), GOW1 (22), GOW2 (24)
    # 21: data -> gow_i1080.gtf (27)
    # 22: GOW1 -> exec (23)
    # 23: GOW1/exec -> gow1.psarc (28)
    # 24: GOW2 -> exec (25)
    # 25: GOW2/exec -> gow2.psarc (29)
    sfo_data = _make_param_sfo(title_id=title_id)
    gtf_data = b"\xff" * 0x30 if encrypted else _make_decrypted_gtf()
    psarc_data = b"PSAR1234"

    dirs: dict[int, bytes] = {}
    dirs[25] = _iso_dir_record(b"GOW2.PSARC;1", 29, len(psarc_data), False)
    dirs[24] = _iso_dir_record(b"EXEC", 25, len(dirs[25]), True)
    dirs[23] = _iso_dir_record(b"GOW1.PSARC;1", 28, len(psarc_data), False)
    dirs[22] = _iso_dir_record(b"EXEC", 23, len(dirs[23]), True)
    dirs[21] = _iso_dir_record(b"GOW_I1080.GTF;1", 27, len(gtf_data), False)
    dirs[20] = (
        _iso_dir_record(b"DATA", 21, len(dirs[21]), True)
        + _iso_dir_record(b"GOW1", 22, len(dirs[22]), True)
        + _iso_dir_record(b"GOW2", 24, len(dirs[24]), True)
    )
    dirs[19] = (
        _iso_dir_record(b"PARAM.SFO;1", 26, len(sfo_data), False)
        + _iso_dir_record(b"USRDIR", 20, len(dirs[20]), True)
    )
    dirs[18] = _iso_dir_record(b"PS3_GAME", 19, len(dirs[19]), True)

    image = bytearray(30 * sector)
    pvd = bytearray(sector)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    struct.pack_into("<H", pvd, 128, sector)
    root_rec = _iso_dir_record(b"\x00", 18, len(dirs[18]), True)
    pvd[156 : 156 + len(root_rec)] = root_rec
    image[16 * sector : 17 * sector] = pvd

    term = bytearray(sector)
    term[0] = 255
    term[1:6] = b"CD001"
    image[17 * sector : 18 * sector] = term

    for lba, data in dirs.items():
        image[lba * sector : lba * sector + len(data)] = data
    image[26 * sector : 26 * sector + len(sfo_data)] = sfo_data
    image[27 * sector : 27 * sector + len(gtf_data)] = gtf_data
    image[28 * sector : 28 * sector + len(psarc_data)] = psarc_data
    image[29 * sector : 29 * sector + len(psarc_data)] = psarc_data

    iso_path.write_bytes(bytes(image))


def _make_fake_msys2(
    msys_root: Path,
    *,
    with_clang64: bool = True,
    tools: tuple[str, ...] = ("clang++", "cmake", "ninja"),
    with_zlib_header: bool = True,
    with_zlib_static: bool = True,
    with_zlib_dll_a: bool = False,
) -> None:
    (msys_root / "usr" / "bin").mkdir(parents=True, exist_ok=True)
    (msys_root / "usr" / "bin" / "pacman.exe").write_bytes(b"MZ")
    if not with_clang64:
        return
    c64 = msys_root / "clang64"
    (c64 / "bin").mkdir(parents=True, exist_ok=True)
    (c64 / "include").mkdir(parents=True, exist_ok=True)
    (c64 / "lib").mkdir(parents=True, exist_ok=True)
    for t in tools:
        (c64 / "bin" / f"{t}.exe").write_bytes(b"MZ")
    if with_zlib_header:
        (c64 / "include" / "zlib.h").write_text("/* zlib */\n", encoding="utf-8")
    if with_zlib_static:
        (c64 / "lib" / "libz.a").write_bytes(b"!<arch>\n")
    if with_zlib_dll_a:
        (c64 / "lib" / "libz.dll.a").write_bytes(b"!<arch>\n")


def _disk_gb(gb: float):
    free = int(gb * (1024 ** 3))
    return lambda _path: types.SimpleNamespace(total=free * 2, used=free, free=free)


def _by_id(report: dict) -> dict[str, dict]:
    return {c["id"]: c for c in report["checks"]}


# ---------------------------------------------------------------------------
# Windows tests
# ---------------------------------------------------------------------------


class TestDoctorWindows(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.repo = self.root / "repo"
        self.home = self.root / "home"
        self.disc = self.root / "BCUS98229"
        self.msys = self.root / "msys64"
        self.home.mkdir()
        _make_fake_repo(self.repo, with_exes=True)
        _make_fake_disc(self.disc)
        _make_fake_msys2(self.msys)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def _run_cmd_versions(self, cmd, _timeout):
        exe = os.path.basename(cmd[0]).lower()
        if "clang++" in exe:
            return 0, "clang version 19.1.7\n", ""
        if "cmake" in exe:
            return 0, "cmake version 3.31.5\n", ""
        if "ninja" in exe:
            return 0, "1.12.1\n", ""
        if "ffmpeg" in exe:
            return 0, "ffmpeg version 7.1 Copyright\n", ""
        return 1, "", "unknown"

    def test_windows_reports_the_tools_build_will_use(self) -> None:
        # on a real Windows host the doctor takes clang++ / cmake / ninja from runner.find_windows_toolchain()
        from gowc_harness import runner

        build_tools = {
            "clang++": r"D:\tc\bin\clang++.exe",
            "cmake": r"D:\tc\bin\cmake.exe",
            "ninja": r"D:\tc\bin\ninja.exe",
        }
        seen: list[str] = []

        def run_cmd(cmd, timeout):
            seen.append(cmd[0])
            return self._run_cmd_versions(cmd, timeout)

        env = {"GOWC_HARNESS_MSYS2": str(self.msys), "MSYSTEM": "CLANG64"}
        with mock.patch.object(doctor.os, "name", "nt"), mock.patch.object(
            runner, "find_windows_toolchain", return_value={"ok": True, "bin_dir": r"D:\tc\bin", "tools": build_tools}
        ):
            doctor._windows_checks(env=env, which=lambda _n: None, run_cmd=run_cmd, probe_d3d12=None)
        for tool in ("clang++", "cmake", "ninja"):
            self.assertIn(build_tools[tool], seen)

    def test_windows_all_ok_and_no_linux_checks(self) -> None:
        env = {
            "GOWC_HARNESS_MSYS2": str(self.msys),
            "MSYSTEM": "CLANG64",
            "GOWC_HARNESS_DISC": str(self.disc),
        }
        report = doctor.run_doctor(
            platform="win32",
            python_version=(3, 12, 4),
            repo_root=self.repo,
            env=env,
            home=self.home,
            which=lambda name: "C:\\Tools\\ffmpeg.exe" if name == "ffmpeg" else None,
            disk_usage=_disk_gb(80.0),
            run_cmd=self._run_cmd_versions,
            is_port_listening=lambda _p: False,
            probe_d3d12=lambda: {"available": True, "dll": True, "feature_level": "12_0"},
            windows_msys2_roots=[self.msys],
        )

        self.assertTrue(report["ok"])
        self.assertEqual(report["platform"], "windows")
        self.assertEqual(report["summary"]["missing"], 0)
        self.assertEqual(report["summary"]["warning"], 0)

        checks = _by_id(report)
        # Linux-only checks must NOT appear on Windows.
        for linux_id in ("podman", "gamescope", "umu_proton", "wine_prefix"):
            self.assertNotIn(linux_id, checks)

        self.assertEqual(checks["msys2_clang64"]["status"], "ok")
        self.assertIn("active CLANG64 shell", checks["msys2_clang64"]["detail"])
        self.assertEqual(checks["windows_toolchain"]["status"], "ok")
        self.assertIn("clang++ 19.1.7", checks["windows_toolchain"]["detail"])
        self.assertIn("zlib (libz.a)", checks["windows_toolchain"]["detail"])
        self.assertEqual(checks["d3d12_gpu"]["status"], "ok")
        self.assertEqual(checks["game_copy"]["status"], "ok")
        self.assertEqual(checks["built_exes"]["status"], "ok")
        self.assertEqual(checks["ffmpeg"]["status"], "ok")
        self.assertEqual(checks["mcp_config"]["status"], "ok")

        text = doctor.format_report(report)
        self.assertIn("gowc-harness doctor (windows)", text)
        self.assertIn("(ready)", text)

    def test_windows_missing_msys2_and_tools_and_d3d12_variants(self) -> None:
        # 1. No MSYS2, no tools, no disc, d3d12.dll missing
        report = doctor.run_doctor(
            platform="win32",
            python_version=(3, 11, 0),
            repo_root=self.repo,
            env={},
            home=self.home,
            which=lambda _n: None,
            disk_usage=_disk_gb(10.0),
            run_cmd=self._run_cmd_versions,
            is_port_listening=lambda _p: False,
            probe_d3d12=lambda: {"available": False, "dll": False},
            windows_msys2_roots=[],
        )
        self.assertFalse(report["ok"])
        checks = _by_id(report)
        self.assertEqual(checks["msys2_clang64"]["status"], "missing")
        self.assertIn("msys2.org", checks["msys2_clang64"]["fix"])
        self.assertEqual(checks["windows_toolchain"]["status"], "missing")
        for pkg in (
            "mingw-w64-clang-x86_64-clang",
            "mingw-w64-clang-x86_64-cmake",
            "mingw-w64-clang-x86_64-ninja",
            "mingw-w64-clang-x86_64-zlib",
        ):
            self.assertIn(pkg, checks["windows_toolchain"]["fix"])
        self.assertEqual(checks["d3d12_gpu"]["status"], "missing")
        self.assertEqual(checks["game_copy"]["status"], "missing")

        # 2. MSYS2 with wrong shell (MINGW64), partial packages (missing ninja & zlib), D3D12 skipped (None)
        msys_partial = self.root / "msys_partial"
        _make_fake_msys2(msys_partial, tools=("clang++", "cmake"), with_zlib_header=False, with_zlib_static=False)
        report2 = doctor.run_doctor(
            platform="win32",
            python_version=(3, 11, 0),
            repo_root=self.repo,
            env={"GOWC_HARNESS_MSYS2": str(msys_partial), "MSYSTEM": "MINGW64", "GOWC_HARNESS_DISC": str(self.disc)},
            home=self.home,
            which=lambda _n: None,
            disk_usage=_disk_gb(10.0),
            run_cmd=self._run_cmd_versions,
            is_port_listening=lambda _p: False,
            probe_d3d12=lambda: None,
            windows_msys2_roots=[msys_partial],
        )
        checks2 = _by_id(report2)
        self.assertEqual(checks2["msys2_clang64"]["status"], "warning")
        self.assertIn("MINGW64", checks2["msys2_clang64"]["detail"])
        self.assertEqual(checks2["windows_toolchain"]["status"], "missing")
        self.assertIn("mingw-w64-clang-x86_64-ninja", checks2["windows_toolchain"]["fix"])
        self.assertIn("mingw-w64-clang-x86_64-zlib", checks2["windows_toolchain"]["fix"])
        self.assertNotIn("mingw-w64-clang-x86_64-clang", checks2["windows_toolchain"]["fix"])
        self.assertNotIn("d3d12_gpu", checks2)

        # 3. Windows disc discovered via %LOCALAPPDATA%\gowc-pc\game\gowc.ini + D3D12 driver warning
        local_app = self.root / "LocalAppData"
        ini_dir = local_app / "gowc-pc" / "game"
        ini_dir.mkdir(parents=True)
        (ini_dir / "gowc.ini").write_text(f"disc={self.disc}\r\n", encoding="utf-8")
        report3 = doctor.run_doctor(
            platform="win32",
            python_version=(3, 12, 0),
            repo_root=self.repo,
            env={"GOWC_HARNESS_MSYS2": str(self.msys), "LOCALAPPDATA": str(local_app)},
            home=self.home,
            which=lambda _n: None,
            disk_usage=_disk_gb(10.0),
            run_cmd=self._run_cmd_versions,
            is_port_listening=lambda _p: False,
            probe_d3d12=lambda: {"available": False, "dll": True, "hresult": -2005270524},
            windows_msys2_roots=[self.msys],
        )
        self.assertTrue(report3["ok"])
        checks3 = _by_id(report3)
        self.assertEqual(checks3["game_copy"]["status"], "ok")
        self.assertEqual(checks3["d3d12_gpu"]["status"], "warning")


# ---------------------------------------------------------------------------
# Linux tests
# ---------------------------------------------------------------------------


class TestDoctorLinux(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.repo = self.root / "repo"
        self.home = self.root / "home"
        self.disc = self.root / "BCUS98229"
        self.home.mkdir()
        _make_fake_repo(self.repo, with_exes=True)
        _make_fake_disc(self.disc)

        # Fake GE-Proton under home
        self.proton_dir = self.home / ".local" / "share" / "Steam" / "compatibilitytools.d" / "GE-Proton9-25"
        self.proton_dir.mkdir(parents=True)
        (self.proton_dir / "proton").write_text("#!/bin/sh\n", encoding="utf-8")

        # Fake initialized harness prefix
        self.prefix_dir = self.repo / "build" / "harness" / "prefix"
        self.prefix_dir.mkdir(parents=True)
        (self.prefix_dir / "system.reg").write_text("WINE REGISTRY\n", encoding="utf-8")

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_linux_all_ok_and_no_windows_checks(self) -> None:
        bins = {
            "podman": "/usr/bin/podman",
            "gamescope": "/usr/bin/gamescope",
            "umu-run": "/usr/bin/umu-run",
            "ffmpeg": "/usr/bin/ffmpeg",
        }

        def _run_cmd(cmd, _timeout):
            if cmd[:3] == ["/usr/bin/podman", "image", "exists"]:
                return (0, "", "") if cmd[3] == "gowc-harness-builder" else (1, "", "")
            if cmd[0] == "/usr/bin/ffmpeg":
                return 0, "ffmpeg version 6.1.1\n", ""
            return 1, "", ""

        report = doctor.run_doctor(
            platform="linux",
            python_version=(3, 12, 3),
            repo_root=self.repo,
            env={"GOWC_HARNESS_DISC": str(self.disc)},
            home=self.home,
            which=bins.get,
            disk_usage=_disk_gb(120.0),
            run_cmd=_run_cmd,
            is_port_listening=lambda _p: False,
        )

        self.assertTrue(report["ok"])
        self.assertEqual(report["platform"], "linux")
        self.assertEqual(report["summary"]["missing"], 0)
        self.assertEqual(report["summary"]["warning"], 0)

        checks = _by_id(report)
        # Windows-only checks must NOT appear on Linux.
        for win_id in ("msys2_clang64", "windows_toolchain", "d3d12_gpu"):
            self.assertNotIn(win_id, checks)

        self.assertEqual(checks["podman"]["status"], "ok")
        self.assertEqual(checks["gamescope"]["status"], "ok")
        self.assertEqual(checks["umu_proton"]["status"], "ok")
        self.assertIn("GE-Proton9-25", checks["umu_proton"]["detail"])
        self.assertEqual(checks["wine_prefix"]["status"], "ok")

    def test_linux_fallbacks_and_missing_states(self) -> None:
        # Base image present (localhost/gowc-cpp-builder), xvfb-run only, direct Proton (no umu-run),
        # uninitialized prefix.
        (self.prefix_dir / "system.reg").unlink()
        bins = {
            "podman": "/usr/bin/podman",
            "xvfb-run": "/usr/bin/xvfb-run",
        }

        def _run_cmd(cmd, _timeout):
            if cmd[:3] == ["/usr/bin/podman", "image", "exists"]:
                return (0, "", "") if cmd[3] == "localhost/gowc-cpp-builder" else (1, "", "")
            return 1, "", ""

        report = doctor.run_doctor(
            platform="linux",
            python_version=(3, 11, 5),
            repo_root=self.repo,
            env={"GOWC_HARNESS_DISC": str(self.disc)},
            home=self.home,
            which=bins.get,
            disk_usage=_disk_gb(30.0),
            run_cmd=_run_cmd,
            is_port_listening=lambda _p: False,
        )
        self.assertTrue(report["ok"])
        checks = _by_id(report)
        self.assertEqual(checks["podman"]["status"], "warning")
        self.assertIn("localhost/gowc-cpp-builder", checks["podman"]["detail"])
        self.assertEqual(checks["gamescope"]["status"], "warning")
        self.assertIn("xvfb-run", checks["gamescope"]["detail"])
        self.assertEqual(checks["umu_proton"]["status"], "warning")
        self.assertIn("direct Proton", checks["umu_proton"]["detail"])
        self.assertEqual(checks["wine_prefix"]["status"], "warning")

        # Now missing podman, missing umu-run + Proton, and prefix illegally set to player's install prefix.
        empty_home = self.root / "empty_home"
        empty_home.mkdir()
        player_prefix = empty_home / ".local" / "share" / "gowc-pc" / "prefix"
        report2 = doctor.run_doctor(
            platform="linux",
            python_version=(3, 11, 5),
            repo_root=self.repo,
            env={"GOWC_HARNESS_DISC": str(self.disc), "GOWC_HARNESS_PREFIX": str(player_prefix)},
            home=empty_home,
            which=lambda _n: None,
            disk_usage=_disk_gb(30.0),
            run_cmd=lambda _c, _t: (1, "", ""),
            is_port_listening=lambda _p: False,
        )
        self.assertFalse(report2["ok"])
        checks2 = _by_id(report2)
        self.assertEqual(checks2["podman"]["status"], "missing")
        self.assertEqual(checks2["umu_proton"]["status"], "missing")
        self.assertEqual(checks2["wine_prefix"]["status"], "missing")


# ---------------------------------------------------------------------------
# Common checks: disc validation, exes, disk, port, Python, --live, CLI, MCP
# ---------------------------------------------------------------------------


class TestDoctorCommonAndIntegrations(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.repo = self.root / "repo"
        self.home = self.root / "home"
        self.home.mkdir()
        _make_fake_repo(self.repo, with_exes=True)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_disc_validation_iso_split_encrypted_region_missing(self) -> None:
        # 1. Valid ISO 9660 copy
        iso_ok = self.root / "gowc.iso"
        _make_fake_iso(iso_ok, title_id="BCUS98229")
        insp = doctor._inspect_disc_copy(iso_ok)
        self.assertTrue(insp["valid"], insp)
        self.assertEqual(insp["kind"], "iso")
        self.assertEqual(insp["title_id"], "BCUS98229")

        # 2. Encrypted ISO
        iso_enc = self.root / "enc.iso"
        _make_fake_iso(iso_enc, encrypted=True)
        insp_enc = doctor._inspect_disc_copy(iso_enc)
        self.assertFalse(insp_enc["valid"])
        self.assertTrue(insp_enc.get("encrypted"))

        # 3. Corrupt ISO
        iso_bad = self.root / "bad.iso"
        iso_bad.write_bytes(b"not an iso" * 10)
        insp_bad = doctor._inspect_disc_copy(iso_bad)
        self.assertFalse(insp_bad["valid"])

        # 4. FAT32 split .psarc.66600 folder dump
        split_disc = self.root / "split_disc"
        _make_fake_disc(split_disc, split_fat32=True)
        insp_split = doctor._inspect_disc_copy(split_disc)
        self.assertTrue(insp_split["valid"], insp_split)
        self.assertTrue(insp_split.get("split_fat32"))

        # 5. Missing gow2.psarc
        incomplete = self.root / "incomplete"
        _make_fake_disc(incomplete, omit_gow2_psarc=True)
        insp_inc = doctor._inspect_disc_copy(incomplete)
        self.assertFalse(insp_inc["valid"])
        self.assertIn("PS3_GAME/USRDIR/GOW2/exec/gow2.psarc", insp_inc["missing"])

        # 6. Non-US region produces warning
        eu_disc = self.root / "BCES00791"
        _make_fake_disc(eu_disc, title_id="BCES00791")
        chk = doctor._check_game_copy(
            repo_root=self.repo,
            env={"GOWC_HARNESS_DISC": str(eu_disc)},
            is_windows=True,
            home=self.home,
            runner_mod=doctor._default_runner,
        )
        self.assertEqual(chk["status"], "warning")
        self.assertIn("BCES00791", chk["detail"])

    def test_common_checks_python_repo_exes_disk_port_mcp(self) -> None:
        # Old Python
        self.assertEqual(doctor._check_python((3, 8, 18))["status"], "missing")
        self.assertEqual(doctor._check_python((3, 9, 0))["status"], "ok")

        # Missing repo files
        empty_repo = self.root / "empty_repo"
        empty_repo.mkdir()
        self.assertEqual(doctor._check_repo_layout(empty_repo)["status"], "missing")

        # Stale exes vs unbuilt exes
        stale_repo = self.root / "stale_repo"
        _make_fake_repo(stale_repo, with_exes=True, stale_exe=True)
        stale_chk = doctor._check_built_exes(stale_repo, is_windows=False)
        self.assertEqual(stale_chk["status"], "warning")
        self.assertIn("stale:", stale_chk["detail"])
        self.assertIn("src/gow1/main.cpp", stale_chk["detail"])

        unbuilt_repo = self.root / "unbuilt_repo"
        _make_fake_repo(unbuilt_repo, with_exes=False)
        unbuilt_chk = doctor._check_built_exes(unbuilt_repo, is_windows=True)
        self.assertEqual(unbuilt_chk["status"], "warning")
        self.assertIn("gowc-harness.cmd build", unbuilt_chk["fix"])

        # Disk thresholds
        self.assertEqual(doctor._check_disk_space(self.repo, _disk_gb(1.0))["status"], "missing")
        self.assertEqual(doctor._check_disk_space(self.repo, _disk_gb(3.5))["status"], "warning")
        self.assertEqual(doctor._check_disk_space(self.repo, _disk_gb(20.0))["status"], "ok")

        # Busy port (tracked vs untracked)
        fake_runner = types.SimpleNamespace(
            running=lambda port=28771: {"alive": True, "game": "gow1", "pid": 4242}
        )
        p_tracked = doctor._check_default_port(
            28771, is_port_listening_fn=lambda _p: True, runner_mod=fake_runner
        )
        self.assertEqual(p_tracked["status"], "warning")
        self.assertIn("gow1", p_tracked["detail"])
        self.assertIn("stop", p_tracked["fix"])

        p_untracked = doctor._check_default_port(
            28771,
            is_port_listening_fn=lambda _p: True,
            runner_mod=types.SimpleNamespace(running=lambda port=28771: None),
        )
        self.assertEqual(p_untracked["status"], "warning")
        self.assertIn("another process", p_untracked["detail"])

        # Missing .mcp.json
        (self.repo / ".mcp.json").unlink()
        self.assertEqual(doctor._check_mcp_config(self.repo)["status"], "warning")

    def test_live_check_success_failure_and_missing_exe(self) -> None:
        calls: list[tuple[str, dict]] = []

        def _launch(**kwargs):
            calls.append(("launch", kwargs))
            return {"pid": 123, "port": kwargs["port"], "game": kwargs["game"]}

        def _stop(port=28771, force=False):
            calls.append(("stop", {"port": port, "force": force}))
            return True

        fake_runner = types.SimpleNamespace(launch=_launch, stop=_stop)
        chk = doctor._check_live_launch(
            repo_root=self.repo,
            is_windows=False,
            runner_mod=fake_runner,
            live_port=28812,
            live_timeout=30.0,
        )
        self.assertEqual(chk["status"], "ok")
        self.assertEqual(chk["info"]["port"], 28812)
        self.assertEqual([c[0] for c in calls], ["launch", "stop"])
        self.assertTrue(calls[0][1]["headless"])
        self.assertTrue(calls[0][1]["wait"])
        self.assertEqual(calls[0][1]["game"], "gow1")

        # Launch failure still triggers stop cleanup
        calls.clear()

        def _boom(**_kwargs):
            raise RuntimeError("boom on boot")

        fake_runner_fail = types.SimpleNamespace(launch=_boom, stop=_stop)
        chk_fail = doctor._check_live_launch(
            repo_root=self.repo,
            is_windows=False,
            runner_mod=fake_runner_fail,
            live_port=28812,
            live_timeout=30.0,
        )
        self.assertEqual(chk_fail["status"], "missing")
        self.assertIn("boom on boot", chk_fail["detail"])
        self.assertEqual(calls[-1], ("stop", {"port": 28812, "force": True}))

        # Missing gow1.exe fails without calling launch
        (self.repo / "build" / "harness" / "cmake" / "gow1.exe").unlink()
        calls.clear()
        chk_no_exe = doctor._check_live_launch(
            repo_root=self.repo,
            is_windows=False,
            runner_mod=fake_runner,
            live_port=28812,
            live_timeout=30.0,
        )
        self.assertEqual(chk_no_exe["status"], "missing")
        self.assertEqual(calls, [])

    def test_cli_text_json_and_exit_codes(self) -> None:
        ok_report = {
            "ok": True,
            "platform": "windows",
            "summary": {"ok": 1, "warning": 0, "missing": 0, "total": 1},
            "checks": [
                {"id": "python", "name": "Python version", "status": "ok", "detail": "Python 3.12", "fix": None, "platform": "common"}
            ],
        }
        fail_report = {
            "ok": False,
            "platform": "windows",
            "summary": {"ok": 0, "warning": 0, "missing": 1, "total": 1},
            "checks": [
                {
                    "id": "game_copy",
                    "name": "PS3 game copy",
                    "status": "missing",
                    "detail": "not configured",
                    "fix": "Set GOWC_HARNESS_DISC",
                    "platform": "common",
                }
            ],
        }

        def _run_cli(argv: list[str], report: dict) -> tuple[int, str, str]:
            out = io.StringIO()
            err = io.StringIO()
            with mock.patch.object(doctor, "run_doctor", return_value=report) as m_run:
                with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                    rc = cli.main(argv)
            return rc, out.getvalue(), err.getvalue(), m_run

        rc, out, _, m_run = _run_cli(["doctor"], ok_report)
        self.assertEqual(rc, 0)
        self.assertIn("gowc-harness doctor (windows)", out)
        self.assertIn("[ok]", out)
        m_run.assert_called_once_with(live=False, live_port=None, live_timeout=180.0)

        rc, out, _, _ = _run_cli(["doctor"], fail_report)
        self.assertEqual(rc, 1)
        self.assertIn("[missing]", out)
        self.assertIn("fix: Set GOWC_HARNESS_DISC", out)

        rc, out, _, m_run = _run_cli(["doctor", "--json", "--live", "--live-port", "28812"], ok_report)
        self.assertEqual(rc, 0)
        self.assertEqual(json.loads(out)["platform"], "windows")
        m_run.assert_called_once_with(live=True, live_port=28812, live_timeout=180.0)

        rc, out, _, _ = _run_cli(["doctor", "--json"], fail_report)
        self.assertEqual(rc, 1)
        self.assertFalse(json.loads(out)["ok"])

        # Invalid port -> usage error (exit 2)
        out = io.StringIO()
        err = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = cli.main(["doctor", "--live-port", "70000"])
        self.assertEqual(rc, 2)

    def test_mcp_gowc_doctor(self) -> None:
        fake_report = {
            "ok": True,
            "platform": "linux",
            "summary": {"ok": 2, "warning": 0, "missing": 0, "total": 2},
            "checks": [
                {"id": "python", "name": "Python version", "status": "ok", "detail": "Python 3.12", "fix": None, "platform": "common"}
            ],
        }
        server = HarnessMCPServer(repo_root=str(self.repo))
        with mock.patch.object(doctor, "run_doctor", return_value=fake_report) as m_run:
            in_buf = io.StringIO(
                json.dumps(
                    {
                        "jsonrpc": "2.0",
                        "id": 1,
                        "method": "tools/call",
                        "params": {
                            "name": "gowc_doctor",
                            "arguments": {"live": True, "live_port": 28812, "timeout": 60},
                        },
                    }
                )
                + "\n"
            )
            out_buf = io.StringIO()
            server.serve(in_buf, out_buf)

        reply = json.loads(out_buf.getvalue().splitlines()[0])
        result = reply["result"]
        self.assertFalse(result["isError"])
        payload = json.loads(result["content"][0]["text"])
        self.assertTrue(payload["ok"])
        self.assertEqual(payload["platform"], "linux")
        m_run.assert_called_once()
        kwargs = m_run.call_args.kwargs
        self.assertTrue(kwargs["live"])
        self.assertEqual(kwargs["live_port"], 28812)
        self.assertEqual(kwargs["live_timeout"], 60.0)


if __name__ == "__main__":
    unittest.main()
