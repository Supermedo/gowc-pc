"""MCP (Model Context Protocol) stdio server for the God of War Collection PC agent harness.

Speaks JSON-RPC 2.0 (newline-delimited JSON on stdin/stdout, logging strictly to stderr)
and bridges MCP tool calls to the running game's TCP harness server (127.0.0.1:28771)
and host-side helper modules (runner, symbols, scenario, png, paths).

Standard library only; Python 3.9+ compatible on Linux and Windows.
"""
from __future__ import annotations

import argparse
import base64
import contextlib
from dataclasses import dataclass
import importlib
import json
import os
import queue
import struct
import sys
import threading
import time
import traceback
from typing import Any, Callable, TextIO
import uuid

from . import DEFAULT_PORT, paths, png
from . import input_inject as _input_inject
from . import symbols as _symbols_helpers

SERVER_NAME = "gowc-harness"
SERVER_VERSION = "1.0.0"
SUPPORTED_PROTOCOL_VERSIONS = (
    "2024-11-05",
    "2025-03-26",
    "2025-06-18",
)
DEFAULT_PROTOCOL_VERSION = "2025-06-18"

SERVER_INSTRUCTIONS = (
    "Control a running God of War Collection PC build (gow1 / gow2 / gamesel) over the agent harness. "
    "Typical workflow: (1) gowc_build to compile targets if needed; "
    "(2) gowc_launch to start the game (use paused=true to park at tick 1, fixed_step=true for deterministic 1/60s steps, "
    "level=... to boot directly into a WAD, or headless=true when no screenshots are needed); "
    "(3) gowc_status to inspect connection/tick/frame/pause state, then gowc_pause / gowc_resume / gowc_step / gowc_wait to control time; "
    "(4) gowc_press or gowc_pad (with gowc_input_mode script_only=true to isolate from host input) to drive PS3 controller inputs; "
    "(5) gowc_screenshot to capture the rendered frame (downscaled inline PNG, optional full-size save_path); "
    "(6) gowc_game_state, gowc_hero_warp, gowc_hero_set, gowc_symbol, and gowc_mem_read/peek/poke/call to inspect or modify game state; "
    "(7) gowc_stop when finished. "
    "Ticks vs frames: a TICK is one read of pad port 0 by the game thread (once per game frame in play, many times while loading) — "
    "pause, step, pad scripts, and game-thread commands run at ticks. "
    "A FRAME is one presented picture (buffer flip) — screenshots capture frames (and while paused will advance ticks until a frame flips, then park again)."
)

_CONNECTION_ERROR_KEYWORDS = (
    "connection refused",
    "connection reset",
    "broken pipe",
    "not connected",
    "cannot connect",
    "failed to connect",
    "could not connect",
    "eof",
    "closed",
    "timed out",
    "timeout",
    "socket",
    "winerror 10061",
    "winerror 10054",
    "errno 111",
    "errno 104",
    "errno 32",
)

_MEM_TYPES = ["u8", "s8", "u16", "s16", "u32", "s32", "u64", "f32", "f64", "ptr", "cstr"]
_LONG_TOOLS = frozenset(
    ("gowc_build", "gowc_launch", "gowc_scenario", "gowc_suite", "gowc_record", "gowc_doctor", "gowc_benchmark")
)


class _ToolError(Exception):
    """Expected tool failure that maps to an MCP CallToolResult with isError=True."""


@dataclass(frozen=True)
class ToolResult:
    """Explicit MCP CallToolResult content list and error flag."""

    content: list[dict[str, Any]]
    is_error: bool = False


@dataclass(frozen=True)
class ToolSpec:
    """Declarative specification for an MCP tool."""

    name: str
    description: str
    input_schema: dict[str, Any]
    handler: Callable[["HarnessMCPServer", dict[str, Any]], Any]


def _compact_json(obj: Any) -> str:
    """Serialize an object to compact single-line JSON."""
    return json.dumps(obj, separators=(",", ":"), ensure_ascii=True)


def _log_err(message: str) -> None:
    """Write a diagnostic message to stderr (never stdout)."""
    sys.stderr.write(f"[gowc-harness-mcp] {message}\n")
    sys.stderr.flush()


def _resolve_port(port: int | None) -> int:
    """Determine target harness TCP port from explicit arg, $GOWC_HARNESS_PORT, or DEFAULT_PORT."""
    if port is not None:
        return int(port)
    env_val = os.environ.get("GOWC_HARNESS_PORT", "").strip()
    if env_val:
        try:
            return int(env_val)
        except ValueError:
            _log_err(f"Ignoring invalid GOWC_HARNESS_PORT={env_val!r}; using default {DEFAULT_PORT}")
    return DEFAULT_PORT


def _default_repo_root() -> str:
    """Infer the repository root from tools/harness/gowc_harness/mcp_server.py."""
    here = os.path.abspath(__file__)
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(here))))


def _strip_envelope(reply: dict[str, Any]) -> dict[str, Any]:
    """Return a copy of a game reply without JSON-lines transport envelope keys."""
    return {k: v for k, v in reply.items() if k not in ("id", "ok")}


def _is_connection_error(exc: BaseException) -> bool:
    """Check whether an exception represents a broken/refused TCP link."""
    if getattr(exc, "reply", None) is not None:
        return False
    if isinstance(exc, OSError):
        return True
    cause = exc.__cause__ or exc.__context__
    if isinstance(cause, OSError):
        return True
    msg = str(exc).lower()
    return any(kw in msg for kw in _CONNECTION_ERROR_KEYWORDS)


def _is_refused_error(exc: BaseException) -> bool:
    """Check whether an exception indicates nothing is listening on the harness port."""
    if isinstance(exc, ConnectionRefusedError):
        return True
    cause = exc.__cause__ or exc.__context__
    if isinstance(cause, ConnectionRefusedError):
        return True
    msg = str(exc).lower()
    return "refused" in msg or "winerror 10061" in msg or "errno 111" in msg


def _is_timeout_error(exc: BaseException) -> bool:
    """Check whether an exception represents a socket/operation timeout."""
    if isinstance(exc, TimeoutError):
        return True
    cause = exc.__cause__ or exc.__context__
    if isinstance(cause, TimeoutError):
        return True
    msg = str(exc).lower()
    return "timed out" in msg or "timeout" in msg


# ---------------------------------------------------------------------------
# Argument validation helpers
# ---------------------------------------------------------------------------

def _require_str(args: dict[str, Any], key: str) -> str:
    val = args.get(key)
    if not isinstance(val, str) or not val:
        raise _ToolError(f"Parameter '{key}' must be a non-empty string.")
    return val


def _opt_str(args: dict[str, Any], key: str) -> str | None:
    val = args.get(key)
    if val is None:
        return None
    if not isinstance(val, str):
        raise _ToolError(f"Parameter '{key}' must be a string.")
    return val


def _require_int(
    args: dict[str, Any],
    key: str,
    *,
    minimum: int | None = None,
    maximum: int | None = None,
) -> int:
    val = args.get(key)
    if isinstance(val, bool) or not isinstance(val, int):
        raise _ToolError(f"Parameter '{key}' must be an integer.")
    if minimum is not None and val < minimum:
        raise _ToolError(f"Parameter '{key}' must be >= {minimum} (got {val}).")
    if maximum is not None and val > maximum:
        raise _ToolError(f"Parameter '{key}' must be <= {maximum} (got {val}).")
    return val


def _opt_int(
    args: dict[str, Any],
    key: str,
    default: int | None = None,
    *,
    minimum: int | None = None,
    maximum: int | None = None,
) -> int | None:
    val = args.get(key)
    if val is None:
        return default
    if isinstance(val, bool) or not isinstance(val, int):
        raise _ToolError(f"Parameter '{key}' must be an integer.")
    if minimum is not None and val < minimum:
        raise _ToolError(f"Parameter '{key}' must be >= {minimum} (got {val}).")
    if maximum is not None and val > maximum:
        raise _ToolError(f"Parameter '{key}' must be <= {maximum} (got {val}).")
    return val


def _require_number(args: dict[str, Any], key: str) -> int | float:
    val = args.get(key)
    if isinstance(val, bool) or not isinstance(val, (int, float)):
        raise _ToolError(f"Parameter '{key}' must be a number.")
    return val


def _opt_number(args: dict[str, Any], key: str, default: float | None = None) -> int | float | None:
    val = args.get(key)
    if val is None:
        return default
    if isinstance(val, bool) or not isinstance(val, (int, float)):
        raise _ToolError(f"Parameter '{key}' must be a number.")
    return val


def _require_bool(args: dict[str, Any], key: str) -> bool:
    val = args.get(key)
    if not isinstance(val, bool):
        raise _ToolError(f"Parameter '{key}' must be a boolean.")
    return val


def _opt_bool(args: dict[str, Any], key: str, default: bool = False) -> bool:
    val = args.get(key)
    if val is None:
        return default
    if not isinstance(val, bool):
        raise _ToolError(f"Parameter '{key}' must be a boolean.")
    return val


# ---------------------------------------------------------------------------
# Server implementation
# ---------------------------------------------------------------------------

