"""Unit tests for the Windows host branches of runner.py (toolchain, build, launch, process identity, stop).

The Windows platform functions (kernel32, msvcrt, CreateProcess flags, the MSYS2 tools) are faked, so these run on
any host. The real thing was checked by running the Windows host side under Wine (docs/AGENT_HARNESS.md: Windows).
"""
from __future__ import annotations

import ctypes
import errno
import io
import json
import os
import subprocess
import sys
import types
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from unittest import mock

HARNESS_ROOT = Path(__file__).resolve().parents[1]
for _p in (HARNESS_ROOT, Path(__file__).resolve().parent):
    if str(_p) not in sys.path:
        sys.path.insert(0, str(_p))

from gowc_harness import runner  # noqa: E402
from test_runner import _IsolatedHarnessTestCase, _free_port  # noqa: E402

MINGW = "x86_64-w64-windows-gnu"


def _touch(path: Path) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"")
    return path


def _msys2_root(base: Path, *, cmake: bool = True, ninja: bool = True, zlib: bool = True) -> Path:
    """A fake MSYS2 install: <base>/clang64/bin/{clang++,cmake,ninja,windres}.exe and clang64/lib/libz.a."""
    bin_dir = base / "clang64" / "bin"
    _touch(bin_dir / "clang++.exe")
    _touch(bin_dir / "windres.exe")
    if cmake:
        _touch(bin_dir / "cmake.exe")
    if ninja:
        _touch(bin_dir / "ninja.exe")
    if zlib:
        _touch(base / "clang64" / "lib" / "libz.a")
    return bin_dir


