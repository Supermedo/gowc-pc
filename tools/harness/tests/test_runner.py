"""Unit tests for tools/harness/gowc_harness/runner.py (no game binaries required)."""
from __future__ import annotations

import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest import mock

HARNESS_ROOT = Path(__file__).resolve().parents[1]
if str(HARNESS_ROOT) not in sys.path:
    sys.path.insert(0, str(HARNESS_ROOT))

from gowc_harness import runner  # noqa: E402


def _free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


class _FakeHarnessServer:
    """Tiny TCP JSON-lines server implementing ping and quit."""

    def __init__(self, port: int, *, start_delay: float = 0.0, reply_pong: bool = True) -> None:
        self.port = port
        self.start_delay = start_delay
        self.reply_pong = reply_pong
        self.received: list[dict] = []
        self._stop = threading.Event()
        self._sock: socket.socket | None = None
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def _run(self) -> None:
        if self.start_delay > 0:
            if self._stop.wait(self.start_delay):
                return
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", self.port))
        srv.listen(5)
        srv.settimeout(0.1)
        self._sock = srv
        try:
            while not self._stop.is_set():
                try:
                    conn, _ = srv.accept()
                except socket.timeout:
                    continue
                except OSError:
                    break
                with conn:
                    conn.settimeout(1.0)
                    raw = b""
                    while b"\n" not in raw:
                        chunk = conn.recv(4096)
                        if not chunk:
                            break
                        raw += chunk
                    if not raw:
                        continue
                    msg = json.loads(raw.decode("utf-8").strip())
                    self.received.append(msg)
                    cmd = msg.get("cmd")
                    req_id = msg.get("id")
                    if cmd == "ping" and self.reply_pong:
                        reply = {"id": req_id, "ok": True, "pong": True}
                        conn.sendall((json.dumps(reply) + "\n").encode("utf-8"))
                    elif cmd == "quit":
                        reply = {"id": req_id, "ok": True}
                        conn.sendall((json.dumps(reply) + "\n").encode("utf-8"))
                        self._stop.set()
        finally:
            srv.close()

    def close(self) -> None:
        self._stop.set()
        if self._sock is not None:
            try:
                self._sock.close()
            except OSError:
                pass
        self._thread.join(timeout=2.0)


class _IsolatedHarnessTestCase(unittest.TestCase):
    """Redirect all runner paths to a temporary directory for complete isolation."""

    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_harness_test_")
        self.tmp = Path(self._tmp.name)
        self.build_root = self.tmp / "build" / "harness"
        self.cmake_dir = self.build_root / "cmake"
        self.run_root = self.build_root / "run"
        self.logs_dir = self.build_root / "logs"
        self.prefix_dir = self.build_root / "prefix"
        self.local_cfg = self.tmp / "harness.local.json"

        self._patches = [
            mock.patch.object(runner, "BUILD_ROOT", self.build_root),
            mock.patch.object(runner, "CMAKE_DIR", self.cmake_dir),
            mock.patch.object(runner, "RUN_ROOT", self.run_root),
            mock.patch.object(runner, "LOGS_DIR", self.logs_dir),
            mock.patch.object(runner, "DEFAULT_PREFIX_DIR", self.prefix_dir),
            mock.patch.object(runner, "LOCAL_CONFIG_PATH", self.local_cfg),
            mock.patch.object(runner, "DEV_GOWC_INI_PATH", self.tmp / "build" / "gowc.ini"),
        ]
        for p in self._patches:
            p.start()
        self._children: list[subprocess.Popen] = []

    def tearDown(self) -> None:
        for proc in self._children:
            if proc.poll() is None:
                try:
                    if sys.platform != "win32":
                        os.killpg(proc.pid, 9)
                    else:
                        proc.kill()
                except OSError:
                    pass
                try:
                    proc.wait(timeout=2.0)
                except subprocess.TimeoutExpired:
                    pass
            runner._SPAWNED_PROCS.pop(proc.pid, None)
        for p in reversed(self._patches):
            p.stop()
        self._tmp.cleanup()

    def _spawn_sleeper(
        self,
        code: str = "import time; time.sleep(60)",
        *,
        env: dict[str, str] | None = None,
    ) -> subprocess.Popen:
        kwargs: dict = {
            "stdin": subprocess.DEVNULL,
            "stdout": subprocess.DEVNULL,
            "stderr": subprocess.DEVNULL,
        }
        if env is not None:
            kwargs["env"] = env
        if sys.platform != "win32":
            kwargs["start_new_session"] = True
        proc = subprocess.Popen([sys.executable, "-c", code], **kwargs)
        self._children.append(proc)
        runner._SPAWNED_PROCS[proc.pid] = proc
        return proc

    def _make_state(self, proc: subprocess.Popen, port: int, **extra) -> dict:
        st = {
            "pid": proc.pid,
            "proc_starttime": runner._get_proc_starttime(proc.pid),
            "port": port,
            "game": "gow1",
            "run_dir": str(runner._run_dir("gow1", port)),
            "log": str(self.logs_dir / f"gow1-{port}.log"),
            "started": time.time(),
        }
        if sys.platform != "win32":
            st["pgid"] = proc.pid
        st.update(extra)
        return st


class TestDiscDiscovery(_IsolatedHarnessTestCase):
    def test_discovery_priority_order(self) -> None:
        ini_path = self.tmp / "launcher" / "gowc.ini"
        ini_path.parent.mkdir(parents=True)
        ini_path.write_text(
            "; comment\ndisc=Z:\\from\\launcher\\ini\nupdates=off\n",
            encoding="utf-8",
        )
        self.local_cfg.write_text(json.dumps({"disc": "/from/local/json"}), encoding="utf-8")

        # 1. Env var wins over local json and launcher ini.
        got = runner.discover_disc(
            env={"GOWC_HARNESS_DISC": "/from/env"},
            local_config=self.local_cfg,
            launcher_ini=ini_path,
        )
        self.assertEqual(got, "/from/env")

        # 2. Local json wins over launcher ini when env var absent.
        got = runner.discover_disc(
            env={},
            local_config=self.local_cfg,
            launcher_ini=ini_path,
        )
        self.assertEqual(got, "/from/local/json")

        # 3. Launcher gowc.ini used when neither env nor local json present.
        self.local_cfg.unlink()
        got = runner.discover_disc(
            env={},
            local_config=self.local_cfg,
            launcher_ini=ini_path,
        )
        self.assertEqual(got, r"Z:\from\launcher\ini")

        # 4. Raises clear error when none exist.
        ini_path.unlink()
        with self.assertRaises(RuntimeError) as ctx:
            runner.discover_disc(
                env={},
                local_config=self.local_cfg,
                launcher_ini=ini_path,
            )
        self.assertIn("GOWC_HARNESS_DISC", str(ctx.exception))

    def test_disc_path_translation(self) -> None:
        self.assertEqual(
            runner.to_game_disc_path("/run/media/user/God of War Collection", windows_host=False),
            r"Z:\run\media\user\God of War Collection",
        )
        self.assertEqual(
            runner.to_game_disc_path(r"Z:\run\media\user\God of War Collection", windows_host=False),
            r"Z:\run\media\user\God of War Collection",
        )
        self.assertEqual(
            runner.to_host_disc_path(r"Z:\run\media\user\God of War Collection", windows_host=False),
            Path("/run/media/user/God of War Collection"),
        )
        self.assertEqual(
            runner.to_game_disc_path(r"D:\Games\GOWC", windows_host=True),
            r"D:\Games\GOWC",
        )


