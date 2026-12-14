"""TCP JSON-lines client for the God of War Collection PC agent harness.

Implements the host-side wire protocol defined in ``docs/AGENT_HARNESS_PROTOCOL.md``
(section 2 and section 7). Standard library only; Python 3.9+.
"""
from __future__ import annotations

import json
import os
import socket
import threading
import time
from typing import Any

from . import DEFAULT_PORT

# Protocol allows lines up to 1 MiB; allow a generous client-side ceiling for
# multi-MiB replies while still bounding memory on malformed streams.
_MAX_LINE_BYTES = 16 * 1024 * 1024
_RECV_CHUNK = 65536
_TIMEOUT_GRACE_SECONDS = 5.0


class HarnessError(Exception):
    """Raised when the game replies with ``ok: false`` or the link fails."""

    def __init__(self, message: str, reply: dict[str, Any] | None = None) -> None:
        super().__init__(message)
        self.reply: dict[str, Any] | None = reply


def resolve_port(port: int | None = None) -> int:
    """Resolve an explicit port, ``$GOWC_HARNESS_PORT``, or ``DEFAULT_PORT``."""
    if port is not None:
        return int(port)
    env_val = os.environ.get("GOWC_HARNESS_PORT", "").strip()
    if env_val:
        try:
            return int(env_val)
        except ValueError as exc:
            raise HarnessError(
                f"invalid GOWC_HARNESS_PORT value: {env_val!r}"
            ) from exc
    return DEFAULT_PORT


