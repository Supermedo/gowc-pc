"""Unit tests for gowc_harness.client (HarnessClient and HarnessError)."""
from __future__ import annotations

import json
import os
import socket
import sys
import threading
import time
import unittest
from unittest import mock

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import DEFAULT_PORT
from gowc_harness.client import HarnessClient, HarnessError, resolve_port
from gowc_harness.mock_game import MEM_BASE, MockGame


def _start_raw_server(handler):
    """Start a tiny single-accept TCP server for protocol edge-case tests."""
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.bind(("127.0.0.1", 0))
    srv.listen(4)
    port = srv.getsockname()[1]

    def _run():
        try:
            conn, _ = srv.accept()
            with conn:
                handler(conn)
        except OSError:
            pass
        finally:
            srv.close()

    thread = threading.Thread(target=_run, daemon=True)
    thread.start()
    return port, thread


class TestHarnessClient(unittest.TestCase):
    def setUp(self) -> None:
        self.game = MockGame(port=0, game="gow1").start()

    def tearDown(self) -> None:
        self.game.stop()

    def test_port_resolution(self) -> None:
        with mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("GOWC_HARNESS_PORT", None)
            self.assertEqual(resolve_port(None), DEFAULT_PORT)
            self.assertEqual(HarnessClient().port, DEFAULT_PORT)

        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PORT": "29123"}):
            self.assertEqual(resolve_port(None), 29123)
            self.assertEqual(HarnessClient().port, 29123)
            self.assertEqual(HarnessClient(port=12345).port, 12345)

        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PORT": "notaport"}):
            with self.assertRaises(HarnessError):
                HarnessClient()

    def test_lazy_connect_and_context_manager(self) -> None:
        client = HarnessClient(port=self.game.port)
        try:
            reply = client.request("ping")
            self.assertTrue(reply["ok"])
            self.assertTrue(reply["pong"])
            self.assertEqual(reply["id"], 1)

            reply2 = client.request("ping")
            self.assertEqual(reply2["id"], 2)
        finally:
            client.close()

        with HarnessClient(port=self.game.port) as cm_client:
            info = cm_client.info()
            self.assertEqual(info["game"], "gow1")
            self.assertEqual(info["port"], self.game.port)

    def test_convenience_methods(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            self.assertTrue(c.ping()["pong"])
            self.assertIn("commands", c.help())
            self.assertEqual(c.info()["game"], "gow1")
            self.assertIn("tick", c.status())

            paused = c.pause()
            self.assertTrue(paused["paused"])
            self.assertTrue(paused["parked"])
            t0 = paused["tick"]

            stepped = c.step(4)
            self.assertEqual(stepped["tick"], t0 + 4)
            self.assertTrue(stepped["parked"])

            resumed = c.resume()
            self.assertFalse(resumed["paused"])

            waited = c.wait(ticks=2, timeout_ms=2000)
            self.assertFalse(waited["timed_out"])
            self.assertGreaterEqual(waited["tick"], resumed["tick"] + 2)

            c.pad("0+4:cross", append=True)
            c.pad_clear()
            self.assertTrue(c.input_mode(True)["script_only"])

            self.assertIn("Upscaler", c.settings_get()["settings"])
            self.assertEqual(c.settings_set("Upscaler", "FSR")["value"], "FSR")
            self.assertEqual(c.var_set("god", 1)["value"], 1)
            self.assertEqual(c.var_get("god")["value"], 1)
            self.assertTrue(any(v["name"] == "god" for v in c.var_list()["vars"]))
            self.assertIn("lines", c.log_tail())
            self.assertEqual(c.window(width=1600, height=900)["window_w"], 1600)

            c.mem_write(MEM_BASE, "deadbeef")
            self.assertEqual(c.mem_read(MEM_BASE, 4)["hex"], "deadbeef")
            c.poke(MEM_BASE + 16, "u32", [0x11223344])
            self.assertEqual(c.peek(MEM_BASE + 16, "u32")["values"], [0x11223344])
            self.assertEqual(c.call(MEM_BASE, [10, 20], ret="u32")["ret"], 30)

            self.assertEqual(c.hero_warp(1.0, 2.0, 3.0)["hero_pos"], [1.0, 2.0, 3.0])
            self.assertEqual(c.hero_set(health=55.0, red_orbs=999)["red_orbs"], 999)
            self.assertEqual(c.game_state()["hero_pos"], [1.0, 2.0, 3.0])

    def test_unknown_command_raises_with_reply(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.request("no_such_command")
            self.assertIn("unknown command: no_such_command", str(ctx.exception))
            self.assertIsInstance(ctx.exception.reply, dict)
            self.assertFalse(ctx.exception.reply["ok"])
            # Connection remains usable after a protocol-level error.
            self.assertTrue(c.ping()["pong"])

    def test_connection_refused(self) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.bind(("127.0.0.1", 0))
        unused_port = sock.getsockname()[1]
        sock.close()

        client = HarnessClient(port=unused_port, timeout=1.0)
        with self.assertRaises(HarnessError) as ctx:
            client.request("ping")
        self.assertIsNone(ctx.exception.reply)

    def test_timeout_override_and_timeout_ms_extension(self) -> None:
        received: list[dict] = []

        def _slow_server(conn: socket.socket) -> None:
            data = conn.recv(4096)
            req = json.loads(data.decode("utf-8").strip())
            received.append(req)
            time.sleep(0.4)
            reply = {"id": req["id"], "ok": True, "done": True}
            try:
                conn.sendall((json.dumps(reply) + "\n").encode("utf-8"))
            except OSError:
                pass

        # 1. _timeout is honored and NOT sent over the wire.
        port1, t1 = _start_raw_server(_slow_server)
        with HarnessClient(port=port1, timeout=5.0) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.request("slow", _timeout=0.1)
            self.assertIn("timed out", str(ctx.exception))
        t1.join(timeout=2.0)
        self.assertEqual(len(received), 1)
        self.assertNotIn("_timeout", received[0])

        # 2. timeout_ms extends a tiny client timeout automatically.
        received.clear()
        port2, t2 = _start_raw_server(_slow_server)
        with HarnessClient(port=port2, timeout=0.05) as c:
            reply = c.request("slow", timeout_ms=2000)
            self.assertTrue(reply["done"])
        t2.join(timeout=2.0)

    def test_partial_line_and_multi_megabyte_reply(self) -> None:
        big_payload = "A" * (2 * 1024 * 1024 + 1234)  # > 2 MiB

        def _chunked_server(conn: socket.socket) -> None:
            data = conn.recv(4096)
            req = json.loads(data.decode("utf-8").strip())
            reply = {"id": req["id"], "ok": True, "blob": big_payload}
            raw = (json.dumps(reply) + "\n").encode("utf-8")
            # Send in small partial chunks, including split across header/body.
            step = 13107
            for i in range(0, len(raw), step):
                conn.sendall(raw[i : i + step])

        port, thread = _start_raw_server(_chunked_server)
        with HarnessClient(port=port, timeout=10.0) as c:
            reply = c.request("big")
            self.assertEqual(len(reply["blob"]), len(big_payload))
            self.assertEqual(reply["blob"], big_payload)
        thread.join(timeout=2.0)

    def test_reply_id_mismatch_raises(self) -> None:
        def _bad_id_server(conn: socket.socket) -> None:
            conn.recv(4096)
            conn.sendall(b'{"id":999,"ok":true}\n')

        port, thread = _start_raw_server(_bad_id_server)
        with HarnessClient(port=port, timeout=2.0) as c:
            with self.assertRaises(HarnessError) as ctx:
                c.request("ping")
            self.assertIn("id mismatch", str(ctx.exception))
        thread.join(timeout=2.0)

    def test_thread_safe_requests(self) -> None:
        errors: list[Exception] = []
        results: list[int] = []
        lock = threading.Lock()

        with HarnessClient(port=self.game.port, timeout=5.0) as c:
            def _worker(n: int) -> None:
                try:
                    for i in range(15):
                        reply = c.request("call", addr=MEM_BASE, args=[n, i], ret="u32")
                        with lock:
                            results.append(reply["ret"])
                except Exception as exc:
                    with lock:
                        errors.append(exc)

            threads = [threading.Thread(target=_worker, args=(k,)) for k in range(6)]
            for t in threads:
                t.start()
            for t in threads:
                t.join(timeout=10.0)

        self.assertEqual(errors, [])
        self.assertEqual(len(results), 90)

    def test_advance_uses_step_when_paused_and_wait_when_running(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            # While running -> uses wait
            r0 = c.status()
            w = c.advance(3, timeout_ms=2000)
            self.assertIn("timed_out", w)
            self.assertFalse(w["timed_out"])
            self.assertGreaterEqual(w["tick"], r0["tick"] + 3)

            # While paused -> uses step
            p = c.pause()
            t0 = p["tick"]
            s = c.advance(5, timeout_ms=2000)
            self.assertTrue(s["parked"])
            self.assertEqual(s["tick"], t0 + 5)

    def test_wait_default_timeout_extends_socket_timeout(self) -> None:
        seen_timeouts: list[float | None] = []

        def _slow_wait_server(conn: socket.socket) -> None:
            data = conn.recv(4096)
            if not data:
                return
            req = json.loads(data.decode("utf-8").strip())
            time.sleep(0.2)
            reply = {"id": req["id"], "ok": True, "tick": 1, "frame": 1, "timed_out": True}
            conn.sendall((json.dumps(reply) + "\n").encode("utf-8"))

        class _SpySocket:
            def __init__(self, inner: socket.socket) -> None:
                self._inner = inner

            def settimeout(self, t: float | None) -> None:
                seen_timeouts.append(t)
                self._inner.settimeout(t)

            def __getattr__(self, name: str):
                return getattr(self._inner, name)

        port, thread = _start_raw_server(_slow_wait_server)
        with HarnessClient(port=port, timeout=0.05) as c:
            assert c._sock is not None
            c._sock = _SpySocket(c._sock)  # type: ignore[assignment]
            reply = c.wait(frames=999999)
            self.assertTrue(reply["timed_out"])
        thread.join(timeout=2.0)
        # Socket timeout must be extended past C++ wait's 30000 ms default (30s + grace = 35s).
        self.assertTrue(any(t is not None and t >= 35.0 for t in seen_timeouts), seen_timeouts)

    def test_reserved_keys_rejected_in_request_args(self) -> None:
        with HarnessClient(port=self.game.port) as c:
            with self.assertRaises(HarnessError):
                c.request("ping", id=999)
            # Connection remains usable after rejecting invalid args.
            self.assertTrue(c.ping()["pong"])


if __name__ == "__main__":
    unittest.main()