class TestEnvComposition(unittest.TestCase):
    def test_defaults_and_clears_inherited_flags(self) -> None:
        base = {
            "PATH": "/usr/bin",
            "GOWC_HEADLESS": "1",
            "GOWC_HARNESS_PAUSED": "1",
            "GOWC_FIXED_STEP": "1",
            "GOWC_START_LEVEL": "old_lvl",
        }
        env = runner.compose_game_env(port=28771, base_env=base)
        self.assertEqual(env["GOWC_HARNESS"], "28771")
        self.assertEqual(env["GOWC_NO_UPDATE"], "1")
        self.assertNotIn("GOWC_HEADLESS", env)
        self.assertNotIn("GOWC_HARNESS_PAUSED", env)
        self.assertNotIn("GOWC_FIXED_STEP", env)
        self.assertNotIn("GOWC_START_LEVEL", env)

    def test_fps_limit_defaults_to_30_for_rendered_runs(self) -> None:
        env = runner.compose_game_env(port=28771, base_env={})
        self.assertEqual(env["GOWC_FPS_LIMIT"], "30")
        self.assertEqual(runner.compose_game_env(port=28771, fps=45, base_env={})["GOWC_FPS_LIMIT"], "45")
        for off in (0, None):
            self.assertNotIn("GOWC_FPS_LIMIT", runner.compose_game_env(port=28771, fps=off, base_env={}))
        # the null renderer draws nothing: headless runs stay unpaced
        self.assertNotIn("GOWC_FPS_LIMIT", runner.compose_game_env(port=28771, headless=True, base_env={}))
        # an inherited value never leaks; an explicit extra_env one wins
        self.assertEqual(
            runner.compose_game_env(port=28771, fps=0, base_env={"GOWC_FPS_LIMIT": "5"}).get("GOWC_FPS_LIMIT"), None
        )
        self.assertEqual(
            runner.compose_game_env(port=28771, extra_env={"GOWC_FPS_LIMIT": "60"}, base_env={})["GOWC_FPS_LIMIT"],
            "60",
        )

    def test_muted_by_default(self) -> None:
        self.assertEqual(runner.compose_game_env(port=28771, base_env={})["GOWC_MUTE"], "1")
        self.assertEqual(runner.compose_game_env(port=28771, headless=True, base_env={})["GOWC_MUTE"], "1")
        self.assertNotIn("GOWC_MUTE", runner.compose_game_env(port=28771, audio=True, base_env={}))
        # an inherited shell value never leaks in; an explicit extra_env one wins
        self.assertNotIn("GOWC_MUTE", runner.compose_game_env(port=28771, audio=True, base_env={"GOWC_MUTE": "1"}))
        self.assertEqual(
            runner.compose_game_env(port=28771, extra_env={"GOWC_MUTE": "0"}, base_env={})["GOWC_MUTE"], "0"
        )

    def test_all_flags_and_extra_env_override(self) -> None:
        env = runner.compose_game_env(
            port=29001,
            headless=True,
            level="athn01a",
            paused=True,
            fixed_step=True,
            extra_env={"GOWC_SHOT": "60", "CUSTOM_VAR": "abc", "GOWC_HARNESS_PAUSED": "0"},
            base_env={"PATH": "/usr/bin"},
        )
        self.assertEqual(env["GOWC_HARNESS"], "29001")
        self.assertEqual(env["GOWC_HEADLESS"], "1")
        self.assertEqual(env["GOWC_START_LEVEL"], "athn01a")
        self.assertEqual(env["GOWC_FIXED_STEP"], "1")
        self.assertEqual(env["GOWC_SHOT"], "60")
        self.assertEqual(env["CUSTOM_VAR"], "abc")
        # Caller extra_env overrides default flag.
        self.assertEqual(env["GOWC_HARNESS_PAUSED"], "0")


class TestStateAndRunning(_IsolatedHarnessTestCase):
    def test_missing_and_stale_state_file(self) -> None:
        port = _free_port()
        self.assertIsNone(runner.running(port))

        # Write state for a process that has already exited.
        proc = self._spawn_sleeper("pass")
        proc.wait(timeout=5.0)
        runner._write_state(
            port,
            {
                "pid": proc.pid,
                "port": port,
                "game": "gow1",
                "run_dir": str(self.run_root / "gow1"),
                "log": str(self.logs_dir / f"gow1-{port}.log"),
                "started": time.time(),
            },
        )
        self.assertTrue(runner._state_path(port).is_file())
        self.assertIsNone(runner.running(port))
        self.assertFalse(runner._state_path(port).is_file())

    def test_running_reports_alive_and_responding(self) -> None:
        port = _free_port()
        proc = self._spawn_sleeper()
        runner._write_state(port, self._make_state(proc, port))

        st = runner.running(port)
        self.assertIsNotNone(st)
        assert st is not None
        self.assertTrue(st["alive"])
        self.assertFalse(st["responding"])

        srv = _FakeHarnessServer(port)
        srv.start()
        try:
            # Give server thread a brief moment to bind.
            deadline = time.monotonic() + 2.0
            while time.monotonic() < deadline:
                st2 = runner.running(port)
                if st2 and st2["responding"]:
                    break
                time.sleep(0.05)
            self.assertIsNotNone(st2)
            assert st2 is not None
            self.assertTrue(st2["alive"])
            self.assertTrue(st2["responding"])
        finally:
            srv.close()

    def test_launch_refuses_when_port_already_running(self) -> None:
        port = _free_port()
        proc = self._spawn_sleeper()
        runner._write_state(port, self._make_state(proc, port))
        with self.assertRaises(RuntimeError) as ctx:
            runner.launch(game="gow1", port=port, wait=False)
        self.assertIn("already running", str(ctx.exception))


