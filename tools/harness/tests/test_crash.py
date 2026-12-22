"""Unit tests for tools/harness/gowc_harness/crash.py and the crash parts of runner/cli/mcp (no game needed)."""
from __future__ import annotations

import contextlib
import io
import json
import os
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

HARNESS_ROOT = Path(__file__).resolve().parents[1]
if str(HARNESS_ROOT) not in sys.path:
    sys.path.insert(0, str(HARNESS_ROOT))

from gowc_harness import cli, crash, runner, symbols  # noqa: E402
from gowc_harness.mcp_server import HarnessMCPServer  # noqa: E402

REPO_ROOT = HARNESS_ROOT.parents[1]
BUILT_GOW1 = REPO_ROOT / "build" / "harness" / "cmake" / "gow1.exe"
BUILT_LINUX_GOW1 = REPO_ROOT / "build" / "linux" / "gow1"


def _report(**over) -> dict:
    """A report as crash_report.cpp writes it (crash_test read, unwound through game_frame)."""
    r = {
        "schema": "gowc-crash/1",
        "time_utc": "2026-12-13T17:19:37.138Z",
        "pid": 356,
        "uptime_ms": 2557,
        "game": "gow1",
        "exe": {"name": "gow1.exe", "path": "X:\\run\\gow1.exe", "base": "0x10000000", "size": "0x4d3a000",
                "preferred_base": "0x10000000", "timestamp": "0x6b1ed397", "checksum": "0x0"},
        "exception": {"code": "0xc0000005", "name": "EXCEPTION_ACCESS_VIOLATION", "address": "0x10350004",
                      "module": "gow1.exe", "offset": "0x350004", "flags": 0, "params": ["0x0", "0x10"],
                      "access": "read", "target": "0x10", "target_kind": "null pointer (+offset)"},
        "thread": {"id": 360, "main": True},
        "harness": {"enabled": True, "tick": 1, "frame": 379, "port": 28801, "paused": False, "parked": False},
        "registers": {"rip": "0x10350004", "rsp": "0x91e950"},
        "stack": [
            {"addr": "0x10350004", "module": "gow1.exe", "offset": "0x350004"},
            {"addr": "0x100d7fd9", "module": "gow1.exe", "offset": "0xd7fd9"},
            {"addr": "0x7b0116b9", "module": "kernel32.dll", "offset": "0x116b9"},
        ],
        "stack_scan": [
            {"addr": "0x100d7fd9", "module": "gow1.exe", "offset": "0xd7fd9"},   # in the stack: left out
            {"addr": "0x101e9716", "module": "gow1.exe", "offset": "0x1e9716"},
            {"addr": "0x101e9716", "module": "gow1.exe", "offset": "0x1e9716"},  # duplicate: left out
        ],
        "modules": [{"name": "gow1.exe", "base": "0x10000000", "size": "0x4d3a000"}],
        "log_tail": ["[rsx] flip 256 -> buffer 0", "[crash] crash_test read: crashing the game thread on purpose"],
        "commands": [
            {"seq": 1, "tick": 0, "frame": 0, "count": 3, "state": "done", "cmd": "status", "request": "{\"cmd\":\"status\"}"},
            {"seq": 4, "tick": 1, "frame": 379, "count": 1, "state": "running", "cmd": "crash_test",
             "request": "{\"cmd\":\"crash_test\",\"kind\":\"read\"}"},
        ],
        "minidump": {"file": "gowc_crash.dmp", "state": "written"},
    }
    r.update(over)
    return r


class _FakeTable:
    image_base = 0x10000000
    size_of_image = 0x4d3a000
    _syms = [
        (0x100d7fd0, "gowc::engine::game_frame"),
        (0x101e9560, "gowc::mem::heap_alloc"),
        (0x1034fd40, "gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test"),
    ]

    def nearest(self, va):
        best = None
        for start, name in self._syms:
            if start <= va:
                best = (name, va - start)
        return best


def _fake_tags() -> symbols.TagIndex:
    return symbols.TagIndex([
        symbols.TagEntry(game="gow1", ps3_addr=0x1bded4, file=str(REPO_ROOT / "src/gow1/engine/main_loop.cpp"),
                         line=46, function="game_frame", qualified_name="gowc::engine::game_frame"),
        symbols.TagEntry(game="gow2", ps3_addr=0x2b29e4, file=str(REPO_ROOT / "src/gow1/engine/main_loop.cpp"),
                         line=46, function="game_frame", qualified_name="gowc::engine::game_frame", kind="open"),
    ])


