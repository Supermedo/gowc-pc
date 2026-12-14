"""Unit tests for gowc_harness.mcp_server and the gowc-harness-mcp launcher."""
from __future__ import annotations

import base64
import io
import json
import os
import socket
import socketserver
import struct
import subprocess
import sys
import tempfile
import threading
import types
import unittest
from typing import Any

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import paths
from gowc_harness.mcp_server import HarnessMCPServer, SUPPORTED_PROTOCOL_VERSIONS

# Reuse BMP builder and PNG decoder from sibling test module.
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
if _TESTS_DIR not in sys.path:
    sys.path.insert(0, _TESTS_DIR)
from test_png import decode_png, make_bmp, pattern_pixels


# ---------------------------------------------------------------------------
# Minimal fake TCP harness server & test TCP client (independent of mock_game/client)
# ---------------------------------------------------------------------------

class _FakeHarnessState:
    def __init__(self) -> None:
        self.tick = 100
        self.frame = 50
        self.paused = False
        self.parked = False
        self.script_only = False
        self.exe_game_path = paths.to_game_path("/fake/build/gow1.exe")
        self.requests: list[dict[str, Any]] = []
        self.settings: dict[str, Any] = {"Fullscreen": 0, "Upscaler": "None"}
        self.vars: dict[str, int] = {"fixed_step": 0, "mute_paused": 1, "god": 0}
        self.shot_size = (1280, 720)
        self.memory: dict[str, bytes] = {
            "0x10a4f000": bytes.fromhex("deadbeef11223344"),
        }

    def handle(self, req: dict[str, Any]) -> dict[str, Any]:
        self.requests.append(req)
        req_id = req.get("id")
        cmd = req.get("cmd")
        base: dict[str, Any] = {"ok": True}
        if req_id is not None:
            base["id"] = req_id

        if cmd == "ping":
            return {**base, "pong": True}
        if cmd == "help":
            return {
                **base,
                "commands": [
                    {"name": "status", "where": "any", "help": "status"},
                    {"name": "gow1_custom", "where": "game", "help": "custom"},
                ],
            }
        if cmd == "info":
            return {
                **base,
                "protocol": 1,
                "game": "gow1",
                "pid": 4242,
                "port": 28771,
                "exe": self.exe_game_path,
                "cwd": paths.to_game_path("/fake/run"),
                "headless": False,
            }
        if cmd == "status":
            return {
                **base,
                "tick": self.tick,
                "frame": self.frame,
                "paused": self.paused,
                "parked": self.parked,
                "fps": 60,
                "uptime_ms": 12345,
                "script_only": self.script_only,
                "can_shoot": True,
                "window_w": self.shot_size[0],
                "window_h": self.shot_size[1],
                "fullscreen": False,
                "focused": True,
            }
        if cmd == "pause":
            self.paused = True
            self.parked = True
            return {**base, "paused": True, "parked": True, "tick": self.tick, "frame": self.frame}
        if cmd == "resume":
            self.paused = False
            self.parked = False
            return {**base, "paused": False, "tick": self.tick, "frame": self.frame}
        if cmd == "step":
            n = int(req.get("ticks", 1))
            self.paused = True
            self.parked = True
            self.tick += n
            self.frame += n
            return {**base, "tick": self.tick, "frame": self.frame, "parked": True}
        if cmd == "wait":
            if self.paused:
                err_w: dict[str, Any] = {
                    "ok": False,
                    "error": "cannot wait while the game is paused",
                }
                if req_id is not None:
                    err_w["id"] = req_id
                return err_w
            if "ticks" in req:
                self.tick += int(req["ticks"])
            elif "frames" in req:
                self.frame += int(req["frames"])
            elif "until_tick" in req:
                self.tick = max(self.tick, int(req["until_tick"]))
            elif "until_frame" in req:
                self.frame = max(self.frame, int(req["until_frame"]))
            return {**base, "tick": self.tick, "frame": self.frame, "timed_out": False}
        if cmd == "pad":
            return {**base, "queued": req.get("script"), "append": bool(req.get("append", False))}
        if cmd == "pad_clear":
            return {**base, "cleared": True}
        if cmd == "input_mode":
            self.script_only = bool(req["script_only"])
            return {**base, "script_only": self.script_only}
        if cmd == "screenshot":
            game_path = req["path"]
            host_path = paths.to_host_path(game_path)
            w, h = self.shot_size
            # Fast synthetic 32-bit BMP (small pattern tiled or uniform gradient).
            row = b"".join(struct.pack("<BBBB", x & 0xFF, (x * 3) & 0xFF, 0xCC, 0xFF) for x in range(w))
            pixel_data = row * h
            pixel_offset = 54
            file_hdr = struct.pack("<2sIHHI", b"BM", pixel_offset + len(pixel_data), 0, 0, pixel_offset)
            dib_hdr = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 32, 0, len(pixel_data), 2835, 2835, 0, 0)
            os.makedirs(os.path.dirname(host_path), exist_ok=True)
            with open(host_path, "wb") as f:
                f.write(file_hdr + dib_hdr + pixel_data)
            self.frame += 1
            return {**base, "path": game_path, "width": w, "height": h, "frame": self.frame}
        if cmd == "settings_get":
            name = req.get("name")
            if name is not None:
                return {**base, "settings": {name: self.settings.get(name)}}
            return {**base, "settings": dict(self.settings)}
        if cmd == "settings_set":
            self.settings[req["name"]] = req["value"]
            return {**base, "name": req["name"], "value": req["value"]}
        if cmd == "var_list":
            return {
                **base,
                "vars": [{"name": k, "value": v, "env": "", "help": ""} for k, v in self.vars.items()],
            }
        if cmd == "var_get":
            return {**base, "name": req["name"], "value": self.vars[req["name"]]}
        if cmd == "var_set":
            self.vars[req["name"]] = int(req["value"])
            return {**base, "name": req["name"], "value": self.vars[req["name"]]}
        if cmd == "game_state":
            return {
                **base,
                "game": "gow1",
                "level": "athn01a",
                "hero_present": True,
                "hero_pos": [1.0, 2.0, 3.0],
                "hero_health": 100.0,
                "hero_health_max": 100.0,
                "hero_magic": 50.0,
                "hero_magic_max": 100.0,
                "red_orbs": 500,
            }
        if cmd == "hero_warp":
            return {**base, "hero_pos": [req["x"], req["y"], req["z"]]}
        if cmd == "hero_set":
            out = dict(base)
            for k in ("health", "magic", "red_orbs"):
                if k in req:
                    out[k] = req[k]
            return out
        if cmd == "mem_read":
            addr = req["addr"]
            length = int(req["len"])
            raw = self.memory.get(addr, b"\x00" * length)[:length]
            return {**base, "addr": addr, "hex": raw.hex()}
        if cmd == "mem_write":
            addr = req["addr"]
            raw = bytes.fromhex(req["hex"])
            self.memory[addr] = raw
            return {**base, "addr": addr, "len": len(raw)}
        if cmd == "peek":
            return {**base, "addr": req["addr"], "values": [42] * int(req.get("count", 1))}
        if cmd == "poke":
            return {**base, "addr": req["addr"], "len": 4}
        if cmd == "call":
            return {**base, "ret": 1234}
        if cmd == "log_tail":
            return {**base, "lines": [{"seq": 1, "text": "boot ok"}], "next": 2}
        if cmd == "gow1_custom":
            return {**base, "echo": req.get("foo")}

        err: dict[str, Any] = {"ok": False, "error": f"unknown command: {cmd}"}
        if req_id is not None:
            err["id"] = req_id
        return err