class TestWaitForPort(_IsolatedHarnessTestCase):
    def test_wait_succeeds_after_delayed_server_start(self) -> None:
        port = _free_port()
        proc = self._spawn_sleeper()
        log_path = self.logs_dir / f"gow1-{port}.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        log_path.write_text("booting...\n", encoding="utf-8")

        srv = _FakeHarnessServer(port, start_delay=0.25)
        srv.start()
        try:
            runner._wait_for_harness(
                proc,
                game="gow1",
                port=port,
                log_path=log_path,
                run_dir=self.run_root / "gow1",
                timeout=5.0,
                poll_interval=0.05,
            )
            self.assertTrue(any(m.get("cmd") == "ping" for m in srv.received))
        finally:
            srv.close()

    def test_wait_raises_runtime_error_with_log_tail_when_process_dies(self) -> None:
        port = _free_port()
        log_path = self.logs_dir / f"gow1-{port}.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        log_path.write_text("line1\nfatal boom on startup\n", encoding="utf-8")

        runner._write_state(port, {"pid": 999999, "port": port, "game": "gow1"})
        proc = self._spawn_sleeper("import sys, time; time.sleep(0.1); sys.exit(42)")

        with self.assertRaises(RuntimeError) as ctx:
            runner._wait_for_harness(
                proc,
                game="gow1",
                port=port,
                log_path=log_path,
                run_dir=self.run_root / "gow1",
                timeout=5.0,
                poll_interval=0.05,
            )
        msg = str(ctx.exception)
        self.assertIn("42", msg)
        self.assertIn("fatal boom on startup", msg)
        self.assertFalse(runner._state_path(port).is_file())

    def test_wait_raises_timeout_error(self) -> None:
        port = _free_port()
        proc = self._spawn_sleeper()
        log_path = self.logs_dir / f"gow1-{port}.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        log_path.write_text("still loading\n", encoding="utf-8")

        with self.assertRaises(TimeoutError):
            runner._wait_for_harness(
                proc,
                game="gow1",
                port=port,
                log_path=log_path,
                run_dir=self.run_root / "gow1",
                timeout=0.35,
                poll_interval=0.05,
            )


class TestStop(_IsolatedHarnessTestCase):
    def test_stop_returns_false_when_not_running(self) -> None:
        self.assertFalse(runner.stop(_free_port()))

    def test_stop_graceful_tcp_quit(self) -> None:
        port = _free_port()
        # Dummy child runs a TCP server and exits 0 upon receiving {"cmd":"quit"}.
        child_code = f"""
import json, socket, sys
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("127.0.0.1", {port}))
s.listen(5)
while True:
    c, _ = s.accept()
    with c:
        data = c.recv(4096).decode("utf-8").strip()
        msg = json.loads(data)
        if msg.get("cmd") == "ping":
            c.sendall(b'{{"id":1,"ok":true,"pong":true}}\\n')
        elif msg.get("cmd") == "quit":
            c.sendall(b'{{"ok":true}}\\n')
            break
s.close()
sys.exit(0)
"""
        proc = self._spawn_sleeper(child_code)
        # Wait until child's server answers ping.
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline and not runner._ping_harness(port, timeout=0.2):
            time.sleep(0.05)
        self.assertTrue(runner._ping_harness(port, timeout=0.5))

        runner._write_state(port, self._make_state(proc, port))
        self.assertTrue(runner.stop(port))
        self.assertEqual(proc.wait(timeout=3.0), 0)
        self.assertIsNone(runner.running(port))
        self.assertFalse(runner._state_path(port).is_file())

    def test_stop_sigterm_on_dummy_child(self) -> None:
        port = _free_port()
        proc = self._spawn_sleeper()
        runner._write_state(port, self._make_state(proc, port))
        self.assertTrue(runner.stop(port))
        proc.wait(timeout=3.0)
        self.assertIsNotNone(proc.poll())
        self.assertFalse(runner._state_path(port).is_file())

    @unittest.skipIf(sys.platform == "win32", "SIGTERM-ignoring test uses POSIX signals")
    def test_stop_force_sigkill_on_sigterm_ignoring_child(self) -> None:
        port = _free_port()
        child_code = "import signal, time; signal.signal(signal.SIGTERM, signal.SIG_IGN); time.sleep(60)"
        proc = self._spawn_sleeper(child_code)
        time.sleep(0.1)
        runner._write_state(port, self._make_state(proc, port))
        self.assertTrue(runner.stop(port, force=True))
        proc.wait(timeout=3.0)
        self.assertIsNotNone(proc.poll())
        self.assertFalse(runner._state_path(port).is_file())


class TestPrepareRunDir(_IsolatedHarnessTestCase):
    def test_stages_exe_dlls_ini_and_preserves_settings(self) -> None:
        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "gow1.exe").write_bytes(b"MZfakeexe")
        (self.cmake_dir / "amd_fidelityfx_loader_dx12.dll").write_bytes(b"MZfakedll")

        rdir, exe = runner._prepare_run_dir("gow1", "/run/media/test/GOWC")
        self.assertEqual(exe, rdir / "gow1.exe")
        self.assertTrue(exe.is_file())
        self.assertTrue((rdir / "amd_fidelityfx_loader_dx12.dll").is_file())
        self.assertTrue((rdir / "userdata").is_dir())

        gowc_ini = (rdir / "gowc.ini").read_text(encoding="utf-8")
        if sys.platform != "win32":
            self.assertIn(r"disc=Z:\run\media\test\GOWC", gowc_ini)
        self.assertIn("updates=off", gowc_ini)

        settings_path = rdir / "settings.ini"
        settings_text = settings_path.read_text(encoding="utf-8")
        self.assertIn("Fullscreen=0", settings_text)
        self.assertIn("WindowWidth=1280", settings_text)
        self.assertIn("WindowHeight=720", settings_text)
        self.assertIn("VSync=0", settings_text)

        # User edits to settings.ini must not be overwritten on subsequent launches.
        settings_path.write_text("Fullscreen=0\nWindowWidth=800\n", encoding="utf-8")
        runner._prepare_run_dir("gow1", "/run/media/test/GOWC")
        self.assertIn("WindowWidth=800", settings_path.read_text(encoding="utf-8"))