class TestFindWindowsToolchain(_IsolatedHarnessTestCase):
    def _find(self, env: dict, target: str | None = MINGW, which=None) -> dict:
        with mock.patch.object(runner, "_clang_target", return_value=target) as tgt, mock.patch.object(
            runner, "_msys2_roots", return_value=[str(self.tmp / "nowhere")]
        ), mock.patch.object(runner.shutil, "which", side_effect=which or (lambda name, path=None: None)):
            res = runner.find_windows_toolchain(env)
        self._target_calls = tgt.call_args_list
        return res

    def test_override_bin_dir(self) -> None:
        bin_dir = _msys2_root(self.tmp / "msys64")
        res = self._find({"GOWC_HARNESS_TOOLCHAIN": str(bin_dir)})
        self.assertTrue(res["ok"], res)
        self.assertEqual(res["source"], "GOWC_HARNESS_TOOLCHAIN")
        self.assertEqual(res["bin_dir"], str(bin_dir))
        self.assertEqual(res["tools"]["clang++"], str(bin_dir / "clang++.exe"))
        self.assertEqual(res["tools"]["cmake"], str(bin_dir / "cmake.exe"))
        self.assertEqual(res["tools"]["ninja"], str(bin_dir / "ninja.exe"))
        self.assertEqual(res["tools"]["windres"], str(bin_dir / "windres.exe"))
        self.assertEqual(res["tools"]["zlib"], str(self.tmp / "msys64" / "clang64" / "lib" / "libz.a"))
        self.assertEqual(res["target"], MINGW)
        self.assertEqual(res["missing"], [])
        self.assertIsNone(res["error"])

    def test_override_msys2_root_and_clang64_prefix(self) -> None:
        bin_dir = _msys2_root(self.tmp / "msys64")
        for given in (self.tmp / "msys64", self.tmp / "msys64" / "clang64"):
            res = self._find({"GOWC_HARNESS_TOOLCHAIN": str(given)})
            self.assertTrue(res["ok"], res)
            self.assertEqual(os.path.normpath(res["bin_dir"]), str(bin_dir))

    def test_override_without_clang_fails_without_falling_back(self) -> None:
        _msys2_root(self.tmp / "elsewhere")
        res = self._find(
            {"GOWC_HARNESS_TOOLCHAIN": str(self.tmp / "empty"), "PATH": "x"},
            which=lambda name, path=None: str(self.tmp / "elsewhere" / "clang64" / "bin" / f"{name}.exe"),
        )
        self.assertFalse(res["ok"])
        self.assertIn("GOWC_HARNESS_TOOLCHAIN", res["error"])
        self.assertIn("pacman -S", res["error"])
        self.assertIsNone(res["bin_dir"])

    def test_path_clang_for_mingw_with_cmake_and_ninja_from_path(self) -> None:
        llvm = self.tmp / "llvm-mingw" / "bin"
        _touch(llvm / "clang++.exe")
        _touch(self.tmp / "llvm-mingw" / "x86_64-w64-mingw32" / "lib" / "libz.a")
        tools = {"clang++": llvm / "clang++.exe", "cmake": self.tmp / "CMake" / "cmake.exe",
                 "ninja": self.tmp / "ninja" / "ninja.exe"}
        res = self._find(
            {"PATH": "somewhere"}, which=lambda name, path=None: str(tools[name]) if name in tools else None
        )
        self.assertTrue(res["ok"], res)
        self.assertEqual(res["source"], "PATH")
        self.assertEqual(res["tools"]["cmake"], str(tools["cmake"]))
        self.assertEqual(res["tools"]["ninja"], str(tools["ninja"]))
        self.assertIsNone(res["tools"]["windres"])  # optional: CMake looks for one itself

    def test_msvc_clang_on_path_is_skipped_for_msys2(self) -> None:
        bin_dir = _msys2_root(self.tmp / "msys64")
        msvc_clang = self.tmp / "LLVM" / "bin" / "clang++.exe"

        def target(clang: str) -> str:
            return "x86_64-pc-windows-msvc" if clang == str(msvc_clang) else MINGW

        with mock.patch.object(runner, "_clang_target", side_effect=target), mock.patch.object(
            runner, "_msys2_roots", return_value=[str(self.tmp / "msys64")]
        ), mock.patch.object(
            runner.shutil, "which", side_effect=lambda name, path=None: str(msvc_clang) if name == "clang++" else None
        ):
            res = runner.find_windows_toolchain({"PATH": "x"})
        self.assertTrue(res["ok"], res)
        self.assertEqual(res["source"], "msys2")
        self.assertEqual(res["bin_dir"], str(bin_dir))
        self.assertTrue(any("x86_64-pc-windows-msvc" in n for n in res["notes"]), res["notes"])

    def test_missing_ninja_and_zlib_names_the_packages(self) -> None:
        bin_dir = _msys2_root(self.tmp / "msys64", ninja=False, zlib=False)
        res = self._find({"GOWC_HARNESS_TOOLCHAIN": str(bin_dir)})
        self.assertFalse(res["ok"])
        self.assertEqual(res["missing"], ["ninja", "zlib"])
        self.assertIn("mingw-w64-clang-x86_64-ninja", res["error"])
        self.assertIn("mingw-w64-clang-x86_64-zlib", res["error"])
        self.assertNotIn("mingw-w64-clang-x86_64-cmake", res["error"])

    def test_override_clang_for_another_target_is_an_error(self) -> None:
        bin_dir = _msys2_root(self.tmp / "msys64")
        res = self._find({"GOWC_HARNESS_TOOLCHAIN": str(bin_dir)}, target="x86_64-pc-windows-msvc")
        self.assertFalse(res["ok"])
        self.assertIn("x86_64-pc-windows-msvc", res["error"])

    def test_nothing_found_says_what_to_install(self) -> None:
        res = self._find({"PATH": "x"})
        self.assertFalse(res["ok"])
        self.assertEqual(res["missing"], ["clang++", "cmake", "ninja", "zlib"])
        self.assertIn("https://www.msys2.org/", res["error"])
        self.assertIn(str(self.tmp / "nowhere"), res["error"])

    def test_default_msys2_roots(self) -> None:
        roots = runner._msys2_roots({"SystemDrive": "D:", "USERPROFILE": "C:\\Users\\dev"})
        self.assertEqual(roots[:3], ["C:\\msys64", "D:\\msys64", "C:\\tools\\msys64"])
        self.assertTrue(roots[3].endswith(os.path.join("scoop", "apps", "msys2", "current")))

    def test_clang_target_runs_dumpmachine(self) -> None:
        done = subprocess.CompletedProcess(["clang++", "-dumpmachine"], 0, stdout=b"x86_64-w64-windows-gnu\r\n")
        with mock.patch.object(runner.subprocess, "run", return_value=done) as run:
            self.assertEqual(runner._clang_target("clang++"), MINGW)
        self.assertEqual(run.call_args.args[0], ["clang++", "-dumpmachine"])
        with mock.patch.object(runner.subprocess, "run", side_effect=OSError("nope")):
            self.assertIsNone(runner._clang_target("clang++"))


