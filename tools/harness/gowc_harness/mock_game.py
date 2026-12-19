"""Stand-in mock game server speaking the agent harness TCP JSON-lines protocol.

Simulates all core commands (protocol section 3) and game commands (section 4)
so host-side clients, CLI subcommands, and MCP tools can be tested without
launching the real game executable.

Usage::

    python -m gowc_harness.mock_game --port 28771 --game gow1
"""
from __future__ import annotations

import argparse
from collections import deque
import json
import math
import os
import re
import socket
import struct
import sys
import threading
import time
from typing import Any, Callable

from . import DEFAULT_PORT, PROTOCOL
from . import input_inject as _input_inject
from . import paths as harness_paths

MEM_BASE = 0x20000000
MEM_SIZE = 65536
_MAX_LINE_BYTES = 1024 * 1024
_SHOT_WIDTH = 320
_SHOT_HEIGHT = 180

# Real setting definitions from src/platform/settings.cpp
_SETTING_DEFS: list[tuple[str, int, int, int, tuple[str, ...]]] = [
    ("Fullscreen", 0, 0, 1, ()),
    ("TextureFilter", 2, 0, 2, ()),
    ("Vibration", 1, 0, 1, ()),
    ("BackgroundAudio", 1, 0, 1, ()),
    ("WindowWidth", 1280, 320, 7680, ()),
    ("WindowHeight", 720, 240, 4320, ()),
    ("UnlockedFPS", 0, 0, 1, ()),
    ("MaxFPS", 0, 0, 1000, ()),
    ("RenderScale", 1, 1, 3, ()),
    ("VSync", 1, 0, 1, ()),
    ("AntiAliasing", 0, 0, 1, ()),
    ("Upscaler", 0, 0, 2, ("Off", "DLSS", "FSR")),
    (
        "UpscaleMode",
        1,
        0,
        4,
        ("Native", "Quality", "Balanced", "Performance", "UltraPerformance"),
    ),
    ("Sharpness", 3, 0, 10, ()),
    ("ShowFPS", 0, 0, 1, ()),
    ("RenderHeight", 0, 0, 4320, ()),
    ("CameraFov", 100, 75, 150, ()),
    ("CameraDistance", 100, 80, 130, ()),
    ("PhotoMode", 0, 0, 1, ()),
    ("ControlPreset", 0, 0, 4, ("Classic", "ClassicPlus", "Modern", "Southpaw", "Custom")),
    ("CustomButtons", 0x1AC688, 0, 0x1FFFFF, ()),
    ("CustomFlags", 0, 0, 0xFF, ()),
    ("VibrationStrength", 3, 0, 3, ("Light", "Original", "Strong", "Max")),
    ("DLSSModel", 0, 0, 3, ("Auto", "K", "M", "L")),
    ("FPSCounterSize", 2, 0, 2, ("Small", "Medium", "Large")),
    ("HideCursor", 1, 0, 1, ()),
    ("HUDOpacity", 100, 0, 100, ()),
    ("TrophySound", 1, 0, 1, ()),
    ("AutoQTE", 0, 0, 1, ()),
    ("CheatHealth", 0, 0, 1, ()),
    ("CheatMagic", 0, 0, 1, ()),
    ("CheatRage", 0, 0, 1, ()),
    ("OrbMultiplier", 0, 0, 3, ()),
    ("WideScreen", 0, 0, 1, ()),
    ("TextureDump", 0, 0, 1, ()),
    ("Costume", 0, 0, 7, ()),
    ("ExperimentalCameraWarned", 0, 0, 1, ()),
]

_SETTING_BY_LOWER: dict[str, tuple[str, int, int, int, tuple[str, ...]]] = {
    entry[0].lower(): entry for entry in _SETTING_DEFS
}

_SETTING_BY_NAME: dict[str, tuple[str, int, int, int, tuple[str, ...]]] = {
    entry[0]: entry for entry in _SETTING_DEFS
}

_HEX_RE = re.compile(r"^[0-9a-fA-F]*$")


def _setting_wire_value(canon: str, val: int) -> int | str:
    value_names = _SETTING_BY_NAME[canon][4]
    if value_names and 0 <= val < len(value_names):
        return value_names[val]
    return val

_STRUCT_FORMATS: dict[str, str] = {
    "u8": "B",
    "s8": "b",
    "u16": "H",
    "s16": "h",
    "u32": "I",
    "s32": "i",
    "u64": "Q",
    "f32": "f",
    "f64": "d",
    "ptr": "I",
}


class _CommandError(Exception):
    """Internal error converted into an ``{"ok": false, "error": ...}`` reply."""


def _parse_int(value: Any, name: str) -> int:
    if isinstance(value, bool):
        raise _CommandError(f"{name} must be an integer")
    if isinstance(value, int):
        return value
    if isinstance(value, str):
        s = value.strip()
        try:
            return int(s, 0)
        except ValueError as exc:
            raise _CommandError(f"invalid integer for {name}: {value!r}") from exc
    raise _CommandError(f"{name} must be an integer")


def _parse_float(value: Any, name: str) -> float:
    if isinstance(value, bool):
        raise _CommandError(f"{name} must be a number")
    if isinstance(value, (int, float)):
        return float(value)
    if isinstance(value, str):
        try:
            return float(value.strip())
        except ValueError as exc:
            raise _CommandError(f"invalid number for {name}: {value!r}") from exc
    raise _CommandError(f"{name} must be a number")


def _parse_bool(value: Any, name: str) -> bool:
    if isinstance(value, bool):
        return value
    if isinstance(value, int):
        return value != 0
    if isinstance(value, str):
        low = value.strip().lower()
        if low in ("1", "true", "yes", "on"):
            return True
        if low in ("0", "false", "no", "off"):
            return False
    raise _CommandError(f"{name} must be a boolean")