class TestLaunchSize(_IsolatedHarnessTestCase):
    """launch(size="WxH") sets the off-screen gamescope output and the seeded window size."""

    def test_parse_size(self) -> None:
        self.assertEqual(runner.parse_size("3440x1440"), (3440, 1440))
        self.assertEqual(runner.parse_size(" 5120X1440 "), (5120, 1440))
        self.assertEqual(runner.parse_size((1920, 1080)), (1920, 1080))
        for bad in ("3440", "axb", "3440x1440x2", "10x10", "20000x1440", None):
            with self.assertRaises(ValueError):
                runner.parse_size(bad)

    def test_window_size_for_launch(self) -> None:
        self.assertEqual(runner.window_size_for((3440, 1440), visible=False), (3440, 1440))
        self.assertEqual(runner.window_size_for((3440, 1440), visible=True), (3440, 1440))
        # a plain off-screen launch resets a size left by an earlier --size launch
        self.assertEqual(runner.window_size_for(None, visible=False), runner.DEFAULT_SIZE)
        self.assertIsNone(runner.window_size_for(None, visible=True))

    def test_size_rewrites_window_keys_and_keeps_other_settings(self) -> None:
        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "gow1.exe").write_bytes(b"MZfakeexe")
        rdir, _ = runner._prepare_run_dir("gow1", "/tmp/disc", size=(3440, 1440))
        settings_path = rdir / "settings.ini"
        text = settings_path.read_bytes().decode("utf-8")  # keep the CRLFs the game writes
        self.assertIn("WindowWidth=3440\r\n", text)
        self.assertIn("WindowHeight=1440\r\n", text)
        self.assertNotIn("WindowWidth=1280", text)
        self.assertIn("VSync=0", text)

        # A later sized launch replaces only the window keys (once each); the game's other settings stay.
        settings_path.write_text(
            "Fullscreen=0\r\nWindowWidth=3440\r\nAspectRatio=21:9\r\nWindowWidth=99\r\nBind.Cross=Space\r\n",
            encoding="utf-8",
        )
        runner._prepare_run_dir("gow1", "/tmp/disc", size=(5120, 1440))
        lines = settings_path.read_bytes().decode("utf-8").split("\r\n")
        self.assertEqual(
            lines,
            ["Fullscreen=0", "WindowWidth=5120", "AspectRatio=21:9", "Bind.Cross=Space", "WindowHeight=1440", ""],
        )

        # Without size the file is left alone.
        runner._prepare_run_dir("gow1", "/tmp/disc")
        self.assertIn("WindowWidth=5120", settings_path.read_text(encoding="utf-8"))

    @unittest.skipIf(sys.platform == "win32", "Linux launch command test")
    def test_gamescope_output_size(self) -> None:
        fake_umu = self.tmp / "umu-run"
        fake_umu.write_text("#!/bin/sh\n", encoding="utf-8")
        fake_umu.chmod(0o755)
        run_dir = self.run_root / "gow1"
        run_dir.mkdir(parents=True)
        run_exe = run_dir / "gow1.exe"
        run_exe.write_bytes(b"MZ")

        def _cmd(size):
            with mock.patch.object(runner.shutil, "which", return_value="/usr/bin/gamescope"):
                cmd, _env, meta = runner._build_linux_launch_cmd(
                    run_exe=run_exe,
                    run_dir=run_dir,
                    disc_host=None,
                    headless=False,
                    visible=False,
                    game_env={"PATH": "/usr/bin"},
                    runner_env={"GOWC_HARNESS_UMU": str(fake_umu), "GOWC_HARNESS_PROTON": "GE-Proton"},
                    size=size,
                )
            self.assertEqual(meta["display"], "headless-gamescope")
            return cmd[: cmd.index("--")]

        self.assertEqual(
            _cmd(None)[1:],
            ["--backend", "headless", "-W", "1280", "-H", "720", "-w", "1280", "-h", "720"],
        )
        self.assertEqual(
            _cmd((3440, 1440))[1:],
            ["--backend", "headless", "-W", "3440", "-H", "1440", "-w", "3440", "-h", "1440"],
        )

    def test_launch_rejects_bad_size_before_starting(self) -> None:
        with self.assertRaises(ValueError):
            runner.launch(game="gow1", port=_free_port(), size="wide", wait=False)