def _write(path: Path, data) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data) if not isinstance(data, str) else data, encoding="utf-8")
    return path


class TestLoadReport(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_crash_test_")
        self.tmp = Path(self._tmp.name)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_valid_and_invalid(self) -> None:
        good = _write(self.tmp / "a.json", _report())
        self.assertEqual(crash.load_report(good)["pid"], 356)
        with self.assertRaises(crash.CrashReportError):
            crash.load_report(_write(self.tmp / "b.json", {"schema": "other"}))
        with self.assertRaises(crash.CrashReportError):
            crash.load_report(_write(self.tmp / "c.json", "{not json"))
        with self.assertRaises(crash.CrashReportError):
            crash.load_report(self.tmp / "missing.json")

    def test_non_utf8_log_bytes_are_tolerated(self) -> None:
        raw = json.dumps(_report(log_tail=["XX"])).replace("XX", "bad \udcff")
        p = self.tmp / "d.json"
        p.write_bytes(raw.encode("utf-8", errors="surrogateescape"))
        self.assertIn("bad", crash.load_report(p)["log_tail"][0])


class TestSummarize(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_crash_test_")
        self.tmp = Path(self._tmp.name)
        self.sym = crash.Symbolizer(None, "gow1", table=_FakeTable(), tags=_fake_tags())

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_frames_named_with_ps3_tags(self) -> None:
        path = _write(self.tmp / "run" / crash.CRASH_JSON, _report())
        s = crash.summarize(path, symbolizer=self.sym, use_addr2line=False)
        st = s["stack"]
        self.assertEqual(st[0]["function"], "gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test")
        self.assertEqual(st[0]["function_offset"], 0x2c4)
        self.assertEqual(st[1]["function"], "gowc::engine::game_frame")
        self.assertEqual(st[1]["function_offset"], 9)
        self.assertEqual(st[1]["ps3"], ["@gow1 001bded4", "@gow2-open 002b29e4"])   # this game's tag first
        self.assertEqual(st[1]["defined_at"], "src/gow1/engine/main_loop.cpp:46")
        self.assertEqual(st[2]["where"], "kernel32.dll+0x116b9")
        self.assertNotIn("function", st[2])
        self.assertEqual([f["where"] for f in s["stack_scan"]], ["gow1.exe+0x1e9716"])
        self.assertEqual(s["stack_scan"][0]["function"], "gowc::mem::heap_alloc")
        self.assertEqual(s["crash_at"]["function"], st[0]["function"])
        self.assertIsNone(s["minidump"])   # no .dmp beside it

    def test_text_summary(self) -> None:
        run = self.tmp / "run"
        path = _write(run / crash.CRASH_JSON, _report())
        (run / crash.CRASH_DMP).write_bytes(b"MDMP")
        text = crash.summarize(path, symbolizer=self.sym, use_addr2line=False)["text"]
        self.assertIn("gow1 crashed: EXCEPTION_ACCESS_VIOLATION (0xc0000005) reading 0x10 (null pointer (+offset))", text)
        self.assertIn("at gow1.exe+0x350004  gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test+0x2c4", text)
        self.assertIn("#1 gow1.exe+0xd7fd9  gowc::engine::game_frame+0x9  [@gow1 001bded4, @gow2-open 002b29e4]", text)
        self.assertIn("tick 1 frame 379", text)
        self.assertIn("running: {\"cmd\":\"crash_test\",\"kind\":\"read\"}", text)
        self.assertIn("done x3: {\"cmd\":\"status\"}", text)
        self.assertIn("[crash] crash_test read", text)
        self.assertIn("minidump " + str((run / crash.CRASH_DMP).resolve()), text)

    def test_div0_has_no_access_fields(self) -> None:
        exc = {"code": "0xc0000094", "name": "EXCEPTION_INT_DIVIDE_BY_ZERO", "address": "0x10350010",
               "module": "gow1.exe", "offset": "0x350010", "params": []}
        path = _write(self.tmp / crash.CRASH_JSON, _report(exception=exc))
        s = crash.summarize(path, symbolizer=self.sym, use_addr2line=False)
        self.assertTrue(s["text"].startswith("gow1 crashed: EXCEPTION_INT_DIVIDE_BY_ZERO (0xc0000094)\n"))
        self.assertEqual(s["crash_at"]["function"], "gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test")

    def test_source_lines_parsing(self) -> None:
        out = (
            "0x00000000100d7fd8\n"
            "gowc::engine::server_update_all()\n/src/src/engine/engine/server.cpp:44\n"
            "gowc::engine::game_frame()\n/src/src/gow1/engine/main_loop.cpp:48 (discriminator 2)\n"
            "0x0000000010350004\n"
            "??\n??:0\n"
        ).encode()
        done = subprocess.CompletedProcess(args=[], returncode=0, stdout=out)
        with mock.patch.object(crash, "_find_addr2line", return_value="/usr/bin/addr2line"), \
                mock.patch.object(crash.subprocess, "run", return_value=done) as run:
            lines = crash.source_lines("/x/gow1.exe", [0x100d7fd8, 0x10350004])
        self.assertIn("-a", run.call_args[0][0])
        self.assertEqual(lines[0x100d7fd8][0], {"function": "gowc::engine::server_update_all()",
                                                 "source": "src/engine/engine/server.cpp:44"})
        self.assertEqual(lines[0x100d7fd8][1]["source"], "src/gow1/engine/main_loop.cpp:48")
        self.assertNotIn(0x10350004, lines)

        # frame #1 is a return address: its line is looked up at addr - 1; the outer function is the frame's line
        path = _write(self.tmp / crash.CRASH_JSON, _report())
        with mock.patch.object(crash, "source_lines", return_value=lines):
            sym = crash.Symbolizer(Path("/x/gow1.exe"), "gow1", table=_FakeTable(), tags=_fake_tags())
            with mock.patch.object(crash, "find_exe", return_value=(Path("/x/gow1.exe"), True)):
                s = crash.summarize(path, symbolizer=sym)
        f1 = s["stack"][1]
        self.assertEqual(f1["source"], "src/gow1/engine/main_loop.cpp:48")
        self.assertEqual(f1["inlined"], ["gowc::engine::server_update_all (src/engine/engine/server.cpp:44)"])
        self.assertTrue(s["source_lines"])

    def test_no_addr2line(self) -> None:
        with mock.patch.object(crash, "_find_addr2line", return_value=None):
            self.assertEqual(crash.source_lines("/x/gow1.exe", [1, 2]), {})


def _fake_pe(path: Path, timestamp: int, size_of_image: int, image_base: int = 0x10000000) -> None:
    dos = bytearray(64)
    dos[0:2] = b"MZ"
    struct.pack_into("<I", dos, 0x3C, 64)
    nt = bytearray(24 + 240)
    nt[0:4] = b"PE\0\0"
    struct.pack_into("<HHI", nt, 4, 0x8664, 0, timestamp)
    struct.pack_into("<H", nt, 24, 0x20B)
    struct.pack_into("<Q", nt, 24 + 24, image_base)
    struct.pack_into("<I", nt, 24 + 56, size_of_image)
    path.write_bytes(bytes(dos) + bytes(nt))


class TestFilesAndExe(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_crash_test_")
        self.tmp = Path(self._tmp.name)
        self._cmake = mock.patch.object(crash, "_CMAKE_DIR", self.tmp / "cmake")   # not the real build
        self._cmake.start()

    def tearDown(self) -> None:
        self._cmake.stop()
        self._tmp.cleanup()

    def test_pe_identity_and_find_exe(self) -> None:
        run = self.tmp / "run" / "gow1"
        run.mkdir(parents=True)
        _fake_pe(run / "gow1.exe", 0x6b1ed397, 0x4d3a000)
        self.assertEqual(crash.pe_identity(run / "gow1.exe"),
                         {"timestamp": 0x6b1ed397, "size_of_image": 0x4d3a000, "image_base": 0x10000000})
        report_path = _write(run / crash.CRASH_JSON, _report())
        exe, match = crash.find_exe(_report(), report_path)
        self.assertEqual((exe, match), (run.resolve() / "gow1.exe", True))
        _fake_pe(run / "gow1.exe", 0x11111111, 0x4d3a000)   # rebuilt since
        self.assertEqual(crash.find_exe(_report(), report_path)[1], False)
        self.assertEqual(crash.find_exe(_report(), report_path, override=str(self.tmp / "nope.exe")), (None, None))

    def test_archive_moves_report_dump_and_exe(self) -> None:
        run = self.tmp / "run"
        run.mkdir()
        _fake_pe(run / "gow1.exe", 0x6b1ed397, 0x4d3a000)
        _write(run / crash.CRASH_JSON, _report())
        (run / crash.CRASH_DMP).write_bytes(b"MDMP")
        dest = crash.archive_reports(run)
        self.assertIsNotNone(dest)
        self.assertFalse((run / crash.CRASH_JSON).exists())
        self.assertTrue((dest / crash.CRASH_JSON).is_file())
        self.assertTrue((dest / crash.CRASH_DMP).is_file())
        self.assertTrue((dest / "gow1.exe").is_file())
        self.assertTrue(dest.name.endswith("-pid356"))
        self.assertIsNone(crash.archive_reports(run))   # nothing left to move
        # the archived exe is the one find_exe picks after a rebuild (runner._sync_file replaces the file: a new
        # inode, so the hard link keeps the old build)
        _fake_pe(run / "new.exe", 0x22222222, 0x4d3a000)
        os.replace(run / "new.exe", run / "gow1.exe")
        self.assertEqual(crash.find_exe(_report(), dest / crash.CRASH_JSON), ((dest / "gow1.exe").resolve(), True))
        self.assertEqual(crash.latest_report([run]), dest / crash.CRASH_JSON)

    def test_archive_keeps_newest(self) -> None:
        run = self.tmp / "run"
        run.mkdir()
        for i in range(4):
            _write(run / crash.CRASH_JSON, _report(pid=100 + i))
            dest = crash.archive_reports(run, keep=2)
            os.utime(dest, (time.time() + i, time.time() + i))
            self.assertTrue(dest.is_dir())
        names = sorted(p.name for p in (run / crash.ARCHIVE_DIRNAME).iterdir())
        self.assertEqual(len(names), 2)
        self.assertTrue(names[-1].endswith("pid103"))

    def test_current_report_freshness(self) -> None:
        run = self.tmp / "run"
        path = _write(run / crash.CRASH_JSON, _report())
        old = time.time() - 100
        os.utime(path, (old, old))
        self.assertIsNone(crash.current_report(run, started=time.time()))
        self.assertEqual(crash.current_report(run, started=old - 1), path)
        self.assertEqual(crash.current_report(run), path)


class TestRunnerCrashState(unittest.TestCase):
    """runner.running() reports a crashed instance and keeps pointing at its report until stop/launch."""

    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_crash_runner_")
        self.tmp = Path(self._tmp.name)
        self.build_root = self.tmp / "build" / "harness"
        self._patches = [
            mock.patch.object(runner, "BUILD_ROOT", self.build_root),
            mock.patch.object(runner, "RUN_ROOT", self.build_root / "run"),
            mock.patch.object(runner, "LOGS_DIR", self.build_root / "logs"),
        ]
        for p in self._patches:
            p.start()
        self.port = 28999
        self.run_dir = runner._run_dir("gow1", self.port)

    def tearDown(self) -> None:
        for p in reversed(self._patches):
            p.stop()
        self._tmp.cleanup()

    def _state(self, pid: int, started: float) -> dict:
        return {"pid": pid, "port": self.port, "game": "gow1", "run_dir": str(self.run_dir),
                "started": started, "proc_starttime": 1}

    def test_dead_instance_with_report_is_crashed(self) -> None:
        started = time.time() - 5
        runner._write_state(self.port, self._state(999999, started))
        report = _write(self.run_dir / crash.CRASH_JSON, _report())
        with mock.patch.object(runner, "_is_state_alive", return_value=False):
            st = runner.running(self.port)
            self.assertIsNotNone(st)
            self.assertFalse(st["alive"])
            self.assertFalse(st["responding"])
            self.assertTrue(st["crashed"])
            self.assertEqual(st["crash_report"], str(report))
            self.assertIn("EXCEPTION_ACCESS_VIOLATION", st["crash"])
            self.assertIn("gow1.exe+0x350004", st["crash"])
            self.assertEqual(st["crash_tick"], 1)
            # still reported on the next call (the state file is kept, marked crashed)
            self.assertTrue(runner.running(self.port)["crashed"])
            # stop() of a dead instance forgets it
            self.assertFalse(runner.stop(self.port))
            self.assertIsNone(runner.running(self.port))

    def test_dead_instance_with_old_report_is_just_gone(self) -> None:
        report = _write(self.run_dir / crash.CRASH_JSON, _report())
        old = time.time() - 100
        os.utime(report, (old, old))
        runner._write_state(self.port, self._state(999999, time.time() - 5))
        with mock.patch.object(runner, "_is_state_alive", return_value=False):
            self.assertIsNone(runner.running(self.port))
        self.assertFalse(runner._state_path(self.port).exists())

    def test_hung_instance_after_crash(self) -> None:
        runner._write_state(self.port, self._state(os.getpid(), time.time() - 5))
        _write(self.run_dir / crash.CRASH_JSON, _report())
        with mock.patch.object(runner, "_is_state_alive", return_value=True), \
                mock.patch.object(runner, "_ping_harness", return_value=False):
            st = runner.running(self.port)
        self.assertTrue(st["alive"])
        self.assertTrue(st["crashed"])

    def test_cli_running_and_error_note(self) -> None:
        runner._write_state(self.port, self._state(999999, time.time() - 5))
        _write(self.run_dir / crash.CRASH_JSON, _report())
        with mock.patch.object(runner, "_is_state_alive", return_value=False):
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf):
                rc = cli.main(["--port", str(self.port), "running"])
            out = json.loads(buf.getvalue())
            self.assertEqual(rc, 0)
            self.assertFalse(out["running"])
            self.assertTrue(out["crashed"])
            note = cli._crash_note(cli.build_parser().parse_args(["--port", str(self.port), "status"]))
            self.assertTrue(note["crashed"])
            self.assertEqual(note["crash_report"], str(self.run_dir / crash.CRASH_JSON))
            # crash finds it through the port
            self.assertEqual(crash.find_report_for_port(self.port), self.run_dir / crash.CRASH_JSON)


class TestCliAndMcp(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_crash_cli_")
        self.tmp = Path(self._tmp.name)
        self.path = _write(self.tmp / crash.CRASH_JSON, _report())

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_cli_crash_text_and_json(self) -> None:
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = cli.main(["crash", str(self.path), "--text", "--no-lines"])
        self.assertEqual(rc, 0)
        self.assertIn("EXCEPTION_ACCESS_VIOLATION", buf.getvalue())
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = cli.main(["crash", str(self.path), "--no-lines", "--log-lines", "1"])
        out = json.loads(buf.getvalue())
        self.assertTrue(out["ok"])
        self.assertEqual(out["log_tail"], ["[crash] crash_test read: crashing the game thread on purpose"])
        self.assertEqual(len(out["stack"]), 3)

    def test_cli_crash_missing(self) -> None:
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(io.StringIO()):
            rc = cli.main(["crash", str(self.tmp / "nope.json")])
        self.assertEqual(rc, 1)
        self.assertIn("not found", json.loads(buf.getvalue())["error"])

    def test_mcp_error_names_the_crash(self) -> None:
        class _Refused:
            def __init__(self, *a) -> None:
                pass

            def request(self, *a, **k):
                raise ConnectionRefusedError("[Errno 111] Connection refused")

            def close(self) -> None:
                pass

        class _Runner:
            @staticmethod
            def running(port):
                return {"alive": False, "crashed": True, "crash_report": "/r/gowc_crash.json",
                        "crash": "EXCEPTION_ACCESS_VIOLATION (0xc0000005) at gow1.exe+0x10"}

        server = HarnessMCPServer(port=28999, client_factory=_Refused, runner_module=_Runner)
        with self.assertRaises(Exception) as ctx:
            server._tool_status({})
        msg = str(ctx.exception)
        self.assertIn("The game crashed: EXCEPTION_ACCESS_VIOLATION", msg)
        self.assertIn("/r/gowc_crash.json", msg)
        self.assertIn("gowc_crash", msg)
        self.assertEqual(server._tool_running({})["running"], False)

    def test_mcp_tool(self) -> None:
        server = HarnessMCPServer(port=28999)
        out = server._tool_crash({"report": str(self.path), "text_only": True})
        self.assertIn("gow1 crashed", out["text"])
        out = server._tool_crash({"report": str(self.path), "log_lines": 0})
        self.assertEqual(out["log_tail"], [])
        self.assertEqual(out["commands"][-1]["cmd"], "crash_test")


@unittest.skipUnless(BUILT_GOW1.is_file(), "build/harness/cmake/gow1.exe not built")
class TestRealExe(unittest.TestCase):
    """Symbolize a report against the real built gow1.exe (offsets taken from its own symbols)."""

    def test_real_symbols_and_tags(self) -> None:
        table = symbols.load(str(BUILT_GOW1), use_external_demangler=False)
        va = table.lookup("gowc::engine::game_frame")
        self.assertIsNotNone(va)
        off = va - table.image_base + 9
        ident = crash.pe_identity(BUILT_GOW1)
        rep = _report(
            exe={"name": "gow1.exe", "timestamp": hex(ident["timestamp"]), "size": hex(ident["size_of_image"])},
            stack=[{"addr": hex(0x10000000 + off), "module": "gow1.exe", "offset": hex(off)}],
            stack_scan=[],
        )
        with tempfile.TemporaryDirectory(prefix="gowc_crash_real_") as tmp:
            path = _write(Path(tmp) / crash.CRASH_JSON, rep)
            s = crash.summarize(path, exe=str(BUILT_GOW1), use_addr2line=False)
        self.assertTrue(s["exe_matches_crash"])
        f = s["stack"][0]
        self.assertEqual(f["function"], "gowc::engine::game_frame")
        self.assertEqual(f["function_offset"], 9)
        self.assertIn("@gow1 001bded4", f["ps3"])


def _build_elf64_with_build_id(build_id: bytes, fn_name: str = "_ZN4gowc6engine10game_frameEv", fn_va: int = 0x401010) -> bytes:
    """Minimal ELF64 with .text, .symtab, .strtab, .shstrtab, and NT_GNU_BUILD_ID note."""
    shstr = b"\x00.text\x00.symtab\x00.strtab\x00.shstrtab\x00.note.gnu.build-id\x00"
    strtab = b"\x00" + fn_name.encode("utf-8") + b"\x00"
    symtab = struct.pack("<IBBHQQ", 0, 0, 0, 0, 0, 0) + struct.pack("<IBBHQQ", 1, (1 << 4) | 2, 0, 1, fn_va, 0x40)
    note_name = b"GNU\x00"
    desc_pad = (-len(build_id)) & 3
    note = struct.pack("<III", len(note_name), len(build_id), 3) + note_name + build_id + (b"\x00" * desc_pad)
    text = b"\x90" * 0x100

    ehdr_sz = 64
    phdr_off = ehdr_sz
    phdr_sz = 56
    text_off = phdr_off + phdr_sz
    sym_off = text_off + len(text)
    str_off = sym_off + len(symtab)
    shstr_off = str_off + len(strtab)
    note_off = shstr_off + len(shstr)
    shdr_off = note_off + len(note)

    # PT_NOTE=4, PF_R=4
    phdr = struct.pack("<IIQQQQQQ", 4, 4, note_off, 0x400200, 0x400200, len(note), len(note), 4)
    shdrs = b"".join([
        struct.pack("<IIQQQQIIQQ", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        struct.pack("<IIQQQQIIQQ", shstr.index(b".text"), 1, 6, 0x401000, text_off, len(text), 0, 0, 16, 0),
        struct.pack("<IIQQQQIIQQ", shstr.index(b".symtab"), 2, 0, 0, sym_off, len(symtab), 3, 1, 8, 24),
        struct.pack("<IIQQQQIIQQ", shstr.index(b".strtab"), 3, 0, 0, str_off, len(strtab), 0, 0, 1, 0),
        struct.pack("<IIQQQQIIQQ", shstr.index(b".shstrtab"), 3, 0, 0, shstr_off, len(shstr), 0, 0, 1, 0),
        struct.pack("<IIQQQQIIQQ", shstr.index(b".note.gnu.build-id"), 7, 2, 0x400200, note_off, len(note), 0, 0, 4, 0),
    ])
    ehdr = struct.pack(
        "<16sHHIQQQIHHHHHH",
        b"\x7fELF\x02\x01\x01" + b"\x00" * 9,
        3, 62, 1, 0x401000, phdr_off, shdr_off, 0, ehdr_sz, phdr_sz, 1, 64, 6, 4,
    )
    return ehdr + phdr + text + symtab + strtab + shstr + note + shdrs


class TestLinuxElfCrash(unittest.TestCase):
    def test_elf_identity_matching_and_summarize(self) -> None:
        bid = bytes.fromhex("deadbeef0123456789abcdef0011223344556677")
        blob = _build_elf64_with_build_id(bid)
        with tempfile.TemporaryDirectory(prefix="gowc_elf_crash_") as tmp:
            exe_path = Path(tmp) / "gow1"
            exe_path.write_bytes(blob)

            ident = crash.elf_identity(exe_path)
            self.assertIsNotNone(ident)
            assert ident is not None
            self.assertEqual(ident["build_id"], bid.hex())
            self.assertEqual(ident["file_size"], len(blob))

            rep = _report(
                exe={
                    "name": "gow1",
                    "path": str(exe_path),
                    "base": "0x555555000000",
                    "size": "0x500000",
                    "preferred_base": "0x0",
                    "build_id": bid.hex(),
                    "file_size": hex(len(blob)),
                },
                exception={
                    "code": "11",
                    "name": "SIGSEGV",
                    "address": "0x555555401019",
                    "module": "gow1",
                    "offset": "0x401019",
                    "access": "write",
                    "target": "0x10",
                    "target_kind": "null pointer (+offset)",
                },
                stack=[{"addr": "0x555555401019", "module": "gow1", "offset": "0x401019"}],
                stack_scan=[],
                minidump={"file": "", "written": False},
            )
            path = _write(Path(tmp) / crash.CRASH_JSON, rep)
            found, matched = crash.find_exe(rep, path)
            self.assertEqual(found, exe_path)
            self.assertTrue(matched)

            s = crash.summarize(path, use_addr2line=False)
            self.assertTrue(s["exe_matches_crash"])
            self.assertIsNone(s["minidump"])
            self.assertEqual(s["stack"][0]["function"], "gowc::engine::game_frame")
            self.assertEqual(s["stack"][0]["function_offset"], 9)
            self.assertIn("SIGSEGV", s["text"])
            self.assertNotIn("minidump", s["text"])

            # Mismatched build_id must flag exe_matches_crash=False
            rep["exe"]["build_id"] = "00" * 20
            path2 = _write(Path(tmp) / "mismatch.json", rep)
            s2 = crash.summarize(path2, exe=str(exe_path), use_addr2line=False)
            self.assertFalse(s2["exe_matches_crash"])

    @unittest.skipUnless(BUILT_LINUX_GOW1.is_file(), "build/linux/gow1 not built")
    def test_real_linux_elf_identity_and_symbolize(self) -> None:
        ident = crash.elf_identity(BUILT_LINUX_GOW1)
        self.assertIsNotNone(ident)
        assert ident is not None
        self.assertTrue(ident["build_id"])
        table = symbols.load(str(BUILT_LINUX_GOW1), use_external_demangler=False)
        va = table.lookup("gowc::engine::game_frame")
        self.assertIsNotNone(va)
        assert va is not None
        off = va + 5
        rep = _report(
            exe={
                "name": "gow1",
                "path": str(BUILT_LINUX_GOW1),
                "base": "0x550000000000",
                "size": "0x5000000",
                "preferred_base": "0x0",
                "build_id": ident["build_id"],
                "file_size": hex(ident["file_size"]),
            },
            stack=[{"addr": hex(0x550000000000 + off), "module": "gow1", "offset": hex(off)}],
            stack_scan=[],
            minidump={"file": "", "written": False},
        )
        with tempfile.TemporaryDirectory(prefix="gowc_elf_real_") as tmp:
            path = _write(Path(tmp) / crash.CRASH_JSON, rep)
            s = crash.summarize(path, exe=str(BUILT_LINUX_GOW1), use_addr2line=False)
        self.assertTrue(s["exe_matches_crash"])
        self.assertEqual(s["stack"][0]["function"], "gowc::engine::game_frame")
        self.assertEqual(s["stack"][0]["function_offset"], 5)
        self.assertIn("@gow1 001bded4", s["stack"][0]["ps3"])


if __name__ == "__main__":
    unittest.main()