class _FakeTCPHarnessServer:
    """Minimal threaded TCP JSON-lines harness server for tests."""

    def __init__(self, state: _FakeHarnessState) -> None:
        self.state = state

        class _Handler(socketserver.StreamRequestHandler):
            def handle(handler_self) -> None:
                while True:
                    line = handler_self.rfile.readline()
                    if not line:
                        break
                    try:
                        req = json.loads(line.decode("utf-8"))
                    except json.JSONDecodeError as exc:
                        reply = {"ok": False, "error": f"bad request: {exc}"}
                    else:
                        reply = state.handle(req)
                    handler_self.wfile.write((json.dumps(reply) + "\n").encode("utf-8"))
                    handler_self.wfile.flush()

        class _Server(socketserver.ThreadingTCPServer):
            allow_reuse_address = True
            daemon_threads = True

        self._server = _Server(("127.0.0.1", 0), _Handler)
        self.port: int = self._server.server_address[1]
        self._thread = threading.Thread(
            target=self._server.serve_forever, kwargs={"poll_interval": 0.02}, daemon=True
        )

    def start(self) -> "_FakeTCPHarnessServer":
        self._thread.start()
        return self

    def stop(self) -> None:
        self._server.shutdown()
        self._server.server_close()


class _TestTCPClient:
    """Small JSON-lines TCP client matching HarnessClient's contract for isolated tests."""

    def __init__(self, host: str, port: int, timeout: float = 10.0) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self._sock: socket.socket | None = None
        self._rfile: Any = None
        self._next_id = 1

    def connect(self) -> "_TestTCPClient":
        if self._sock is None:
            sock = socket.create_connection((self.host, self.port), timeout=self.timeout)
            self._sock = sock
            self._rfile = sock.makefile("rb")
        return self

    def close(self) -> None:
        if self._rfile is not None:
            try:
                self._rfile.close()
            except OSError:
                pass
            self._rfile = None
        if self._sock is not None:
            try:
                self._sock.close()
            except OSError:
                pass
            self._sock = None

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        self.connect()
        assert self._sock is not None and self._rfile is not None
        req = {"id": self._next_id, "cmd": cmd, **args}
        self._next_id += 1
        self._sock.sendall((json.dumps(req) + "\n").encode("utf-8"))
        raw = self._rfile.readline()
        if not raw:
            raise ConnectionResetError("EOF from fake harness server")
        reply = json.loads(raw.decode("utf-8"))
        if not reply.get("ok"):
            raise RuntimeError(reply.get("error", "harness error"))
        return reply

    def advance(self, ticks: int, timeout_ms: int | None = None) -> dict[str, Any]:
        extra = {"timeout_ms": timeout_ms} if timeout_ms is not None else {}
        if self.request("status").get("paused"):
            return self.request("step", ticks=ticks, **extra)
        return self.request("wait", ticks=ticks, **extra)


# ---------------------------------------------------------------------------
# Fake injected sibling modules
# ---------------------------------------------------------------------------

class _FakeSymbolTable:
    def __init__(self, mapping: dict[str, int]) -> None:
        self._map = mapping

    def lookup(self, name: str) -> int | None:
        return self._map.get(name)

    def find(self, text: str, limit: int = 50) -> list[tuple[str, int]]:
        needle = text.lower()
        return [(k, v) for k, v in self._map.items() if needle in k.lower()][:limit]

    def nearest(self, addr: int) -> tuple[str, int] | None:
        best: tuple[str, int] | None = None
        for k, v in self._map.items():
            if v <= addr:
                off = addr - v
                if best is None or off < best[1]:
                    best = (k, off)
        return best


def _make_fake_symbols_module(mapping: dict[str, int]) -> tuple[Any, list[str]]:
    loaded_paths: list[str] = []
    mod = types.SimpleNamespace()

    def _load(exe_path: str) -> _FakeSymbolTable:
        loaded_paths.append(exe_path)
        return _FakeSymbolTable(mapping)

    mod.load = _load
    return mod, loaded_paths