class TestProcessIdentityAndPrefixSafety(_IsolatedHarnessTestCase):
    """Findings #1 and #2: never signal unrelated processes, protect shared prefixes & ancestors."""

    @unittest.skipIf(sys.platform == "win32", "Linux /proc identity test")
    def test_missing_proc_starttime_not_trusted_or_signaled(self) -> None:
        # Exact reproduction from report #2: state file without proc_starttime pointing at a live process.
        port = _free_port()
        unrelated = self._spawn_sleeper()
        runner._write_state(
            port,
            {
                "pid": unrelated.pid,
                "pgid": unrelated.pid,
                "port": port,
                "game": "gow1",
            },
        )
        self.assertIsNone(runner.running(port))
        self.assertFalse(runner._state_path(port).is_file())
        self.assertIsNone(unrelated.poll())

        # Rewrite and verify stop() also refuses to signal it.
        runner._write_state(
            port,
            {
                "pid": unrelated.pid,
                "pgid": unrelated.pid,
                "port": port,
                "game": "gow1",
            },
        )
        self.assertFalse(runner.stop(port, force=True))
        self.assertFalse(runner._state_path(port).is_file())
        time.sleep(0.1)
        self.assertIsNone(unrelated.poll())

    @unittest.skipIf(sys.platform == "win32", "Linux /proc identity test")
    def test_recycled_pid_mismatched_starttime_not_trusted_or_signaled(self) -> None:
        port = _free_port()
        unrelated = self._spawn_sleeper()
        actual_st = runner._get_proc_starttime(unrelated.pid)
        self.assertIsNotNone(actual_st)
        assert actual_st is not None

        runner._write_state(
            port,
            self._make_state(unrelated, port, proc_starttime=actual_st + 99999),
        )
        self.assertIsNone(runner.running(port))
        self.assertIsNone(unrelated.poll())

        runner._write_state(
            port,
            self._make_state(unrelated, port, proc_starttime=actual_st + 99999),
        )
        self.assertFalse(runner.stop(port, force=True))
        time.sleep(0.1)
        self.assertIsNone(unrelated.poll())

    @unittest.skipIf(sys.platform == "win32", "POSIX process group test")
    def test_stop_kills_entire_process_group_we_created(self) -> None:
        port = _free_port()
        pid_file = self.tmp / "grandchild.pid"
        leader_code = (
            "import subprocess, sys, time\n"
            f"p = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)'])\n"
            f"open({str(pid_file)!r}, 'w').write(str(p.pid))\n"
            "time.sleep(60)\n"
        )
        leader = self._spawn_sleeper(leader_code)
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline and not pid_file.is_file():
            time.sleep(0.05)
        self.assertTrue(pid_file.is_file())
        grandchild_pid = int(pid_file.read_text(encoding="utf-8").strip())
        self.assertTrue(runner._is_pid_alive(grandchild_pid))

        runner._write_state(port, self._make_state(leader, port))
        self.assertTrue(runner.stop(port))
        leader.wait(timeout=3.0)
        self.assertTrue(runner._wait_pid_exit(grandchild_pid, 3.0))

    @unittest.skipIf(sys.platform == "win32", "Linux /proc prefix sweep test")
    def test_two_instances_sharing_prefix_skips_wineserver_until_last_stops(self) -> None:
        port1 = _free_port()
        port2 = _free_port()
        pfx = self.prefix_dir
        (pfx / "drive_c").mkdir(parents=True)

        # Fake Proton with a wineserver script that logs calls instead of killing anything.
        proton_dir = self.tmp / "FakeProton"
        ws_path = proton_dir / "files" / "bin" / "wineserver"
        ws_path.parent.mkdir(parents=True)
        ws_log = self.tmp / "wineserver.log"
        ws_path.write_text(
            f"#!/bin/sh\necho \"$@ WINEPREFIX=$WINEPREFIX\" >> {str(ws_log)!r}\n",
            encoding="utf-8",
        )
        ws_path.chmod(0o755)

        # Dummy harness-like process in the shared prefix (named umu-run so _looks_like_harness_process matches).
        fake_umu = self.tmp / "umu-run"
        fake_umu.write_text(
            f"#!{sys.executable}\nimport time\ntime.sleep(60)\n",
            encoding="utf-8",
        )
        fake_umu.chmod(0o755)
        shared_env = dict(os.environ)
        shared_env["WINEPREFIX"] = str(pfx)
        leftover = subprocess.Popen(
            [str(fake_umu)],
            env=shared_env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            start_new_session=True,
        )
        self._children.append(leftover)
        time.sleep(0.15)
        self.assertIn(leftover.pid, runner._pids_for_prefix(str(pfx)))

        proc1 = self._spawn_sleeper()
        proc2 = self._spawn_sleeper()
        runner._write_state(port1, self._make_state(proc1, port1, prefix=str(pfx), proton=str(proton_dir)))
        runner._write_state(port2, self._make_state(proc2, port2, prefix=str(pfx), proton=str(proton_dir)))

        # Stop instance 1 while instance 2 is still alive on the same prefix.
        self.assertTrue(runner.stop(port1))
        proc1.wait(timeout=3.0)
        self.assertFalse(ws_log.exists(), "wineserver -k must NOT run while port2 is still alive on prefix")
        self.assertIsNone(proc2.poll(), "instance 2 must stay alive")
        self.assertIsNone(leftover.poll(), "shared prefix processes must stay alive while port2 runs")

        # Now stop instance 2 (the last instance on the prefix): wineserver -k and sweep SHOULD run.
        self.assertTrue(runner.stop(port2))
        proc2.wait(timeout=3.0)
        self.assertTrue(ws_log.is_file(), "wineserver -k should run once no other instance shares prefix")
        self.assertIn("-k", ws_log.read_text(encoding="utf-8"))
        leftover.wait(timeout=3.0)
        self.assertIsNotNone(leftover.poll())

    @unittest.skipIf(sys.platform == "win32", "Linux /proc ancestor & filter test")
    def test_pids_for_prefix_excludes_ancestors_and_non_harness_processes(self) -> None:
        pfx = self.prefix_dir
        pfx.mkdir(parents=True)
        env = dict(os.environ)
        env["WINEPREFIX"] = str(pfx)

        # 1. Arbitrary python and sh processes with WINEPREFIX must NOT match.
        unrelated_py = self._spawn_sleeper("import time; time.sleep(60)", env=env)
        unrelated_sh = subprocess.Popen(
            ["/bin/sh", "-c", "sleep 60"],
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            start_new_session=True,
        )
        self._children.append(unrelated_sh)

        # 2. A harness-looking process (executable named umu-run) SHOULD match.
        fake_umu = self.tmp / "umu-run"
        fake_umu.write_text(f"#!{sys.executable}\nimport time\ntime.sleep(60)\n", encoding="utf-8")
        fake_umu.chmod(0o755)
        harness_proc = subprocess.Popen(
            [str(fake_umu)],
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            start_new_session=True,
        )
        self._children.append(harness_proc)
        time.sleep(0.15)

        pids = runner._pids_for_prefix(str(pfx))
        self.assertIn(harness_proc.pid, pids)
        self.assertNotIn(unrelated_py.pid, pids)
        self.assertNotIn(unrelated_sh.pid, pids)

        # 3. Ancestor exclusion: even if _looks_like_harness_process returned True for everything,
        # a child spawned under a parent with WINEPREFIX must never return its parent or itself.
        probe_code = (
            f"import json, sys; sys.path.insert(0, {str(HARNESS_ROOT)!r})\n"
            "from unittest import mock\n"
            "from gowc_harness import runner\n"
            "with mock.patch.object(runner, '_looks_like_harness_process', return_value=True):\n"
            f"    print(json.dumps({{'pids': runner._pids_for_prefix({str(pfx)!r}), 'anc': sorted(runner._ancestor_pids())}}))\n"
        )
        # Spawn parent shell with WINEPREFIX=<pfx> that runs our probe child.
        out = subprocess.check_output(
            ["/bin/sh", "-c", f"exec {sys.executable} -c \"$1\"", "_", probe_code],
            env=env,
            text=True,
        )
        # Better: do NOT exec so /bin/sh stays as the direct parent with WINEPREFIX=<pfx>!
        out2 = subprocess.check_output(
            ["/bin/sh", "-c", f"echo $$; {sys.executable} -c \"$1\"", "_", probe_code],
            env=env,
            text=True,
        )
        lines = out2.strip().splitlines()
        parent_sh_pid = int(lines[0])
        payload = json.loads(lines[1])
        self.assertIn(parent_sh_pid, payload["anc"])
        self.assertNotIn(parent_sh_pid, payload["pids"])
        self.assertNotIn(os.getpid(), payload["pids"])
        self.assertTrue(json.loads(out))

    @unittest.skipIf(sys.platform == "win32", "Linux prefix boundary test")
    def test_stop_wine_prefix_refuses_outside_build_harness_and_player_prefix(self) -> None:
        proton_dir = self.tmp / "FakeProton"
        ws_path = proton_dir / "files" / "bin" / "wineserver"
        ws_path.parent.mkdir(parents=True)
        ws_log = self.tmp / "ws_calls.log"
        ws_path.write_text(f"#!/bin/sh\necho \"$@ $WINEPREFIX\" >> {str(ws_log)!r}\n", encoding="utf-8")
        ws_path.chmod(0o755)

        # 1. Prefix outside build/harness without GOWC_HARNESS_PREFIX -> refused.
        outside_pfx = self.tmp / "outside_prefix"
        (outside_pfx / "drive_c").mkdir(parents=True)
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": ""}):
            runner._stop_wine_prefix(str(outside_pfx), str(proton_dir), force=False)
        self.assertFalse(ws_log.exists())

        # 2. Same outside prefix when explicitly set via GOWC_HARNESS_PREFIX -> allowed.
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(outside_pfx)}):
            runner._stop_wine_prefix(str(outside_pfx), str(proton_dir), force=False)
        self.assertTrue(ws_log.is_file())
        ws_log.unlink()

        # 3. Player's prefix (~/.local/share/gowc-pc/prefix or $XDG_DATA_HOME/gowc-pc/prefix)
        # MUST NEVER be touched even if GOWC_HARNESS_PREFIX is set to it.
        fake_xdg = self.tmp / "xdg_data"
        player_pfx = fake_xdg / "gowc-pc" / "prefix"
        (player_pfx / "drive_c").mkdir(parents=True)
        with mock.patch.dict(
            os.environ,
            {"XDG_DATA_HOME": str(fake_xdg), "GOWC_HARNESS_PREFIX": str(player_pfx)},
        ):
            with self.assertRaises(RuntimeError):
                runner.resolve_prefix_dir()
            runner._stop_wine_prefix(str(player_pfx), str(proton_dir), force=True, allow_from_env_flag=True)
        self.assertFalse(ws_log.exists())