class HarnessMCPServer:
    """Stateful MCP server bridging stdio JSON-RPC 2.0 to the GOWC game harness."""

    def __init__(
        self,
        host: str = "127.0.0.1",
        port: int | None = None,
        *,
        client_factory: Callable[[str, int], Any] | None = None,
        runner_module: Any | None = None,
        symbols_module: Any | None = None,
        scenario_module: Any | None = None,
        repo_root: str | None = None,
        env_catalog_path: str | None = None,
    ) -> None:
        self.host = host
        self.port = _resolve_port(port)
        self._client_factory = client_factory or self._default_client_factory
        self._runner_module = runner_module
        self._symbols_module = symbols_module
        self._scenario_module = scenario_module
        self.repo_root = os.path.abspath(repo_root) if repo_root else _default_repo_root()
        self.env_catalog_path = (
            os.path.abspath(env_catalog_path)
            if env_catalog_path
            else os.path.join(self.repo_root, "tools", "harness", "env_catalog.json")
        )
        self.shots_dir = os.path.join(self.repo_root, "build", "harness", "shots")

        self._client: Any = None
        self._symbol_cache: dict[str, tuple[tuple[int, int] | None, Any]] = {}
        self._pkg_name = __package__ or "gowc_harness"

    # -- Module & client management -----------------------------------------

    def _import_sibling(self, name: str, injected: Any | None) -> Any:
        if injected is not None:
            return injected
        full_name = f"{self._pkg_name}.{name}"
        try:
            return importlib.import_module(full_name)
        except ImportError as exc:
            raise _ToolError(f"Required harness module '{full_name}' is not installed/available: {exc}") from exc

    def _default_client_factory(self, host: str, port: int) -> Any:
        client_mod = self._import_sibling("client", None)
        return client_mod.HarnessClient(host=host, port=port)

    def _get_client(self) -> Any:
        if self._client is None:
            self._client = self._client_factory(self.host, self.port)
        return self._client

    def _reset_client(self) -> None:
        client = self._client
        self._client = None
        if client is not None:
            try:
                close_fn = getattr(client, "close", None)
                if callable(close_fn):
                    close_fn()
            except Exception:
                pass

    def close(self) -> None:
        """Close any open TCP harness connection."""
        self._reset_client()

    def _request(self, cmd: str, *, friendly_not_running: bool = False, **args: Any) -> dict[str, Any]:
        """Send one command through the HarnessClient, resetting it on link errors.

        If a previously-open connection drops unexpectedly (e.g. after an external
        game restart), transparently reconnects and retries once.
        """
        was_open = (
            self._client is not None
            and getattr(self._client, "_sock", None) is not None
        )
        reply: Any = None
        for attempt in range(2):
            client = self._get_client()
            try:
                reply = client.request(cmd, **args)
                break
            except _ToolError:
                raise
            except Exception as exc:
                if _is_connection_error(exc):
                    self._reset_client()
                    if (
                        attempt == 0
                        and was_open
                        and cmd != "quit"
                        and not _is_timeout_error(exc)
                        and not _is_refused_error(exc)
                    ):
                        continue
                    if friendly_not_running or _is_refused_error(exc):
                        raise _ToolError(
                            f"No game is answering on {self.host}:{self.port} ({exc}). "
                            f"Start the game with gowc_launch.{self._crash_note()}"
                        ) from exc
                    raise _ToolError(
                        f"Lost connection to game harness on {self.host}:{self.port}: {exc}{self._crash_note()}"
                    ) from exc
                raise _ToolError(str(exc)) from exc

        if not isinstance(reply, dict):
            raise _ToolError(f"Unexpected non-object reply from game for '{cmd}': {reply!r}")
        if reply.get("ok") is False:
            raise _ToolError(str(reply.get("error") or f"Command '{cmd}' failed"))
        return reply

    def _advance(self, ticks: int, timeout_ms: int | None = None) -> dict[str, Any]:
        """Advance ``ticks`` ticks whether the game is paused or running."""
        client = self._get_client()
        advance_fn = getattr(client, "advance", None)
        if callable(advance_fn):
            try:
                reply = advance_fn(ticks, timeout_ms=timeout_ms)
            except _ToolError:
                raise
            except Exception as exc:
                if _is_connection_error(exc):
                    self._reset_client()
                    raise _ToolError(
                        f"Lost connection to game harness on {self.host}:{self.port}: {exc}"
                    ) from exc
                raise _ToolError(str(exc)) from exc
            if not isinstance(reply, dict):
                raise _ToolError(f"Unexpected non-object reply from game for 'advance': {reply!r}")
            if reply.get("ok") is False:
                raise _ToolError(str(reply.get("error") or "Command 'advance' failed"))
            return reply
        if self._request("status").get("paused"):
            return self._request("step", ticks=ticks, timeout_ms=timeout_ms)
        return self._request("wait", ticks=ticks, timeout_ms=timeout_ms)

    def _load_symbols(self, exe_host_path: str | None = None) -> tuple[str, Any]:
        """Load (with mtime/size caching) the SymbolTable for the running game or given exe."""
        symbols_mod = self._import_sibling("symbols", self._symbols_module)

        if exe_host_path is None:
            info = self._request("info")
            raw_exe = info.get("exe")
            if not isinstance(raw_exe, str) or not raw_exe:
                raise _ToolError("Game 'info' response did not include an 'exe' path.")
            exe_host_path = paths.to_host_path(raw_exe)

        stat_key: tuple[int, int] | None = None
        try:
            st = os.stat(exe_host_path)
            stat_key = (st.st_mtime_ns, st.st_size)
        except OSError:
            stat_key = None

        cached = self._symbol_cache.get(exe_host_path)
        if cached is not None and cached[0] == stat_key:
            return exe_host_path, cached[1]

        try:
            with contextlib.redirect_stdout(sys.stderr):
                symtab = symbols_mod.load(exe_host_path)
        except Exception as exc:
            raise _ToolError(f"Failed to load symbols from '{exe_host_path}': {exc}") from exc

        self._symbol_cache[exe_host_path] = (stat_key, symtab)
        return exe_host_path, symtab

    def _resolve_addr(self, value: Any, *, key: str = "addr") -> str:
        """Resolve an int, numeric expression, or ``symbol[+/-offset]`` to ``0x%08x``."""
        def _get_table() -> Any:
            _, symtab = self._load_symbols()
            return symtab

        try:
            resolved = _symbols_helpers.resolve_address(value, _get_table)
        except ValueError as exc:
            raise _ToolError(f"Invalid address for '{key}': {exc}") from exc
        except LookupError as exc:
            raise _ToolError(str(exc)) from exc
        return f"0x{resolved:08x}"

    # -- Tool handlers ------------------------------------------------------

    def _tool_build(self, args: dict[str, Any]) -> ToolResult:
        runner = self._import_sibling("runner", self._runner_module)
        raw_targets = args.get("targets")
        if raw_targets is None:
            targets = ("gow1",)
        else:
            if not isinstance(raw_targets, list) or not raw_targets or not all(
                isinstance(t, str) and t for t in raw_targets
            ):
                raise _ToolError("Parameter 'targets' must be a non-empty list of target names.")
            targets = tuple(raw_targets)

        jobs = _opt_int(args, "jobs", default=None, minimum=1)
        verbose = _opt_bool(args, "verbose", default=False)
        build_kwargs: dict[str, Any] = {"targets": targets, "jobs": jobs, "verbose": verbose}
        if _opt_bool(args, "native", default=False):
            build_kwargs["native"] = True

        try:
            with contextlib.redirect_stdout(sys.stderr):
                rc = int(runner.build(**build_kwargs))
        except Exception as exc:
            raise _ToolError(f"Build failed with exception: {exc}") from exc

        payload = {"ok": rc == 0, "exit_code": rc, "targets": list(targets)}
        return ToolResult(
            content=[{"type": "text", "text": _compact_json(payload)}],
            is_error=(rc != 0),
        )

    def _tool_launch(self, args: dict[str, Any]) -> dict[str, Any]:
        runner = self._import_sibling("runner", self._runner_module)
        game = _opt_str(args, "game") or "gow1"
        level = _opt_str(args, "level")
        headless = _opt_bool(args, "headless", default=False)
        visible = _opt_bool(args, "visible", default=False)
        paused = _opt_bool(args, "paused", default=False)
        fixed_step = _opt_bool(args, "fixed_step", default=False)
        fps = _opt_int(args, "fps", default=None, minimum=0)
        extra: dict[str, Any] = {} if fps is None else {"fps": fps}
        if _opt_bool(args, "audio", default=False):
            extra["audio"] = True
        size = _opt_str(args, "size")
        # runner.launch validates the "WxH" string.
        if size:
            extra["size"] = size
        if _opt_bool(args, "native", default=False):
            extra["native"] = True
        timeout = _opt_number(args, "timeout", default=180.0)
        assert timeout is not None
        if timeout <= 0:
            raise _ToolError("Parameter 'timeout' must be > 0.")

        raw_env = args.get("env")
        env: dict[str, str] | None = None
        if raw_env is not None:
            if not isinstance(raw_env, dict):
                raise _ToolError("Parameter 'env' must be an object mapping variable names to strings.")
            env = {str(k): str(v) for k, v in raw_env.items()}

        # Discard any stale connection from a previous run.
        self._reset_client()

        try:
            with contextlib.redirect_stdout(sys.stderr):
                state = runner.launch(
                    game=game,
                    port=self.port,
                    env=env,
                    headless=headless,
                    visible=visible,
                    level=level,
                    paused=paused,
                    fixed_step=fixed_step,
                    wait=True,
                    timeout=float(timeout),
                    **extra,
                )
        except Exception as exc:
            raise _ToolError(f"Failed to launch {game}: {exc}") from exc

        return state if isinstance(state, dict) else {"result": state}

    def _tool_stop(self, args: dict[str, Any]) -> dict[str, Any]:
        runner = self._import_sibling("runner", self._runner_module)
        force = _opt_bool(args, "force", default=False)
        self._reset_client()
        try:
            with contextlib.redirect_stdout(sys.stderr):
                stopped = bool(runner.stop(port=self.port, force=force))
        except Exception as exc:
            raise _ToolError(f"Failed to stop game on port {self.port}: {exc}") from exc
        self._reset_client()
        return {"stopped": stopped, "port": self.port}

    def _tool_running(self, args: dict[str, Any]) -> dict[str, Any]:
        del args
        runner = self._import_sibling("runner", self._runner_module)
        try:
            with contextlib.redirect_stdout(sys.stderr):
                state = runner.running(port=self.port)
        except Exception as exc:
            raise _ToolError(f"Failed to check running state: {exc}") from exc
        if isinstance(state, dict):
            return {"running": bool(state.get("alive", True)), **state}
        return {"running": False, "port": self.port}

    def _tool_crash(self, args: dict[str, Any]) -> dict[str, Any]:
        """PC harness: the latest crash report of this port's instance (or `report`), symbolized."""
        crash_mod = self._import_sibling("crash", None)
        report = _opt_str(args, "report")
        game = _opt_str(args, "game")
        exe = _opt_str(args, "exe")
        log_lines = _opt_int(args, "log_lines", default=20, minimum=0)
        try:
            with contextlib.redirect_stdout(sys.stderr):
                path = report or crash_mod.find_report_for_port(self.port, game or None)
                if not path:
                    dirs = ", ".join(str(p) for p in crash_mod.run_dirs_for_port(self.port, game or None))
                    raise _ToolError(f"No crash report for port {self.port} (looked in {dirs}).")
                summary = crash_mod.summarize(path, exe=exe or None, max_log=log_lines or 0)
        except _ToolError:
            raise
        except Exception as exc:
            raise _ToolError(f"Failed to read crash report: {exc}") from exc
        if args.get("text_only"):
            return {"report": summary["report"], "text": summary["text"]}
        return summary

    def _crash_note(self) -> str:
        """PC harness: ' The game crashed: ...' when this port's instance left a crash report, else ''."""
        try:
            runner = self._import_sibling("runner", self._runner_module)
            with contextlib.redirect_stdout(sys.stderr):
                state = runner.running(port=self.port)
        except Exception:
            return ""
        if isinstance(state, dict) and state.get("crashed"):
            return (
                f" The game crashed: {state.get('crash', '?')}; report {state.get('crash_report')}. "
                f"Call gowc_crash for the symbolized stack."
            )
        return ""

    def _tool_status(self, args: dict[str, Any]) -> dict[str, Any]:
        del args
        info = self._request("info", friendly_not_running=True)
        status = self._request("status", friendly_not_running=True)
        merged = _strip_envelope(info)
        merged.update(_strip_envelope(status))
        return merged

    def _tool_pause(self, args: dict[str, Any]) -> dict[str, Any]:
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        req: dict[str, Any] = {}
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("pause", **req))

    def _tool_resume(self, args: dict[str, Any]) -> dict[str, Any]:
        del args
        return _strip_envelope(self._request("resume"))

    def _tool_step(self, args: dict[str, Any]) -> dict[str, Any]:
        ticks = _opt_int(args, "ticks", default=1, minimum=1)
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        req: dict[str, Any] = {"ticks": ticks}
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("step", **req))

    def _tool_wait(self, args: dict[str, Any]) -> dict[str, Any]:
        target_keys = ("ticks", "frames", "until_tick", "until_frame")
        provided = [k for k in target_keys if args.get(k) is not None]
        if len(provided) != 1:
            raise _ToolError(
                "Specify exactly one of 'ticks', 'frames', 'until_tick', or 'until_frame'."
            )
        target_key = provided[0]
        target_val = _require_int(args, target_key, minimum=0)
        req: dict[str, Any] = {target_key: target_val}
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("wait", **req))

    def _tool_screenshot(self, args: dict[str, Any]) -> ToolResult:
        max_width = _opt_int(args, "max_width", default=640, minimum=1)
        assert max_width is not None
        save_path = _opt_str(args, "save_path")
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)

        os.makedirs(self.shots_dir, exist_ok=True)
        temp_name = f"shot_{int(time.time() * 1000)}_{uuid.uuid4().hex[:8]}.bmp"
        host_bmp_path = os.path.join(self.shots_dir, temp_name)
        game_bmp_path = paths.to_game_path(host_bmp_path)

        req: dict[str, Any] = {"path": game_bmp_path}
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms

        actual_bmp_path = host_bmp_path
        try:
            reply = self._request("screenshot", **req)
            if not os.path.exists(host_bmp_path):
                reported = reply.get("path")
                if isinstance(reported, str) and reported:
                    candidate = paths.to_host_path(reported)
                    if os.path.exists(candidate):
                        actual_bmp_path = candidate

            try:
                with open(actual_bmp_path, "rb") as f:
                    bmp_data = f.read()
            except OSError as exc:
                raise _ToolError(
                    f"Game reported screenshot success but BMP could not be read at '{actual_bmp_path}': {exc}"
                ) from exc
        finally:
            for p in {host_bmp_path, actual_bmp_path}:
                try:
                    os.unlink(p)
                except OSError:
                    pass

        saved_abs_path: str | None = None
        full_png: bytes | None = None
        if save_path:
            saved_abs_path = os.path.abspath(save_path)
            try:
                full_png = png.bmp_bytes_to_png_bytes(bmp_data, max_width=None)
                parent = os.path.dirname(saved_abs_path)
                if parent:
                    os.makedirs(parent, exist_ok=True)
                with open(saved_abs_path, "wb") as f:
                    f.write(full_png)
            except Exception as exc:
                raise _ToolError(f"Failed to save full-size PNG to '{saved_abs_path}': {exc}") from exc

        try:
            if full_png is not None:
                full_w, full_h = struct.unpack_from(">II", full_png, 16)
                if full_w <= max_width:
                    inline_png = full_png
                else:
                    inline_png = png.bmp_bytes_to_png_bytes(bmp_data, max_width=max_width)
            else:
                inline_png = png.bmp_bytes_to_png_bytes(bmp_data, max_width=max_width)
                full_w = reply.get("width")
                full_h = reply.get("height")
        except Exception as exc:
            raise _ToolError(f"Failed to encode screenshot BMP to PNG: {exc}") from exc

        out_w, out_h = struct.unpack_from(">II", inline_png, 16)
        meta: dict[str, Any] = {
            "frame": reply.get("frame"),
            "width": reply.get("width", full_w if full_w is not None else out_w),
            "height": reply.get("height", full_h if full_h is not None else out_h),
            "image_width": out_w,
            "image_height": out_h,
            "path": saved_abs_path,
        }
        return ToolResult(
            content=[
                {
                    "type": "image",
                    "data": base64.b64encode(inline_png).decode("ascii"),
                    "mimeType": "image/png",
                },
                {
                    "type": "text",
                    "text": _compact_json(meta),
                },
            ],
            is_error=False,
        )

    def _tool_press(self, args: dict[str, Any]) -> dict[str, Any]:
        buttons = args.get("buttons")
        if not isinstance(buttons, list) or not buttons or not all(
            isinstance(b, str) and b.strip() for b in buttons
        ):
            raise _ToolError("Parameter 'buttons' must be a non-empty list of button/stick input names.")
        ticks = _opt_int(args, "ticks", default=6, minimum=1)
        assert ticks is not None
        wait = _opt_bool(args, "wait", default=True)
        append = _opt_bool(args, "append", default=True)

        cleaned = [b.strip() for b in buttons]
        script = f"0+{ticks}:{','.join(cleaned)}"
        pad_reply = _strip_envelope(self._request("pad", script=script, append=append))

        result: dict[str, Any] = {"script": script, "ticks": ticks, **pad_reply}
        if wait:
            adv_reply = _strip_envelope(self._advance(ticks + 2))
            result.update(adv_reply)
        return result

    def _tool_pad(self, args: dict[str, Any]) -> dict[str, Any]:
        script = _require_str(args, "script")
        append = _opt_bool(args, "append", default=False)
        return _strip_envelope(self._request("pad", script=script, append=append))

    def _tool_pad_clear(self, args: dict[str, Any]) -> dict[str, Any]:
        del args
        return _strip_envelope(self._request("pad_clear"))

    def _tool_input_mode(self, args: dict[str, Any]) -> dict[str, Any]:
        script_only = _require_bool(args, "script_only")
        return _strip_envelope(self._request("input_mode", script_only=script_only))

    def _tool_key(self, args: dict[str, Any]) -> dict[str, Any]:
        script = _opt_str(args, "script")
        action = _opt_str(args, "action")
        raw_keys = args.get("keys")
        ticks = _opt_int(args, "ticks", default=None, minimum=1)
        frames = _opt_int(args, "frames", default=None, minimum=1)
        delay = _opt_int(args, "delay", default=0, minimum=0)
        assert delay is not None
        if ticks is not None and frames is not None:
            raise _ToolError("Specify either 'ticks' or 'frames', not both.")

        if script is not None:
            if action is not None and action.lower() != "script":
                raise _ToolError(f"Cannot combine 'script' with action '{action}'.")
            try:
                _input_inject.parse_raw_script(script, "key")
            except ValueError as exc:
                raise _ToolError(str(exc)) from exc
            append = _opt_bool(args, "append", default=False)
            return _strip_envelope(self._request("key", script=script, append=append))

        keys: list[str] | None = None
        if raw_keys is not None:
            if not isinstance(raw_keys, list) or not raw_keys or not all(
                isinstance(k, str) and k.strip() for k in raw_keys
            ):
                raise _ToolError("Parameter 'keys' must be a non-empty list of key names or VK codes.")
            keys = [k.strip() for k in raw_keys]
            for k in keys:
                try:
                    _input_inject.parse_key_token(k)
                except ValueError as exc:
                    raise _ToolError(str(exc)) from exc

        eff_action = (action.lower() if action else ("press" if keys is not None else "state"))
        if eff_action not in ("press", "hold", "release", "clear", "state"):
            raise _ToolError(f"Unknown key action '{action}'.")

        req: dict[str, Any] = {"action": eff_action}
        if keys is not None:
            req["keys"] = keys
        if eff_action in ("press", "hold") and not keys:
            raise _ToolError(f"Action '{eff_action}' requires non-empty 'keys'.")

        if eff_action == "press":
            use_frames = frames is not None
            dur = frames if use_frames else (ticks if ticks is not None else 6)
            assert dur is not None
            req["frames" if use_frames else "ticks"] = dur
            if delay:
                req["delay"] = delay
            req["append"] = _opt_bool(args, "append", default=True)
            reply = _strip_envelope(self._request("key", **req))
            if _opt_bool(args, "wait", default=True):
                if use_frames:
                    adv = _strip_envelope(self._request("wait", frames=delay + dur + 2))
                else:
                    adv = _strip_envelope(self._advance(delay + dur + 2))
                reply.update(adv)
            return reply

        return _strip_envelope(self._request("key", **req))

    def _tool_xpad(self, args: dict[str, Any]) -> dict[str, Any]:
        script = _opt_str(args, "script")
        action = _opt_str(args, "action")
        raw_btns = args.get("buttons")
        ticks = _opt_int(args, "ticks", default=None, minimum=1)
        frames = _opt_int(args, "frames", default=None, minimum=1)
        delay = _opt_int(args, "delay", default=0, minimum=0)
        assert delay is not None
        if ticks is not None and frames is not None:
            raise _ToolError("Specify either 'ticks' or 'frames', not both.")

        if script is not None:
            if action is not None and action.lower() != "script":
                raise _ToolError(f"Cannot combine 'script' with action '{action}'.")
            try:
                _input_inject.parse_raw_script(script, "xpad")
            except ValueError as exc:
                raise _ToolError(str(exc)) from exc
            append = _opt_bool(args, "append", default=False)
            return _strip_envelope(self._request("xpad", script=script, append=append))

        analog: dict[str, int] = {}
        for name in ("lt", "rt"):
            val = _opt_int(args, name, default=None, minimum=0, maximum=255)
            if val is not None:
                analog[name] = val
        for name in ("lx", "ly", "rx", "ry"):
            val = _opt_int(args, name, default=None, minimum=-32768, maximum=32767)
            if val is not None:
                analog[name] = val

        eff_action = (
            action.lower()
            if action
            else ("press" if (raw_btns is not None or analog) else "state")
        )
        if eff_action not in ("press", "hold", "set", "release", "clear", "state"):
            raise _ToolError(f"Unknown xpad action '{action}'.")

        buttons: list[str] | None = None
        if raw_btns is not None:
            if not isinstance(raw_btns, list) or not raw_btns or not all(
                isinstance(b, str) and b.strip() for b in raw_btns
            ):
                raise _ToolError("Parameter 'buttons' must be a non-empty list of Xbox input names.")
            buttons = [b.strip() for b in raw_btns]
            for b in buttons:
                try:
                    _input_inject.parse_xpad_token(b, for_release=(eff_action == "release"))
                except ValueError as exc:
                    raise _ToolError(str(exc)) from exc

        req: dict[str, Any] = {"action": eff_action, **analog}
        if buttons is not None:
            req["buttons"] = buttons
        if eff_action in ("press", "hold") and not buttons and not analog:
            raise _ToolError(f"Action '{eff_action}' requires buttons, triggers, or stick axes.")

        if eff_action == "press":
            use_frames = frames is not None
            dur = frames if use_frames else (ticks if ticks is not None else 6)
            assert dur is not None
            req["frames" if use_frames else "ticks"] = dur
            if delay:
                req["delay"] = delay
            req["append"] = _opt_bool(args, "append", default=True)
            reply = _strip_envelope(self._request("xpad", **req))
            if _opt_bool(args, "wait", default=True):
                if use_frames:
                    adv = _strip_envelope(self._request("wait", frames=delay + dur + 2))
                else:
                    adv = _strip_envelope(self._advance(delay + dur + 2))
                reply.update(adv)
            return reply

        return _strip_envelope(self._request("xpad", **req))

    def _tool_settings(self, args: dict[str, Any]) -> dict[str, Any]:
        name = _opt_str(args, "name")
        has_value = "value" in args and args["value"] is not None
        if has_value:
            if not name:
                raise _ToolError("Parameter 'name' is required when setting a value.")
            value = args["value"]
            if isinstance(value, bool):
                value = 1 if value else 0
            elif not isinstance(value, (int, float, str)):
                raise _ToolError("Parameter 'value' must be a number, string, or boolean.")
            return _strip_envelope(self._request("settings_set", name=name, value=value))
        if name is not None:
            return _strip_envelope(self._request("settings_get", name=name))
        return _strip_envelope(self._request("settings_get"))

    def _tool_var(self, args: dict[str, Any]) -> dict[str, Any]:
        name = _opt_str(args, "name")
        has_value = "value" in args and args["value"] is not None
        if has_value:
            if not name:
                raise _ToolError("Parameter 'name' is required when setting a variable.")
            value = _require_int(args, "value")
            return _strip_envelope(self._request("var_set", name=name, value=value))
        if name is not None:
            return _strip_envelope(self._request("var_get", name=name))
        return _strip_envelope(self._request("var_list"))

    def _tool_game_state(self, args: dict[str, Any]) -> dict[str, Any]:
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        req: dict[str, Any] = {}
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("game_state", **req))

    def _tool_goto(self, args: dict[str, Any]) -> ToolResult | dict[str, Any]:
        """level_load or snapshot_load, optional warp, wait for the game's ready signal, optional shot."""
        goto_mod = self._import_sibling("goto", None)
        level = _opt_str(args, "level")
        snapshot_name = _opt_str(args, "snapshot")
        if level and snapshot_name:
            raise _ToolError("specify either level or snapshot, not both")
        from_level = _opt_str(args, "from")
        until = _opt_str(args, "until") or goto_mod.DEFAULT_UNTIL
        if until not in goto_mod.UNTIL_CHOICES:
            raise _ToolError(f"until must be one of {goto_mod.UNTIL_CHOICES}, got {until!r}")
        settle = _opt_int(args, "settle_frames", default=goto_mod.DEFAULT_SETTLE_FRAMES, minimum=0) or 0
        timeout = float(_opt_number(args, "timeout", default=120.0) or 120.0)
        want_shot = _opt_bool(args, "screenshot", default=True)
        pos = args.get("pos")
        if pos is not None and (
            not isinstance(pos, list) or len(pos) != 3 or not all(isinstance(v, (int, float)) for v in pos)
        ):
            raise _ToolError("pos must be [x, y, z]")

        if snapshot_name:
            return self._tool_snapshot(
                {
                    "action": "load",
                    "name": snapshot_name,
                    "pos": pos,
                    "settle_frames": settle,
                    "timeout": timeout,
                    "until": until,
                    "screenshot": want_shot,
                    "max_width": args.get("max_width", 640),
                    **({"save_path": args["save_path"]} if args.get("save_path") else {}),
                }
            )

        def wait_ready(want_level: str | None) -> dict[str, Any]:
            deadline = time.monotonic() + timeout
            last: dict[str, Any] = {}
            while True:
                try:
                    last = self._request("game_state")
                    here = want_level is None or str(last.get("level", "")).lower() == want_level.lower()
                    if here and goto_mod.is_reached(last, until):
                        return last
                except _ToolError as exc:
                    text = str(exc)
                    if text.startswith("No game is answering") or text.startswith("Lost connection"):
                        raise
                    last = {"error": text}
                if time.monotonic() >= deadline:
                    raise _ToolError(f"not {until} within {timeout:g} s; last state: {_compact_json(last)[:600]}")
                time.sleep(0.1)

        t0 = time.monotonic()
        summary: dict[str, Any] = {}
        if self._request("status").get("paused"):
            raise _ToolError("the game is paused: resume it first (a level cannot load while the game thread is parked)")
        if level:
            current = str(self._request("game_state").get("level", ""))
            if current.lower() != level.lower():
                req: dict[str, Any] = {"name": level}
                if from_level:
                    req["from"] = from_level
                summary["load"] = _strip_envelope(self._request("level_load", **req))
        state = wait_ready(level)
        summary["load_s"] = round(time.monotonic() - t0, 2)
        if pos is not None:
            self._request("hero_warp", x=float(pos[0]), y=float(pos[1]), z=float(pos[2]))
            self._request("wait", frames=2, timeout_ms=10000)
            state = wait_ready(None)
        if settle > 0:
            self._request("wait", frames=settle, timeout_ms=max(10000, settle * 200))
            state = self._request("game_state")
        summary["total_s"] = round(time.monotonic() - t0, 2)
        keys = ("level", "flow_state_name", "ready", "playable", "screen_cover", "controls_locked",
                "camera_blending", "menu_open", "info_popup", "hero_pos", "hero_health", "camera_pos")
        summary["state"] = {k: state[k] for k in keys if k in state}
        if not want_shot:
            return summary
        shot_args: dict[str, Any] = {"max_width": _opt_int(args, "max_width", default=640, minimum=1)}
        save_path = _opt_str(args, "save_path")
        if save_path:
            shot_args["save_path"] = save_path
        result = self._tool_screenshot(shot_args)
        result.content.insert(0, {"type": "text", "text": _compact_json(summary)})
        return result

    def _tool_snapshot(self, args: dict[str, Any]) -> ToolResult | dict[str, Any]:
        """Save, load, list, delete, or rebuild saved game snapshots."""
        snap_mod = self._import_sibling("snapshot", None)
        action = _require_str(args, "action").strip().lower()
        if action not in ("save", "load", "list", "delete", "rebuild"):
            raise _ToolError("action must be one of: save, load, list, delete, rebuild")
        game = _opt_str(args, "game")
        root = os.path.join(self.repo_root, "build", "harness", "snapshots")
        try:
            if action == "list":
                return snap_mod.list_snapshots(game=game, root=root)
            if action == "rebuild":
                lib_mod = self._import_sibling("snapshot_library", None)
                only_raw = args.get("only")
                if only_raw is not None:
                    if not isinstance(only_raw, list) or not all(isinstance(x, str) for x in only_raw):
                        raise _ToolError("only must be a list of snapshot name strings")
                timeout = float(_opt_number(args, "timeout", default=120.0) or 120.0)
                launch_timeout = float(_opt_number(args, "launch_timeout", default=180.0) or 180.0)
                headless = _opt_bool(args, "headless", default=False)
                shots_dir = _opt_str(args, "shots_dir")
                return lib_mod.rebuild_library(
                    game=game,
                    only=only_raw,
                    root=root,
                    host=self.host,
                    port=self.port,
                    timeout=timeout,
                    launch_timeout=launch_timeout,
                    headless=headless,
                    shots_dir=shots_dir,
                )
            name = _require_str(args, "name")
            if action == "delete":
                return snap_mod.delete_snapshot(name, game=game, root=root)
            client = self._get_client()
            if action == "save":
                notes = _opt_str(args, "notes") or ""
                return snap_mod.save_snapshot(client, name, notes=notes, game=game, root=root)

            # action == "load"
            settle = _opt_int(args, "settle_frames", default=3, minimum=0) or 0
            timeout = float(_opt_number(args, "timeout", default=120.0) or 120.0)
            until = _opt_str(args, "until") or "playable"
            want_shot = _opt_bool(args, "screenshot", default=False)
            pos = args.get("pos")
            if pos is not None and (
                not isinstance(pos, list) or len(pos) != 3 or not all(isinstance(v, (int, float)) for v in pos)
            ):
                raise _ToolError("pos must be [x, y, z]")
            summary = snap_mod.load_snapshot(
                client,
                name,
                game=game,
                pos=pos,
                settle_frames=settle,
                timeout=timeout,
                root=root,
                until=until,
            )
            if not want_shot:
                return summary
            shot_args: dict[str, Any] = {"max_width": _opt_int(args, "max_width", default=640, minimum=1)}
            save_path = _opt_str(args, "save_path")
            if save_path:
                shot_args["save_path"] = save_path
            result = self._tool_screenshot(shot_args)
            result.content.insert(0, {"type": "text", "text": _compact_json(summary)})
            return result
        except snap_mod.HarnessError as exc:
            raise _ToolError(str(exc)) from exc

    def _tool_hero_warp(self, args: dict[str, Any]) -> dict[str, Any]:
        x = _require_number(args, "x")
        y = _require_number(args, "y")
        z = _require_number(args, "z")
        req: dict[str, Any] = {"x": x, "y": y, "z": z}
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("hero_warp", **req))

    def _tool_hero_set(self, args: dict[str, Any]) -> dict[str, Any]:
        req: dict[str, Any] = {}
        health = _opt_number(args, "health")
        magic = _opt_number(args, "magic")
        red_orbs = _opt_int(args, "red_orbs")
        if health is not None:
            req["health"] = health
        if magic is not None:
            req["magic"] = magic
        if red_orbs is not None:
            req["red_orbs"] = red_orbs
        if not req:
            raise _ToolError("Provide at least one of 'health', 'magic', or 'red_orbs'.")
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("hero_set", **req))

    def _tool_hero_upgrade(self, args: dict[str, Any]) -> dict[str, Any]:
        req: dict[str, Any] = {}
        for key in (
            "blades",
            "lightning",
            "poseidon",
            "medusa",
            "euryale",
            "thunderbolt",
            "zeus",
            "raise_dead",
            "hades",
            "berserk",
            "artemis",
            "cronos",
            "electric",
            "typhon",
            "wind",
            "atlas",
            "earth",
            "spear",
            "bone",
            "hammer",
            "olympus",
        ):
            val = _opt_int(args, key)
            if val is not None:
                req[key] = val
        if not req:
            raise _ToolError("Provide at least one upgrade level (e.g. blades, poseidon/lightning, medusa, ...).")
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("hero_upgrade", **req))

    def _tool_mem_read(self, args: dict[str, Any]) -> dict[str, Any]:
        addr = self._resolve_addr(args.get("addr"))
        length = _require_int(args, "len", minimum=1, maximum=65536)
        return _strip_envelope(self._request("mem_read", addr=addr, len=length))

    def _tool_mem_write(self, args: dict[str, Any]) -> dict[str, Any]:
        addr = self._resolve_addr(args.get("addr"))
        hex_str = _require_str(args, "hex").replace(" ", "")
        if len(hex_str) % 2 != 0:
            raise _ToolError("Parameter 'hex' must contain an even number of hex digits.")
        try:
            bytes.fromhex(hex_str)
        except ValueError as exc:
            raise _ToolError(f"Parameter 'hex' is not valid hexadecimal: {exc}") from exc
        req: dict[str, Any] = {"addr": addr, "hex": hex_str}
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("mem_write", **req))

    def _tool_peek(self, args: dict[str, Any]) -> dict[str, Any]:
        addr = self._resolve_addr(args.get("addr"))
        typ = _require_str(args, "type")
        if typ not in _MEM_TYPES:
            raise _ToolError(f"Invalid type {typ!r}; expected one of {', '.join(_MEM_TYPES)}.")
        count = _opt_int(args, "count", default=1, minimum=1)
        endian = _opt_str(args, "endian") or "big"
        if endian not in ("big", "little"):
            raise _ToolError("Parameter 'endian' must be 'big' or 'little'.")
        return _strip_envelope(
            self._request("peek", addr=addr, type=typ, count=count, endian=endian)
        )

    def _tool_poke(self, args: dict[str, Any]) -> dict[str, Any]:
        addr = self._resolve_addr(args.get("addr"))
        typ = _require_str(args, "type")
        if typ not in _MEM_TYPES:
            raise _ToolError(f"Invalid type {typ!r}; expected one of {', '.join(_MEM_TYPES)}.")
        if "values" not in args or args["values"] is None:
            raise _ToolError("Parameter 'values' is required.")
        endian = _opt_str(args, "endian") or "big"
        if endian not in ("big", "little"):
            raise _ToolError("Parameter 'endian' must be 'big' or 'little'.")
        raw_values = args["values"]
        if typ == "ptr":
            if isinstance(raw_values, list):
                values: Any = [
                    self._resolve_addr(v, key=f"values[{i}]")
                    for i, v in enumerate(raw_values)
                ]
            else:
                values = self._resolve_addr(raw_values, key="values")
        else:
            values = raw_values
        req: dict[str, Any] = {
            "addr": addr,
            "type": typ,
            "values": values,
            "endian": endian,
        }
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("poke", **req))

    def _tool_call(self, args: dict[str, Any]) -> dict[str, Any]:
        addr = self._resolve_addr(args.get("addr"))
        raw_call_args = args.get("args")
        call_args: list[Any] = []
        if raw_call_args is not None:
            if not isinstance(raw_call_args, list):
                raise _ToolError("Parameter 'args' must be a list of up to 4 integers/addresses.")
            if len(raw_call_args) > 4:
                raise _ToolError("Parameter 'args' supports at most 4 arguments.")
            for idx, item in enumerate(raw_call_args):
                if isinstance(item, bool):
                    raise _ToolError(f"Call argument [{idx}] cannot be a boolean.")
                if isinstance(item, int):
                    call_args.append(item)
                elif isinstance(item, str):
                    stripped = item.strip()
                    if stripped.isascii() and stripped.startswith("-"):
                        try:
                            call_args.append(int(stripped, 0))
                            continue
                        except ValueError:
                            pass
                    call_args.append(self._resolve_addr(item, key=f"args[{idx}]"))
                else:
                    raise _ToolError(f"Call argument [{idx}] must be an integer, hex string, or symbol name.")

        ret = _opt_str(args, "ret") or "u64"
        if ret not in ("u64", "u32", "f32", "none"):
            raise _ToolError("Parameter 'ret' must be one of 'u64', 'u32', 'f32', 'none'.")

        req: dict[str, Any] = {"addr": addr, "args": call_args, "ret": ret}
        timeout_ms = _opt_int(args, "timeout_ms", default=None, minimum=1)
        if timeout_ms is not None:
            req["timeout_ms"] = timeout_ms
        return _strip_envelope(self._request("call", **req))

    def _tool_symbol(self, args: dict[str, Any]) -> dict[str, Any]:
        modes = [k for k in ("name", "find", "addr") if args.get(k) is not None]
        if len(modes) != 1:
            raise _ToolError("Specify exactly one of 'name', 'find', or 'addr'.")
        mode = modes[0]
        raw_exe = _opt_str(args, "exe")
        exe_override = raw_exe.strip() if raw_exe is not None else None
        exe_override = exe_override or None
        exe_path, symtab = self._load_symbols(exe_host_path=exe_override)

        if mode == "name":
            name = _require_str(args, "name")
            val = symtab.lookup(name)
            return {
                "exe": exe_path,
                "name": name,
                "found": val is not None,
                "addr": f"0x{int(val):08x}" if val is not None else None,
            }
        if mode == "find":
            query = _require_str(args, "find")
            limit = _opt_int(args, "limit", default=50, minimum=1)
            assert limit is not None
            matches = symtab.find(query, limit=limit)
            return {
                "exe": exe_path,
                "query": query,
                "count": len(matches),
                "matches": [{"name": n, "addr": f"0x{int(a):08x}"} for n, a in matches],
            }
        # mode == "addr"
        raw_addr = args.get("addr")
        try:
            addr_int = _symbols_helpers.resolve_address(raw_addr, lambda: symtab)
        except LookupError:
            if isinstance(raw_addr, str):
                try:
                    addr_int = _symbols_helpers._parse_addr_arg(raw_addr)
                except ValueError as exc:
                    raise _ToolError(f"Invalid address for 'addr': {exc}") from exc
            else:
                raise _ToolError(f"Invalid address for 'addr': {raw_addr!r}")
        except ValueError as exc:
            raise _ToolError(f"Invalid address for 'addr': {exc}") from exc
        res = symtab.nearest(addr_int)
        if res is None:
            return {
                "exe": exe_path,
                "addr": f"0x{addr_int:08x}",
                "found": False,
                "symbol": None,
                "offset": None,
            }
        sym_name, offset = res
        return {
            "exe": exe_path,
            "addr": f"0x{addr_int:08x}",
            "found": True,
            "symbol": sym_name,
            "offset": int(offset),
            "offset_hex": f"0x{int(offset):x}",
        }

    def _tool_log_tail(self, args: dict[str, Any]) -> dict[str, Any]:
        req: dict[str, Any] = {}
        since = _opt_int(args, "since", default=None, minimum=0)
        max_lines = _opt_int(args, "max", default=None, minimum=1)
        if since is not None:
            req["since"] = since
        if max_lines is not None:
            req["max"] = max_lines
        return _strip_envelope(self._request("log_tail", **req))

    def _tool_command(self, args: dict[str, Any]) -> dict[str, Any]:
        cmd = _require_str(args, "cmd")
        raw_args = args.get("args")
        if raw_args is None:
            cmd_args: dict[str, Any] = {}
        elif isinstance(raw_args, dict):
            if "cmd" in raw_args or "id" in raw_args:
                raise _ToolError("Parameter 'args' must not contain reserved keys 'cmd' or 'id'.")
            cmd_args = dict(raw_args)
        else:
            raise _ToolError("Parameter 'args' must be a JSON object.")
        return _strip_envelope(self._request(cmd, **cmd_args))

    def _tool_help(self, args: dict[str, Any]) -> dict[str, Any]:
        del args
        return _strip_envelope(self._request("help"))

    def _tool_scenario(self, args: dict[str, Any]) -> ToolResult:
        scenario_mod = self._import_sibling("scenario", self._scenario_module)
        raw_path = _require_str(args, "path")
        out_dir = _opt_str(args, "out_dir")
        raw_vars = args.get("vars")
        if raw_vars is not None and not isinstance(raw_vars, dict):
            raise _ToolError("Parameter 'vars' must be a JSON object.")

        if os.path.isabs(raw_path) or os.path.exists(raw_path):
            resolved_path = os.path.abspath(raw_path)
        else:
            candidate = os.path.join(self.repo_root, raw_path)
            resolved_path = os.path.abspath(candidate) if os.path.exists(candidate) else os.path.abspath(raw_path)

        client = self._get_client()
        logs: list[str] = []

        def _collect(*parts: Any, **kwargs: Any) -> None:
            sep = str(kwargs.get("sep", " "))
            logs.append(sep.join(str(p) for p in parts))

        run_kwargs: dict[str, Any] = {"log": _collect}
        if out_dir is not None:
            run_kwargs["out_dir"] = out_dir
        if raw_vars:
            run_kwargs["vars"] = dict(raw_vars)

        try:
            with contextlib.redirect_stdout(sys.stderr):
                passed = bool(scenario_mod.run_file(resolved_path, client, **run_kwargs))
        except Exception as exc:
            if _is_connection_error(exc):
                self._reset_client()
            payload = {"path": resolved_path, "passed": False, "error": str(exc), "log": logs}
            return ToolResult(
                content=[{"type": "text", "text": _compact_json(payload)}],
                is_error=True,
            )

        payload = {"path": resolved_path, "passed": passed, "log": logs}
        return ToolResult(
            content=[{"type": "text", "text": _compact_json(payload)}],
            is_error=(not passed),
        )

    def _tool_suite(self, args: dict[str, Any]) -> ToolResult:
        suite_mod = self._import_sibling("suite", None)
        raw_paths = args.get("paths")
        if raw_paths is not None:
            if not isinstance(raw_paths, list) or not all(isinstance(p, str) and p for p in raw_paths):
                raise _ToolError("Parameter 'paths' must be a list of non-empty path strings.")
        parallel = _opt_int(args, "parallel", default=1, minimum=1)
        assert parallel is not None
        base_port = _opt_int(args, "base_port", default=self.port, minimum=1, maximum=65535)
        assert base_port is not None
        out_dir = _opt_str(args, "out_dir")
        raw_vars = args.get("vars")
        if raw_vars is not None and not isinstance(raw_vars, dict):
            raise _ToolError("Parameter 'vars' must be a JSON object.")

        logs: list[str] = []
        cf = (
            (lambda h, p, _t: self._client_factory(h, p))
            if self._client_factory != self._default_client_factory
            else None
        )
        try:
            with contextlib.redirect_stdout(sys.stderr):
                report = suite_mod.run_suite(
                    raw_paths,
                    parallel=parallel,
                    base_port=base_port,
                    vars=dict(raw_vars) if raw_vars else None,
                    out_dir=out_dir,
                    host=self.host,
                    log=logs.append,
                    runner=self._runner_module,
                    client_factory=cf,
                    repo_root=self.repo_root,
                )
        except Exception as exc:
            raise _ToolError(f"Suite failed: {exc}") from exc

        payload = dict(report)
        payload["log"] = logs
        return ToolResult(
            content=[{"type": "text", "text": _compact_json(payload)}],
            is_error=(not bool(report.get("passed"))),
        )

    def _tool_record(self, args: dict[str, Any]) -> dict[str, Any]:
        record_mod = self._import_sibling("record", None)
        frames = _require_int(args, "frames", minimum=1)
        every = _opt_int(args, "every", default=1, minimum=1)
        assert every is not None
        out_dir = _opt_str(args, "out_dir")
        mp4 = _opt_bool(args, "mp4", default=False)
        fps = _opt_number(args, "fps", default=None)
        if fps is not None and fps <= 0:
            raise _ToolError("Parameter 'fps' must be > 0.")
        timeout_ms = _opt_int(args, "timeout_ms", default=10000, minimum=1)
        assert timeout_ms is not None

        client = self._get_client()
        try:
            with contextlib.redirect_stdout(sys.stderr):
                return record_mod.record_frames(
                    client,
                    frames=frames,
                    every=every,
                    out_dir=out_dir,
                    mp4=mp4,
                    fps=float(fps) if fps is not None else None,
                    timeout_ms=timeout_ms,
                )
        except _ToolError:
            raise
        except Exception as exc:
            if _is_connection_error(exc):
                self._reset_client()
            raise _ToolError(f"Recording failed: {exc}") from exc

    def _tool_benchmark(self, args: dict[str, Any]) -> dict[str, Any]:
        bench_mod = self._import_sibling("benchmark", None)
        list_only = _opt_bool(args, "list_baselines", default=False)
        if list_only:
            return {"ok": True, "baselines": bench_mod.list_baselines()}

        scenes = _opt_str(args, "scenes")
        raw_only = args.get("only")
        only: list[str] | None = None
        if raw_only is not None:
            if isinstance(raw_only, str):
                only = [raw_only]
            elif isinstance(raw_only, list) and all(isinstance(x, str) for x in raw_only):
                only = list(raw_only)
            else:
                raise _ToolError("Parameter 'only' must be a list of scene id strings.")

        frames = _opt_int(args, "frames", default=None, minimum=1)
        warmup = _opt_int(args, "warmup", default=None, minimum=0)
        repeat = _opt_int(args, "repeat", default=bench_mod.DEFAULT_REPEAT, minimum=1)
        assert repeat is not None
        save_baseline = _opt_str(args, "save_baseline")
        compare = _opt_str(args, "compare")
        if save_baseline and compare:
            raise _ToolError("Specify at most one of 'save_baseline' or 'compare'.")
        threshold = _opt_number(args, "threshold", default=bench_mod.DEFAULT_THRESHOLD_PCT)
        assert threshold is not None
        if threshold < 0:
            raise _ToolError("Parameter 'threshold' must be >= 0.")
        size = _opt_str(args, "size") or bench_mod.DEFAULT_SIZE
        hitch_ms = _opt_number(args, "hitch_ms", default=bench_mod.DEFAULT_HITCH_MS)
        assert hitch_ms is not None
        if hitch_ms <= 0:
            raise _ToolError("Parameter 'hitch_ms' must be > 0.")
        spin_us = _opt_int(args, "spin_us", default=None, minimum=0)

        try:
            baseline = bench_mod.load_baseline(compare) if compare else None
            if save_baseline:
                bench_mod.validate_baseline_name(save_baseline)

            with contextlib.redirect_stdout(sys.stderr):
                report = bench_mod.run_benchmark(
                    scenes_file=scenes,
                    only=only,
                    frames=frames,
                    warmup=warmup,
                    repeat=repeat,
                    size=size,
                    hitch_ms=float(hitch_ms),
                    port=self.port,
                    spin_us=spin_us,
                )

            if save_baseline:
                saved_path = bench_mod.save_baseline(save_baseline, report)
                report["baseline_saved"] = str(saved_path)
                report["baseline_name"] = save_baseline

            table = bench_mod.format_run_table(report)
            if compare and baseline is not None:
                comparison = bench_mod.compare_results(report, baseline, threshold_pct=float(threshold))
                report["baseline_name"] = compare
                report["comparison"] = comparison
                report["passed"] = comparison["passed"]
                table = (
                    table
                    + "\n\n"
                    + bench_mod.format_compare_table(
                        comparison,
                        baseline_name=compare,
                        current=report,
                        baseline=baseline,
                    )
                )
            report["summary"] = table
            return report
        except _ToolError:
            raise
        except Exception as exc:
            raise _ToolError(f"Benchmark failed: {exc}") from exc

    def _tool_env_catalog(self, args: dict[str, Any]) -> dict[str, Any]:
        grep = _opt_str(args, "grep")
        if not os.path.exists(self.env_catalog_path):
            return {
                "available": False,
                "path": self.env_catalog_path,
                "count": 0,
                "entries": [],
                "note": "env_catalog.json is not present.",
            }

        try:
            with open(self.env_catalog_path, "r", encoding="utf-8") as f:
                data = json.load(f)
        except Exception as exc:
            raise _ToolError(f"Failed to read '{self.env_catalog_path}': {exc}") from exc

        if isinstance(data, list):
            entries = data
        elif isinstance(data, dict):
            raw_list = data.get("entries") or data.get("vars") or data.get("env")
            if isinstance(raw_list, list):
                entries = raw_list
            else:
                entries = [data]
        else:
            raise _ToolError("env_catalog.json did not contain a JSON list.")

        if grep:
            needle = grep.lower()
            filtered = []
            for entry in entries:
                if isinstance(entry, dict):
                    haystack = " ".join(str(v) for v in entry.values()).lower()
                else:
                    haystack = str(entry).lower()
                if needle in haystack:
                    filtered.append(entry)
            entries = filtered

        return {
            "available": True,
            "count": len(entries),
            "entries": entries,
        }

    def _tool_doctor(self, args: dict[str, Any]) -> dict[str, Any]:
        doctor_mod = self._import_sibling("doctor", None)
        live = _opt_bool(args, "live", default=False)
        live_port = _opt_int(args, "live_port", default=None, minimum=1, maximum=65535)
        timeout = _opt_number(args, "timeout", default=180.0)
        assert timeout is not None
        if timeout <= 0:
            raise _ToolError("Parameter 'timeout' must be > 0.")

        runner_override = (
            self._runner_module
            if (self._runner_module is not None and hasattr(self._runner_module, "discover_disc"))
            else None
        )
        try:
            with contextlib.redirect_stdout(sys.stderr):
                return doctor_mod.run_doctor(
                    live=live,
                    live_port=live_port,
                    live_timeout=float(timeout),
                    repo_root=self.repo_root,
                    runner_mod=runner_override,
                )
        except Exception as exc:
            raise _ToolError(f"Doctor check failed: {exc}") from exc

    # -- JSON-RPC 2.0 dispatch ----------------------------------------------

    def list_tools(self) -> list[dict[str, Any]]:
        """Return MCP Tool definitions for tools/list."""
        return [
            {
                "name": spec.name,
                "description": spec.description,
                "inputSchema": spec.input_schema,
            }
            for spec in TOOLS
        ]

    def call_tool(self, name: str, arguments: dict[str, Any]) -> dict[str, Any]:
        """Execute one tool call and return an MCP CallToolResult dict."""
        spec = TOOL_MAP.get(name)
        if spec is None:
            return {
                "content": [{"type": "text", "text": f"Unknown tool: {name}"}],
                "isError": True,
            }

        try:
            res = spec.handler(self, arguments)
        except _ToolError as exc:
            return {
                "content": [{"type": "text", "text": str(exc)}],
                "isError": True,
            }
        except Exception as exc:
            _log_err(f"Unhandled exception in tool {name}:\n{traceback.format_exc()}")
            return {
                "content": [{"type": "text", "text": f"Internal error in {name}: {exc}"}],
                "isError": True,
            }

        if isinstance(res, ToolResult):
            return {"content": res.content, "isError": res.is_error}
        return {
            "content": [{"type": "text", "text": _compact_json(res)}],
            "isError": False,
        }

    def handle_line(self, raw_line: str) -> str | None:
        """Process one newline-delimited JSON-RPC 2.0 line and return a response line or None."""
        line = raw_line.strip()
        if not line:
            return None

        try:
            msg = json.loads(line)
        except json.JSONDecodeError as exc:
            return _compact_json(
                {
                    "jsonrpc": "2.0",
                    "id": None,
                    "error": {"code": -32700, "message": f"Parse error: {exc}"},
                }
            )

        reply = self.handle_message(msg)
        return _compact_json(reply) if reply is not None else None

    def handle_message(self, msg: Any) -> dict[str, Any] | None:
        """Process one decoded JSON-RPC 2.0 message dict."""
        if not isinstance(msg, dict):
            return {
                "jsonrpc": "2.0",
                "id": None,
                "error": {"code": -32600, "message": "Invalid Request: expected a JSON object."},
            }

        raw_has_id = "id" in msg
        req_id = msg.get("id")
        if raw_has_id and req_id is not None:
            if isinstance(req_id, bool) or not isinstance(req_id, (int, str)):
                return {
                    "jsonrpc": "2.0",
                    "id": None,
                    "error": {
                        "code": -32600,
                        "message": "Invalid Request: 'id' must be a string or integer.",
                    },
                }
        has_id = raw_has_id and req_id is not None
        method = msg.get("method")

        if not isinstance(method, str) or not method:
            return {
                "jsonrpc": "2.0",
                "id": req_id if has_id else None,
                "error": {"code": -32600, "message": "Invalid Request: missing or invalid 'method'."},
            }

        params = msg.get("params")
        if params is None:
            params = {}
        elif not isinstance(params, dict):
            if not has_id:
                return None
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32602, "message": "Invalid params: expected a JSON object."},
            }

        # Notifications: never emit a reply for notifications/* (even if 'id': null).
        if method.startswith("notifications/"):
            return None

        if method == "initialize":
            req_ver = params.get("protocolVersion")
            negotiated = (
                req_ver
                if isinstance(req_ver, str) and req_ver in SUPPORTED_PROTOCOL_VERSIONS
                else DEFAULT_PROTOCOL_VERSION
            )
            result: dict[str, Any] = {
                "protocolVersion": negotiated,
                "capabilities": {"tools": {}},
                "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
                "instructions": SERVER_INSTRUCTIONS,
            }
            return {"jsonrpc": "2.0", "id": req_id, "result": result} if has_id else None

        if method == "ping":
            return {"jsonrpc": "2.0", "id": req_id, "result": {}} if has_id else None

        if method == "tools/list":
            if not has_id:
                return None
            return {"jsonrpc": "2.0", "id": req_id, "result": {"tools": self.list_tools()}}

        if method == "tools/call":
            if not has_id:
                return None
            tool_name = params.get("name")
            if not isinstance(tool_name, str) or not tool_name:
                return {
                    "jsonrpc": "2.0",
                    "id": req_id,
                    "error": {"code": -32602, "message": "Invalid params: 'name' must be a non-empty string."},
                }
            arguments = params.get("arguments")
            if arguments is None:
                arguments = {}
            elif not isinstance(arguments, dict):
                return {
                    "jsonrpc": "2.0",
                    "id": req_id,
                    "error": {"code": -32602, "message": "Invalid params: 'arguments' must be an object."},
                }
            call_result = self.call_tool(tool_name, arguments)
            return {"jsonrpc": "2.0", "id": req_id, "result": call_result}

        if not has_id:
            return None
        return {
            "jsonrpc": "2.0",
            "id": req_id,
            "error": {"code": -32601, "message": f"Method not found: {method}"},
        }

    def serve(self, in_stream: TextIO, out_stream: TextIO) -> int:
        """Read JSON-RPC lines from ``in_stream`` and write replies to ``out_stream``.

        Long-running tool calls (``gowc_build``, ``gowc_launch``, ``gowc_scenario``)
        execute on a single FIFO worker thread so ``ping`` and notifications remain
        responsive while keeping all tool calls strictly serialized in arrival order.
        """
        out_lock = threading.Lock()
        work_lock = threading.Lock()
        work_queue: queue.Queue[Any] = queue.Queue()
        worker_busy = [False]
        worker_started = [False]

        def _write_reply(reply_line: str | None) -> None:
            if reply_line is None:
                return
            with out_lock:
                out_stream.write(reply_line + "\n")
                out_stream.flush()

        def _dispatch_message(msg: Any) -> str | None:
            try:
                reply = self.handle_message(msg)
                return _compact_json(reply) if reply is not None else None
            except Exception as exc:
                _log_err(f"Unexpected dispatch failure:\n{traceback.format_exc()}")
                return _compact_json(
                    {
                        "jsonrpc": "2.0",
                        "id": None,
                        "error": {"code": -32603, "message": f"Internal error: {exc}"},
                    }
                )

        def _worker_loop() -> None:
            while True:
                item = work_queue.get()
                if item is None:
                    work_queue.task_done()
                    break
                try:
                    _write_reply(_dispatch_message(item))
                finally:
                    with work_lock:
                        work_queue.task_done()
                        if work_queue.empty():
                            worker_busy[0] = False

        worker_thread = threading.Thread(
            target=_worker_loop, name="gowc-mcp-worker", daemon=True
        )

        try:
            for raw_line in in_stream:
                line = raw_line.strip()
                if not line:
                    continue
                try:
                    msg = json.loads(line)
                except json.JSONDecodeError as exc:
                    _write_reply(
                        _compact_json(
                            {
                                "jsonrpc": "2.0",
                                "id": None,
                                "error": {"code": -32700, "message": f"Parse error: {exc}"},
                            }
                        )
                    )
                    continue

                is_tool_call = isinstance(msg, dict) and msg.get("method") == "tools/call"
                tool_name = (
                    msg.get("params", {}).get("name")
                    if is_tool_call and isinstance(msg.get("params"), dict)
                    else None
                )
                use_worker = False
                if is_tool_call:
                    with work_lock:
                        if worker_busy[0] or tool_name in _LONG_TOOLS:
                            if not worker_started[0]:
                                worker_started[0] = True
                                worker_thread.start()
                            worker_busy[0] = True
                            work_queue.put(msg)
                            use_worker = True

                if not use_worker:
                    _write_reply(_dispatch_message(msg))
        finally:
            if worker_started[0]:
                work_queue.put(None)
                worker_thread.join()
            self.close()
        return 0