def _make_bmp_32(width: int, height: int, frame: int) -> bytes:
    """Build a valid 32-bit uncompressed bottom-up BGRA BMP image."""
    blue = (frame * 17 + 40) & 0xFF
    pixel_size = width * height * 4
    file_size = 54 + pixel_size

    file_header = struct.pack("<2sIHHI", b"BM", file_size, 0, 0, 54)
    info_header = struct.pack(
        "<IiiHHIIiiII",
        40,          # biSize
        width,       # biWidth
        height,      # biHeight (positive = bottom-up)
        1,           # biPlanes
        32,          # biBitCount
        0,           # biCompression = BI_RGB
        pixel_size,  # biSizeImage
        2835,        # biXPelsPerMeter
        2835,        # biYPelsPerMeter
        0,           # biClrUsed
        0,           # biClrImportant
    )

    # Precompute red gradient across x once, then emit rows bottom-up.
    xs = [(x * 255) // max(1, width - 1) for x in range(width)]
    rows = bytearray()
    for y in range(height - 1, -1, -1):
        green = (y * 255) // max(1, height - 1)
        row = bytearray(width * 4)
        for x, red in enumerate(xs):
            off = x * 4
            row[off] = blue
            row[off + 1] = green
            row[off + 2] = red
            row[off + 3] = 255
        rows.extend(row)

    return file_header + info_header + bytes(rows)


class MockGame:
    """In-process mock game server implementing the agent harness protocol."""

    def __init__(
        self,
        port: int = 0,
        game: str = "gow1",
        *,
        host: str = "127.0.0.1",
        headless: bool = False,
        paused: bool = False,
        exe_path: str | None = None,
        cwd: str | None = None,
        tick_hz: float = 60.0,
        mock_frame_ms: float | None = None,
    ) -> None:
        self.host: str = host
        self._requested_port: int = int(port)
        self.port: int = int(port)
        self.game: str = game
        self.headless: bool = bool(headless)
        self._tick_hz: float = max(1.0, float(tick_hz))
        self._mock_frame_ms: float | None = mock_frame_ms
        self._mock_game_ms: float = 2.0
        self._mock_rsx_ms: float | None = None
        self._mock_gpu_ms: float | None = 1.0
        self._mock_jitter_ms: float = 0.0
        self._frame_stats_ring: deque[tuple[float, float, float, float | None]] = deque(maxlen=4096)
        self._last_flip_t: float | None = None
        self._mock_sample_seq: int = 0

        self._cwd: str = os.path.abspath(cwd or os.getcwd())
        self._exe: str = os.path.abspath(
            exe_path or os.path.join(self._cwd, f"{game}.exe")
        )

        self._lock = threading.Lock()
        self._cond = threading.Condition(self._lock)
        self._stop_event = threading.Event()
        self._started = False

        # Timing & simulation state
        # Real GOWC_HARNESS_PAUSED increments tick to 1 before parking.
        self._start_time: float = time.monotonic()
        self._tick: int = 1 if paused else 0
        self._frame: int = 0
        self._paused: bool = bool(paused)
        self._parked: bool = bool(paused)
        self._step_budget: int = 0
        self._frame_times: deque[float] = deque()

        # Input & pad state
        self._script_only: bool = False
        self.pad_scripts: list[dict[str, Any]] = []
        self._active_pad_scripts: list[str] = []
        self.key_events: list[dict[str, Any]] = []
        self._held_keys: set[int] = set()
        self._key_steps: int = 0
        self.xpad_events: list[dict[str, Any]] = []
        self._held_xpad: dict[str, Any] = {
            "active": False, "buttons": set(),
            "lt": 0, "rt": 0, "lx": 0, "ly": 0, "rx": 0, "ry": 0,
            "has": set(),
        }
        self._xpad_steps: int = 0

        # Window & settings
        self._settings: dict[str, int] = {
            name: default for name, default, _, _, _ in _SETTING_DEFS
        }
        self._window_w: int = self._settings["WindowWidth"]
        self._window_h: int = self._settings["WindowHeight"]
        self._fullscreen: bool = bool(self._settings["Fullscreen"])
        self._focused: bool = True
        self._icon_mode: str = "auto"

        # Debug variables
        self._vars: dict[str, dict[str, Any]] = {
            "fixed_step": {
                "name": "fixed_step",
                "value": 0,
                "env": "GOWC_FIXED_STEP",
                "help": "every game frame steps 1/60 s whatever its real length",
            },
            "fps_limit": {
                "name": "fps_limit",
                "value": 0,
                "env": "GOWC_FPS_LIMIT",
                "help": "frames shown a second at most (0: the port's own pacing; the runner sets 30)",
            },
            "mute_paused": {
                "name": "mute_paused",
                "value": 1,
                "env": "",
                "help": "mute audio while the game is paused by the harness",
            },
            "bench_spin_us": {
                "name": "bench_spin_us",
                "value": 0,
                "env": "",
                "help": "busy-wait microseconds per shown frame (0: off; benchmark regression self-test)",
            },
        }
        if game != "gamesel":
            self._vars["god"] = {
                "name": "god",
                "value": 0,
                "env": "GOWC_GOD",
                "help": "keep the hero's health full",
            }
            self._vars["magic"] = {
                "name": "magic",
                "value": 0,
                "env": "GOWC_MAGIC",
                "help": "keep the hero's magic full",
            }

        # Fake 64 KiB memory region at MEM_BASE (0x20000000)
        self.memory: bytearray = bytearray(MEM_SIZE)

        # Log ring buffer
        self._logs: list[dict[str, Any]] = []
        self._next_log_seq: int = 1
        self._add_log_unlocked(f"mock {game} harness initialized")

        # Game state (section 4)
        self._level: str = "Aegean01" if game == "gow1" else "Rhodes01"
        self._zone: str = "" if game == "gow1" else "Rhod10"
        self._flow_state: int = 11
        self._flow_state_name: str = "playing"
        self._controls_locked: bool = False
        self._hero_ctl_locked: bool = False
        self._info_popup: bool = False
        self._movie_playing: bool = False
        self._level_queue_count: int = 0
        self._level_queue_cmd: int = 0
        self._black_shots_left: int = 0
        self._hero_present: bool = True
        self._hero_pos: list[float] = [0.0, 0.0, 0.0]
        self._hero_health: float = 100.0
        self._hero_health_max: float = 100.0
        self._hero_magic: float = 100.0
        self._hero_magic_max: float = 100.0
        self._hero_rage: float = 0.0
        self._red_orbs: int = 500
        self._gorgon_eyes: int = 0
        self._phoenix_feathers: int = 0
        self._muse_keys: int = 0
        self._health_level: int = 0 if game == "gow1" else 4
        self._magic_level: int = 1 if game == "gow1" else 5
        self._bar3_level: int = 0
        self._blades_level: int = 0 if game == "gow1" else 5
        self._items_owned: int = 0 if game == "gow1" else 1
        self._magic_levels: dict[str, int] = {
            "lightning": 0,
            "medusa": 0,
            "thunderbolt": 0,
            "raise_dead": 0,
            "berserk": 0,
        }
        self._hero_levels2: dict[str, int] = {
            "health": 4,
            "magic": 5,
            "bar3": 0,
            "blades": 5,
            "poseidon": 2,
            "cronos": 0,
            "typhon": 0,
            "atlas": 0,
            "medusa": 0,
            "spear": 0,
            "hammer": 0,
            "olympus": 0,
        }
        self._global_vars: dict[str, Any] = {}

        # Networking threads & sockets
        self._server_sock: socket.socket | None = None
        self._accept_thread: threading.Thread | None = None
        self._ticker_thread: threading.Thread | None = None
        self._client_socks: set[socket.socket] = set()
        self._client_threads: list[threading.Thread] = []
        self.exit_code: int | None = None

        # Command registry: name -> (where, help, handler)
        self._commands: dict[
            str, tuple[str, str, Callable[[dict[str, Any]], dict[str, Any]]]
        ] = {
            "ping": ("any", "check connectivity", self._cmd_ping),
            "help": ("any", "list available commands", self._cmd_help),
            "info": ("any", "process and protocol information", self._cmd_info),
            "status": ("any", "current tick, frame, pause, and window state", self._cmd_status),
            "frame_stats": ("any", "per-frame timing stats and hitches", self._cmd_frame_stats),
            "pause": ("any", "pause and park the game thread", self._cmd_pause),
            "resume": ("any", "resume a paused game", self._cmd_resume),
            "step": ("any", "advance N ticks while paused", self._cmd_step),
            "wait": ("any", "wait for ticks or frames to advance", self._cmd_wait),
            "screenshot": ("any", "capture a 32-bit BMP screenshot", self._cmd_screenshot),
            "pad": ("any", "queue a pad input script", self._cmd_pad),
            "pad_clear": ("any", "clear queued pad scripts", self._cmd_pad_clear),
            "key": ("any", "inject raw keyboard input", self._cmd_key),
            "key_clear": ("any", "clear injected keyboard input", self._cmd_key_clear),
            "xpad": ("any", "inject raw XInput controller state", self._cmd_xpad),
            "xpad_clear": ("any", "clear injected XInput state", self._cmd_xpad_clear),
            "input_mode": ("any", "toggle script-only input mode", self._cmd_input_mode),
            "settings_get": ("any", "read one or all PC settings", self._cmd_settings_get),
            "settings_set": ("any", "update a PC setting", self._cmd_settings_set),
            "button_icons": ("any", "read or set the button prompts shown", self._cmd_button_icons),
            "var_list": ("any", "list runtime debug variables", self._cmd_var_list),
            "var_get": ("any", "get a runtime debug variable", self._cmd_var_get),
            "var_set": ("any", "set a runtime debug variable", self._cmd_var_set),
            "log_tail": ("any", "read recent log lines", self._cmd_log_tail),
            "window": ("any", "query or resize the game window", self._cmd_window),
            "mem_read": ("any", "read raw bytes from memory", self._cmd_mem_read),
            "mem_write": ("game", "write raw bytes to memory", self._cmd_mem_write),
            "peek": ("any", "read typed values from memory", self._cmd_peek),
            "poke": ("game", "write typed values to memory", self._cmd_poke),
            "call": ("game", "invoke a native function", self._cmd_call),
            "quit": ("any", "shut down the game process", self._cmd_quit),
        }
        if game != "gamesel":
            self._commands["game_state"] = (
                "game",
                "query current level and hero state",
                self._cmd_game_state,
            )
            self._commands["hero_warp"] = (
                "game",
                "teleport the hero to (x, y, z)",
                self._cmd_hero_warp,
            )
            self._commands["hero_set"] = (
                "game",
                "set hero health, magic, red orbs, or rage",
                self._cmd_hero_set,
            )
            self._commands["hero_upgrade"] = (
                "game",
                "set 0-based weapon and magic upgrade levels",
                self._cmd_hero_upgrade,
            )
            self._commands["level_load"] = (
                "game",
                "load level by name",
                self._cmd_level_load,
            )
            self._commands["script_var_set"] = (
                "game",
                "set a GlobalData or table script variable",
                self._cmd_script_var_set,
            )
            self._commands["snapshot_save"] = (
                "game",
                "save a full save-image snapshot",
                self._cmd_snapshot_save,
            )
            self._commands["snapshot_load"] = (
                "game",
                "load a full save-image snapshot",
                self._cmd_snapshot_load,
            )
            if game == "gow1":
                self._commands["give_item"] = (
                    "game",
                    "grant an item/stat to the hero",
                    self._cmd_give_item,
                )

    # ------------------------------------------------------------ lifecycle

    def start(self) -> MockGame:
        """Bind the TCP listener and start the background threads."""
        if self._started:
            return self
        self._stop_event.clear()
        self._start_time = time.monotonic()

        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if os.name != "nt":
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.bind((self.host, self._requested_port))
        sock.listen(16)
        sock.settimeout(0.2)
        self.port = sock.getsockname()[1]
        self._server_sock = sock
        self._started = True

        self._ticker_thread = threading.Thread(
            target=self._ticker_loop,
            name=f"MockGame-ticker-{self.port}",
            daemon=True,
        )
        self._accept_thread = threading.Thread(
            target=self._accept_loop,
            name=f"MockGame-accept-{self.port}",
            daemon=True,
        )
        self._ticker_thread.start()
        self._accept_thread.start()
        return self

    def stop(self) -> None:
        """Stop the server, close all sockets, and join background threads."""
        self._stop_event.set()
        with self._cond:
            self._cond.notify_all()

        srv = self._server_sock
        self._server_sock = None
        if srv is not None:
            try:
                srv.close()
            except OSError:
                pass

        with self._lock:
            socks = list(self._client_socks)
            self._client_socks.clear()
        for csock in socks:
            try:
                csock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                csock.close()
            except OSError:
                pass

        current = threading.current_thread()
        for thread in (self._ticker_thread, self._accept_thread):
            if thread is not None and thread is not current and thread.is_alive():
                thread.join(timeout=2.0)

        for thread in list(self._client_threads):
            if thread is not current and thread.is_alive():
                thread.join(timeout=1.0)
        self._client_threads.clear()
        self._started = False

    def is_running(self) -> bool:
        """Return True while the mock server is accepting connections."""
        return self._started and not self._stop_event.is_set()

    def add_log(self, text: str) -> int:
        """Append a log line and return its assigned sequence number."""
        with self._lock:
            return self._add_log_unlocked(text)

    def _add_log_unlocked(self, text: str) -> int:
        seq = self._next_log_seq
        self._next_log_seq += 1
        self._logs.append({"seq": seq, "text": text})
        if len(self._logs) > 2000:
            del self._logs[: len(self._logs) - 2000]
        return seq

    def __enter__(self) -> MockGame:
        return self.start()

    def __exit__(self, exc_type: Any, exc: Any, tb: Any) -> None:
        self.stop()

    # ------------------------------------------------------------ threads

    def set_mock_timings(
        self,
        *,
        frame_ms: float | None = None,
        game_ms: float | None = None,
        rsx_ms: float | None = None,
        gpu_ms: float | None = None,
        jitter_ms: float | None = None,
    ) -> None:
        """Configure deterministic synthetic per-frame timings for benchmark tests."""
        with self._lock:
            if frame_ms is not None:
                self._mock_frame_ms = float(frame_ms)
            if game_ms is not None:
                self._mock_game_ms = float(game_ms)
            if rsx_ms is not None:
                self._mock_rsx_ms = float(rsx_ms)
            if gpu_ms is not None:
                self._mock_gpu_ms = float(gpu_ms)
            if jitter_ms is not None:
                self._mock_jitter_ms = float(jitter_ms)

    def _ticker_loop(self) -> None:
        tick_interval = 1.0 / self._tick_hz
        next_tick_at = time.monotonic() + tick_interval
        while not self._stop_event.is_set():
            with self._cond:
                if self._stop_event.is_set():
                    break
                if self._paused:
                    if self._step_budget > 0:
                        self._parked = False
                        self._advance_one_tick_unlocked()
                        self._step_budget -= 1
                        if self._step_budget == 0:
                            self._parked = True
                        self._cond.notify_all()
                        continue
                    if not self._parked:
                        self._parked = True
                        self._cond.notify_all()
                    self._cond.wait(timeout=0.1)
                    next_tick_at = time.monotonic() + tick_interval
                    continue

                now = time.monotonic()
                wait_s = next_tick_at - now
                if wait_s > 0:
                    self._cond.wait(timeout=wait_s)
                    continue

                self._parked = False
                self._advance_one_tick_unlocked()
                self._cond.notify_all()
                next_tick_at += tick_interval
                if next_tick_at < now - 0.1:
                    next_tick_at = now + tick_interval

    def _advance_one_tick_unlocked(self) -> None:
        self._tick += 1
        self._frame += 1
        now = time.monotonic()
        self._frame_times.append(now)
        cutoff = now - 1.0
        while self._frame_times and self._frame_times[0] < cutoff:
            self._frame_times.popleft()

        spin_ms = max(0.0, float(self._vars["bench_spin_us"]["value"]) / 1000.0)
        if self._last_flip_t is not None:
            if self._mock_frame_ms is not None:
                # Deterministic sawtooth jitter in [-jitter_ms, +jitter_ms] when configured
                j = 0.0
                if self._mock_jitter_ms > 0.0:
                    phase = ((self._mock_sample_seq % 5) - 2) / 2.0
                    j = phase * self._mock_jitter_ms
                self._mock_sample_seq += 1
                f_ms = max(0.1, self._mock_frame_ms + j + spin_ms)
                g_ms = min(f_ms, max(0.0, self._mock_game_ms))
                r_ms = (self._mock_rsx_ms if self._mock_rsx_ms is not None else self._mock_frame_ms) + spin_ms
                gpu_ms = None if self.headless else self._mock_gpu_ms
            else:
                f_ms = max(0.1, (now - self._last_flip_t) * 1000.0 + spin_ms)
                g_ms = min(f_ms, self._mock_game_ms)
                r_ms = f_ms
                gpu_ms = None if self.headless else self._mock_gpu_ms
            self._frame_stats_ring.append((f_ms, g_ms, r_ms, gpu_ms))
        self._last_flip_t = now

    def _accept_loop(self) -> None:
        while not self._stop_event.is_set():
            srv = self._server_sock
            if srv is None:
                break
            try:
                conn, _addr = srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break

            try:
                conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                conn.settimeout(0.5)
            except OSError:
                try:
                    conn.close()
                except OSError:
                    pass
                continue

            with self._lock:
                self._client_socks.add(conn)
            worker = threading.Thread(
                target=self._serve_client,
                args=(conn,),
                name=f"MockGame-client-{self.port}",
                daemon=True,
            )
            self._client_threads.append(worker)
            worker.start()

    def _serve_client(self, conn: socket.socket) -> None:
        buf = bytearray()
        discarding = False
        try:
            while not self._stop_event.is_set():
                try:
                    chunk = conn.recv(65536)
                except socket.timeout:
                    if self._stop_event.is_set():
                        return
                    continue
                except OSError:
                    return
                if not chunk:
                    return

                pos = 0
                avail = len(chunk)
                while pos < avail:
                    nl = chunk.find(b"\n", pos)
                    if nl == -1:
                        rem = avail - pos
                        if not discarding:
                            if len(buf) + rem > _MAX_LINE_BYTES:
                                buf.clear()
                                discarding = True
                            else:
                                buf.extend(chunk[pos:])
                        break

                    seg_len = nl - pos
                    if discarding:
                        discarding = False
                        buf.clear()
                        if not self._send_json(
                            conn,
                            {"ok": False, "error": "bad request: line exceeds 1 MiB"},
                        ):
                            return
                    elif len(buf) + seg_len > _MAX_LINE_BYTES:
                        buf.clear()
                        if not self._send_json(
                            conn,
                            {"ok": False, "error": "bad request: line exceeds 1 MiB"},
                        ):
                            return
                    else:
                        buf.extend(chunk[pos:nl])
                        if buf.endswith(b"\r"):
                            del buf[-1]
                        raw_line = bytes(buf)
                        buf.clear()

                        reply, should_quit = self._handle_line(raw_line)
                        if not self._send_json(conn, reply):
                            return
                        if should_quit:
                            threading.Thread(
                                target=self.stop,
                                name=f"MockGame-quit-{self.port}",
                                daemon=True,
                            ).start()
                            return
                    pos = nl + 1
        finally:
            with self._lock:
                self._client_socks.discard(conn)
            try:
                conn.close()
            except OSError:
                pass

    @staticmethod
    def _send_json(conn: socket.socket, obj: dict[str, Any]) -> bool:
        data = (
            json.dumps(
                obj, separators=(",", ":"), ensure_ascii=False, allow_nan=False
            ).encode("utf-8")
            + b"\n"
        )
        try:
            conn.sendall(data)
            return True
        except OSError:
            return False

    def _handle_line(self, raw_line: bytes) -> tuple[dict[str, Any], bool]:
        if not raw_line:
            return {"ok": False, "error": "bad request: empty line"}, False

        try:
            req = json.loads(raw_line.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            return {"ok": False, "error": f"bad request: {exc}"}, False

        if not isinstance(req, dict):
            return {"ok": False, "error": "bad request: expected JSON object"}, False

        req_id = req.get("id")
        has_id = "id" in req
        if has_id and isinstance(req_id, (dict, list)):
            return {"ok": False, "error": "bad request: id must be a scalar"}, False

        cmd = req.get("cmd")
        if not isinstance(cmd, str) or not cmd:
            reply: dict[str, Any] = {
                "ok": False,
                "error": "bad request: missing string 'cmd'",
            }
            if has_id:
                reply["id"] = req_id
            return reply, False

        entry = self._commands.get(cmd)
        if entry is None:
            reply = {"ok": False, "error": f"unknown command: {cmd}"}
            if has_id:
                reply["id"] = req_id
            return reply, False

        _, _, handler = entry
        try:
            result = handler(req)
        except _CommandError as exc:
            reply = {"ok": False, "error": str(exc)}
            if has_id:
                reply["id"] = req_id
            return reply, False
        except Exception as exc:  # pragma: no cover - defensive guard
            reply = {"ok": False, "error": f"internal error: {exc}"}
            if has_id:
                reply["id"] = req_id
            return reply, False

        reply = {}
        if has_id:
            reply["id"] = req_id
        reply["ok"] = True
        reply.update(result)
        return reply, cmd == "quit"

    # ------------------------------------------------------------ core commands

    def _cmd_ping(self, _req: dict[str, Any]) -> dict[str, Any]:
        return {"pong": True}

    def _cmd_help(self, _req: dict[str, Any]) -> dict[str, Any]:
        commands = [
            {"name": name, "where": where, "help": help_text}
            for name, (where, help_text, _) in self._commands.items()
        ]
        return {"commands": commands}

    def _cmd_info(self, _req: dict[str, Any]) -> dict[str, Any]:
        return {
            "protocol": PROTOCOL,
            "game": self.game,
            "pid": os.getpid(),
            "port": self.port,
            "exe": harness_paths.to_game_path(self._exe),
            "cwd": harness_paths.to_game_path(self._cwd),
            "headless": self.headless,
        }

    def _window_fields_unlocked(self) -> dict[str, Any]:
        if self.headless:
            return {
                "window_w": 0,
                "window_h": 0,
                "fullscreen": False,
                "focused": False,
            }
        return {
            "window_w": self._window_w,
            "window_h": self._window_h,
            "fullscreen": bool(self._fullscreen),
            "focused": bool(self._focused),
        }

    def _cmd_frame_stats(self, req: dict[str, Any]) -> dict[str, Any]:
        from . import benchmark as _benchmark

        reset = _parse_bool(req.get("reset", False), "reset")
        req_frames = _parse_int(req.get("frames", 0), "frames")
        if req_frames < 0:
            raise _CommandError("frames must be non-negative")
        hitch_ms = _parse_float(req.get("hitch_ms", 33.333), "hitch_ms")
        if not math.isfinite(hitch_ms) or hitch_ms <= 0.0:
            raise _CommandError("hitch_ms must be a positive number")

        with self._lock:
            if reset:
                self._frame_stats_ring.clear()
                self._last_flip_t = None
                return {
                    "reset": True,
                    "frame": self._frame,
                    "ring_capacity": self._frame_stats_ring.maxlen,
                    "count": 0,
                }
            samples = list(self._frame_stats_ring)
            cur_frame = self._frame

        if req_frames > 0 and req_frames < len(samples):
            samples = samples[-req_frames:]
        frame_vals = [s[0] for s in samples]
        game_vals = [s[1] for s in samples]
        rsx_vals = [s[2] for s in samples]
        gpu_vals = [s[3] for s in samples if s[3] is not None]
        hitches = sum(1 for v in frame_vals if v > hitch_ms)
        mean_fps = (1000.0 * len(frame_vals) / sum(frame_vals)) if frame_vals and sum(frame_vals) > 1e-6 else 0.0
        return {
            "frame": cur_frame,
            "ring_capacity": 4096,
            "count": len(frame_vals),
            "hitch_ms": hitch_ms,
            "hitches": hitches,
            "fps": round(mean_fps, 4),
            "frame_ms": _benchmark.summarize_values(frame_vals),
            "game_ms": _benchmark.summarize_values(game_vals),
            "rsx_ms": _benchmark.summarize_values(rsx_vals),
            "gpu_ms": _benchmark.summarize_values(gpu_vals),
        }

    def _cmd_status(self, _req: dict[str, Any]) -> dict[str, Any]:
        now = time.monotonic()
        with self._lock:
            cutoff = now - 1.0
            while self._frame_times and self._frame_times[0] < cutoff:
                self._frame_times.popleft()
            fps = len(self._frame_times)
            out: dict[str, Any] = {
                "tick": self._tick,
                "frame": self._frame,
                "paused": self._paused,
                "parked": self._parked,
                "fps": fps,
                "uptime_ms": int((now - self._start_time) * 1000),
                "script_only": self._script_only,
                "can_shoot": not self.headless,
            }
            out.update(self._window_fields_unlocked())
            return out

    def _cmd_pause(self, req: dict[str, Any]) -> dict[str, Any]:
        timeout_ms = max(0, _parse_int(req.get("timeout_ms", 5000), "timeout_ms"))
        deadline = time.monotonic() + timeout_ms / 1000.0
        with self._cond:
            self._paused = True
            self._step_budget = 0
            self._cond.notify_all()
            while not self._parked and not self._stop_event.is_set():
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    break
                self._cond.wait(timeout=remaining)
            self._add_log_unlocked(f"paused at tick {self._tick}")
            return {
                "paused": True,
                "parked": self._parked,
                "tick": self._tick,
                "frame": self._frame,
            }

    def _cmd_resume(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._cond:
            self._paused = False
            self._parked = False
            self._step_budget = 0
            self._cond.notify_all()
            self._add_log_unlocked(f"resumed at tick {self._tick}")
            return {
                "paused": False,
                "tick": self._tick,
                "frame": self._frame,
            }

    def _cmd_step(self, req: dict[str, Any]) -> dict[str, Any]:
        ticks = _parse_int(req.get("ticks", 1), "ticks")
        if ticks < 0:
            raise _CommandError("ticks must be non-negative")
        timeout_ms = max(0, _parse_int(req.get("timeout_ms", 10000), "timeout_ms"))

        deadline = time.monotonic() + timeout_ms / 1000.0
        with self._cond:
            self._paused = True
            if ticks > 0:
                self._parked = False
                self._step_budget += ticks
            self._cond.notify_all()
            while (
                (self._step_budget > 0 or not self._parked)
                and not self._stop_event.is_set()
            ):
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    self._step_budget = 0
                    break
                self._cond.wait(timeout=remaining)
            return {
                "tick": self._tick,
                "frame": self._frame,
                "parked": self._parked,
            }

    def _cmd_wait(self, req: dict[str, Any]) -> dict[str, Any]:
        timeout_ms = max(0, _parse_int(req.get("timeout_ms", 30000), "timeout_ms"))

        has_ticks = "ticks" in req and req["ticks"] is not None
        has_frames = "frames" in req and req["frames"] is not None
        has_until_tick = "until_tick" in req and req["until_tick"] is not None
        has_until_frame = "until_frame" in req and req["until_frame"] is not None

        if sum((has_ticks, has_frames, has_until_tick, has_until_frame)) != 1:
            raise _CommandError(
                "wait requires exactly one of ticks, frames, until_tick, until_frame"
            )

        deadline = time.monotonic() + timeout_ms / 1000.0
        with self._cond:
            target_tick: int | None = None
            target_frame: int | None = None
            if has_ticks:
                delta = max(0, _parse_int(req["ticks"], "ticks"))
                target_tick = self._tick + delta
            elif has_frames:
                delta = max(0, _parse_int(req["frames"], "frames"))
                target_frame = self._frame + delta
            elif has_until_tick:
                target_tick = max(0, _parse_int(req["until_tick"], "until_tick"))
            else:
                target_frame = max(0, _parse_int(req["until_frame"], "until_frame"))

            def _reached() -> bool:
                if target_tick is not None and self._tick < target_tick:
                    return False
                if target_frame is not None and self._frame < target_frame:
                    return False
                return True

            if _reached():
                return {
                    "tick": self._tick,
                    "frame": self._frame,
                    "timed_out": False,
                }
            if self._paused:
                raise _CommandError("cannot wait while the game is paused")

            while not _reached() and not self._stop_event.is_set():
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    break
                self._cond.wait(timeout=remaining)

            return {
                "tick": self._tick,
                "frame": self._frame,
                "timed_out": not _reached(),
            }

    def _cmd_screenshot(self, req: dict[str, Any]) -> dict[str, Any]:
        if self.headless:
            raise _CommandError("screenshots are not available (headless / null backend)")

        timeout_ms = max(0, _parse_int(req.get("timeout_ms", 5000), "timeout_ms"))

        deadline = time.monotonic() + timeout_ms / 1000.0
        with self._cond:
            if self._paused:
                # Protocol: while paused, let ticks through until a frame is shown, then park again.
                self._parked = False
                self._step_budget += 1
                self._cond.notify_all()
                while (
                    (self._step_budget > 0 or not self._parked)
                    and not self._stop_event.is_set()
                ):
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        self._step_budget = 0
                        raise _CommandError("screenshot timed out")
                    self._cond.wait(timeout=remaining)
            else:
                target = self._frame + 1
                while self._frame < target and not self._stop_event.is_set():
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        raise _CommandError("screenshot timed out")
                    self._cond.wait(timeout=remaining)
            frame = self._frame

        raw_path = req.get("path")
        if raw_path is None or raw_path == "":
            host_path = os.path.join(
                os.path.dirname(self._exe), f"harness_shot_{frame}.bmp"
            )
        elif isinstance(raw_path, str):
            host_path = harness_paths.to_host_path(raw_path)
            if not os.path.isabs(host_path):
                host_path = os.path.join(self._cwd, host_path)
        else:
            raise _CommandError("path must be a string")

        abs_host = os.path.abspath(host_path)
        parent = os.path.dirname(abs_host)
        if parent:
            os.makedirs(parent, exist_ok=True)

        with self._lock:
            is_black = self._black_shots_left > 0
            if is_black:
                self._black_shots_left -= 1
        if is_black:
            pixel_size = _SHOT_WIDTH * _SHOT_HEIGHT * 4
            file_header = struct.pack("<2sIHHI", b"BM", 54 + pixel_size, 0, 0, 54)
            info_header = struct.pack(
                "<IiiHHIIiiII", 40, _SHOT_WIDTH, _SHOT_HEIGHT, 1, 32, 0, pixel_size, 2835, 2835, 0, 0
            )
            bmp = file_header + info_header + (b"\x00\x00\x00\xff" * (_SHOT_WIDTH * _SHOT_HEIGHT))
        else:
            bmp = _make_bmp_32(_SHOT_WIDTH, _SHOT_HEIGHT, frame)
        try:
            with open(abs_host, "wb") as fh:
                fh.write(bmp)
        except OSError as exc:
            raise _CommandError(f"failed to write screenshot: {exc}") from exc

        return {
            "path": harness_paths.to_game_path(abs_host),
            "width": _SHOT_WIDTH,
            "height": _SHOT_HEIGHT,
            "frame": frame,
        }

    def _cmd_pad(self, req: dict[str, Any]) -> dict[str, Any]:
        script = req.get("script")
        if not isinstance(script, str):
            raise _CommandError("script must be a string")
        append = _parse_bool(req.get("append", False), "append")
        with self._lock:
            self.pad_scripts.append({"script": script, "append": append})
            if not append:
                self._active_pad_scripts.clear()
            if script:
                self._active_pad_scripts.append(script)
        return {}

    def _cmd_pad_clear(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            self._active_pad_scripts.clear()
        return {}

    def _key_reply_unlocked(self, queued: int | None = None) -> dict[str, Any]:
        out: dict[str, Any] = {
            "held": [_input_inject.vk_name(vk) for vk in sorted(self._held_keys)],
            "steps": self._key_steps,
        }
        if queued is not None:
            out["queued_steps"] = queued
        return out

    def _xpad_reply_unlocked(self, queued: int | None = None) -> dict[str, Any]:
        h = self._held_xpad
        btns = [name for name, _ in _input_inject.XPAD_CANON_ORDER if name in h["buttons"]]
        out: dict[str, Any] = {
            "held": {
                "active": bool(h["active"]),
                "buttons": btns,
                "lt": h["lt"],
                "rt": h["rt"],
                "lx": h["lx"],
                "ly": h["ly"],
                "rx": h["rx"],
                "ry": h["ry"],
            },
            "steps": self._xpad_steps,
        }
        if queued is not None:
            out["queued_steps"] = queued
        return out

    def _cmd_key(self, req: dict[str, Any]) -> dict[str, Any]:
        has_script = "script" in req and req["script"] is not None
        action = req.get("action")
        if action is not None and not isinstance(action, str):
            raise _CommandError("action must be a string")

        if has_script:
            if action and action.lower() != "script":
                raise _CommandError(f"cannot combine 'script' with action '{action}'")
            script = req["script"]
            try:
                steps = _input_inject.parse_raw_script(script, "key")
            except ValueError as exc:
                raise _CommandError(str(exc)) from exc
            append = _parse_bool(req.get("append", False), "append")
            with self._lock:
                self.key_events.append({"script": script, "append": append})
                self._key_steps = (self._key_steps + len(steps)) if append else len(steps)
                return self._key_reply_unlocked(queued=len(steps))

        raw_keys = req.get("keys", req.get("key"))
        has_keys = raw_keys is not None
        vks: list[int] = []
        if has_keys:
            items = raw_keys if isinstance(raw_keys, list) else [raw_keys]
            for item in items:
                if isinstance(item, str) and "," in item and item != ",":
                    for part in item.split(","):
                        try:
                            vks.append(_input_inject.parse_key_token(part))
                        except ValueError as exc:
                            raise _CommandError(str(exc)) from exc
                else:
                    try:
                        vks.append(_input_inject.parse_key_token(item))
                    except ValueError as exc:
                        raise _CommandError(str(exc)) from exc

        eff_action = (action.lower() if action else ("press" if has_keys else "state"))
        with self._lock:
            self.key_events.append(dict(req))
            if eff_action == "state":
                return self._key_reply_unlocked()
            if eff_action == "clear":
                self._held_keys.clear()
                self._key_steps = 0
                return self._key_reply_unlocked()
            if eff_action == "release":
                if has_keys:
                    self._held_keys.difference_update(vks)
                else:
                    self._held_keys.clear()
                    self._key_steps = 0
                return self._key_reply_unlocked()
            if eff_action == "hold":
                if not vks:
                    raise _CommandError("key hold requires non-empty 'keys'")
                self._held_keys.update(vks)
                return self._key_reply_unlocked()
            if eff_action == "press":
                if not vks:
                    raise _CommandError("key press requires non-empty 'keys'")
                if "ticks" in req and "frames" in req:
                    raise _CommandError("specify either 'ticks' or 'frames', not both")
                dur_key = "frames" if "frames" in req else "ticks"
                dur = _parse_int(req.get(dur_key, 6), dur_key)
                if dur < 1:
                    raise _CommandError(f"{dur_key} must be >= 1")
                delay = _parse_int(req.get("delay", 0), "delay")
                if delay < 0:
                    raise _CommandError("delay must be >= 0")
                append = _parse_bool(req.get("append", True), "append")
                self._key_steps = (self._key_steps + 1) if append else 1
                return self._key_reply_unlocked(queued=1)
        raise _CommandError(f"unknown key action: {action}")

    def _cmd_key_clear(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            self._held_keys.clear()
            self._key_steps = 0
            return self._key_reply_unlocked()

    def _cmd_xpad(self, req: dict[str, Any]) -> dict[str, Any]:
        has_script = "script" in req and req["script"] is not None
        action = req.get("action")
        if action is not None and not isinstance(action, str):
            raise _CommandError("action must be a string")

        if has_script:
            if action and action.lower() != "script":
                raise _CommandError(f"cannot combine 'script' with action '{action}'")
            script = req["script"]
            try:
                steps = _input_inject.parse_raw_script(script, "xpad")
            except ValueError as exc:
                raise _CommandError(str(exc)) from exc
            append = _parse_bool(req.get("append", False), "append")
            with self._lock:
                self.xpad_events.append({"script": script, "append": append})
                self._xpad_steps = (self._xpad_steps + len(steps)) if append else len(steps)
                return self._xpad_reply_unlocked(queued=len(steps))

        has_fields = any(
            k in req and req[k] is not None for k in ("buttons", "button", "lt", "rt", "lx", "ly", "rx", "ry")
        )
        eff_action = (action.lower() if action else ("press" if has_fields else "state"))

        with self._lock:
            self.xpad_events.append(dict(req))
            if eff_action == "state":
                return self._xpad_reply_unlocked()
            if eff_action == "clear":
                self._held_xpad = {
                    "active": False, "buttons": set(),
                    "lt": 0, "rt": 0, "lx": 0, "ly": 0, "rx": 0, "ry": 0, "has": set(),
                }
                self._xpad_steps = 0
                return self._xpad_reply_unlocked()

            raw_btns = req.get("buttons", req.get("button"))
            tokens: list[str] = []
            if raw_btns is not None:
                raw_list = raw_btns if isinstance(raw_btns, list) else [raw_btns]
                for item in raw_list:
                    if not isinstance(item, str):
                        raise _CommandError("xpad 'buttons' elements must be strings")
                    for part in item.split(","):
                        if part.strip():
                            tokens.append(part.strip())

            if eff_action == "release":
                if raw_btns is None:
                    self._held_xpad = {
                        "active": False, "buttons": set(),
                        "lt": 0, "rt": 0, "lx": 0, "ly": 0, "rx": 0, "ry": 0, "has": set(),
                    }
                    self._xpad_steps = 0
                else:
                    for tok in tokens:
                        try:
                            parsed = _input_inject.parse_xpad_token(tok, for_release=True)
                        except ValueError as exc:
                            raise _CommandError(str(exc)) from exc
                        self._held_xpad["buttons"].difference_update(parsed["buttons"])
                        for f in parsed["fields"]:
                            self._held_xpad[f] = 0
                            self._held_xpad["has"].discard(f)
                    self._held_xpad["active"] = bool(self._held_xpad["buttons"] or self._held_xpad["has"])
                return self._xpad_reply_unlocked()

            buttons: set[str] = set()
            fields: dict[str, int] = {}
            for tok in tokens:
                try:
                    parsed = _input_inject.parse_xpad_token(tok)
                except ValueError as exc:
                    raise _CommandError(str(exc)) from exc
                buttons |= parsed["buttons"]
                fields.update(parsed["triggers"])
                fields.update(parsed["axes"])
            for k in ("lt", "rt"):
                if k in req and req[k] is not None:
                    v = _parse_int(req[k], k)
                    if not (0 <= v <= 255):
                        raise _CommandError(f"{k} out of range (0..255)")
                    fields[k] = v
            for k in ("lx", "ly", "rx", "ry"):
                if k in req and req[k] is not None:
                    v = _parse_int(req[k], k)
                    if not (-32768 <= v <= 32767):
                        raise _CommandError(f"{k} out of range (-32768..32767)")
                    fields[k] = v

            if eff_action == "press":
                if not buttons and not fields:
                    raise _CommandError("xpad press requires at least one button, trigger, or axis")
                if "ticks" in req and "frames" in req:
                    raise _CommandError("specify either 'ticks' or 'frames', not both")
                dur_key = "frames" if "frames" in req else "ticks"
                dur = _parse_int(req.get(dur_key, 6), dur_key)
                if dur < 1:
                    raise _CommandError(f"{dur_key} must be >= 1")
                delay = _parse_int(req.get("delay", 0), "delay")
                if delay < 0:
                    raise _CommandError("delay must be >= 0")
                append = _parse_bool(req.get("append", True), "append")
                self._xpad_steps = (self._xpad_steps + 1) if append else 1
                return self._xpad_reply_unlocked(queued=1)

            if eff_action == "hold":
                if not buttons and not fields:
                    raise _CommandError("xpad hold requires at least one button, trigger, or axis")
                self._held_xpad["buttons"] |= buttons
                for k, v in fields.items():
                    self._held_xpad[k] = v
                    self._held_xpad["has"].add(k)
                self._held_xpad["active"] = True
                return self._xpad_reply_unlocked()

            if eff_action == "set":
                nh: dict[str, Any] = {
                    "active": bool(buttons or fields),
                    "buttons": set(buttons),
                    "lt": 0, "rt": 0, "lx": 0, "ly": 0, "rx": 0, "ry": 0,
                    "has": set(fields.keys()),
                }
                nh.update(fields)
                self._held_xpad = nh
                return self._xpad_reply_unlocked()

        raise _CommandError(f"unknown xpad action: {action}")

    def _cmd_xpad_clear(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            self._held_xpad = {
                "active": False, "buttons": set(),
                "lt": 0, "rt": 0, "lx": 0, "ly": 0, "rx": 0, "ry": 0, "has": set(),
            }
            self._xpad_steps = 0
            return self._xpad_reply_unlocked()

    def _cmd_input_mode(self, req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            if "script_only" in req and req["script_only"] is not None:
                self._script_only = _parse_bool(req["script_only"], "script_only")
            return {"script_only": self._script_only}

    def _cmd_settings_get(self, req: dict[str, Any]) -> dict[str, Any]:
        has_name = "name" in req and req["name"] is not None
        with self._lock:
            if not has_name:
                return {
                    "settings": {
                        k: _setting_wire_value(k, v)
                        for k, v in self._settings.items()
                    }
                }
            name = req["name"]
            if not isinstance(name, str):
                raise _CommandError("name must be a string")
            entry = _SETTING_BY_LOWER.get(name.lower())
            if entry is None:
                raise _CommandError(f"unknown setting: {name}")
            canon = entry[0]
            return {
                "settings": {canon: _setting_wire_value(canon, self._settings[canon])}
            }

    def _cmd_settings_set(self, req: dict[str, Any]) -> dict[str, Any]:
        name = req.get("name")
        if not isinstance(name, str) or not name:
            raise _CommandError("name must be a non-empty string")
        if "value" not in req or req["value"] is None:
            raise _CommandError("missing required argument: value")

        entry = _SETTING_BY_LOWER.get(name.lower())
        if entry is None:
            raise _CommandError(f"unknown setting: {name}")
        canon, _default, lo, hi, value_names = entry

        raw_val = req["value"]
        parsed: int | None = None
        if isinstance(raw_val, bool):
            parsed = int(raw_val)
        elif isinstance(raw_val, int):
            parsed = raw_val
        elif isinstance(raw_val, float):
            if not math.isfinite(raw_val):
                raise _CommandError(f"invalid value for {canon}: {raw_val!r}")
            parsed = int(raw_val)
        elif isinstance(raw_val, str):
            text = raw_val.strip()
            for idx, vname in enumerate(value_names):
                if text.lower() == vname.lower():
                    parsed = idx
                    break
            if parsed is None and canon == "UpscaleMode" and text.lower() in (
                "dlaa",
                "nativeaa",
            ):
                parsed = 0
            if parsed is None:
                try:
                    parsed = int(text, 0)
                except ValueError as exc:
                    raise _CommandError(
                        f"invalid value for {canon}: {raw_val!r}"
                    ) from exc
        else:
            raise _CommandError(f"invalid value for {canon}: {raw_val!r}")

        clamped = max(lo, min(hi, parsed))
        with self._lock:
            self._settings[canon] = clamped
            if canon == "Fullscreen":
                self._fullscreen = bool(clamped)
            elif canon == "WindowWidth":
                self._window_w = clamped
            elif canon == "WindowHeight":
                self._window_h = clamped
            elif canon == "RenderScale":
                self._window_w = 1280 * clamped
                self._window_h = 720 * clamped
                self._settings["WindowWidth"] = self._window_w
                self._settings["WindowHeight"] = self._window_h
            self._add_log_unlocked(f"setting {canon}={clamped}")
        return {"name": canon, "value": _setting_wire_value(canon, clamped)}

    def _cmd_button_icons(self, req: dict[str, Any]) -> dict[str, Any]:
        valid = ("auto", "xbox", "keyboard", "ps")
        with self._lock:
            if "mode" in req and req["mode"] is not None:
                mode = str(req["mode"]).strip().lower()
                if mode not in valid:
                    raise _CommandError("mode must be auto, xbox, keyboard or ps")
                self._icon_mode = mode
            shown = "xbox" if self._icon_mode == "auto" else self._icon_mode
            return {
                "mode": self._icon_mode,
                "shown": shown,
                "env_override": "GOWC_ICON_MODE" in os.environ,
            }

    def _cmd_var_list(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            return {"vars": [dict(v) for v in self._vars.values()]}

    def _cmd_var_get(self, req: dict[str, Any]) -> dict[str, Any]:
        name = req.get("name")
        if not isinstance(name, str) or not name:
            raise _CommandError("name must be a non-empty string")
        with self._lock:
            var = self._vars.get(name)
            if var is None:
                raise _CommandError(f"unknown variable: {name}")
            return {"name": name, "value": var["value"]}

    def _cmd_var_set(self, req: dict[str, Any]) -> dict[str, Any]:
        name = req.get("name")
        if not isinstance(name, str) or not name:
            raise _CommandError("name must be a non-empty string")
        if "value" not in req or req["value"] is None:
            raise _CommandError("missing required argument: value")
        raw_val = req["value"]
        if isinstance(raw_val, bool):
            val = 1 if raw_val else 0
        else:
            val = _parse_int(raw_val, "value")
        with self._lock:
            var = self._vars.get(name)
            if var is None:
                raise _CommandError(f"unknown variable: {name}")
            var["value"] = val
            self._add_log_unlocked(f"var {name}={val}")
            return {"name": name, "value": val}

    def _cmd_log_tail(self, req: dict[str, Any]) -> dict[str, Any]:
        max_lines = max(0, _parse_int(req.get("max", 200), "max"))
        since = req.get("since")
        since_int = max(0, _parse_int(since, "since")) if since is not None else None

        with self._lock:
            if since_int is None:
                selected = self._logs[-max_lines:] if max_lines > 0 else []
                next_seq = (
                    selected[-1]["seq"] + 1 if selected else self._next_log_seq
                )
            else:
                filtered = [item for item in self._logs if item["seq"] >= since_int]
                selected = filtered[:max_lines]
                if selected:
                    next_seq = selected[-1]["seq"] + 1
                else:
                    next_seq = self._next_log_seq
            return {
                "lines": [dict(item) for item in selected],
                "next": next_seq,
            }

    def _cmd_window(self, req: dict[str, Any]) -> dict[str, Any]:
        want_w = "width" in req and req["width"] is not None
        want_h = "height" in req and req["height"] is not None
        want_fs = "fullscreen" in req and req["fullscreen"] is not None
        with self._lock:
            if self.headless:
                if want_w or want_h or want_fs:
                    raise _CommandError("no window (headless)")
                return self._window_fields_unlocked()

            if want_fs:
                fs_bool = _parse_bool(req["fullscreen"], "fullscreen")
                self._fullscreen = fs_bool
                self._settings["Fullscreen"] = 1 if fs_bool else 0
            if want_w or want_h:
                nw = _parse_int(req["width"], "width") if want_w else self._window_w
                nh = _parse_int(req["height"], "height") if want_h else self._window_h
                if nw < 64 or nh < 64 or nw > 16384 or nh > 16384:
                    raise _CommandError("window width/height out of range (64..16384)")
                self._window_w = nw
                self._window_h = nh
                self._settings["WindowWidth"] = max(320, min(7680, nw))
                self._settings["WindowHeight"] = max(240, min(4320, nh))
            return self._window_fields_unlocked()

    def _mem_slice(self, addr: int, length: int) -> tuple[int, int]:
        if length < 0 or length > MEM_SIZE:
            raise _CommandError(f"length out of range: {length}")
        if addr < MEM_BASE or addr + length > MEM_BASE + MEM_SIZE:
            raise _CommandError(
                f"memory range 0x{addr:08x}+{length} is not accessible"
            )
        off = addr - MEM_BASE
        return off, off + length

    def _cmd_mem_read(self, req: dict[str, Any]) -> dict[str, Any]:
        if "addr" not in req:
            raise _CommandError("missing required argument: addr")
        if "len" not in req:
            raise _CommandError("missing required argument: len")
        addr = _parse_int(req["addr"], "addr")
        length = _parse_int(req["len"], "len")
        if length < 0 or length > MEM_SIZE:
            raise _CommandError(f"length out of range: {length}")
        if length == 0:
            return {"addr": f"0x{addr:08x}", "hex": ""}
        with self._lock:
            lo, hi = self._mem_slice(addr, length)
            data = bytes(self.memory[lo:hi])
        return {"addr": f"0x{addr:08x}", "hex": data.hex()}

    def _cmd_mem_write(self, req: dict[str, Any]) -> dict[str, Any]:
        if "addr" not in req:
            raise _CommandError("missing required argument: addr")
        if "hex" not in req or not isinstance(req["hex"], str):
            raise _CommandError("hex must be a string")
        addr = _parse_int(req["addr"], "addr")
        raw_hex = req["hex"]
        if not _HEX_RE.fullmatch(raw_hex):
            raise _CommandError("bad hex: invalid hex character")
        if len(raw_hex) % 2 != 0:
            raise _CommandError("bad hex: odd number of hex digits")
        raw = bytes.fromhex(raw_hex)
        if len(raw) > MEM_SIZE:
            raise _CommandError("write exceeds 65536 bytes")
        if not raw:
            return {"addr": f"0x{addr:08x}", "len": 0}
        with self._lock:
            lo, hi = self._mem_slice(addr, len(raw))
            self.memory[lo:hi] = raw
        return {"addr": f"0x{addr:08x}", "len": len(raw)}

    def _cmd_peek(self, req: dict[str, Any]) -> dict[str, Any]:
        if "addr" not in req:
            raise _CommandError("missing required argument: addr")
        type_name = req.get("type")
        if not isinstance(type_name, str):
            raise _CommandError("missing or invalid type")
        addr = _parse_int(req["addr"], "addr")
        endian = req.get("endian", "big")
        if endian not in ("big", "little"):
            raise _CommandError(f"invalid endian: {endian!r}")
        prefix = ">" if endian == "big" else "<"

        if type_name == "cstr":
            with self._lock:
                if addr < MEM_BASE or addr >= MEM_BASE + MEM_SIZE:
                    raise _CommandError(f"memory address 0x{addr:08x} is not readable")
                off = addr - MEM_BASE
                limit = min(off + 1024, MEM_SIZE)
                chunk = bytes(self.memory[off:limit])
            nul = chunk.find(b"\x00")
            if nul != -1:
                chunk = chunk[:nul]
            return {
                "value": chunk.decode("utf-8", errors="replace"),
            }

        fmt_char = _STRUCT_FORMATS.get(type_name)
        if fmt_char is None:
            raise _CommandError(f"unknown type: {type_name}")
        count = _parse_int(req.get("count", 1), "count")
        if count < 1:
            raise _CommandError("count must be >= 1")
        fmt = f"{prefix}{count}{fmt_char}"
        total = struct.calcsize(fmt)
        with self._lock:
            lo, hi = self._mem_slice(addr, total)
            vals = struct.unpack(fmt, self.memory[lo:hi])

        if type_name == "ptr":
            out_vals: list[Any] = [f"0x{v:08x}" for v in vals]
        elif type_name in ("f32", "f64"):
            out_vals = [v if math.isfinite(v) else None for v in vals]
        else:
            out_vals = list(vals)
        return {"values": out_vals}

    def _cmd_poke(self, req: dict[str, Any]) -> dict[str, Any]:
        if "addr" not in req:
            raise _CommandError("missing required argument: addr")
        type_name = req.get("type")
        if not isinstance(type_name, str):
            raise _CommandError("missing or invalid type")
        if "values" not in req:
            raise _CommandError("missing required argument: values")
        addr = _parse_int(req["addr"], "addr")
        endian = req.get("endian", "big")
        if endian not in ("big", "little"):
            raise _CommandError(f"invalid endian: {endian!r}")
        prefix = ">" if endian == "big" else "<"
        raw_values = req["values"]

        if type_name == "cstr":
            if isinstance(raw_values, list):
                if len(raw_values) != 1 or not isinstance(raw_values[0], str):
                    raise _CommandError("cstr requires a single string value")
                text = raw_values[0]
            elif isinstance(raw_values, str):
                text = raw_values
            else:
                raise _CommandError("cstr requires a string value")
            packed = text.encode("utf-8") + b"\x00"
        else:
            fmt_char = _STRUCT_FORMATS.get(type_name)
            if fmt_char is None:
                raise _CommandError(f"unknown type: {type_name}")
            items = raw_values if isinstance(raw_values, list) else [raw_values]
            if not items:
                raise _CommandError("values must not be empty")
            parsed_items: list[Any] = []
            for item in items:
                if type_name in ("f32", "f64"):
                    parsed_items.append(_parse_float(item, "value"))
                else:
                    parsed_items.append(_parse_int(item, "value"))
            try:
                packed = struct.pack(f"{prefix}{len(parsed_items)}{fmt_char}", *parsed_items)
            except struct.error as exc:
                raise _CommandError(f"value out of range for {type_name}: {exc}") from exc

        with self._lock:
            lo, hi = self._mem_slice(addr, len(packed))
            self.memory[lo:hi] = packed
        return {"addr": f"0x{addr:08x}", "len": len(packed)}

    def _cmd_call(self, req: dict[str, Any]) -> dict[str, Any]:
        if "addr" not in req:
            raise _CommandError("missing required argument: addr")
        addr = _parse_int(req["addr"], "addr")
        if addr <= 0:
            raise _CommandError("call address is not executable committed memory")
        raw_args = req.get("args")
        if raw_args is None:
            parsed_args: list[int] = []
        elif isinstance(raw_args, list):
            if len(raw_args) > 4:
                raise _CommandError("call supports at most 4 arguments")
            parsed_args = [_parse_int(a, "arg") for a in raw_args]
        else:
            parsed_args = [_parse_int(raw_args, "arg")]
        ret_type = req.get("ret", "u64")
        if ret_type not in ("u64", "u32", "f32", "none"):
            raise _CommandError(f"invalid ret type: {ret_type!r}")
        total = sum(parsed_args)
        if ret_type == "none":
            return {"ret": None}
        if ret_type == "f32":
            return {"ret": float(total)}
        if ret_type == "u32":
            return {"ret": total & 0xFFFFFFFF}
        return {"ret": total & 0xFFFFFFFFFFFFFFFF}

    def _cmd_quit(self, req: dict[str, Any]) -> dict[str, Any]:
        code = _parse_int(req.get("code", 0), "code")
        self.exit_code = code
        return {"code": code}

    # ------------------------------------------------------------ game commands

    def _cmd_game_state(self, _req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            ready = (
                self._flow_state_name == "playing"
                and self._hero_present
                and not self._movie_playing
                and self._level_queue_count == 0
                and self._level_queue_cmd == 0
            )
            playable = (
                ready
                and self._hero_health >= 1.0
                and not self._controls_locked
                and not self._hero_ctl_locked
                and not self._info_popup
            )
            out: dict[str, Any] = {
                "game": self.game,
                "level": self._level,
                "flow_state": self._flow_state,
                "flow_state_name": self._flow_state_name,
                "controls_locked": self._controls_locked,
                "hero_ctl_locked": self._hero_ctl_locked,
                "info_popup": self._info_popup,
                "movie_playing": self._movie_playing,
                "level_queue_count": self._level_queue_count,
                "level_queue_cmd": self._level_queue_cmd,
                "ready": ready,
                "playable": playable,
                "hero_present": self._hero_present,
                "hero_pos": list(self._hero_pos),
                "hero_health": self._hero_health,
                "hero_health_max": self._hero_health_max,
                "hero_magic": self._hero_magic,
                "hero_magic_max": self._hero_magic_max,
                "hero_rage": self._hero_rage,
                "red_orbs": self._red_orbs,
                "gorgon_eyes": self._gorgon_eyes,
                "phoenix_feathers": self._phoenix_feathers,
            }
            if self.game == "gow1":
                out["health_level"] = self._health_level
                out["magic_level"] = self._magic_level
                out["blades_level"] = self._blades_level
                out["magic_levels"] = dict(self._magic_levels)
                out["items_owned"] = f"0x{self._items_owned:08x}"
                out["muse_keys"] = self._muse_keys
            else:
                out["zone"] = self._zone
                out["level_command"] = self._level_queue_cmd
                out["hero_items"] = f"0x{self._items_owned:08x}"
                out["hero_levels"] = dict(self._hero_levels2)
            return out

    def _cmd_hero_warp(self, req: dict[str, Any]) -> dict[str, Any]:
        for axis in ("x", "y", "z"):
            if axis not in req:
                raise _CommandError(f"missing required argument: {axis}")
        pos = [
            _parse_float(req["x"], "x"),
            _parse_float(req["y"], "y"),
            _parse_float(req["z"], "z"),
        ]
        if not all(math.isfinite(c) for c in pos):
            raise _CommandError("hero_warp coordinates must be finite numbers")
        with self._lock:
            if not self._hero_present:
                raise _CommandError("no hero present")
            self._hero_pos = pos
            self._add_log_unlocked(f"hero warped to {pos}")
            return {"hero_pos": list(self._hero_pos), "queued": True}

    def _cmd_hero_set(self, req: dict[str, Any]) -> dict[str, Any]:
        updated = False
        orb_cap = 60000 if self.game == "gow1" else 999999
        with self._lock:
            if not self._hero_present:
                raise _CommandError("no hero present")
            if self.game == "gow2" and req.get("fill_all"):
                self._items_owned = 0xFFFFFFFF
                self._hero_health_max = 200.0
                self._hero_health = 200.0
                self._hero_magic_max = 200.0
                self._hero_magic = 200.0
                self._gorgon_eyes = max(1, self._gorgon_eyes)
                self._phoenix_feathers = max(1, self._phoenix_feathers)
                self._blades_level = 4
                self._hero_levels2.update({
                    "health": 4, "magic": 5, "bar3": 1, "blades": 4,
                    "poseidon": 2, "cronos": 2, "typhon": 2, "atlas": 2,
                    "medusa": 2, "spear": 2, "hammer": 2, "olympus": 2,
                })
                updated = True
            if self.game == "gow2" and "items_or" in req and req["items_or"] is not None:
                mask = _parse_int(req["items_or"], "items_or")
                self._items_owned |= mask & 0xFFFFFFFF
                updated = True
            if "health" in req and req["health"] is not None:
                hp = _parse_float(req["health"], "health")
                if not math.isfinite(hp):
                    raise _CommandError("health must be a finite number")
                self._hero_health = max(0.0, min(self._hero_health_max, hp))
                updated = True
            if "magic" in req and req["magic"] is not None:
                mp = _parse_float(req["magic"], "magic")
                if not math.isfinite(mp):
                    raise _CommandError("magic must be a finite number")
                self._hero_magic = max(0.0, min(self._hero_magic_max, mp))
                updated = True
            if "red_orbs" in req and req["red_orbs"] is not None:
                orbs = _parse_int(req["red_orbs"], "red_orbs")
                self._red_orbs = max(0, min(orb_cap, orbs))
                updated = True
            if "rage" in req and req["rage"] is not None:
                rage = _parse_float(req["rage"], "rage")
                if not math.isfinite(rage):
                    raise _CommandError("rage must be a finite number")
                self._hero_rage = max(0.0, min(100.0, rage))
                updated = True
            if not updated:
                raise _CommandError(
                    "hero_set requires at least one of health, magic, red_orbs, rage"
                )
            rep: dict[str, Any] = {
                "hero_health": self._hero_health,
                "hero_health_max": self._hero_health_max,
                "hero_magic": self._hero_magic,
                "hero_magic_max": self._hero_magic_max,
                "red_orbs": self._red_orbs,
                "hero_rage": self._hero_rage,
            }
            if self.game == "gow2":
                rep["hero_items"] = f"0x{self._items_owned:08x}"
            return rep

    def _cmd_give_item(self, req: dict[str, Any]) -> dict[str, Any]:
        if "item" not in req:
            raise _CommandError("give_item requires item")
        name_map = {
            "lightning": 3, "poseidon": 3, "medusa": 4, "thunderbolt": 5, "zeus": 5,
            "raise_dead": 6, "hades": 6, "berserk": 7, "artemis": 7, "trident": 9,
            "gorgon_eye": 10, "health_orb": 10, "phoenix_feather": 11, "magic_orb": 11,
            "muse_key": 14,
        }
        raw_item = req["item"]
        if isinstance(raw_item, str) and raw_item.lower() in name_map:
            stat = name_map[raw_item.lower()]
        else:
            stat = _parse_int(raw_item, "item")
            if stat not in (3, 4, 5, 6, 7, 9, 10, 11, 14):
                raise _CommandError(f"unknown item: {raw_item!r}")
        count = _parse_int(req.get("count", 1), "count")
        if count < 1 or count > 100:
            raise _CommandError("count must be in 1..100")
        quiet = bool(req.get("quiet", False))
        hp_table = (100.0, 125.0, 150.0, 175.0, 200.0)
        mp_table = (0.0, 100.0, 125.0, 150.0, 175.0, 200.0)
        with self._lock:
            if not self._hero_present:
                raise _CommandError("no hero present")
            self._items_owned |= 1 << (stat - 1)
            if stat in (3, 4, 5, 6) and self._magic_level == 0:
                self._magic_level = 1
                self._hero_magic_max = mp_table[1]
            elif stat == 10:
                self._gorgon_eyes = min(18, self._gorgon_eyes + count)
                self._health_level = min(4, self._gorgon_eyes // 6)
                self._hero_health_max = hp_table[self._health_level]
                self._hero_health = self._hero_health_max
                if not quiet:
                    self._info_popup = True
                    self._controls_locked = True
            elif stat == 11:
                self._phoenix_feathers = min(18, self._phoenix_feathers + count)
                base_mp = 1 if self._magic_level > 0 else 0
                self._magic_level = min(5, base_mp + self._phoenix_feathers // 6)
                self._hero_magic_max = mp_table[self._magic_level]
                self._hero_magic = self._hero_magic_max
                if not quiet:
                    self._info_popup = True
                    self._controls_locked = True
            elif stat == 14:
                self._muse_keys = min(2, self._muse_keys + count)
            return {
                "item": stat,
                "level": 0,
                "count": count,
                "items_owned": f"0x{self._items_owned:08x}",
            }

    def _cmd_hero_upgrade(self, req: dict[str, Any]) -> dict[str, Any]:
        with self._lock:
            if self._movie_playing:
                raise _CommandError("cannot run while a movie is playing")
            if self._flow_state not in (11, 12, 13):
                raise _CommandError(
                    f"cannot upgrade hero while loading or outside gameplay (flow_state {self._flow_state})"
                )
            if not self._hero_present:
                raise _CommandError("no hero present")

            if self.game == "gow1":
                specs = (
                    ("lightning", "poseidon", 0, 2),
                    ("medusa", None, 0, 2),
                    ("thunderbolt", "zeus", 0, 2),
                    ("raise_dead", "hades", 0, 2),
                    ("berserk", "artemis", 0, 2),
                    ("blades", None, 0, 5),
                )
            else:
                specs = (
                    ("blades", None, 0, 5),
                    ("atlas", "earth", 0, 2),
                    ("cronos", "electric", 0, 2),
                    ("poseidon", "lightning", 2, 2),
                    ("typhon", "wind", 0, 2),
                    ("spear", "bone", 0, 2),
                    ("hammer", None, 0, 2),
                    ("medusa", "euryale", 0, 2),
                    ("olympus", None, 0, 2),
                )

            parsed: dict[str, int] = {}
            clamped = False
            for key, alias, lo, hi in specs:
                has_k = key in req and req[key] is not None
                has_a = alias is not None and alias in req and req[alias] is not None
                if has_k and has_a:
                    raise _CommandError(f"specify only one of {key} or {alias}")
                if not has_k and not has_a:
                    continue
                used = key if has_k else str(alias)
                raw_v = _parse_int(req[used], used)
                val = max(lo, min(hi, raw_v))
                if val != raw_v:
                    clamped = True
                parsed[key] = val

            if not parsed:
                raise _CommandError("hero_upgrade requires at least one upgrade level")

            if self.game == "gow1":
                for k, v in parsed.items():
                    if k == "blades":
                        self._blades_level = v
                    else:
                        self._magic_levels[k] = v
                return {
                    "blades_level": self._blades_level,
                    "magic_levels": dict(self._magic_levels),
                    "clamped": clamped,
                }
            for k, v in parsed.items():
                self._hero_levels2[k] = v
                if k == "blades":
                    self._blades_level = v
            return {
                "blades_level": self._hero_levels2["blades"],
                "hero_levels": dict(self._hero_levels2),
                "clamped": clamped,
            }

    def _cmd_level_load(self, req: dict[str, Any]) -> dict[str, Any]:
        name = req.get("name")
        if not isinstance(name, str) or not name.strip():
            raise _CommandError("level_load requires name")
        with self._lock:
            if self._movie_playing:
                raise _CommandError("cannot run while a movie is playing")
            if self._flow_state not in (3, 11):
                raise _CommandError(f"cannot load level in flow_state {self._flow_state}")
            mode = "menu_bonus" if self._flow_state == 3 else "playing_fresh"
            self._level = name.strip()
            self._flow_state = 11
            self._flow_state_name = "playing"
            self._controls_locked = False
            self._hero_ctl_locked = False
            self._info_popup = False
            self._hero_present = True
            if self.game == "gow1":
                self._hero_health = 100.0
                self._hero_health_max = 100.0
                self._hero_magic = 0.0
                self._hero_magic_max = 0.0
                self._red_orbs = 0
                self._hero_rage = 100.0
                self._gorgon_eyes = 0
                self._phoenix_feathers = 0
                self._health_level = 0
                self._magic_level = 0
                self._blades_level = 0
                self._items_owned = 0
                self._magic_levels = {k: 0 for k in self._magic_levels}
                if self._level.lower() == "athn01b":
                    self._global_vars.setdefault("HydraDead", False)
            else:
                self._zone = self._level
                self._hero_health = 200.0
                self._hero_health_max = 200.0
                self._hero_magic = 200.0
                self._hero_magic_max = 200.0
                self._red_orbs = 0
                self._hero_rage = 100.0
                self._items_owned = 1
                self._blades_level = 5
                self._hero_levels2 = {
                    "health": 4, "magic": 5, "bar3": 0, "blades": 5,
                    "poseidon": 2, "cronos": 0, "typhon": 0, "atlas": 0,
                    "medusa": 0, "spear": 0, "hammer": 0, "olympus": 0,
                }
            return {"level": self._level, "mode": mode}

    def _cmd_script_var_set(self, req: dict[str, Any]) -> dict[str, Any]:
        if "value" not in req:
            raise _CommandError("script_var_set requires value")
        name = req.get("name")
        with self._lock:
            if isinstance(name, str) and name:
                if name not in self._global_vars:
                    raise _CommandError(f"unknown global variable: {name}")
                self._global_vars[name] = req["value"]
                return {"scope": "global", "name": name, "value": req["value"]}
            return {"scope": "table", "value": req["value"]}

    def _cmd_snapshot_save(self, req: dict[str, Any]) -> dict[str, Any]:
        raw_path = req.get("path")
        if not isinstance(raw_path, str) or not raw_path:
            raise _CommandError("snapshot_save requires path")
        host_path = harness_paths.to_host_path(raw_path)
        with self._lock:
            if self._movie_playing:
                raise _CommandError("cannot run while a movie is playing")
            if self._flow_state != 11:
                raise _CommandError(f"snapshot_save requires playing state (flow_state 11), currently {self._flow_state}")
            if not self._hero_present:
                raise _CommandError("no hero present")
            size = 0x14000 if self.game == "gow1" else 0xA000
            magic = 0xCAFEBAD1 if self.game == "gow1" else 0xCAFEBAD4
            buf = bytearray(size)
            struct.pack_into(">Ii", buf, 0, magic, 0)
            lvl_bytes = self._level.encode("ascii")[:9]
            buf[8 : 8 + len(lvl_bytes)] = lvl_bytes
            buf[18 if self.game == "gow1" else 0x1C] = 1
            snap_payload = {
                "game": self.game,
                "level": self._level,
                "zone": self._zone,
                "controls_locked": self._controls_locked,
                "hero_ctl_locked": self._hero_ctl_locked,
                "hero_pos": list(self._hero_pos),
                "hero_health": self._hero_health,
                "hero_health_max": self._hero_health_max,
                "hero_magic": self._hero_magic,
                "hero_magic_max": self._hero_magic_max,
                "hero_rage": self._hero_rage,
                "red_orbs": self._red_orbs,
                "gorgon_eyes": self._gorgon_eyes,
                "phoenix_feathers": self._phoenix_feathers,
                "health_level": self._health_level,
                "magic_level": self._magic_level,
                "blades_level": self._blades_level,
                "items_owned": self._items_owned,
                "magic_levels": dict(self._magic_levels),
                "hero_levels2": dict(self._hero_levels2),
                "global_vars": dict(self._global_vars),
            }
            encoded = json.dumps(snap_payload).encode("utf-8")
            struct.pack_into(">I", buf, 0x100, len(encoded))
            buf[0x104 : 0x104 + len(encoded)] = encoded
            os.makedirs(os.path.dirname(os.path.abspath(host_path)), exist_ok=True)
            with open(host_path, "wb") as fh:
                fh.write(buf)
            rep: dict[str, Any] = {
                "path": raw_path,
                "bytes": 0x104 + len(encoded),
                "file_bytes": size,
                "level": self._level,
                "slots": [self._level, ""],
            }
            if self.game == "gow2":
                rep["zone"] = self._zone
                rep["hero_index"] = 0
            else:
                rep["hero_costume"] = 0
            return rep

    def _cmd_snapshot_load(self, req: dict[str, Any]) -> dict[str, Any]:
        raw_path = req.get("path")
        if not isinstance(raw_path, str) or not raw_path:
            raise _CommandError("snapshot_load requires path")
        host_path = harness_paths.to_host_path(raw_path)
        if not os.path.isfile(host_path):
            raise _CommandError(f"snapshot_load could not open file: {raw_path}")
        with open(host_path, "rb") as fh:
            raw = fh.read()
        expected_size = 0x14000 if self.game == "gow1" else 0xA000
        expected_magic = 0xCAFEBAD1 if self.game == "gow1" else 0xCAFEBAD4
        if len(raw) != expected_size or struct.unpack_from(">I", raw, 0)[0] != expected_magic:
            raise _CommandError("invalid snapshot file")
        plen = struct.unpack_from(">I", raw, 0x100)[0]
        payload = json.loads(raw[0x104 : 0x104 + plen].decode("utf-8")) if plen > 0 else {}
        with self._lock:
            if self._movie_playing:
                raise _CommandError("cannot run while a movie is playing")
            if self._flow_state not in (3, 11, 12, 14):
                raise _CommandError(f"cannot load snapshot in flow_state {self._flow_state}")
            mode = "menu_load" if self._flow_state == 3 else "playing_load"
            from_flow = self._flow_state
            self._flow_state = 11
            self._flow_state_name = "playing"
            self._hero_present = True
            self._info_popup = False
            if payload:
                self._level = payload["level"]
                self._zone = payload.get("zone", "")
                self._controls_locked = bool(payload.get("controls_locked", False))
                self._hero_ctl_locked = bool(payload.get("hero_ctl_locked", False))
                self._hero_pos = list(payload["hero_pos"])
                self._hero_health = float(payload["hero_health"])
                self._hero_health_max = float(payload["hero_health_max"])
                self._hero_magic = float(payload["hero_magic"])
                self._hero_magic_max = float(payload["hero_magic_max"])
                self._hero_rage = float(payload["hero_rage"])
                self._red_orbs = int(payload["red_orbs"])
                self._gorgon_eyes = int(payload.get("gorgon_eyes", 0))
                self._phoenix_feathers = int(payload.get("phoenix_feathers", 0))
                self._health_level = int(payload.get("health_level", 0))
                self._magic_level = int(payload.get("magic_level", 0))
                self._blades_level = int(payload.get("blades_level", 0))
                self._items_owned = int(payload.get("items_owned", 0))
                if "magic_levels" in payload:
                    self._magic_levels = dict(payload["magic_levels"])
                if "hero_levels2" in payload:
                    self._hero_levels2 = dict(payload["hero_levels2"])
                if "global_vars" in payload:
                    self._global_vars = dict(payload["global_vars"])
            return {
                "loading": True,
                "mode": mode,
                "from_flow_state": from_flow,
                "level": self._level,
                "slots": [self._level, ""],
            }


def main(argv: list[str] | None = None) -> int:
    """Run ``MockGame`` in the foreground until Ctrl-C or a ``quit`` command."""
    parser = argparse.ArgumentParser(
        prog="python -m gowc_harness.mock_game",
        description="Run the mock God of War Collection PC agent harness server.",
    )
    parser.add_argument(
        "--host", default="127.0.0.1", help="bind address (default: 127.0.0.1)"
    )
    parser.add_argument(
        "--port",
        type=int,
        default=DEFAULT_PORT,
        help=f"TCP port to listen on (0 for ephemeral, default: {DEFAULT_PORT})",
    )
    parser.add_argument(
        "--game",
        default="gow1",
        choices=("gow1", "gow2", "gamesel"),
        help="game identity reported by info/game_state (default: gow1)",
    )
    parser.add_argument(
        "--paused",
        action="store_true",
        help="start with the game thread parked at tick 1",
    )
    parser.add_argument(
        "--headless",
        action="store_true",
        help="simulate the null video backend (screenshots fail)",
    )
    args = parser.parse_args(argv)

    server = MockGame(
        port=args.port,
        game=args.game,
        host=args.host,
        headless=args.headless,
        paused=args.paused,
    ).start()
    print(
        json.dumps(
            {
                "port": server.port,
                "pid": os.getpid(),
                "game": server.game,
                "protocol": PROTOCOL,
            }
        ),
        flush=True,
    )
    try:
        while server.is_running():
            time.sleep(0.1)
    except KeyboardInterrupt:
        pass
    finally:
        server.stop()
    return server.exit_code or 0


if __name__ == "__main__":
    raise SystemExit(main())