class TestBuildOutputRedirection(_IsolatedHarnessTestCase):
    """Finding #3: build() subprocess output must go to stderr, never stdout."""

    @unittest.skipIf(sys.platform == "win32", "POSIX build.sh test")
    def test_build_redirects_subprocess_stdout_to_stderr(self) -> None:
        fake_script = self.tmp / "fake_build.sh"
        fake_script.write_text(
            "#!/bin/sh\n"
            "echo '[1/10] Building CXX object foo.cpp.obj'\n"
            "echo 'compiler warning' >&2\n"
            "exit 0\n",
            encoding="utf-8",
        )
        fake_script.chmod(0o755)

        # Invoke runner._cli_main(['build', 'gow1']) in a subprocess so real OS fd 1 and fd 2 are captured.
        driver = (
            f"import sys; sys.path.insert(0, {str(HARNESS_ROOT)!r})\n"
            "from pathlib import Path\n"
            "from gowc_harness import runner\n"
            f"runner.BUILD_SCRIPT_PATH = Path({str(fake_script)!r})\n"
            "sys.exit(runner._cli_main(['build', 'gow1']))\n"
        )
        proc = subprocess.run(
            [sys.executable, "-c", driver],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(proc.returncode, 0)
        # fd 1 (stdout) must contain ONLY the JSON result - zero compiler output.
        parsed = json.loads(proc.stdout.strip())
        self.assertEqual(parsed, {"rc": 0, "ok": True, "targets": ["gow1"]})
        self.assertNotIn("Building CXX object", proc.stdout)
        # fd 2 (stderr) must contain the build script's stdout AND stderr.
        self.assertIn("[1/10] Building CXX object foo.cpp.obj", proc.stderr)
        self.assertIn("compiler warning", proc.stderr)


class TestRunnerPathsIntegration(_IsolatedHarnessTestCase):
    """Finding #8: runner.py delegates host<->game translation to paths.py."""

    @unittest.skipIf(sys.platform == "win32", "POSIX symlink dosdevices test")
    def test_to_host_disc_path_uses_dosdevices_and_pfx_dosdevices(self) -> None:
        host_games = self.tmp / "host_home"
        host_games.mkdir()

        # Direct <prefix>/dosdevices/x:
        pfx1 = self.tmp / "pfx_umu"
        (pfx1 / "dosdevices").mkdir(parents=True)
        os.symlink(str(host_games), pfx1 / "dosdevices" / "x:")
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx1)}):
            self.assertEqual(
                runner.to_host_disc_path(r"X:\Games\BCUS98229", windows_host=False),
                host_games / "Games" / "BCUS98229",
            )
            self.assertIsNone(runner.to_host_disc_path(r"Q:\Unmapped\BCUS98229", windows_host=False))

        # Proton <prefix>/pfx/dosdevices/x:
        pfx2 = self.tmp / "pfx_proton"
        (pfx2 / "pfx" / "dosdevices").mkdir(parents=True)
        os.symlink(str(host_games), pfx2 / "pfx" / "dosdevices" / "x:")
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx2)}):
            self.assertEqual(
                runner.to_host_disc_path(r"X:\Games\BCUS98229", windows_host=False),
                host_games / "Games" / "BCUS98229",
            )


class TestMultiPortAndLocking(_IsolatedHarnessTestCase):
    """Finding #11: per-port run dirs, occupied-port check, and launch lock."""

    def test_run_dir_is_keyed_by_port_when_non_default(self) -> None:
        self.assertEqual(runner._run_dir("gow1", runner.DEFAULT_PORT), self.run_root / "gow1")
        self.assertEqual(runner._run_dir("gow1", 28772), self.run_root / "gow1-28772")

        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "gow1.exe").write_bytes(b"MZfakeexe")
        rdir1, exe1 = runner._prepare_run_dir("gow1", "/tmp/disc", port=runner.DEFAULT_PORT)
        rdir2, exe2 = runner._prepare_run_dir("gow1", "/tmp/disc", port=28772)
        self.assertEqual(rdir1, self.run_root / "gow1")
        self.assertEqual(rdir2, self.run_root / "gow1-28772")
        self.assertNotEqual(rdir1, rdir2)
        self.assertTrue(exe1.is_file() and exe2.is_file())

    def test_launch_refuses_when_untracked_server_listens_on_port(self) -> None:
        # Exact reproduction from report #11: server answers on port with NO state file.
        port = _free_port()
        srv = _FakeHarnessServer(port)
        srv.start()
        try:
            deadline = time.monotonic() + 2.0
            while time.monotonic() < deadline and not runner._is_port_listening(port, timeout=0.1):
                time.sleep(0.02)
            self.assertTrue(runner._is_port_listening(port, timeout=0.2))
            self.assertIsNone(runner.running(port))

            with self.assertRaises(RuntimeError) as ctx:
                runner.launch(game="gow1", port=port, wait=False)
            self.assertIn("already in use", str(ctx.exception))
        finally:
            srv.close()

    @unittest.skipIf(sys.platform == "win32", "POSIX dummy launch test")
    def test_two_instances_and_concurrent_same_port_lock(self) -> None:
        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "gow1.exe").write_bytes(b"MZfakeexe")
        disc_dir = self.tmp / "BCUS98229"
        disc_dir.mkdir()

        def _fake_linux_cmd(**kwargs):
            return (
                [sys.executable, "-c", "import time; time.sleep(60)"],
                dict(kwargs["game_env"]),
                {"prefix": str(self.prefix_dir), "proton": "", "display": "none"},
            )

        p1 = _free_port()
        p2 = _free_port()
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_DISC": str(disc_dir)}), mock.patch.object(
            runner, "_build_linux_launch_cmd", side_effect=_fake_linux_cmd
        ):
            # 1. Two different ports succeed with distinct run_dir and log.
            info1 = runner.launch(game="gow1", port=p1, headless=True, wait=False)
            info2 = runner.launch(game="gow1", port=p2, headless=True, wait=False)
            try:
                self.assertEqual(set(info1.keys()), {"pid", "port", "run_dir", "log", "game", "display"})
                self.assertNotEqual(info1["run_dir"], info2["run_dir"])
                self.assertNotEqual(info1["log"], info2["log"])
                self.assertTrue(Path(info1["run_dir"]).name == f"gow1-{p1}")
                self.assertTrue(Path(info2["run_dir"]).name == f"gow1-{p2}")
                self.assertIsNotNone(runner.running(p1))
                self.assertIsNotNone(runner.running(p2))
            finally:
                runner.stop(p1, force=True)
                runner.stop(p2, force=True)

            # 2. Concurrent launches on the SAME port are serialized by _port_lock:
            #    exactly one succeeds and one raises RuntimeError("already running").
            p3 = _free_port()
            barrier = threading.Barrier(2)
            results: list[dict] = []
            errors: list[Exception] = []

            def _worker() -> None:
                barrier.wait()
                try:
                    results.append(runner.launch(game="gow1", port=p3, headless=True, wait=False))
                except Exception as exc:  # noqa: BLE001
                    errors.append(exc)

            t1 = threading.Thread(target=_worker)
            t2 = threading.Thread(target=_worker)
            t1.start()
            t2.start()
            t1.join(timeout=10.0)
            t2.join(timeout=10.0)
            try:
                self.assertEqual(len(results), 1)
                self.assertEqual(len(errors), 1)
                self.assertIn("already running", str(errors[0]))
            finally:
                runner.stop(p3, force=True)