# ---------------------------------------------------------------------------
# Declarative tool registry
# ---------------------------------------------------------------------------

_ADDR_SCHEMA: dict[str, Any] = {
    "type": "string",
    "description": (
        "Native process address as a '0x...' hex string, decimal string, or 'symbol[+/-offset]' "
        "(resolved via the running exe's COFF symbol table; exes are linked at fixed base 0x10000000; "
        "integers are also accepted at runtime)."
    ),
}

_TIMEOUT_MS_PROP: dict[str, Any] = {
    "type": "integer",
    "minimum": 1,
    "description": "Game-thread wait timeout in milliseconds (game default: 10000 ms).",
}

TOOLS: tuple[ToolSpec, ...] = (
    ToolSpec(
        name="gowc_build",
        description=(
            "Build one or more God of War Collection PC targets (gow1, gow2, gamesel) using the repo build runner. "
            "Defaults to ['gow1']. May take tens of seconds to minutes; returns exit_code (0 on success)."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "targets": {
                    "type": "array",
                    "items": {"type": "string", "enum": ["gow1", "gow2", "gamesel"]},
                    "default": ["gow1"],
                    "description": "Targets to build (default: ['gow1']).",
                },
                "jobs": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Optional parallel build job count.",
                },
                "verbose": {
                    "type": "boolean",
                    "default": False,
                    "description": "Enable verbose compiler output (default: false).",
                },
                "native": {
                    "type": "boolean",
                    "default": False,
                    "description": "Linux only: build native ELF binaries via tools/linux/build_linux.py (default: false).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_build,
    ),
    ToolSpec(
        name="gowc_launch",
        description=(
            "Deploy and launch a game executable with the agent harness enabled and wait until its TCP port answers. "
            "Defaults: game='gow1', headless=false, visible=false, paused=false, fixed_step=false, timeout=180s. "
            "Caveat: headless=true uses the null renderer so gowc_screenshot will fail; paused=true parks at tick 1."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "game": {
                    "type": "string",
                    "enum": ["gow1", "gow2", "gamesel"],
                    "default": "gow1",
                    "description": "Executable to launch: 'gow1', 'gow2', or 'gamesel' (default: 'gow1').",
                },
                "level": {
                    "type": "string",
                    "description": "Optional level/WAD name to boot directly into.",
                },
                "env": {
                    "type": "object",
                    "additionalProperties": {"type": "string"},
                    "description": "Extra environment variables (e.g. GOWC_* flags from gowc_env_catalog) as NAME: VALUE strings.",
                },
                "headless": {
                    "type": "boolean",
                    "default": False,
                    "description": "Use null renderer with no window (faster, but screenshots fail). Default: false.",
                },
                "visible": {
                    "type": "boolean",
                    "default": False,
                    "description": "Show the game window visibly on screen rather than offscreen. Default: false.",
                },
                "native": {
                    "type": "boolean",
                    "default": False,
                    "description": "Linux only: launch native ELF binary from build/linux/ directly without Wine/Proton (default: false).",
                },
                "paused": {
                    "type": "boolean",
                    "default": False,
                    "description": "Set GOWC_HARNESS_PAUSED=1 to park the game thread at tick 1. Default: false.",
                },
                "fixed_step": {
                    "type": "boolean",
                    "default": False,
                    "description": "Set GOWC_FIXED_STEP=1 so every game frame advances exactly 1/60s. Default: false.",
                },
                "audio": {
                    "type": "boolean",
                    "default": False,
                    "description": "Play sound through the speakers. Default: false (muted with GOWC_MUTE=1).",
                },
                "fps": {
                    "type": "integer",
                    "minimum": 0,
                    "maximum": 1000,
                    "description": (
                        "Frame rate limit (GOWC_FPS_LIMIT). Default 30 for rendered runs (with fixed_step each frame "
                        "then steps 2/60 s, so the game keeps its speed); 0: the game's own 60 FPS. Headless runs "
                        "are never limited."
                    ),
                },
                "size": {
                    "type": "string",
                    "pattern": "^[0-9]+[xX][0-9]+$",
                    "description": (
                        "Off-screen output and game window size as WIDTHxHEIGHT, e.g. '3440x1440' or "
                        "'5120x1440' (default: 1280x720). Sets the off-screen output (gamescope on Linux, the off-screen "
                        "window on Windows) and settings.ini WindowWidth/WindowHeight, so screenshots come out at "
                        "this size."
                    ),
                },
                "timeout": {
                    "type": "number",
                    "minimum": 1,
                    "default": 180.0,
                    "description": "Maximum seconds to wait for the harness TCP port to answer (default: 180).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_launch,
    ),
    ToolSpec(
        name="gowc_stop",
        description=(
            "Stop the game instance started by gowc_launch on this harness port. "
            "Tries a graceful quit unless force=true."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "force": {
                    "type": "boolean",
                    "default": False,
                    "description": "Force-terminate the process immediately instead of graceful quit (default: false).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_stop,
    ),
    ToolSpec(
        name="gowc_running",
        description=(
            "Check the host runner's recorded state for the game instance on this harness port "
            "(pid, port, run_dir, log, game), or running=false if none is tracked."
        ),
        input_schema={
            "type": "object",
            "properties": {},
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_running,
    ),
    ToolSpec(
        name="gowc_crash",
        description=(
            "Read the latest crash report (gowc_crash.json, written when gow1/gow2/gamesel crashes with the harness "
            "on) of this port's instance and symbolize it: exception and faulting address, every stack frame as "
            "function+offset with its PS3 address tag (@gow1 xxxxxxxx) and source line, registers, harness tick/frame, "
            "the last harness commands and log lines, and the minidump path. 'text' holds a compact summary."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "report": {"type": "string", "description": "Host path of a gowc_crash.json to read instead of this port's latest."},
                "game": {"type": "string", "enum": ["gow1", "gow2", "gamesel"], "description": "Only look in this game's run folder."},
                "exe": {"type": "string", "description": "Host path of the exe to take symbols from (default: the one that crashed)."},
                "log_lines": {"type": "integer", "minimum": 0, "default": 20, "description": "Log tail lines to include (default 20)."},
                "text_only": {"type": "boolean", "default": False, "description": "Return only the compact text summary."},
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_crash,
    ),
    ToolSpec(
        name="gowc_status",
        description=(
            "Query the live game over TCP and merge its 'info' (game, pid, port, exe, cwd, headless) and "
            "'status' (tick, frame, paused, parked, fps, uptime_ms, script_only, can_shoot, window_w/h, fullscreen, focused). "
            "Reports plainly if nothing is listening on the harness port."
        ),
        input_schema={
            "type": "object",
            "properties": {},
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_status,
    ),
    ToolSpec(
        name="gowc_pause",
        description=(
            "Request a pause and wait until the game thread parks at its next tick (pad port 0 read). "
            "If no tick occurs within timeout_ms (default 5000 ms), returns parked=false while keeping pause requested."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "timeout_ms": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 5000,
                    "description": "Maximum milliseconds to wait for the game thread to park (default: 5000).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_pause,
    ),
    ToolSpec(
        name="gowc_resume",
        description="Unpause the game thread so simulation and rendering continue freely.",
        input_schema={
            "type": "object",
            "properties": {},
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_resume,
    ),
    ToolSpec(
        name="gowc_step",
        description=(
            "Pause if not already paused, advance exactly N ticks (pad port 0 reads; default 1), "
            "and park the game thread again. Note: during loading screens many ticks occur per rendered frame."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "ticks": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 1,
                    "description": "Number of ticks to advance before parking again (default: 1).",
                },
                "timeout_ms": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 10000,
                    "description": "Maximum milliseconds to wait for the step to complete (default: 10000).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_step,
    ),
    ToolSpec(
        name="gowc_wait",
        description=(
            "Wait while the game is running (must be unpaused) until a tick or frame target is reached. "
            "Provide exactly one of ticks, frames (relative from now), until_tick, or until_frame (absolute). "
            "Returns tick, frame, and timed_out (boolean; still succeeds on timeout)."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "ticks": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Wait this many ticks from the current tick.",
                },
                "frames": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Wait this many presented frames from the current frame.",
                },
                "until_tick": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Wait until the game's tick counter reaches at least this value.",
                },
                "until_frame": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Wait until the game's presented frame counter reaches at least this value.",
                },
                "timeout_ms": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 30000,
                    "description": "Maximum milliseconds to wait before returning timed_out=true (default: 30000).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_wait,
    ),
    ToolSpec(
        name="gowc_screenshot",
        description=(
            "Capture the next presented game frame (including PC overlay) as an inline PNG image downscaled to "
            "at most max_width pixels (default 640), plus JSON metadata (frame, width, height, image_width, image_height, path). "
            "Optionally saves the full-resolution PNG to save_path on the host. "
            "Caveats: fails under headless=true; while paused, advances ticks until one frame flips then re-parks."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "max_width": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 640,
                    "description": "Maximum width in pixels for the inline returned PNG (integer downscale; default: 640).",
                },
                "save_path": {
                    "type": "string",
                    "description": "Optional host filesystem path where the full-resolution PNG should also be saved.",
                },
                "timeout_ms": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 5000,
                    "description": "Maximum milliseconds to wait for the next shown frame (default: 5000).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_screenshot,
    ),
    ToolSpec(
        name="gowc_press",
        description=(
            "Press and hold one or more PS3 controller buttons/sticks immediately for 'ticks' ticks (default 6) "
            "by queuing pad script '0+<ticks>:<buttons>' (with append=true by default so active holds are not cancelled). "
            "Valid inputs: cross, circle, square, triangle, l1, r1, l2, r2, l3, r3, start, select, "
            "up, down, left, right, ls_up/down/left/right, rs_up/down/left/right, or axis like lx=-12000. "
            "When wait=true (default), advances 'ticks + 2' ticks (using step when paused, wait when running) "
            "so the press completes and releases before returning."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "buttons": {
                    "type": "array",
                    "items": {"type": "string"},
                    "minItems": 1,
                    "description": "One or more PS3 button/stick input names to hold simultaneously.",
                },
                "ticks": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 6,
                    "description": "Number of ticks to hold the inputs (default: 6).",
                },
                "wait": {
                    "type": "boolean",
                    "default": True,
                    "description": "Advance 'ticks + 2' ticks after queuing so the press completes and releases (default: true; works while paused).",
                },
                "append": {
                    "type": "boolean",
                    "default": True,
                    "description": "Append to existing active pad inputs instead of replacing them (default: true).",
                },
            },
            "required": ["buttons"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_press,
    ),
    ToolSpec(
        name="gowc_pad",
        description=(
            "Queue a GOWC_PADSCRIPT sequence starting at the next tick. "
            "Syntax: semicolon-separated steps 'N+M:input[,input...]' holding inputs for M ticks starting N ticks from now "
            "(+M defaults to 1; prefix N with 'f' for shown frames or 't' for milliseconds). "
            "Example: '0+6:cross;30+120:ls_up,r1'. Player key bindings do not apply; use PS3 button names."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "script": {
                    "type": "string",
                    "description": "Pad script string, e.g. '0+6:cross;30+120:ls_up,r1'.",
                },
                "append": {
                    "type": "boolean",
                    "default": False,
                    "description": "Append steps to existing queued script instead of replacing it (default: false).",
                },
            },
            "required": ["script"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_pad,
    ),
    ToolSpec(
        name="gowc_pad_clear",
        description="Cancel and clear all currently queued or active harness pad script steps.",
        input_schema={
            "type": "object",
            "properties": {},
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_pad_clear,
    ),
    ToolSpec(
        name="gowc_input_mode",
        description=(
            "Toggle whether physical keyboard and controller input is ignored. "
            "When script_only=true, physical devices are blocked while harness-injected pad, key, and xpad inputs are still delivered."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "script_only": {
                    "type": "boolean",
                    "description": "True to ignore real keyboard/controller input; false to allow normal host input.",
                },
            },
            "required": ["script_only"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_input_mode,
    ),
    ToolSpec(
        name="gowc_key",
        description=(
            "Inject raw Windows keyboard input before PC bindings, button-icon device tracking, the F1 controls screen, "
            "and gamesel's Esc handler (works even unfocused or in script_only mode). Supports action='press' (timed "
            "by ticks or frames; wait=true by default), 'hold', 'release' (specific keys, or omit keys to release all "
            "and clear key scripts), 'clear', 'state', or a timed 'script' ('[f|t]N[+M]:key[,key...];...'). "
            "Keys may be names ('F1', 'Enter', 'Space', 'Up', 'W', 'LShift', 'Esc') or VK codes ('#112', '0x70')."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "action": {
                    "type": "string",
                    "enum": ["press", "hold", "release", "clear", "script", "state"],
                    "description": "Keyboard action (defaults to 'script' if script set, 'press' if keys set, else 'state').",
                },
                "keys": {
                    "type": "array",
                    "items": {"type": "string"},
                    "minItems": 1,
                    "description": "Key names or VK codes (e.g. ['F1'], ['W', 'LShift'], ['0x70']).",
                },
                "script": {
                    "type": "string",
                    "description": "Timed key script '[f|t]N[+M]:key[,key...];...' (prefix 'f' for frames, 't' for ms).",
                },
                "ticks": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Hold duration in ticks for press (default 6 unless frames is set).",
                },
                "frames": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Hold duration in shown frames for press (mutually exclusive with ticks).",
                },
                "delay": {
                    "type": "integer",
                    "minimum": 0,
                    "default": 0,
                    "description": "Delay before press starts, in ticks or frames (default 0).",
                },
                "append": {
                    "type": "boolean",
                    "description": "Append to active key script steps (default true for press, false for script).",
                },
                "wait": {
                    "type": "boolean",
                    "default": True,
                    "description": "For press: wait duration+2 ticks/frames for completion (default true).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_key,
    ),
    ToolSpec(
        name="gowc_xpad",
        description=(
            "Inject raw Xbox/XInput controller state before PC bindings, button-icon device tracking, and the F1 "
            "controls screen (works even unfocused or in script_only mode). Supports action='press' (timed by ticks "
            "or frames; wait=true by default), 'hold' (merge), 'set' (replace held state), 'release' (specific inputs "
            "or omit to clear all), 'clear', 'state', or a timed 'script' ('[f|t]N[+M]:item[,item...];...'). "
            "Buttons: a, b, x, y, lb, rb, ls, rs, menu, view, up, down, left, right, lt, rt, ls_up/down/left/right, rs_*."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "action": {
                    "type": "string",
                    "enum": ["press", "hold", "set", "release", "clear", "script", "state"],
                    "description": "XInput action (defaults to 'script' if script set, 'press' if inputs set, else 'state').",
                },
                "buttons": {
                    "type": "array",
                    "items": {"type": "string"},
                    "minItems": 1,
                    "description": "Xbox button/trigger/stick tokens (e.g. ['a'], ['down', 'lt=200'], ['ls_up']).",
                },
                "lt": {"type": "integer", "minimum": 0, "maximum": 255, "description": "Left trigger (0..255)."},
                "rt": {"type": "integer", "minimum": 0, "maximum": 255, "description": "Right trigger (0..255)."},
                "lx": {"type": "integer", "minimum": -32768, "maximum": 32767, "description": "Left stick X (-32768..32767)."},
                "ly": {"type": "integer", "minimum": -32768, "maximum": 32767, "description": "Left stick Y (-32768..32767, +up)."},
                "rx": {"type": "integer", "minimum": -32768, "maximum": 32767, "description": "Right stick X (-32768..32767)."},
                "ry": {"type": "integer", "minimum": -32768, "maximum": 32767, "description": "Right stick Y (-32768..32767, +up)."},
                "script": {
                    "type": "string",
                    "description": "Timed xpad script '[f|t]N[+M]:item[,item...];...' (prefix 'f' for frames, 't' for ms).",
                },
                "ticks": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Hold duration in ticks for press (default 6 unless frames is set).",
                },
                "frames": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Hold duration in shown frames for press (mutually exclusive with ticks).",
                },
                "delay": {
                    "type": "integer",
                    "minimum": 0,
                    "default": 0,
                    "description": "Delay before press starts, in ticks or frames (default 0).",
                },
                "append": {
                    "type": "boolean",
                    "description": "Append to active xpad script steps (default true for press, false for script).",
                },
                "wait": {
                    "type": "boolean",
                    "default": True,
                    "description": "For press: wait duration+2 ticks/frames for completion (default true).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_xpad,
    ),
    ToolSpec(
        name="gowc_settings",
        description=(
            "Read or update runtime settings from settings.ini (applied immediately and saved, like the Options menu). "
            "Omit both name and value to get all settings; provide name only to get one; provide name and value to set."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "name": {
                    "type": "string",
                    "description": "Setting name in settings.ini (e.g. 'Fullscreen'). Omit to fetch all settings.",
                },
                "value": {
                    "type": "string",
                    "description": "New value as a string (e.g. '1', '7', 'FSR', 'Quality'; numbers and booleans also accepted at runtime). Requires 'name'.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_settings,
    ),
    ToolSpec(
        name="gowc_var",
        description=(
            "List, read, or set runtime harness integer variables (e.g. fixed_step, mute_paused, game-specific vars like god). "
            "Omit name and value to list all variables; provide name to read one; provide name and integer value to set."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "name": {
                    "type": "string",
                    "description": "Variable name. Omit to list all registered variables.",
                },
                "value": {
                    "type": "integer",
                    "description": "Integer value to assign. Requires 'name'.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_var,
    ),
    ToolSpec(
        name="gowc_game_state",
        description=(
            "Query the current game state on the game thread: game, level name, hero_present, hero_pos [x,y,z], "
            "hero_health/max, hero_magic/max, red_orbs, and game-specific fields."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_game_state,
    ),
    ToolSpec(
        name="gowc_goto",
        description=(
            "Go straight to a place: load a level WAD (skipped when already there; gow1 e.g. athn04a, dest01, "
            "pand01a, hdes01a, olymp01), optionally warp the hero to pos, wait until the game says the level is "
            "ready (in play, no movie, nothing streaming, no fade over the picture), let settle_frames pass, and "
            "return a screenshot. Works from the title menu or in play."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "level": {"type": "string", "description": "Level WAD name; omit to just wait for ready."},
                "snapshot": {
                    "type": "string",
                    "description": "Saved snapshot name to restore instead of loading a fresh level.",
                },
                "pos": {
                    "type": "array",
                    "items": {"type": "number"},
                    "minItems": 3,
                    "maxItems": 3,
                    "description": "Warp the hero here once ready: [x, y, z].",
                },
                "from": {"type": "string", "description": "Entry point: the level arrived from (gow1)."},
                "settle_frames": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Frames to let pass once ready/playable (default 3).",
                },
                "until": {
                    "type": "string",
                    "enum": ["ready", "playable"],
                    "description": "Wait until game_state reports ready or playable (default playable when reported).",
                },
                "screenshot": {"type": "boolean", "description": "Return a screenshot (default true)."},
                "max_width": {"type": "integer", "minimum": 1, "description": "Inline image width (default 640)."},
                "save_path": {"type": "string", "description": "Also save the full-size PNG here."},
                "timeout": {"type": "number", "description": "Seconds to wait for ready (default 120)."},
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_goto,
    ),
    ToolSpec(
        name="gowc_snapshot",
        description=(
            "Save, load, list, or delete full saved-game snapshots under build/harness/snapshots/<game>/. "
            "Uses the game's own full save image (hero pos, stats, items, magic, script vars, visited levels) "
            "and restores directly from either the title menu or mid-play."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "action": {
                    "type": "string",
                    "enum": ["save", "load", "list", "delete", "rebuild"],
                    "description": "Snapshot operation to perform.",
                },
                "name": {
                    "type": "string",
                    "description": "Snapshot name (required for save, load, and delete).",
                },
                "game": {
                    "type": "string",
                    "enum": ["gow1", "gow2"],
                    "description": "Game folder override (default: auto-detect from running game, or all for list/rebuild).",
                },
                "only": {
                    "type": "array",
                    "items": {"type": "string"},
                    "description": "Subset of snapshot names to rebuild (rebuild only).",
                },
                "headless": {
                    "type": "boolean",
                    "description": "Launch headless during rebuild (skips non-black frame check; default false).",
                },
                "shots_dir": {
                    "type": "string",
                    "description": "Optional directory to save fresh-title verification PNGs (rebuild only).",
                },
                "launch_timeout": {
                    "type": "number",
                    "description": "Seconds to wait for game launch during rebuild (default 180).",
                },
                "notes": {
                    "type": "string",
                    "description": "Free-text notes recorded in the JSON sidecar (save only).",
                },
                "pos": {
                    "type": "array",
                    "items": {"type": "number"},
                    "minItems": 3,
                    "maxItems": 3,
                    "description": "Optional [x, y, z] warp after restoring (load only).",
                },
                "settle_frames": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Frames to let pass once ready (load only, default 3).",
                },
                "screenshot": {
                    "type": "boolean",
                    "description": "Return an inline screenshot after loading (load only, default false).",
                },
                "max_width": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Inline image width when screenshot=true (default 640).",
                },
                "save_path": {
                    "type": "string",
                    "description": "Also save the full-size PNG here when screenshot=true.",
                },
                "timeout": {
                    "type": "number",
                    "description": "Seconds to wait for ready after load (default 120).",
                },
            },
            "required": ["action"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_snapshot,
    ),
    ToolSpec(
        name="gowc_hero_warp",
        description="Teleport the hero to world coordinates (x, y, z) on the game thread.",
        input_schema={
            "type": "object",
            "properties": {
                "x": {"type": "number", "description": "World X coordinate."},
                "y": {"type": "number", "description": "World Y coordinate."},
                "z": {"type": "number", "description": "World Z coordinate."},
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "required": ["x", "y", "z"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_hero_warp,
    ),
    ToolSpec(
        name="gowc_hero_set",
        description=(
            "Modify hero stats on the game thread. Provide at least one of health, magic, or red_orbs."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "health": {"type": "number", "description": "New hero health value."},
                "magic": {"type": "number", "description": "New hero magic value."},
                "red_orbs": {"type": "integer", "description": "New red orb count."},
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_hero_set,
    ),
    ToolSpec(
        name="gowc_hero_upgrade",
        description=(
            "Set 0-based weapon and magic upgrade levels on the game thread (matching Power Up and game_state: "
            "blades 0..5, magics/sub-weapons 0..2). Triggers weapon/magic WAD reload when playing."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "blades": {"type": "integer", "description": "Blades level (0..5; 0=Lv1..4=Lv5 MAX, 5=Athena/opening)."},
                "lightning": {"type": "integer", "description": "Poseidon's Rage level (GOW1 0..2; GOW2 clamped to 2)."},
                "poseidon": {"type": "integer", "description": "Alias for lightning."},
                "medusa": {"type": "integer", "description": "Medusa's Gaze (GOW1) / Head of Euryale (GOW2) level (0..2)."},
                "euryale": {"type": "integer", "description": "GOW2 alias for medusa."},
                "thunderbolt": {"type": "integer", "description": "GOW1 Zeus' Fury level (0..2)."},
                "zeus": {"type": "integer", "description": "GOW1 alias for thunderbolt."},
                "raise_dead": {"type": "integer", "description": "GOW1 Army of Hades level (0..2)."},
                "hades": {"type": "integer", "description": "GOW1 alias for raise_dead."},
                "berserk": {"type": "integer", "description": "GOW1 Blade of Artemis level (0..2)."},
                "artemis": {"type": "integer", "description": "GOW1 alias for berserk."},
                "cronos": {"type": "integer", "description": "GOW2 Cronos' Rage level (0..2)."},
                "electric": {"type": "integer", "description": "GOW2 alias for cronos."},
                "typhon": {"type": "integer", "description": "GOW2 Typhon's Bane level (0..2)."},
                "wind": {"type": "integer", "description": "GOW2 alias for typhon."},
                "atlas": {"type": "integer", "description": "GOW2 Atlas Quake level (0..2)."},
                "earth": {"type": "integer", "description": "GOW2 alias for atlas."},
                "spear": {"type": "integer", "description": "GOW2 Spear of Destiny level (0..2)."},
                "bone": {"type": "integer", "description": "GOW2 alias for spear."},
                "hammer": {"type": "integer", "description": "GOW2 Barbarian Hammer level (0..2)."},
                "olympus": {"type": "integer", "description": "GOW2 Blade of Olympus level (0..2)."},
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_hero_upgrade,
    ),
    ToolSpec(
        name="gowc_mem_read",
        description=(
            "Read raw bytes (up to 65536) from the game process memory as a lowercase hex string. "
            "Safely fails without crashing if the range is not readable committed memory. "
            "Accepts a numeric address, '0x...' string, or symbol name."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "addr": _ADDR_SCHEMA,
                "len": {
                    "type": "integer",
                    "minimum": 1,
                    "maximum": 65536,
                    "description": "Number of bytes to read (1..65536).",
                },
            },
            "required": ["addr", "len"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_mem_read,
    ),
    ToolSpec(
        name="gowc_mem_write",
        description=(
            "Write raw hex bytes to game process memory on the game thread. "
            "Safely checks writability before writing. Accepts a numeric address, '0x...' string, or symbol name."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "addr": _ADDR_SCHEMA,
                "hex": {
                    "type": "string",
                    "description": "Hexadecimal byte string (2 hex digits per byte, spaces allowed).",
                },
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "required": ["addr", "hex"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_mem_write,
    ),
    ToolSpec(
        name="gowc_peek",
        description=(
            "Read one or more typed values from game memory. "
            "Default endian is 'big' (matching PS3 be<T> game data); pass endian='little' for native x64 variables. "
            "For type='cstr', returns a single string (up to 1024 bytes). 'ptr' is a 32-bit game pointer returned as hex."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "addr": _ADDR_SCHEMA,
                "type": {
                    "type": "string",
                    "enum": _MEM_TYPES,
                    "description": "Data type to read: u8, s8, u16, s16, u32, s32, u64, f32, f64, ptr, or cstr.",
                },
                "count": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 1,
                    "description": "Number of elements to read (default: 1).",
                },
                "endian": {
                    "type": "string",
                    "enum": ["big", "little"],
                    "default": "big",
                    "description": "Byte order: 'big' for PS3 game structs (default), 'little' for native x64 data.",
                },
            },
            "required": ["addr", "type"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_peek,
    ),
    ToolSpec(
        name="gowc_poke",
        description=(
            "Write one or more typed values to game memory on the game thread. "
            "Default endian is 'big' (matching PS3 be<T> game data); pass endian='little' for native x64 variables."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "addr": _ADDR_SCHEMA,
                "type": {
                    "type": "string",
                    "enum": _MEM_TYPES,
                    "description": "Data type to write: u8, s8, u16, s16, u32, s32, u64, f32, f64, ptr, or cstr.",
                },
                "values": {
                    "type": "array",
                    "items": {"type": "string"},
                    "minItems": 1,
                    "description": "Array of values to write as strings (e.g. ['42'], ['1.5'], ['gHero+0x10'], or ['Kratos'] for cstr; numbers and single scalars also accepted at runtime).",
                },
                "endian": {
                    "type": "string",
                    "enum": ["big", "little"],
                    "default": "big",
                    "description": "Byte order: 'big' for PS3 game structs (default), 'little' for native x64 data.",
                },
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "required": ["addr", "type", "values"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_poke,
    ),
    ToolSpec(
        name="gowc_call",
        description=(
            "Invoke a native Windows x64 function at addr on the game thread with up to 4 integer/address arguments. "
            "WARNING: an incorrect address, calling convention, or argument type will crash the game process."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "addr": _ADDR_SCHEMA,
                "args": {
                    "type": "array",
                    "maxItems": 4,
                    "items": {"type": "string"},
                    "default": [],
                    "description": "Up to 4 arguments as decimal/hex strings or 'symbol[+/-offset]' (integers also accepted at runtime).",
                },
                "ret": {
                    "type": "string",
                    "enum": ["u64", "u32", "f32", "none"],
                    "default": "u64",
                    "description": "Return value type: 'u64' (default), 'u32', 'f32', or 'none'.",
                },
                "timeout_ms": _TIMEOUT_MS_PROP,
            },
            "required": ["addr"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_call,
    ),
    ToolSpec(
        name="gowc_symbol",
        description=(
            "Inspect the game executable's COFF symbol table (default: the running game's exe from info.exe). "
            "Provide exactly one of: name (exact/demangled lookup), find (substring search), or addr (nearest symbol + offset)."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "name": {
                    "type": "string",
                    "description": "Exact symbol name (plain or mangled) or unique demangled name to look up.",
                },
                "find": {
                    "type": "string",
                    "description": "Substring to search for across symbol names.",
                },
                "addr": {
                    "type": "string",
                    "description": "Address as a '0x...' hex string, decimal string, or 'symbol[+/-offset]' to resolve to its nearest symbol + offset (integers also accepted at runtime).",
                },
                "limit": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 50,
                    "description": "Maximum number of matches returned for 'find' (default: 50).",
                },
                "exe": {
                    "type": "string",
                    "description": "Optional host path to an exe file; omit to use the currently running game's exe.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_symbol,
    ),
    ToolSpec(
        name="gowc_log_tail",
        description=(
            "Read recent lines from the in-memory gowc.log ring buffer. "
            "Pass the previous response's 'next' sequence number as 'since' to fetch only new lines."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "since": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Sequence number from a previous gowc_log_tail response's 'next' field.",
                },
                "max": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 200,
                    "description": "Maximum number of log lines to return (default: 200).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_log_tail,
    ),
    ToolSpec(
        name="gowc_command",
        description=(
            "Send any raw harness command and JSON arguments directly to the game (e.g. 'window', 'quit', "
            "or game-specific commands listed by gowc_help)."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "cmd": {
                    "type": "string",
                    "description": "Harness command name (use gowc_help to see all supported commands).",
                },
                "args": {
                    "type": "object",
                    "default": {},
                    "description": "Optional JSON object of keyword arguments for the command.",
                },
            },
            "required": ["cmd"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_command,
    ),
    ToolSpec(
        name="gowc_help",
        description="List every command registered by the running game (both core and game-specific commands).",
        input_schema={
            "type": "object",
            "properties": {},
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_help,
    ),
    ToolSpec(
        name="gowc_scenario",
        description=(
            "Run a scripted JSON scenario file (e.g. tools/harness/scenarios/*.json) against the running game "
            "and return its pass/fail outcome along with all collected log lines."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "path": {
                    "type": "string",
                    "description": "Path to the scenario JSON file (absolute or relative to cwd / repo root).",
                },
                "vars": {
                    "type": "object",
                    "description": "Optional variable overrides (equivalent to CLI --set key=value).",
                },
                "out_dir": {
                    "type": "string",
                    "description": "Optional output directory override for reports and screenshots.",
                },
            },
            "required": ["path"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_scenario,
    ),
    ToolSpec(
        name="gowc_suite",
        description=(
            "Run multiple scenarios (files or directories) on per-scenario ports (base_port + i) with bounded "
            "concurrency, stopping all instances when done. Writes aggregate report.json and report.md."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "paths": {
                    "type": "array",
                    "items": {"type": "string"},
                    "description": "Scenario files or directories to run (default: tools/harness/scenarios).",
                },
                "parallel": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 1,
                    "description": "Maximum concurrent game instances (default: 1).",
                },
                "base_port": {
                    "type": "integer",
                    "minimum": 1,
                    "maximum": 65535,
                    "description": "First TCP port; scenario i uses base_port + i (default: server port).",
                },
                "vars": {
                    "type": "object",
                    "description": "Optional variable overrides passed to every scenario.",
                },
                "out_dir": {
                    "type": "string",
                    "description": "Optional suite output directory for report.json, report.md, and shots.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_suite,
    ),
    ToolSpec(
        name="gowc_record",
        description=(
            "Record a frame-accurate PNG sequence every 'every' frames over 'frames' presented frames "
            "(pausing and stepping so no frames are dropped, then restoring pause state). "
            "Optionally encodes recording.mp4 with ffmpeg when on PATH; returns PNG and MP4 paths."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "frames": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Number of presented frames to cover.",
                },
                "every": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 1,
                    "description": "Capture one PNG every K frames (default: 1).",
                },
                "out_dir": {
                    "type": "string",
                    "description": "Output directory for numbered PNGs (and recording.mp4).",
                },
                "mp4": {
                    "type": "boolean",
                    "default": False,
                    "description": "Encode captured PNGs into recording.mp4 via ffmpeg when on PATH.",
                },
                "fps": {
                    "type": "number",
                    "description": "Optional MP4 playback framerate (default: auto from fps_limit / every).",
                },
                "timeout_ms": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 10000,
                    "description": "Per-screenshot timeout in ms (default: 10000).",
                },
            },
            "required": ["frames"],
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_record,
    ),
    ToolSpec(
        name="gowc_benchmark",
        description=(
            "Run performance benchmark scenes off-screen under fixed uncapped conditions, collecting per-frame "
            "frame_ms, game_ms, rsx_ms, gpu_ms, and hitches across repeated windows. Optionally saves a named "
            "baseline in build/harness/benchmarks/ or compares against one with a regression verdict and noise spread."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "scenes": {
                    "type": "string",
                    "description": "Optional path to a benchmark scenes JSON file (default: tools/harness/benchmarks/default.json).",
                },
                "only": {
                    "type": "array",
                    "items": {"type": "string"},
                    "description": "Optional list of scene IDs to run instead of the full suite.",
                },
                "frames": {
                    "type": "integer",
                    "minimum": 1,
                    "description": "Measured frames per repeat window (default: scene file or 120).",
                },
                "warmup": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Warm-up frames discarded before measuring (default: scene file or 45).",
                },
                "repeat": {
                    "type": "integer",
                    "minimum": 1,
                    "default": 3,
                    "description": "Number of repeat measurement windows per scene for spread/noise estimation (default: 3).",
                },
                "save_baseline": {
                    "type": "string",
                    "description": "Save benchmark results under build/harness/benchmarks/<name>.json.",
                },
                "compare": {
                    "type": "string",
                    "description": "Compare benchmark results against a previously saved baseline name.",
                },
                "list_baselines": {
                    "type": "boolean",
                    "default": False,
                    "description": "List saved baselines and return immediately without running scenes.",
                },
                "threshold": {
                    "type": "number",
                    "minimum": 0,
                    "default": 5.0,
                    "description": "Median frame-time regression threshold in percent (default: 5.0).",
                },
                "size": {
                    "type": "string",
                    "default": "1280x720",
                    "description": "Fixed off-screen render size as WxH (default: '1280x720').",
                },
                "hitch_ms": {
                    "type": "number",
                    "default": 33.333,
                    "description": "Frame interval threshold in ms counted as a hitch (must be > 0; default: 33.333).",
                },
                "spin_us": {
                    "type": "integer",
                    "minimum": 0,
                    "description": "Optional self-test busy-wait microseconds per frame via bench_spin_us.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_benchmark,
    ),
    ToolSpec(
        name="gowc_env_catalog",
        description=(
            "List documented GOWC_* environment variables from tools/harness/env_catalog.json "
            "that can be passed to gowc_launch(env=...). Optionally filter with a case-insensitive substring."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "grep": {
                    "type": "string",
                    "description": "Optional case-insensitive substring filter applied to variable names and descriptions.",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_env_catalog,
    ),
    ToolSpec(
        name="gowc_doctor",
        description=(
            "Check host prerequisites for building, launching, and testing God of War Collection PC "
            "(Python, repo layout, platform toolchain/runtime, PS3 game copy, built exes, disk space, "
            "default port, ffmpeg, .mcp.json). Optionally runs a headless gow1 launch/ping/stop smoke test."
        ),
        input_schema={
            "type": "object",
            "properties": {
                "live": {
                    "type": "boolean",
                    "default": False,
                    "description": "Launch gow1 headless on a spare port, wait for harness ping, and stop it (builds nothing).",
                },
                "live_port": {
                    "type": "integer",
                    "minimum": 1,
                    "maximum": 65535,
                    "description": "Optional TCP port for the live headless check (default: spare ephemeral port).",
                },
                "timeout": {
                    "type": "number",
                    "default": 180.0,
                    "description": "Seconds to wait for the live headless launch to answer (default: 180).",
                },
            },
            "additionalProperties": False,
        },
        handler=HarnessMCPServer._tool_doctor,
    ),
)

TOOL_MAP: dict[str, ToolSpec] = {spec.name: spec for spec in TOOLS}


def _build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="gowc-harness-mcp",
        description="MCP stdio server for the God of War Collection PC agent harness.",
    )
    parser.add_argument(
        "--host",
        default="127.0.0.1",
        help="Harness TCP host (default: 127.0.0.1).",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=None,
        help=f"Harness TCP port (default: $GOWC_HARNESS_PORT or {DEFAULT_PORT}).",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    """CLI entry point for the MCP stdio server."""
    parser = _build_arg_parser()
    ns = parser.parse_args(argv)

    # Ensure UTF-8 stdio when supported (helps on Windows consoles/pipes).
    for stream in (sys.stdin, sys.stdout, sys.stderr):
        reconfigure = getattr(stream, "reconfigure", None)
        if callable(reconfigure):
            try:
                reconfigure(encoding="utf-8")
            except Exception:
                pass

    # Reserve OS fd 1 for the JSON-RPC protocol stream so no child process or
    # C extension can corrupt stdout (e.g. build logs during gowc_build).
    try:
        sys.stdout.flush()
    except Exception:
        pass
    try:
        proto_fd = os.dup(1)
    except OSError:
        server = HarnessMCPServer(host=ns.host, port=ns.port)
        return server.serve(sys.stdin, sys.stdout)

    try:
        os.dup2(2, 1)
    except OSError:
        os.close(proto_fd)
        server = HarnessMCPServer(host=ns.host, port=ns.port)
        return server.serve(sys.stdin, sys.stdout)

    sys.stdout = sys.stderr
    server = HarnessMCPServer(host=ns.host, port=ns.port)
    with os.fdopen(proto_fd, "w", encoding="utf-8", buffering=1) as proto_out:
        return server.serve(sys.stdin, proto_out)


if __name__ == "__main__":
    sys.exit(main())