class TestWindowsBuild(_IsolatedHarnessTestCase):
    def _toolchain(self) -> dict:
        bin_dir = _msys2_root(self.tmp / "msys64")
        with mock.patch.object(runner, "_clang_target", return_value=MINGW):
            tc = runner.find_windows_toolchain({"GOWC_HARNESS_TOOLCHAIN": str(bin_dir)})
        self.assertTrue(tc["ok"], tc)
        return tc

    def test_commands_configure_with_ninja_and_forward_slashes(self) -> None:
        tc = self._toolchain()
        tc["tools"]["clang++"] = "C:\\msys64\\clang64\\bin\\clang++.exe"
        configure, build_cmd, env = runner.windows_build_commands(tc, ["gow1", "gow2"], jobs=8, verbose=True)
        self.assertIsNotNone(configure)
        self.assertEqual(configure[0], tc["tools"]["cmake"])
        self.assertIn("Ninja", configure)
        self.assertIn("-DCMAKE_CXX_COMPILER=C:/msys64/clang64/bin/clang++.exe", configure)
        self.assertIn("-DCMAKE_BUILD_TYPE=RelWithDebInfo", configure)
        # the game sources include what they use: no forced includes
        self.assertFalse(any(a.startswith("-DCMAKE_CXX_FLAGS=") for a in configure))
        self.assertTrue(any(a.startswith("-DCMAKE_MAKE_PROGRAM=") and "ninja.exe" in a for a in configure))
        self.assertTrue(any(a.startswith("-DCMAKE_RC_COMPILER=") and "windres.exe" in a for a in configure))
        self.assertEqual(configure[configure.index("-B") + 1], str(self.cmake_dir))
        self.assertEqual(
            build_cmd, [tc["tools"]["cmake"], "--build", str(self.cmake_dir), "--target", "gow1", "gow2", "-j", "8",
                        "--verbose"]
        )
        path_key = next(k for k in env if k.upper() == "PATH")
        self.assertTrue(env[path_key].startswith(tc["bin_dir"] + os.pathsep))

    def test_no_configure_once_build_ninja_exists(self) -> None:
        tc = self._toolchain()
        _touch(self.cmake_dir / "build.ninja")
        configure, _, _ = runner.windows_build_commands(tc, ["gow1"])
        self.assertIsNone(configure)

    def test_build_on_windows_runs_configure_then_build(self) -> None:
        tc = self._toolchain()
        calls = []

        def fake_run(cmd, **kw):
            calls.append((cmd, kw))
            return subprocess.CompletedProcess(cmd, 0)

        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.object(
            runner, "find_windows_toolchain", return_value=tc
        ), mock.patch.object(runner.subprocess, "run", side_effect=fake_run), redirect_stderr(io.StringIO()):
            rc = runner.build(("gow1", "gamesel"))
        self.assertEqual(rc, 0)
        self.assertEqual(len(calls), 2)
        self.assertIn("-G", calls[0][0])
        self.assertEqual(calls[1][0][1:3], ["--build", str(self.cmake_dir)])
        for cmd, kw in calls:
            self.assertEqual(kw["cwd"], str(runner.REPO_ROOT))
            self.assertIn("env", kw)
            self.assertNotIn("build.sh", " ".join(cmd))

    def test_build_on_windows_stops_on_configure_failure(self) -> None:
        tc = self._toolchain()
        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.object(
            runner, "find_windows_toolchain", return_value=tc
        ), mock.patch.object(
            runner.subprocess, "run", return_value=subprocess.CompletedProcess([], 3)
        ) as run, redirect_stderr(io.StringIO()):
            self.assertEqual(runner.build("gow1"), 3)
        self.assertEqual(run.call_count, 1)

    def test_build_on_windows_without_toolchain_explains(self) -> None:
        missing = {"ok": False, "error": "No MSYS2 CLANG64 clang++ found. Install MSYS2"}
        err = io.StringIO()
        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.object(
            runner, "find_windows_toolchain", return_value=missing
        ), mock.patch.object(runner.subprocess, "run") as run, redirect_stderr(err):
            self.assertEqual(runner.build("gow1"), 2)
        run.assert_not_called()
        self.assertIn("Install MSYS2", err.getvalue())

    def test_build_on_windows_refuses_tree_configured_elsewhere(self) -> None:
        tc = self._toolchain()
        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "CMakeCache.txt").write_text(
            "CMAKE_HOME_DIRECTORY:INTERNAL=/src\n", encoding="utf-8"
        )
        err = io.StringIO()
        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.object(
            runner, "find_windows_toolchain", return_value=tc
        ), mock.patch.object(runner.subprocess, "run") as run, redirect_stderr(err):
            self.assertEqual(runner.build("gow1"), 2)
        run.assert_not_called()
        self.assertIn("/src", err.getvalue())
        self.assertIn("Delete", err.getvalue())