class TestEnvLeakPrevention(_IsolatedHarnessTestCase):
    """Finding #12: strip caller's ambient GOWC_* vars while preserving runner config vars."""

    def test_compose_game_env_strips_all_ambient_gowc_vars(self) -> None:
        # Exact reproduction from report #12.
        base = {
            "PATH": "/usr/bin",
            "GOWC_GOD": "1",
            "GOWC_PADSCRIPT": "0+6:cross",
            "GOWC_KILLHERO": "1",
            "GOWC_DISC": "/bad/disc",
            "GOWC_SHOT": "30",
            "GOWC_HARNESS_PORT": "9999",
        }
        env = runner.compose_game_env(port=28771, base_env=base)
        self.assertEqual(env["PATH"], "/usr/bin")
        self.assertEqual(env["GOWC_HARNESS"], "28771")
        self.assertEqual(env["GOWC_NO_UPDATE"], "1")
        for leaked in ("GOWC_GOD", "GOWC_PADSCRIPT", "GOWC_KILLHERO", "GOWC_DISC", "GOWC_SHOT", "GOWC_HARNESS_PORT"):
            self.assertNotIn(leaked, env)

        # Explicit extra_env still passes through.
        env2 = runner.compose_game_env(port=28771, base_env=base, extra_env={"GOWC_GOD": "1"})
        self.assertEqual(env2["GOWC_GOD"], "1")
        self.assertNotIn("GOWC_KILLHERO", env2)

    @unittest.skipIf(sys.platform == "win32", "POSIX launch env test")
    def test_launch_reads_runner_env_vars_without_leaking_game_vars(self) -> None:
        self.cmake_dir.mkdir(parents=True)
        (self.cmake_dir / "gow1.exe").write_bytes(b"MZfakeexe")
        disc_dir = self.tmp / "BCUS98229"
        disc_dir.mkdir()
        custom_pfx = self.build_root / "custom_pfx"
        fake_umu = self.tmp / "umu-run"
        fake_umu.write_text("#!/bin/sh\nsleep 60\n", encoding="utf-8")
        fake_umu.chmod(0o755)
        captured_env: dict[str, str] = {}
        real_popen = subprocess.Popen

        def _fake_popen(cmd, **kwargs):
            captured_env.update(kwargs["env"])
            proc = real_popen(
                [sys.executable, "-c", "import time; time.sleep(60)"],
                stdin=subprocess.DEVNULL,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                start_new_session=True,
            )
            self._children.append(proc)
            return proc

        port = _free_port()
        caller_env = {
            "GOWC_HARNESS_DISC": str(disc_dir),
            "GOWC_HARNESS_PREFIX": str(custom_pfx),
            "GOWC_HARNESS_PROTON": "GE-Proton",
            "GOWC_HARNESS_UMU": str(fake_umu),
            "GOWC_GOD": "1",
            "GOWC_KILLHERO": "1",
            "GOWC_PADSCRIPT": "0+6:cross",
        }
        with mock.patch.dict(os.environ, caller_env), mock.patch.object(
            subprocess, "Popen", side_effect=_fake_popen
        ), mock.patch.object(runner.shutil, "which", return_value=None):
            info = runner.launch(
                game="gow1",
                port=port,
                headless=True,
                env={"GOWC_SHOT": "10"},
                wait=False,
            )
        try:
            self.assertEqual(captured_env["WINEPREFIX"], str(custom_pfx.resolve()))
            self.assertEqual(captured_env["PROTONPATH"], "GE-Proton")
            self.assertEqual(captured_env["GOWC_SHOT"], "10")
            self.assertNotIn("GOWC_GOD", captured_env)
            self.assertNotIn("GOWC_KILLHERO", captured_env)
            self.assertNotIn("GOWC_PADSCRIPT", captured_env)
            # Finding #21: headless without gamescope/xvfb-run reports a warning.
            self.assertIn("warning", info)
        finally:
            runner.stop(port, force=True)


class TestWindowsPathsAndMcpConfig(_IsolatedHarnessTestCase):
    """Finding #13: Windows platform detection, gowc.ini path, tmp cleanup, .mcp.json & .cmd wrapper."""

    def test_is_windows_matches_paths_platforms(self) -> None:
        for plat in ("win32", "cygwin", "msys"):
            with mock.patch.object(sys, "platform", plat):
                self.assertTrue(runner._is_windows(), plat)
        with mock.patch.object(sys, "platform", "linux"):
            self.assertFalse(runner._is_windows())

    def test_launcher_gowc_ini_path_windows(self) -> None:
        local_app = self.tmp / "LocalAppData"
        ini = local_app / "gowc-pc" / "game" / "gowc.ini"
        ini.parent.mkdir(parents=True)
        ini.write_text("disc=D:\\Games\\BCUS98229\n", encoding="utf-8")

        with mock.patch.object(sys, "platform", "win32"):
            got = runner._launcher_gowc_ini_path({"LOCALAPPDATA": str(local_app)})
            self.assertEqual(got, ini)
            disc = runner.discover_disc(
                env={"LOCALAPPDATA": str(local_app)},
                local_config=self.local_cfg,
            )
            self.assertEqual(disc, r"D:\Games\BCUS98229")

    def test_sync_file_cleans_up_tmp_on_replace_failure(self) -> None:
        src = self.tmp / "src.exe"
        dst = self.tmp / "out" / "dst.exe"
        src.write_bytes(b"MZdata")
        with mock.patch.object(os, "replace", side_effect=PermissionError("locked")):
            with self.assertRaises(PermissionError):
                runner._sync_file(src, dst)
        leftovers = list((self.tmp / "out").glob("*.tmp.*"))
        self.assertEqual(leftovers, [])

    def test_mcp_json_and_windows_wrapper(self) -> None:
        mcp_json = runner.REPO_ROOT / ".mcp.json"
        data = json.loads(mcp_json.read_text(encoding="utf-8"))
        srv = data["mcpServers"]["gowc-harness"]
        self.assertEqual(srv["command"], "tools/harness/gowc-harness-mcp")
        self.assertEqual(srv["args"], [])

        cmd_wrapper = runner.HARNESS_DIR / "gowc-harness-mcp.cmd"
        self.assertTrue(cmd_wrapper.is_file())
        self.assertIn("gowc-harness-mcp", cmd_wrapper.read_text(encoding="utf-8"))


class TestHeadlessWarningAndCompatMounts(_IsolatedHarnessTestCase):
    """Finding #21: headless missing-display warning and STEAM_COMPAT_MOUNTS on BUILD_ROOT."""

    @unittest.skipIf(sys.platform == "win32", "Linux launch command test")
    def test_headless_warning_and_build_root_compat_mount(self) -> None:
        fake_umu = self.tmp / "umu-run"
        fake_umu.write_text("#!/bin/sh\n", encoding="utf-8")
        fake_umu.chmod(0o755)
        run_dir = self.run_root / "gow1"
        run_dir.mkdir(parents=True)
        run_exe = run_dir / "gow1.exe"
        run_exe.write_bytes(b"MZ")

        with mock.patch.object(runner.shutil, "which", return_value=None):
            cmd, env, meta = runner._build_linux_launch_cmd(
                run_exe=run_exe,
                run_dir=run_dir,
                disc_host=None,
                headless=True,
                visible=False,
                game_env={"PATH": "/usr/bin"},
                runner_env={"GOWC_HARNESS_UMU": str(fake_umu), "GOWC_HARNESS_PROTON": "GE-Proton"},
            )
        self.assertEqual(cmd, [str(fake_umu), str(run_exe)])
        self.assertEqual(meta["display"], "none")
        self.assertIn("warning", meta)
        self.assertIn("gamescope", meta["warning"])
        # BUILD_ROOT is under /tmp (outside _COMPAT_VISIBLE_ROOTS), so it must be mounted.
        mounts = env.get("STEAM_COMPAT_MOUNTS", "").split(":")
        self.assertIn(self.build_root.resolve().as_posix(), mounts)