class HarnessClient:
    """Thread-safe, line-buffered TCP client for the agent harness protocol."""

    def __init__(
        self,
        host: str = "127.0.0.1",
        port: int | None = None,
        timeout: float = 30.0,
    ) -> None:
        self.host: str = host
        self.port: int = resolve_port(port)
        self.timeout: float = float(timeout)
        self._sock: socket.socket | None = None
        self._buf: bytearray = bytearray()
        self._next_id: int = 1
        self._lock: threading.RLock = threading.RLock()

    def connect(self) -> HarnessClient:
        """Open the TCP connection if not already connected and return ``self``."""
        with self._lock:
            if self._sock is not None:
                return self
            try:
                sock = socket.create_connection(
                    (self.host, self.port), timeout=self.timeout
                )
                sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError as exc:
                raise HarnessError(
                    f"failed to connect to {self.host}:{self.port}: {exc}"
                ) from exc
            self._sock = sock
            self._buf.clear()
            return self

    def close(self) -> None:
        """Close the TCP connection if open."""
        with self._lock:
            sock = self._sock
            self._sock = None
            self._buf.clear()
            if sock is not None:
                try:
                    sock.close()
                except OSError:
                    pass

    def __enter__(self) -> HarnessClient:
        return self.connect()

    def __exit__(self, exc_type: Any, exc: Any, tb: Any) -> None:
        self.close()

    def _close_unlocked(self) -> None:
        sock = self._sock
        self._sock = None
        self._buf.clear()
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass

    def _read_line_unlocked(self, timeout: float) -> bytes:
        assert self._sock is not None
        sock = self._sock
        deadline = time.monotonic() + timeout
        while True:
            nl = self._buf.find(b"\n")
            if nl != -1:
                line = bytes(self._buf[:nl])
                del self._buf[: nl + 1]
                if line.endswith(b"\r"):
                    line = line[:-1]
                return line

            if len(self._buf) > _MAX_LINE_BYTES:
                self._close_unlocked()
                raise HarnessError("reply line exceeded maximum allowed size")

            remaining = deadline - time.monotonic()
            if remaining <= 0:
                self._close_unlocked()
                raise HarnessError(f"timed out after {timeout:.3g}s waiting for reply")

            sock.settimeout(remaining)
            try:
                chunk = sock.recv(_RECV_CHUNK)
            except socket.timeout as exc:
                self._close_unlocked()
                raise HarnessError(
                    f"timed out after {timeout:.3g}s waiting for reply"
                ) from exc
            except OSError as exc:
                self._close_unlocked()
                raise HarnessError(f"connection error while reading reply: {exc}") from exc

            if not chunk:
                self._close_unlocked()
                raise HarnessError("connection closed by game")

            self._buf.extend(chunk)

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        """Send one command and return the parsed JSON reply object.

        Reserved keyword ``_timeout`` overrides the socket timeout in seconds
        (and is not sent on the wire). When ``_timeout`` is not given and
        ``timeout_ms`` is present in ``args``, the socket timeout is extended
        beyond ``timeout_ms`` so the game's own timeout fires first.
        """
        override_timeout = args.pop("_timeout", None)
        if override_timeout is not None:
            eff_timeout = float(override_timeout)
        else:
            eff_timeout = self.timeout
            timeout_ms = args.get("timeout_ms")
            if timeout_ms is None and cmd == "wait":
                timeout_ms = 30000
            if timeout_ms is not None:
                try:
                    eff_timeout = max(
                        eff_timeout,
                        float(timeout_ms) / 1000.0 + _TIMEOUT_GRACE_SECONDS,
                    )
                except (TypeError, ValueError):
                    pass

        for reserved in ("id", "cmd"):
            if reserved in args and args[reserved] is not None:
                raise HarnessError(
                    f"reserved protocol key {reserved!r} cannot be passed as an argument"
                )

        with self._lock:
            if self._sock is None:
                self.connect()
            assert self._sock is not None

            req_id = self._next_id
            self._next_id += 1

            payload: dict[str, Any] = {"id": req_id, "cmd": cmd}
            for key, value in args.items():
                if value is not None:
                    payload[key] = value

            try:
                encoded = (
                    json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode(
                        "utf-8"
                    )
                    + b"\n"
                )
            except (TypeError, ValueError) as exc:
                raise HarnessError(f"failed to encode request for {cmd!r}: {exc}") from exc

            try:
                self._sock.settimeout(eff_timeout)
                self._sock.sendall(encoded)
            except socket.timeout as exc:
                self._close_unlocked()
                raise HarnessError(
                    f"timed out sending {cmd!r} after {eff_timeout:.3g}s"
                ) from exc
            except OSError as exc:
                self._close_unlocked()
                raise HarnessError(f"connection error while sending {cmd!r}: {exc}") from exc

            raw_line = self._read_line_unlocked(eff_timeout)

        try:
            reply = json.loads(raw_line.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            self.close()
            raise HarnessError(f"invalid JSON reply from game: {exc}") from exc

        if not isinstance(reply, dict):
            self.close()
            raise HarnessError(f"expected JSON object reply, got {type(reply).__name__}")

        has_id = "id" in reply
        if has_id and reply["id"] != req_id:
            self.close()
            raise HarnessError(
                f"reply id mismatch: expected {req_id}, got {reply['id']!r}",
                reply=reply,
            )

        if not reply.get("ok", False):
            err = reply.get("error")
            msg = str(err) if err is not None else f"command {cmd!r} failed"
            raise HarnessError(msg, reply=reply)

        if not has_id:
            self.close()
            raise HarnessError(
                f"reply missing id field for request {req_id}",
                reply=reply,
            )

        return reply

    # --------------------------------------------------------- convenience helpers

    def ping(self) -> dict[str, Any]:
        return self.request("ping")

    def help(self) -> dict[str, Any]:
        return self.request("help")

    def info(self) -> dict[str, Any]:
        return self.request("info")

    def status(self) -> dict[str, Any]:
        return self.request("status")

    def pause(self, timeout_ms: int | None = None) -> dict[str, Any]:
        return self.request("pause", timeout_ms=timeout_ms)

    def resume(self) -> dict[str, Any]:
        return self.request("resume")

    def step(
        self, ticks: int = 1, timeout_ms: int | None = None
    ) -> dict[str, Any]:
        return self.request("step", ticks=ticks, timeout_ms=timeout_ms)

    def wait(
        self,
        *,
        ticks: int | None = None,
        frames: int | None = None,
        until_tick: int | None = None,
        until_frame: int | None = None,
        timeout_ms: int | None = None,
    ) -> dict[str, Any]:
        return self.request(
            "wait",
            ticks=ticks,
            frames=frames,
            until_tick=until_tick,
            until_frame=until_frame,
            timeout_ms=timeout_ms,
        )

    def advance(
        self, ticks: int, timeout_ms: int | None = None
    ) -> dict[str, Any]:
        """Advance ``ticks`` ticks whether the game is paused or running."""
        if self.status().get("paused"):
            return self.step(ticks=ticks, timeout_ms=timeout_ms)
        return self.wait(ticks=ticks, timeout_ms=timeout_ms)

    def screenshot(
        self, path: str | None = None, timeout_ms: int | None = None
    ) -> dict[str, Any]:
        return self.request("screenshot", path=path, timeout_ms=timeout_ms)

    def pad(self, script: str, append: bool = False) -> dict[str, Any]:
        return self.request("pad", script=script, append=append)

    def pad_clear(self) -> dict[str, Any]:
        return self.request("pad_clear")

    def key(self, **args: Any) -> dict[str, Any]:
        return self.request("key", **args)

    def key_clear(self) -> dict[str, Any]:
        return self.request("key_clear")

    def xpad(self, **args: Any) -> dict[str, Any]:
        return self.request("xpad", **args)

    def xpad_clear(self) -> dict[str, Any]:
        return self.request("xpad_clear")

    def input_mode(self, script_only: bool) -> dict[str, Any]:
        return self.request("input_mode", script_only=bool(script_only))

    def settings_get(self, name: str | None = None) -> dict[str, Any]:
        return self.request("settings_get", name=name)

    def settings_set(self, name: str, value: int | str) -> dict[str, Any]:
        return self.request("settings_set", name=name, value=value)

    def var_list(self) -> dict[str, Any]:
        return self.request("var_list")

    def var_get(self, name: str) -> dict[str, Any]:
        return self.request("var_get", name=name)

    def var_set(self, name: str, value: int) -> dict[str, Any]:
        return self.request("var_set", name=name, value=int(value))

    def log_tail(
        self, since: int | None = None, max: int | None = None
    ) -> dict[str, Any]:
        return self.request("log_tail", since=since, max=max)

    def window(
        self,
        width: int | None = None,
        height: int | None = None,
        fullscreen: int | bool | None = None,
    ) -> dict[str, Any]:
        fs = int(bool(fullscreen)) if fullscreen is not None else None
        return self.request("window", width=width, height=height, fullscreen=fs)

    def mem_read(self, addr: int | str, length: int) -> dict[str, Any]:
        return self.request("mem_read", addr=addr, len=int(length))

    def mem_write(self, addr: int | str, hex_data: str) -> dict[str, Any]:
        return self.request("mem_write", addr=addr, hex=hex_data)

    def peek(
        self,
        addr: int | str,
        type_name: str,
        count: int = 1,
        endian: str = "big",
    ) -> dict[str, Any]:
        return self.request(
            "peek", addr=addr, type=type_name, count=int(count), endian=endian
        )

    def poke(
        self,
        addr: int | str,
        type_name: str,
        values: Any,
        endian: str = "big",
    ) -> dict[str, Any]:
        return self.request(
            "poke", addr=addr, type=type_name, values=values, endian=endian
        )

    def call(
        self,
        addr: int | str,
        args: list[int | str] | None = None,
        ret: str = "u64",
    ) -> dict[str, Any]:
        return self.request("call", addr=addr, args=args if args is not None else [], ret=ret)

    def game_state(self) -> dict[str, Any]:
        return self.request("game_state")

    def hero_warp(self, x: float, y: float, z: float) -> dict[str, Any]:
        return self.request("hero_warp", x=float(x), y=float(y), z=float(z))

    def hero_set(
        self,
        *,
        health: float | None = None,
        magic: float | None = None,
        red_orbs: int | None = None,
    ) -> dict[str, Any]:
        return self.request("hero_set", health=health, magic=magic, red_orbs=red_orbs)

    def quit(self, code: int = 0) -> dict[str, Any]:
        return self.request("quit", code=int(code))