class TestWindowsLaunch(_IsolatedHarnessTestCase):
    def test_launch_cmd_offscreen_by_default(self) -> None:
        exe = self.tmp / "gow1.exe"
        cmd, env, meta = runner._build_windows_launch_cmd(
            run_exe=exe, headless=False, visible=False, game_env={"GOWC_HARNESS": "28811"}
        )
        self.assertEqual(cmd, [str(exe)])
        self.assertEqual(env["GOWC_OFFSCREEN"], "1")
        self.assertEqual(meta["display"], "offscreen-window")

    def test_launch_cmd_visible_headless_and_explicit_override(self) -> None:
        exe = self.tmp / "gow1.exe"
        _, env, meta = runner._build_windows_launch_cmd(run_exe=exe, headless=False, visible=True, game_env={})
        self.assertNotIn("GOWC_OFFSCREEN", env)
        self.assertEqual(meta["display"], "visible")
        _, env, meta = runner._build_windows_launch_cmd(run_exe=exe, headless=True, visible=False, game_env={})
        self.assertNotIn("GOWC_OFFSCREEN", env)
        self.assertEqual(meta["display"], "none")
        _, env, meta = runner._build_windows_launch_cmd(
            run_exe=exe, headless=False, visible=False, game_env={"GOWC_OFFSCREEN": "0"}
        )
        self.assertEqual(env["GOWC_OFFSCREEN"], "0")
        self.assertEqual(meta["display"], "visible")

    def test_creationflags_new_group_and_no_console(self) -> None:
        flags = runner.windows_creationflags()
        self.assertEqual(flags & 0x00000200, 0x00000200)  # CREATE_NEW_PROCESS_GROUP
        self.assertEqual(flags & 0x08000000, 0x08000000)  # CREATE_NO_WINDOW

    def test_launch_on_windows_runs_exe_directly_off_screen(self) -> None:
        _touch(self.cmake_dir / "gow1.exe")
        disc = self.tmp / "BCUS98229"
        disc.mkdir()
        port = _free_port()
        seen: dict = {}

        class FakeProc:
            pid = 4242

            def poll(self):
                return None

        def fake_popen(cmd, **kw):
            seen["cmd"], seen["kw"] = cmd, kw
            return FakeProc()

        caller_env = {"GOWC_HARNESS_DISC": str(disc), "GOWC_GOD": "1"}
        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.dict(
            os.environ, caller_env
        ), mock.patch.object(runner.subprocess, "Popen", side_effect=fake_popen), mock.patch.object(
            runner, "_get_proc_starttime", return_value=1234567
        ), mock.patch.object(runner, "_port_lock", side_effect=lambda port: _nullcontext()), mock.patch.object(
            runner, "_build_linux_launch_cmd", side_effect=AssertionError("Linux launch path on Windows")
        ):
            info = runner.launch("gow1", port=port, fixed_step=True, wait=False)
        runner._SPAWNED_PROCS.pop(4242, None)
        self.assertEqual(seen["cmd"], [str(runner._run_dir("gow1", port) / "gow1.exe")])
        kw = seen["kw"]
        self.assertEqual(kw["creationflags"], runner.windows_creationflags())
        self.assertNotIn("start_new_session", kw)
        self.assertEqual(kw["cwd"], str(runner._run_dir("gow1", port)))
        env = kw["env"]
        self.assertEqual(env["GOWC_HARNESS"], str(port))
        self.assertEqual(env["GOWC_OFFSCREEN"], "1")
        self.assertEqual(env["GOWC_FIXED_STEP"], "1")
        self.assertEqual(env["GOWC_MUTE"], "1")
        self.assertNotIn("GOWC_GOD", env)
        self.assertNotIn("GOWC_HARNESS_DISC", env)
        self.assertNotIn("WINEPREFIX", env)
        self.assertEqual(info["display"], "offscreen-window")
        state = json.loads(runner._state_path(port).read_text(encoding="utf-8"))
        self.assertEqual(state["pid"], 4242)
        self.assertEqual(state["proc_starttime"], 1234567)
        self.assertNotIn("pgid", state)
        self.assertNotIn("prefix", state)
        ini = (runner._run_dir("gow1", port) / "gowc.ini").read_bytes().decode("utf-8")
        self.assertIn(f"disc={disc}\r\n", ini)  # a Windows path is written as it is (no Z: mapping)
        settings = (runner._run_dir("gow1", port) / "settings.ini").read_text(encoding="utf-8")
        self.assertIn("WindowWidth=1280", settings)