class TestNativeLinuxMode(_IsolatedHarnessTestCase):
    """Verify native Linux (--native / GOWC_HARNESS_NATIVE=1) build, deploy, launch, CLI, MCP, and scenario wiring."""

    def test_native_build_invokes_build_linux_and_rejects_gamesel(self) -> None:
        import io
        from contextlib import redirect_stderr

        with redirect_stderr(io.StringIO()):
            rc_bad = runner.build(["gamesel"], native=True)
        self.assertEqual(rc_bad, 2)

        fake_repo = self.tmp / "repo"
        fake_script = fake_repo / "tools" / "linux" / "build_linux.py"
        fake_script.parent.mkdir(parents=True, exist_ok=True)
        fake_script.write_text("#!/usr/bin/env python3\n", encoding="utf-8")

        calls: list[list[str]] = []

        def fake_run(cmd: list[str], **kwargs) -> subprocess.CompletedProcess[str]:
            calls.append(list(cmd))
            return subprocess.CompletedProcess(cmd, 0, stdout="ok\n", stderr="")

        with mock.patch.object(runner, "REPO_ROOT", fake_repo), \
             mock.patch.object(runner, "LINUX_BUILD_DIR", fake_repo / "build" / "linux"), \
             mock.patch.object(runner, "LINUX_BUILD_SCRIPT_PATH", fake_script), \
             mock.patch.object(runner, "_is_windows", return_value=False), \
             mock.patch.object(runner.subprocess, "run", side_effect=fake_run):
            rc = runner.build(["gow1"], native=True)

        self.assertEqual(rc, 0)
        self.assertEqual(len(calls), 1)
        self.assertIn("build_linux.py", calls[0][1])
        self.assertIn("gow1", calls[0])

    def test_native_deploy_uses_posix_disc_path_and_no_exe_suffix(self) -> None:
        fake_native_dir = self.tmp / "build" / "linux"
        fake_native_dir.mkdir(parents=True, exist_ok=True)
        (fake_native_dir / "gow1").write_bytes(b"\x7fELF_test")
        disc_dir = self.tmp / "disc_dir"
        disc_dir.mkdir()

        with mock.patch.object(runner, "LINUX_BUILD_DIR", fake_native_dir):
            rdir, run_exe = runner._prepare_run_dir("gow1", str(disc_dir), 28901, native=True)

        self.assertEqual(run_exe.name, "gow1")
        self.assertTrue(run_exe.is_file())
        ini_text = (rdir / "gowc.ini").read_text(encoding="utf-8")
        self.assertIn(f"disc={disc_dir}", ini_text)
        self.assertNotIn("Z:\\", ini_text)

    def test_native_launch_cmd_modes(self) -> None:
        run_exe = self.build_root / "run-28901" / "gow1"
        run_exe.parent.mkdir(parents=True, exist_ok=True)
        run_exe.write_bytes(b"\x7fELF")

        # Headless: direct execution, no wrapper
        cmd, env, meta = runner._build_native_linux_launch_cmd(
            run_exe=run_exe, headless=True, visible=False, game_env={"GOWC_HEADLESS": "1"}
        )
        self.assertEqual(cmd, [str(run_exe)])
        self.assertEqual(meta["display"], "none")
        self.assertTrue(meta["native"])

        # Rendered offscreen with gamescope present
        with mock.patch.object(runner.shutil, "which", return_value="/usr/bin/gamescope"):
            cmd, env, meta = runner._build_native_linux_launch_cmd(
                run_exe=run_exe, headless=False, visible=False, game_env={}, size=(1280, 720)
            )
        self.assertEqual(cmd[0], "/usr/bin/gamescope")
        self.assertIn("--backend", cmd)
        self.assertEqual(meta["display"], "headless-gamescope")

        # Rendered offscreen without gamescope -> sets GOWC_VK_OFFSCREEN=1 (still zero desktop windows)
        with mock.patch.object(runner.shutil, "which", return_value=None):
            cmd, env, meta = runner._build_native_linux_launch_cmd(
                run_exe=run_exe, headless=False, visible=False, game_env={}
            )
        self.assertEqual(cmd, [str(run_exe)])
        self.assertEqual(env.get("GOWC_VK_OFFSCREEN"), "1")
        self.assertEqual(meta["display"], "vk-offscreen")

        # Explicit GOWC_VK_OFFSCREEN=1 skips gamescope even if present
        with mock.patch.object(runner.shutil, "which", return_value="/usr/bin/gamescope"):
            cmd, env, meta = runner._build_native_linux_launch_cmd(
                run_exe=run_exe, headless=False, visible=False, game_env={"GOWC_VK_OFFSCREEN": "1"}
            )
        self.assertEqual(cmd, [str(run_exe)])
        self.assertEqual(meta["display"], "vk-offscreen")

    def test_cli_mcp_and_scenario_native_wiring(self) -> None:
        import io
        from contextlib import redirect_stdout
        from gowc_harness import cli, scenario
        from gowc_harness.mcp_server import HarnessMCPServer

        with mock.patch.object(runner, "build", return_value=0) as m_build:
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = cli.main(["build", "--native", "gow1"])
            self.assertEqual(rc, 0)
            self.assertTrue(m_build.call_args.kwargs["native"])

            srv = HarnessMCPServer(port=28999, runner_module=runner)
            try:
                srv._tool_build({"targets": ["gow1"], "native": True})
                self.assertTrue(m_build.call_args.kwargs["native"])
            finally:
                srv.close()

        with mock.patch.object(runner, "launch", return_value={"ok": True, "native": True, "port": 28999}) as m_launch:
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = cli.main(["launch", "gow1", "--native", "--headless", "--port", "28999"])
            self.assertEqual(rc, 0)
            self.assertTrue(m_launch.call_args.kwargs["native"])

            srv = HarnessMCPServer(port=28999, runner_module=runner)
            try:
                srv._tool_launch({"game": "gow1", "native": True, "headless": True})
                self.assertTrue(m_launch.call_args.kwargs["native"])
            finally:
                srv.close()

        # Scenario validation accepts boolean launch.native and rejects non-boolean
        doc_ok = {"name": "nat_ok", "game": "gow1", "launch": {"native": True}, "steps": [{"wait": {"ticks": 1}}]}
        self.assertEqual(scenario.validate(doc_ok), [])
        doc_bad = {"name": "nat_bad", "game": "gow1", "launch": {"native": "yes"}, "steps": [{"wait": {"ticks": 1}}]}
        errs = scenario.validate(doc_bad)
        self.assertTrue(any("native" in e for e in errs))


class TestRunnerCliEntry(_IsolatedHarnessTestCase):
    """Verify runner.py works when executed directly as a script."""

    def test_direct_script_running_command(self) -> None:
        script = runner.HARNESS_DIR / "gowc_harness" / "runner.py"
        port = _free_port()
        res = subprocess.run(
            [sys.executable, str(script), "running", "--port", str(port)],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertIsNone(json.loads(res.stdout.strip()))


if __name__ == "__main__":
    unittest.main()