def _make_fake_runner_module() -> tuple[Any, list[tuple[str, dict[str, Any]]]]:
    calls: list[tuple[str, dict[str, Any]]] = []
    mod = types.SimpleNamespace()

    def _build(targets=("gow1",), jobs=None, verbose=False) -> int:
        # Intentionally print to stdout to verify MCP server redirects it away from JSON-RPC stdout.
        print("NOISY BUILD LOG")
        calls.append(("build", {"targets": targets, "jobs": jobs, "verbose": verbose}))
        return 0

    def _launch(**kwargs: Any) -> dict[str, Any]:
        print("NOISY LAUNCH LOG")
        calls.append(("launch", kwargs))
        return {
            "pid": 9999,
            "port": kwargs["port"],
            "run_dir": "/tmp/run",
            "log": "/tmp/run/gowc.log",
            "game": kwargs["game"],
        }

    def _stop(port: int = 28771, force: bool = False) -> bool:
        calls.append(("stop", {"port": port, "force": force}))
        return True

    def _running(port: int = 28771) -> dict[str, Any] | None:
        calls.append(("running", {"port": port}))
        return {"pid": 9999, "port": port, "game": "gow1"}

    mod.build = _build
    mod.launch = _launch
    mod.stop = _stop
    mod.running = _running
    return mod, calls


def _make_fake_scenario_module(pass_result: bool = True) -> Any:
    mod = types.SimpleNamespace()

    def _run_file(path: str, client: Any, log: Any = print) -> bool:
        log(f"Running {os.path.basename(path)}")
        log("Step 1 ok")
        return pass_result

    mod.run_file = _run_file
    return mod


# ---------------------------------------------------------------------------
# Helpers to drive HarnessMCPServer in-process
# ---------------------------------------------------------------------------

def _rpc_roundtrip(server: HarnessMCPServer, lines: list[str]) -> list[dict[str, Any]]:
    in_buf = io.StringIO("\n".join(lines) + "\n")
    out_buf = io.StringIO()
    server.serve(in_buf, out_buf)
    replies = []
    for raw in out_buf.getvalue().splitlines():
        if raw.strip():
            replies.append(json.loads(raw))
    return replies


def _call_tool_msg(req_id: int, name: str, arguments: dict[str, Any] | None = None) -> str:
    return json.dumps(
        {
            "jsonrpc": "2.0",
            "id": req_id,
            "method": "tools/call",
            "params": {"name": name, "arguments": arguments or {}},
        }
    )


# ---------------------------------------------------------------------------
# Test suite
# ---------------------------------------------------------------------------