class _nullcontext:
    def __enter__(self):
        return None

    def __exit__(self, *exc):
        return False


class TestWindowsDiscDiscovery(_IsolatedHarnessTestCase):
    def test_dev_build_gowc_ini_on_windows_before_launcher_ini(self) -> None:
        dev = self.tmp / "build" / "gowc.ini"
        dev.parent.mkdir(parents=True, exist_ok=True)
        dev.write_text("; mine\r\ndisc=D:\\PS3\\BCUS98229\r\nupdates=off\r\n", encoding="utf-8")
        launcher = self.tmp / "launcher" / "gowc.ini"
        launcher.parent.mkdir(parents=True)
        launcher.write_text("disc=E:\\Other\n", encoding="utf-8")
        with mock.patch.object(runner, "_is_windows", return_value=True):
            got = runner.discover_disc(env={}, local_config=self.local_cfg, launcher_ini=launcher)
        self.assertEqual(got, "D:\\PS3\\BCUS98229")
        # Linux hosts keep their order: the repo's build/gowc.ini is not read there
        with mock.patch.object(runner, "_is_windows", return_value=False):
            got = runner.discover_disc(env={}, local_config=self.local_cfg, launcher_ini=launcher)
        self.assertEqual(got, "E:\\Other")

    def test_relative_disc_is_relative_to_the_ini(self) -> None:
        ini = self.tmp / "game" / "gowc.ini"
        ini.parent.mkdir(parents=True)
        ini.write_text("disc=GOWC.iso\n", encoding="utf-8")
        self.assertEqual(runner._parse_gowc_ini_disc(ini), str(ini.parent / "GOWC.iso"))
        for kept in ("Z:\\run\\media\\GOWC", "/run/media/GOWC", "\\\\server\\share\\GOWC"):
            self.assertEqual(runner._resolve_ini_disc(kept, ini.parent), kept)

    def test_missing_disc_error_names_dev_ini_on_windows(self) -> None:
        with mock.patch.object(runner, "_is_windows", return_value=True):
            with self.assertRaises(RuntimeError) as cm:
                runner.discover_disc(env={}, local_config=self.local_cfg, launcher_ini=self.tmp / "none.ini")
        self.assertIn(str(self.tmp / "build" / "gowc.ini"), str(cm.exception))


class _FakeKernel32:
    """kernel32 for one process: pid, creation FILETIME, alive; records TerminateProcess calls."""

    def __init__(self, pid: int, creation: int, alive: bool = True, open_ok: bool = True) -> None:
        self.pid, self.creation, self.alive, self.open_ok = pid, creation, alive, open_ok
        self.opened: list[tuple[int, int]] = []
        self.terminated: list[int] = []
        self.closed = 0
        self.waited: list[int] = []

    def OpenProcess(self, access, inherit, pid):
        self.opened.append((access, pid))
        return 77 if self.open_ok and pid == self.pid else 0

    def GetExitCodeProcess(self, handle, code_ref):
        code_ref._obj.value = runner._STILL_ACTIVE if self.alive else 0
        return 1

    def GetProcessTimes(self, handle, creation_ref, *_):
        creation_ref._obj.dwHighDateTime = self.creation >> 32
        creation_ref._obj.dwLowDateTime = self.creation & 0xFFFFFFFF
        return 1

    def TerminateProcess(self, handle, code):
        self.terminated.append(handle)
        self.alive = False
        return 1

    def WaitForSingleObject(self, handle, ms):
        self.waited.append(ms)
        return 0

    def CloseHandle(self, handle):
        self.closed += 1
        return 1


@unittest.skipUnless(hasattr(ctypes, "byref"), "ctypes needed")
class TestWindowsProcessIdentity(_IsolatedHarnessTestCase):
    CREATION = 0x01DB_1234_5678_9ABC

    def _with(self, k32: _FakeKernel32):
        # (the msvcrt port lock has its own test below)
        return mock.patch.multiple(
            runner,
            _win_kernel32=mock.Mock(return_value=k32),
            _is_windows=mock.Mock(return_value=True),
            _port_lock=mock.Mock(side_effect=lambda port: _nullcontext()),
        )

    def test_creation_time_and_liveness(self) -> None:
        k32 = _FakeKernel32(500, self.CREATION)
        with self._with(k32):
            self.assertEqual(runner._get_proc_starttime(500), self.CREATION)
            self.assertTrue(runner._is_pid_alive(500))
            self.assertIsNone(runner._get_proc_starttime(501))
            self.assertFalse(runner._is_pid_alive(501))
            k32.alive = False
            self.assertIsNone(runner._get_proc_starttime(500))
            self.assertFalse(runner._is_pid_alive(500))
        self.assertEqual(k32.closed, 4)  # every handle opened was closed

    def test_terminate_verified_only_ends_the_same_process(self) -> None:
        k32 = _FakeKernel32(500, self.CREATION)
        with self._with(k32):
            self.assertFalse(runner._win_terminate_verified(500, self.CREATION + 1))
            self.assertEqual(k32.terminated, [])
            self.assertTrue(runner._win_terminate_verified(500, self.CREATION, timeout=2.0))
        self.assertEqual(k32.terminated, [77])
        self.assertEqual(k32.waited, [2000])
        access = k32.opened[-1][0]
        self.assertEqual(access & runner._PROCESS_TERMINATE, runner._PROCESS_TERMINATE)
        self.assertEqual(access & runner._SYNCHRONIZE, runner._SYNCHRONIZE)
        self.assertEqual(k32.closed, 2)

    def test_terminate_verified_when_process_is_gone(self) -> None:
        k32 = _FakeKernel32(500, self.CREATION, open_ok=False)
        with self._with(k32):
            self.assertFalse(runner._win_terminate_verified(500, self.CREATION))
        self.assertEqual(k32.terminated, [])

    def _state(self, port: int) -> None:
        runner._write_state(port, {"pid": 500, "proc_starttime": self.CREATION, "port": port, "game": "gow1",
                                   "run_dir": str(self.run_root / "gow1"), "started": 1.0})

    def test_stop_sends_quit_first_and_never_kills_when_it_exits(self) -> None:
        port = _free_port()
        self._state(port)
        k32 = _FakeKernel32(500, self.CREATION)

        def quit_ok(p, timeout=1.0):
            k32.alive = False
            return True

        with self._with(k32), mock.patch.object(runner, "_send_tcp_quit", side_effect=quit_ok), mock.patch.object(
            runner.subprocess, "run", side_effect=AssertionError("no taskkill")
        ), mock.patch.object(runner.os, "kill", side_effect=AssertionError("no os.kill")):
            self.assertTrue(runner.stop(port))
        self.assertEqual(k32.terminated, [])
        self.assertFalse(runner._state_path(port).exists())

    def test_stop_terminates_through_verified_handle_when_quit_fails(self) -> None:
        port = _free_port()
        self._state(port)
        k32 = _FakeKernel32(500, self.CREATION)
        with self._with(k32), mock.patch.object(runner, "_send_tcp_quit", return_value=False), mock.patch.object(
            runner.subprocess, "run", side_effect=AssertionError("no taskkill")
        ), mock.patch.object(runner.os, "kill", side_effect=AssertionError("no os.kill")):
            self.assertTrue(runner.stop(port))
        self.assertEqual(k32.terminated, [77])
        self.assertFalse(runner._state_path(port).exists())

    def test_force_stop_skips_quit(self) -> None:
        port = _free_port()
        self._state(port)
        k32 = _FakeKernel32(500, self.CREATION)
        with self._with(k32), mock.patch.object(runner, "_send_tcp_quit") as quit_, mock.patch.object(
            runner.os, "kill", side_effect=AssertionError("no os.kill")
        ):
            self.assertTrue(runner.stop(port, force=True))
        quit_.assert_not_called()
        self.assertEqual(k32.terminated, [77])

    def test_stop_leaves_a_reused_pid_alone(self) -> None:
        port = _free_port()
        self._state(port)
        k32 = _FakeKernel32(500, self.CREATION + 99)  # same PID, another process
        with self._with(k32), mock.patch.object(runner, "_send_tcp_quit") as quit_:
            self.assertFalse(runner.stop(port))
        quit_.assert_not_called()
        self.assertEqual(k32.terminated, [])
        self.assertFalse(runner._state_path(port).exists())