class TestMCPServer(unittest.TestCase):
    def setUp(self) -> None:
        self.tmpdir = tempfile.TemporaryDirectory()
        self.state = _FakeHarnessState()
        self.tcp_server = _FakeTCPHarnessServer(self.state).start()
        self.symbols_mod, self.loaded_symbol_exes = _make_fake_symbols_module(
            {"gHero": 0x10A4F000, "Hero::Update": 0x10012340}
        )
        self.runner_mod, self.runner_calls = _make_fake_runner_module()
        self.scenario_mod = _make_fake_scenario_module(pass_result=True)

    def tearDown(self) -> None:
        self.tcp_server.stop()
        self.tmpdir.cleanup()

    def _make_server(self, *, port: int | None = None, **kwargs: Any) -> HarnessMCPServer:
        return HarnessMCPServer(
            host="127.0.0.1",
            port=self.tcp_server.port if port is None else port,
            client_factory=lambda h, p: _TestTCPClient(h, p),
            runner_module=kwargs.pop("runner_module", self.runner_mod),
            symbols_module=kwargs.pop("symbols_module", self.symbols_mod),
            scenario_module=kwargs.pop("scenario_module", self.scenario_mod),
            repo_root=self.tmpdir.name,
            **kwargs,
        )

    def test_initialize_handshake_and_protocol_negotiation(self) -> None:
        server = self._make_server()
        lines = [
            json.dumps(
                {
                    "jsonrpc": "2.0",
                    "id": 1,
                    "method": "initialize",
                    "params": {"protocolVersion": "2024-11-05"},
                }
            ),
            json.dumps({"jsonrpc": "2.0", "method": "notifications/initialized"}),
            json.dumps({"jsonrpc": "2.0", "id": 2, "method": "ping"}),
            json.dumps(
                {
                    "jsonrpc": "2.0",
                    "id": 3,
                    "method": "initialize",
                    "params": {"protocolVersion": "2099-01-01"},
                }
            ),
        ]
        replies = _rpc_roundtrip(server, lines)
        # notifications/initialized must produce NO reply
        self.assertEqual([r["id"] for r in replies], [1, 2, 3])

        init1 = replies[0]["result"]
        self.assertEqual(init1["protocolVersion"], "2024-11-05")
        self.assertEqual(init1["capabilities"], {"tools": {}})
        self.assertEqual(init1["serverInfo"]["name"], "gowc-harness")
        self.assertIn("tick", init1["instructions"].lower())
        self.assertIn("frame", init1["instructions"].lower())

        self.assertEqual(replies[1]["result"], {})
        self.assertIn(replies[2]["result"]["protocolVersion"], SUPPORTED_PROTOCOL_VERSIONS)

    def test_tools_list_schemas_valid(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})],
        )
        tools = replies[0]["result"]["tools"]
        names = {t["name"] for t in tools}

        expected_tools = {
            "gowc_build",
            "gowc_launch",
            "gowc_stop",
            "gowc_running",
            "gowc_crash",
            "gowc_status",
            "gowc_pause",
            "gowc_resume",
            "gowc_step",
            "gowc_wait",
            "gowc_screenshot",
            "gowc_press",
            "gowc_pad",
            "gowc_pad_clear",
            "gowc_input_mode",
            "gowc_key",
            "gowc_xpad",
            "gowc_settings",
            "gowc_var",
            "gowc_game_state",
            "gowc_goto",
            "gowc_snapshot",
            "gowc_hero_warp",
            "gowc_hero_set",
            "gowc_hero_upgrade",
            "gowc_mem_read",
            "gowc_mem_write",
            "gowc_peek",
            "gowc_poke",
            "gowc_call",
            "gowc_symbol",
            "gowc_log_tail",
            "gowc_command",
            "gowc_help",
            "gowc_scenario",
            "gowc_suite",
            "gowc_record",
            "gowc_benchmark",
            "gowc_env_catalog",
            "gowc_doctor",
        }
        self.assertEqual(names, expected_tools)

        for tool in tools:
            with self.subTest(tool=tool["name"]):
                self.assertTrue(tool["name"].startswith("gowc_"))
                self.assertIsInstance(tool["description"], str)
                self.assertTrue(len(tool["description"]) >= 15)
                schema = tool["inputSchema"]
                self.assertEqual(schema.get("type"), "object")
                self.assertIsInstance(schema.get("properties"), dict)
                for prop_name, prop_schema in schema["properties"].items():
                    self.assertIsInstance(prop_schema, dict, prop_name)
                    self.assertIsInstance(prop_schema.get("description"), str, prop_name)
                    self.assertTrue(prop_schema["description"].strip(), prop_name)

    def test_status_pause_step_resume_wait(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_status"),
                _call_tool_msg(2, "gowc_pause"),
                _call_tool_msg(3, "gowc_step", {"ticks": 5}),
                _call_tool_msg(4, "gowc_resume"),
                _call_tool_msg(5, "gowc_wait", {"frames": 3}),
            ],
        )
        for r in replies:
            self.assertFalse(r["result"]["isError"], r)

        status = json.loads(replies[0]["result"]["content"][0]["text"])
        self.assertEqual(status["game"], "gow1")
        self.assertEqual(status["pid"], 4242)
        self.assertEqual(status["tick"], 100)
        self.assertEqual(status["frame"], 50)

        paused = json.loads(replies[1]["result"]["content"][0]["text"])
        self.assertTrue(paused["paused"])
        self.assertTrue(paused["parked"])

        stepped = json.loads(replies[2]["result"]["content"][0]["text"])
        self.assertEqual(stepped["tick"], 105)
        self.assertEqual(stepped["frame"], 55)

        resumed = json.loads(replies[3]["result"]["content"][0]["text"])
        self.assertFalse(resumed["paused"])

        waited = json.loads(replies[4]["result"]["content"][0]["text"])
        self.assertEqual(waited["frame"], 58)
        self.assertFalse(waited["timed_out"])

    def test_press_builds_expected_pad_script(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_press", {"buttons": ["cross", "r1"], "ticks": 10, "wait": True}),
                _call_tool_msg(2, "gowc_press", {"buttons": ["start"], "wait": False, "append": False}),
            ],
        )
        self.assertFalse(replies[0]["result"]["isError"])
        self.assertFalse(replies[1]["result"]["isError"])

        cmds = [(r["cmd"], r) for r in self.state.requests]
        self.assertEqual(cmds[0][0], "pad")
        self.assertEqual(cmds[0][1]["script"], "0+10:cross,r1")
        self.assertTrue(cmds[0][1]["append"])
        self.assertEqual(cmds[1][0], "status")
        self.assertEqual(cmds[2][0], "wait")
        self.assertEqual(cmds[2][1]["ticks"], 12)  # ticks + 2

        # Second call had wait=False, append=False, and default ticks=6
        self.assertEqual(cmds[3][0], "pad")
        self.assertEqual(cmds[3][1]["script"], "0+6:start")
        self.assertFalse(cmds[3][1]["append"])
        self.assertEqual(len(cmds), 4)

    def test_press_works_while_paused(self) -> None:
        # Finding #7: gowc_press advances via step when paused instead of failing in wait.
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_pause"),
                _call_tool_msg(2, "gowc_press", {"buttons": ["cross"], "ticks": 6, "wait": True}),
            ],
        )
        self.assertFalse(replies[0]["result"]["isError"], replies[0])
        self.assertFalse(replies[1]["result"]["isError"], replies[1])
        body = json.loads(replies[1]["result"]["content"][0]["text"])
        self.assertEqual(body["tick"], 108)  # 100 + (6 + 2)
        self.assertTrue(body["parked"])
        step_reqs = [r for r in self.state.requests if r["cmd"] == "step"]
        self.assertEqual(len(step_reqs), 1)
        self.assertEqual(step_reqs[0]["ticks"], 8)

    def test_screenshot_returns_downscaled_png_and_cleans_bmp(self) -> None:
        server = self._make_server()
        save_path = os.path.join(self.tmpdir.name, "saved", "full.png")
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_screenshot", {"max_width": 640, "save_path": save_path}),
            ],
        )
        res = replies[0]["result"]
        self.assertFalse(res["isError"], res)
        self.assertEqual(len(res["content"]), 2)

        img_block, text_block = res["content"]
        self.assertEqual(img_block["type"], "image")
        self.assertEqual(img_block["mimeType"], "image/png")

        png_bytes = base64.b64decode(img_block["data"])
        w, h, _ = decode_png(png_bytes)
        self.assertLessEqual(w, 640)
        self.assertEqual((w, h), (640, 360))

        meta = json.loads(text_block["text"])
        self.assertEqual(meta["width"], 1280)
        self.assertEqual(meta["height"], 720)
        self.assertEqual(meta["image_width"], 640)
        self.assertEqual(meta["image_height"], 360)
        self.assertEqual(meta["path"], os.path.abspath(save_path))
        self.assertEqual(meta["frame"], 51)

        # Full-size PNG saved to save_path
        with open(save_path, "rb") as f:
            fw, fh, _ = decode_png(f.read())
        self.assertEqual((fw, fh), (1280, 720))

        # Temporary BMP in shots_dir must be deleted
        leftover_bmps = [f for f in os.listdir(server.shots_dir) if f.endswith(".bmp")]
        self.assertEqual(leftover_bmps, [])

    def test_symbol_resolution_in_memory_tools_and_symbol_tool(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_mem_read", {"addr": "gHero", "len": 4}),
                _call_tool_msg(2, "gowc_peek", {"addr": "0x10a4f000", "type": "u32", "count": 2}),
                _call_tool_msg(3, "gowc_symbol", {"name": "gHero"}),
                _call_tool_msg(4, "gowc_symbol", {"find": "hero"}),
                _call_tool_msg(5, "gowc_symbol", {"addr": "0x10012350"}),
                _call_tool_msg(6, "gowc_mem_read", {"addr": "NoSuchSymbol", "len": 4}),
            ],
        )

        # 1: mem_read by symbol name
        self.assertFalse(replies[0]["result"]["isError"])
        mem_res = json.loads(replies[0]["result"]["content"][0]["text"])
        self.assertEqual(mem_res["addr"], "0x10a4f000")
        self.assertEqual(mem_res["hex"], "deadbeef")
        self.assertEqual(self.loaded_symbol_exes, ["/fake/build/gow1.exe"])

        # 2: peek by hex address
        self.assertFalse(replies[1]["result"]["isError"])
        peek_res = json.loads(replies[1]["result"]["content"][0]["text"])
        self.assertEqual(peek_res["values"], [42, 42])

        # 3-5: gowc_symbol modes
        sym_name = json.loads(replies[2]["result"]["content"][0]["text"])
        self.assertTrue(sym_name["found"])
        self.assertEqual(sym_name["addr"], "0x10a4f000")

        sym_find = json.loads(replies[3]["result"]["content"][0]["text"])
        self.assertEqual(sym_find["count"], 2)

        sym_addr = json.loads(replies[4]["result"]["content"][0]["text"])
        self.assertEqual(sym_addr["symbol"], "Hero::Update")
        self.assertEqual(sym_addr["offset"], 0x10)

        # 6: missing symbol returns clean tool error
        self.assertTrue(replies[5]["result"]["isError"])
        self.assertIn("NoSuchSymbol", replies[5]["result"]["content"][0]["text"])

    def test_runner_scenario_and_env_catalog_tools(self) -> None:
        catalog_path = os.path.join(self.tmpdir.name, "env_catalog.json")
        server = self._make_server(env_catalog_path=catalog_path)

        # Missing catalog is tolerated without error
        r_absent = _rpc_roundtrip(server, [_call_tool_msg(1, "gowc_env_catalog")])
        self.assertFalse(r_absent[0]["result"]["isError"])
        absent_data = json.loads(r_absent[0]["result"]["content"][0]["text"])
        self.assertFalse(absent_data["available"])
        self.assertEqual(absent_data["entries"], [])

        # Write catalog and query with grep
        with open(catalog_path, "w", encoding="utf-8") as f:
            json.dump(
                [
                    {"name": "GOWC_FIXED_STEP", "description": "Fixed 1/60s simulation timestep"},
                    {"name": "GOWC_SHOT", "description": "Take automatic screenshots"},
                ],
                f,
            )

        scenario_path = os.path.join(self.tmpdir.name, "smoke.json")
        with open(scenario_path, "w", encoding="utf-8") as f:
            f.write("{}")

        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_build", {"targets": ["gow1", "gow2"]}),
                _call_tool_msg(2, "gowc_launch", {"game": "gow1", "paused": True, "fixed_step": True, "size": "3440x1440"}),
                _call_tool_msg(3, "gowc_running"),
                _call_tool_msg(4, "gowc_scenario", {"path": scenario_path}),
                _call_tool_msg(5, "gowc_env_catalog", {"grep": "fixed"}),
                _call_tool_msg(6, "gowc_stop", {"force": True}),
                _call_tool_msg(7, "gowc_command", {"cmd": "gow1_custom", "args": {"foo": "bar"}}),
                _call_tool_msg(8, "gowc_help"),
            ],
        )
        for r in replies:
            self.assertFalse(r["result"]["isError"], r)

        launch_kwargs = [kw for name, kw in self.runner_calls if name == "launch"][-1]
        self.assertEqual(launch_kwargs["size"], "3440x1440")

        scen_data = json.loads(replies[3]["result"]["content"][0]["text"])
        self.assertTrue(scen_data["passed"])
        self.assertEqual(scen_data["log"], ["Running smoke.json", "Step 1 ok"])

        cat_data = json.loads(replies[4]["result"]["content"][0]["text"])
        self.assertTrue(cat_data["available"])
        self.assertEqual(cat_data["count"], 1)
        self.assertEqual(cat_data["entries"][0]["name"], "GOWC_FIXED_STEP")

        custom_data = json.loads(replies[6]["result"]["content"][0]["text"])
        self.assertEqual(custom_data["echo"], "bar")

    def test_connection_refused_and_reconnect_after_error(self) -> None:
        # Allocate an unused port by binding and immediately closing a socket.
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
            s.bind(("127.0.0.1", 0))
            dead_port = s.getsockname()[1]

        created: list[int] = []

        def _counting_factory(host: str, port: int) -> _TestTCPClient:
            created.append(port)
            return _TestTCPClient(host, port)

        server = HarnessMCPServer(
            host="127.0.0.1",
            port=dead_port,
            client_factory=_counting_factory,
            repo_root=self.tmpdir.name,
        )
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_status"),
                _call_tool_msg(2, "gowc_status"),
            ],
        )
        self.assertTrue(replies[0]["result"]["isError"])
        msg = replies[0]["result"]["content"][0]["text"]
        self.assertIn("gowc_launch", msg)
        self.assertIn(str(dead_port), msg)
        # Client must have been reset after first connection error and re-created on second call
        self.assertEqual(len(created), 2)

    def test_errors_unknown_tool_unknown_method_and_malformed_json(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                "{not valid json",
                json.dumps({"jsonrpc": "2.0", "id": 1, "method": "no/such/method"}),
                _call_tool_msg(2, "gowc_nonexistent"),
                json.dumps({"jsonrpc": "2.0", "id": 3, "method": "ping"}),
            ],
        )
        self.assertEqual(len(replies), 4)
        # Malformed JSON -> -32700 Parse error, server continues running
        self.assertEqual(replies[0]["error"]["code"], -32700)
        self.assertIsNone(replies[0]["id"])
        # Unknown method -> -32601 Method not found
        self.assertEqual(replies[1]["id"], 1)
        self.assertEqual(replies[1]["error"]["code"], -32601)
        # Unknown tool -> CallToolResult with isError=True
        self.assertEqual(replies[2]["id"], 2)
        self.assertTrue(replies[2]["result"]["isError"])
        self.assertIn("gowc_nonexistent", replies[2]["result"]["content"][0]["text"])
        # Subsequent valid request still succeeds
        self.assertEqual(replies[3]["id"], 3)
        self.assertEqual(replies[3]["result"], {})

    def test_settings_vars_game_state_pad_mem_and_log(self) -> None:
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_settings"),
                _call_tool_msg(2, "gowc_settings", {"name": "Upscaler", "value": "FSR"}),
                _call_tool_msg(3, "gowc_settings", {"name": "Upscaler"}),
                _call_tool_msg(4, "gowc_var"),
                _call_tool_msg(5, "gowc_var", {"name": "god", "value": 1}),
                _call_tool_msg(6, "gowc_var", {"name": "god"}),
                _call_tool_msg(7, "gowc_game_state"),
                _call_tool_msg(8, "gowc_hero_warp", {"x": 10.5, "y": 20.0, "z": -5.0}),
                _call_tool_msg(9, "gowc_hero_set", {"health": 80, "red_orbs": 999}),
                _call_tool_msg(10, "gowc_mem_write", {"addr": "gHero", "hex": "cafe babe"}),
                _call_tool_msg(11, "gowc_poke", {"addr": "gHero", "type": "u32", "values": [1, 2]}),
                _call_tool_msg(12, "gowc_call", {"addr": "Hero::Update", "args": ["gHero", 1], "ret": "u64"}),
                _call_tool_msg(13, "gowc_log_tail", {"since": 0, "max": 50}),
                _call_tool_msg(14, "gowc_pad", {"script": "0+4:cross;10+4:circle", "append": True}),
                _call_tool_msg(15, "gowc_pad_clear"),
                _call_tool_msg(16, "gowc_input_mode", {"script_only": True}),
                _call_tool_msg(17, "gowc_wait", {}),
                _call_tool_msg(18, "gowc_wait", {"ticks": 1, "frames": 1}),
            ],
        )
        for r in replies[:16]:
            self.assertFalse(r["result"]["isError"], r)

        self.assertEqual(
            json.loads(replies[2]["result"]["content"][0]["text"])["settings"]["Upscaler"],
            "FSR",
        )
        self.assertEqual(json.loads(replies[5]["result"]["content"][0]["text"])["value"], 1)
        self.assertEqual(json.loads(replies[6]["result"]["content"][0]["text"])["level"], "athn01a")
        self.assertEqual(json.loads(replies[7]["result"]["content"][0]["text"])["hero_pos"], [10.5, 20.0, -5.0])
        self.assertEqual(json.loads(replies[9]["result"]["content"][0]["text"])["len"], 4)
        self.assertEqual(json.loads(replies[11]["result"]["content"][0]["text"])["ret"], 1234)
        self.assertEqual(json.loads(replies[12]["result"]["content"][0]["text"])["next"], 2)
        self.assertTrue(json.loads(replies[15]["result"]["content"][0]["text"])["script_only"])

        # Invalid wait combinations must return clean tool errors
        self.assertTrue(replies[16]["result"]["isError"])
        self.assertTrue(replies[17]["result"]["isError"])

    def test_scenario_failure_sets_is_error_and_preserves_logs(self) -> None:
        server = self._make_server(scenario_module=_make_fake_scenario_module(pass_result=False))
        scenario_path = os.path.join(self.tmpdir.name, "fail.json")
        with open(scenario_path, "w", encoding="utf-8") as f:
            f.write("{}")
        replies = _rpc_roundtrip(server, [_call_tool_msg(1, "gowc_scenario", {"path": scenario_path})])
        self.assertTrue(replies[0]["result"]["isError"])
        body = json.loads(replies[0]["result"]["content"][0]["text"])
        self.assertFalse(body["passed"])
        self.assertEqual(body["log"], ["Running fail.json", "Step 1 ok"])

    def test_subprocess_launcher_over_pipes(self) -> None:
        launcher = os.path.join(_HARNESS_DIR, "gowc-harness-mcp")
        self.assertTrue(os.access(launcher, os.X_OK), "gowc-harness-mcp must be executable")

        proc = subprocess.Popen(
            [sys.executable, launcher, "--port", str(self.tcp_server.port)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        assert proc.stdin is not None and proc.stdout is not None and proc.stderr is not None

        requests = [
            json.dumps(
                {
                    "jsonrpc": "2.0",
                    "id": 1,
                    "method": "initialize",
                    "params": {"protocolVersion": "2025-03-26"},
                }
            ),
            json.dumps({"jsonrpc": "2.0", "method": "notifications/initialized"}),
            json.dumps({"jsonrpc": "2.0", "id": 2, "method": "ping"}),
            json.dumps({"jsonrpc": "2.0", "id": 3, "method": "tools/list"}),
            "{broken json",
            json.dumps({"jsonrpc": "2.0", "id": 4, "method": "bogus/method"}),
            _call_tool_msg(5, "gowc_env_catalog"),
            _call_tool_msg(6, "gowc_does_not_exist"),
            _call_tool_msg(7, "gowc_status"),
        ]
        stdout, stderr = proc.communicate("\n".join(requests) + "\n", timeout=10)
        self.assertEqual(proc.returncode, 0, f"stderr: {stderr}")

        replies = [json.loads(line) for line in stdout.splitlines() if line.strip()]
        # 8 replies (notifications/initialized produces none)
        self.assertEqual(len(replies), 8)
        self.assertEqual(replies[0]["result"]["protocolVersion"], "2025-03-26")
        self.assertEqual(replies[1]["result"], {})
        self.assertGreaterEqual(len(replies[2]["result"]["tools"]), 30)
        self.assertEqual(replies[3]["error"]["code"], -32700)
        self.assertEqual(replies[4]["error"]["code"], -32601)
        self.assertFalse(replies[5]["result"]["isError"])
        self.assertTrue(replies[6]["result"]["isError"])
        # Live gowc_status over real pipes + real HarnessClient (if client.py is present)
        if os.path.exists(os.path.join(_HARNESS_DIR, "gowc_harness", "client.py")):
            self.assertFalse(replies[7]["result"]["isError"], replies[7])
            status_body = json.loads(replies[7]["result"]["content"][0]["text"])
            self.assertEqual(status_body["game"], "gow1")
            self.assertEqual(status_body["tick"], 100)

    def test_strict_tool_schemas_no_oneof_anyof_exclusivemin_or_bare_array(self) -> None:
        # Finding #10: strict MCP validators reject oneOf/anyOf, exclusiveMinimum, and array without items.
        server = self._make_server()
        tools = server.list_tools()

        def _walk(node: Any, path: str) -> None:
            if isinstance(node, dict):
                self.assertNotIn("oneOf", node, f"oneOf forbidden at {path}")
                self.assertNotIn("anyOf", node, f"anyOf forbidden at {path}")
                self.assertNotIn("exclusiveMinimum", node, f"exclusiveMinimum forbidden at {path}")
                self.assertNotIn("exclusiveMaximum", node, f"exclusiveMaximum forbidden at {path}")
                if node.get("type") == "array":
                    self.assertIn("items", node, f"array missing items at {path}")
                    self.assertIsInstance(node["items"], dict, f"items must be dict at {path}")
                for k, v in node.items():
                    _walk(v, f"{path}.{k}")
            elif isinstance(node, list):
                for idx, v in enumerate(node):
                    _walk(v, f"{path}[{idx}]")

        for tool in tools:
            schema = tool["inputSchema"]
            _walk(schema, tool["name"])
            if "addr" in schema.get("properties", {}):
                self.assertEqual(
                    schema["properties"]["addr"].get("type"),
                    "string",
                    f"{tool['name']}.addr must be string in schema",
                )

    def test_screenshot_default_max_width_is_640(self) -> None:
        # Finding #16: default max_width lowered to 640 so 1920x1080 frames stay under 1 MB base64.
        self.state.shot_size = (1920, 1080)
        server = self._make_server()
        replies = _rpc_roundtrip(server, [_call_tool_msg(1, "gowc_screenshot")])
        res = replies[0]["result"]
        self.assertFalse(res["isError"], res)
        meta = json.loads(res["content"][1]["text"])
        self.assertEqual((meta["width"], meta["height"]), (1920, 1080))
        self.assertEqual((meta["image_width"], meta["image_height"]), (640, 360))
        self.assertLess(len(res["content"][0]["data"]), 1024 * 1024)

    def test_symbol_offset_poke_ptr_and_unicode_superscript(self) -> None:
        # Finding #6: symbol+/-offset, poke ptr symbol resolution, int addr leniency, and no crash on '²'.
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_peek", {"addr": "gHero+0x10", "type": "u32"}),
                _call_tool_msg(2, "gowc_peek", {"addr": "Hero::Update-4", "type": "u32"}),
                _call_tool_msg(3, "gowc_peek", {"addr": 0x10A4F000, "type": "u32"}),
                _call_tool_msg(
                    4,
                    "gowc_poke",
                    {"addr": "gHero+0x4", "type": "ptr", "values": ["gHero+0x10", "Hero::Update"]},
                ),
                _call_tool_msg(
                    5,
                    "gowc_call",
                    {"addr": "Hero::Update+4", "args": ["gHero+8", "-1"], "ret": "u64"},
                ),
                _call_tool_msg(6, "gowc_peek", {"addr": "²", "type": "u32"}),
                _call_tool_msg(7, "gowc_symbol", {"name": "gHero", "exe": ""}),
            ],
        )
        for idx in (0, 1, 2, 3, 4, 6):
            self.assertFalse(replies[idx]["result"]["isError"], replies[idx])

        peek_reqs = [r for r in self.state.requests if r["cmd"] == "peek"]
        self.assertEqual(peek_reqs[0]["addr"], "0x10a4f010")
        self.assertEqual(peek_reqs[1]["addr"], "0x1001233c")
        self.assertEqual(peek_reqs[2]["addr"], "0x10a4f000")

        poke_req = [r for r in self.state.requests if r["cmd"] == "poke"][0]
        self.assertEqual(poke_req["addr"], "0x10a4f004")
        self.assertEqual(poke_req["values"], ["0x10a4f010", "0x10012340"])

        call_req = [r for r in self.state.requests if r["cmd"] == "call"][0]
        self.assertEqual(call_req["addr"], "0x10012344")
        self.assertEqual(call_req["args"], ["0x10a4f008", -1])

        # '²' must return a clean tool error, NOT "Internal error".
        self.assertTrue(replies[5]["result"]["isError"])
        err_text = replies[5]["result"]["content"][0]["text"]
        self.assertNotIn("Internal error", err_text)
        self.assertIn("unknown symbol", err_text)

        # Finding #19: exe="" queries info.exe instead of failing on empty path.
        sym_res = json.loads(replies[6]["result"]["content"][0]["text"])
        self.assertTrue(sym_res["found"])
        self.assertEqual(sym_res["addr"], "0x10a4f000")

        # Symbol table cached per exe path + mtime (loaded only once across all symbolic calls).
        self.assertEqual(len(self.loaded_symbol_exes), 1)

    def test_jsonrpc_notification_null_id_and_invalid_ids(self) -> None:
        # Finding #19: notifications/* with id=null must produce no reply; invalid id types -> -32600.
        server = self._make_server()
        replies = _rpc_roundtrip(
            server,
            [
                json.dumps({"jsonrpc": "2.0", "id": None, "method": "notifications/initialized"}),
                json.dumps({"jsonrpc": "2.0", "id": True, "method": "ping"}),
                json.dumps({"jsonrpc": "2.0", "id": [1], "method": "ping"}),
                json.dumps({"jsonrpc": "2.0", "id": {}, "method": "ping"}),
                json.dumps({"jsonrpc": "2.0", "id": "ok-id", "method": "ping"}),
            ],
        )
        self.assertEqual(len(replies), 4)
        for r in replies[:3]:
            self.assertEqual(r["error"]["code"], -32600)
            self.assertIsNone(r["id"])
        self.assertEqual(replies[3], {"jsonrpc": "2.0", "id": "ok-id", "result": {}})

    def test_stale_socket_auto_reconnects_after_external_restart(self) -> None:
        # Finding #19: if the server restarts externally, an already-open client transparently reconnects.
        calls_count = [0]

        class _FlakyOnceClient(_TestTCPClient):
            def request(self, cmd: str, **args: Any) -> dict[str, Any]:
                calls_count[0] += 1
                if calls_count[0] == 3:
                    # Simulate external restart closing the previously-open socket.
                    raise ConnectionResetError("connection reset by peer")
                return super().request(cmd, **args)

        server = HarnessMCPServer(
            host="127.0.0.1",
            port=self.tcp_server.port,
            client_factory=lambda h, p: _FlakyOnceClient(h, p),
            repo_root=self.tmpdir.name,
        )
        replies = _rpc_roundtrip(
            server,
            [
                _call_tool_msg(1, "gowc_status"),
                _call_tool_msg(2, "gowc_status"),
            ],
        )
        self.assertFalse(replies[0]["result"]["isError"], replies[0])
        self.assertFalse(replies[1]["result"]["isError"], replies[1])
        # Call 1 made 2 requests (info, status); Call 2 hit reset on info (#3), reconnected, retried info (#4) + status (#5).
        self.assertEqual(calls_count[0], 5)

    def test_ping_responds_during_long_build(self) -> None:
        # Finding #19: long-running gowc_build must not block JSON-RPC ping responses.
        build_started = threading.Event()
        allow_build_finish = threading.Event()
        slow_runner = types.SimpleNamespace()

        def _slow_build(targets=("gow1",), jobs=None, verbose=False) -> int:
            build_started.set()
            allow_build_finish.wait(timeout=5.0)
            return 0

        slow_runner.build = _slow_build
        server = self._make_server(runner_module=slow_runner)

        r_in, w_in = os.pipe()
        r_out, w_out = os.pipe()
        in_f = os.fdopen(r_in, "r", encoding="utf-8")
        out_f = os.fdopen(w_out, "w", encoding="utf-8", buffering=1)
        writer_f = os.fdopen(w_in, "w", encoding="utf-8", buffering=1)
        reader_f = os.fdopen(r_out, "r", encoding="utf-8")

        t = threading.Thread(target=server.serve, args=(in_f, out_f), daemon=True)
        t.start()
        try:
            writer_f.write(_call_tool_msg(1, "gowc_build", {"targets": ["gow1"]}) + "\n")
            self.assertTrue(build_started.wait(timeout=3.0), "build did not start")
            # Send ping while gowc_build is still blocked!
            writer_f.write(json.dumps({"jsonrpc": "2.0", "id": 2, "method": "ping"}) + "\n")
            first_reply = json.loads(reader_f.readline())
            self.assertEqual(first_reply, {"jsonrpc": "2.0", "id": 2, "result": {}})
            allow_build_finish.set()
            second_reply = json.loads(reader_f.readline())
            self.assertEqual(second_reply["id"], 1)
            self.assertFalse(second_reply["result"]["isError"])
        finally:
            allow_build_finish.set()
            writer_f.close()
            t.join(timeout=3.0)
            in_f.close()
            out_f.close()
            reader_f.close()

    def test_fd1_reserved_child_process_stdout_cannot_corrupt_protocol(self) -> None:
        # Finding #3: spawn a real MCP server process where gowc_build spawns a real child
        # printing to its stdout (fd 1); protocol stdout must contain ONLY valid JSON-RPC.
        driver = (
            "import subprocess, sys, types\n"
            f"sys.path.insert(0, {_HARNESS_DIR!r})\n"
            "fake_runner = types.ModuleType('gowc_harness.runner')\n"
            "def _build(targets=('gow1',), jobs=None, verbose=False):\n"
            "    subprocess.run([sys.executable, '-c', \"print('[1/10] Building CXX object foo.cpp.obj')\"], check=True)\n"
            "    return 0\n"
            "fake_runner.build = _build\n"
            "sys.modules['gowc_harness.runner'] = fake_runner\n"
            "from gowc_harness import mcp_server\n"
            "raise SystemExit(mcp_server.main([]))\n"
        )
        proc = subprocess.Popen(
            [sys.executable, "-c", driver],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        reqs = [
            _call_tool_msg(1, "gowc_build", {"targets": ["gow1"]}),
            json.dumps({"jsonrpc": "2.0", "id": 2, "method": "ping"}),
        ]
        stdout, stderr = proc.communicate("\n".join(reqs) + "\n", timeout=10)
        self.assertEqual(proc.returncode, 0, stderr)
        # Every single line on stdout MUST parse as valid JSON-RPC (no build log contamination).
        lines = [ln for ln in stdout.splitlines() if ln.strip()]
        replies = [json.loads(ln) for ln in lines]
        self.assertEqual(len(replies), 2)
        by_id = {r["id"]: r for r in replies}
        self.assertFalse(by_id[1]["result"]["isError"])
        self.assertEqual(by_id[2]["result"], {})
        self.assertIn("[1/10] Building CXX object foo.cpp.obj", stderr)


if __name__ == "__main__":
    unittest.main()