class TestWindowsPythonAndCrashTools(unittest.TestCase):
    @unittest.skipIf(hasattr(ctypes, "WinDLL"), "this Python has the Windows API")
    def test_python_without_windows_api_is_told_what_to_use(self) -> None:
        with self.assertRaises(RuntimeError) as cm:
            runner._win_kernel32()
        self.assertIn("native Windows Python", str(cm.exception))

    def test_crash_finds_msys2_addr2line_beside_the_toolchain(self) -> None:
        from gowc_harness import crash

        bin_dir = "C:\\msys64\\clang64\\bin"
        tc = {"bin_dir": bin_dir}

        def which(name, path=None):
            return f"{bin_dir}\\{name}.exe" if path == bin_dir and name == "llvm-addr2line" else None

        with mock.patch.dict(os.environ, {"GOWC_ADDR2LINE": ""}), mock.patch.object(
            crash.os, "name", "nt"
        ), mock.patch.object(crash.shutil, "which", side_effect=which), mock.patch.object(
            runner, "find_windows_toolchain", return_value=tc
        ):
            self.assertEqual(crash._find_addr2line(), f"{bin_dir}\\llvm-addr2line.exe")


class TestWindowsPortLock(_IsolatedHarnessTestCase):
    def test_msvcrt_lock_retries_while_held_and_unlocks(self) -> None:
        calls: list[tuple[int, int]] = []
        busy = [2]

        def locking(fd, mode, nbytes):
            calls.append((mode, nbytes))
            if mode == fake.LK_NBLCK and busy[0] > 0:
                busy[0] -= 1
                raise OSError(errno.EACCES, "locked")

        fake = types.SimpleNamespace(LK_NBLCK=2, LK_UNLCK=0, locking=locking)
        with mock.patch.object(runner, "_is_windows", return_value=True), mock.patch.dict(
            sys.modules, {"msvcrt": fake}
        ), mock.patch.object(runner.time, "sleep"):
            with runner._port_lock(28811):
                held = list(calls)
        self.assertEqual(held, [(2, 1)] * 3)
        self.assertEqual(calls[-1], (0, 1))
        self.assertEqual((self.build_root / "launch-28811.lock").read_bytes(), b"\x00")


if __name__ == "__main__":
    unittest.main()
