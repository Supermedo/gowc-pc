"""Command-line interface for the God of War Collection PC agent harness.

Every subcommand prints a single JSON document to stdout (except ``logs -f``
which streams text lines) and returns exit code 0 on success, 1 on runtime or
protocol failure, and 2 on usage or missing-module errors.
"""
from __future__ import annotations

import argparse
import contextlib
from datetime import datetime, timezone
import importlib
import json
import os
from pathlib import Path
import sys
import time
from typing import Any, Callable, Iterator

from . import DEFAULT_PORT
from . import input_inject as _input_inject
from . import benchmark as _benchmark
from . import crash as _crash
from . import doctor as _doctor
from . import paths as harness_paths
from . import symbols as _symbols_helpers
from .client import HarnessClient, HarnessError, resolve_port

_PEEK_POKE_TYPES = (
    "u8",
    "s8",
    "u16",
    "s16",
    "u32",
    "s32",
    "u64",
    "f32",
    "f64",
    "ptr",
    "cstr",
)
_CALL_RET_TYPES = ("u64", "u32", "f32", "none")
_HOLD_TICKS = 9_999_999

_EPILOG = """\
examples:
  gowc-harness status --pretty
  gowc-harness pause && gowc-harness step 5
  gowc-harness shot -o /tmp/frame.png
  gowc-harness press cross --ticks 6 --wait
  gowc-harness tap "cross wait:30 square,triangle:10 ls_up:120" --wait
  gowc-harness settings Upscaler FSR
  gowc-harness peek 0x20000000 u32 --count 4
  gowc-harness raw hero_warp x=10.5 y=0 z=-5
"""

_TAP_HELP = """\
Compile and send a friendly input sequence as a pad script.

Sequence syntax (space-separated items, passed as one quoted string or multiple args):
  INPUTS          press INPUTS for --default-ticks (default 6) ticks
  INPUTS:TICKS    press INPUTS for TICKS ticks (e.g. square,triangle:10, ls_up:120)
  wait:TICKS      wait TICKS ticks before the next item (e.g. wait:30)

Example:
  gowc-harness tap "cross wait:30 square,triangle:10 ls_up:120"
  -> sends pad script "0+6:cross;36+10:square,triangle;46+120:ls_up"
"""


class _UsageError(Exception):
    """CLI argument or usage error (exit code 2)."""


class _MissingModuleError(Exception):
    """Optional sibling harness module is not present (exit code 2)."""


class _SilentFail(Exception):
    """Error with an explicit JSON payload and exit code."""

    def __init__(self, payload: dict[str, Any], message: str, code: int = 1) -> None:
        super().__init__(message)
        self.payload = payload
        self.code = code


class _HarnessArgumentParser(argparse.ArgumentParser):
    """ArgumentParser that raises ``_UsageError`` instead of exiting directly."""

    def error(self, message: str) -> None:  # type: ignore[override]
        raise _UsageError(message)


# ---------------------------------------------------------------- helpers


def _repo_root() -> Path:
    return Path(__file__).resolve().parents[3]


def _harness_dir() -> Path:
    return Path(__file__).resolve().parents[1]


def _format_json(obj: Any, pretty: bool) -> str:
    if pretty:
        return json.dumps(obj, indent=2, ensure_ascii=False)
    return json.dumps(obj, separators=(",", ":"), ensure_ascii=False)


def _lazy_import(module_name: str) -> Any:
    full = f"gowc_harness.{module_name}"
    try:
        return importlib.import_module(full)
    except ImportError as exc:
        missing = getattr(exc, "name", None)
        if missing in (None, module_name, full):
            raise _MissingModuleError(
                f"harness module '{full}' is not available"
            ) from exc
        raise


def _try_import(module_name: str) -> Any | None:
    try:
        return _lazy_import(module_name)
    except _MissingModuleError:
        return None


def _make_client(args: argparse.Namespace) -> HarnessClient:
    return HarnessClient(host=args.host, port=args.port, timeout=args.timeout)


def _parse_int_arg(text: str, label: str) -> int:
    try:
        return int(text, 0)
    except ValueError as exc:
        raise _UsageError(f"invalid integer for {label}: {text!r}") from exc


def parse_raw_value(text: str) -> Any:
    """Parse ``text`` as JSON when valid (numbers, bools, arrays, objects), else str."""
    try:
        return json.loads(text)
    except json.JSONDecodeError:
        return text


def compile_tap_sequence(
    tokens: list[str], default_ticks: int = 6
) -> tuple[str, int]:
    """Compile a ``tap`` sequence into ``(pad_script, total_ticks)``."""
    if default_ticks < 1:
        raise _UsageError("default-ticks must be >= 1")
    items: list[str] = []
    for tok in tokens:
        items.extend(tok.split())
    if not items:
        raise _UsageError("tap sequence must not be empty")

    steps: list[str] = []
    offset = 0
    for item in items:
        low = item.lower()
        if low == "wait":
            raise _UsageError("wait item requires :TICKS (e.g. wait:30)")
        if low.startswith("wait:"):
            dur_str = item.split(":", 1)[1]
            dur = _parse_int_arg(dur_str, "wait ticks")
            if dur < 0:
                raise _UsageError(f"wait ticks must be >= 0, got {dur}")
            offset += dur
            continue

        if ":" in item:
            inputs, dur_str = item.rsplit(":", 1)
            dur = _parse_int_arg(dur_str, f"ticks for {inputs!r}")
        else:
            inputs = item
            dur = default_ticks

        inputs = inputs.strip()
        if not inputs:
            raise _UsageError(f"empty input specification in {item!r}")
        if dur < 1:
            raise _UsageError(f"ticks must be >= 1 in {item!r}")

        steps.append(f"{offset}+{dur}:{inputs}")
        offset += dur

    if not steps:
        raise _UsageError("tap sequence contains no button or stick inputs")

    return ";".join(steps), offset


def _resolve_exe_path(
    client: HarnessClient | None, exe_override: str | None
) -> str:
    if exe_override:
        return os.path.abspath(exe_override)
    if client is None:
        raise _UsageError("specify --exe PATH or connect to a running game")
    info = client.request("info")
    raw_exe = info.get("exe")
    if not isinstance(raw_exe, str) or not raw_exe:
        raise HarnessError("game info reply did not include an exe path", reply=info)
    return harness_paths.to_host_path(raw_exe)


@contextlib.contextmanager
def _redirect_stdout_to_stderr() -> Iterator[None]:
    """Redirect both Python ``sys.stdout`` and OS fd 1 to stderr.

    Keeps stdout strictly JSON-only even when a child process (e.g. cmake/ninja
    inside ``runner.build``) inherits fd 1.
    """
    saved_fd: int | None = None
    try:
        try:
            sys.stdout.flush()
        except Exception:
            pass
        try:
            sys.stderr.flush()
        except Exception:
            pass
        try:
            err_fd = sys.stderr.fileno()
        except Exception:
            err_fd = 2
        try:
            saved_fd = os.dup(1)
            os.dup2(err_fd, 1)
        except OSError:
            if saved_fd is not None:
                try:
                    os.close(saved_fd)
                except OSError:
                    pass
                saved_fd = None
        with contextlib.redirect_stdout(sys.stderr):
            yield
    finally:
        try:
            sys.stdout.flush()
        except Exception:
            pass
        try:
            sys.stderr.flush()
        except Exception:
            pass
        if saved_fd is not None:
            try:
                os.dup2(saved_fd, 1)
            except OSError:
                pass
            try:
                os.close(saved_fd)
            except OSError:
                pass


def _make_addr_resolver(
    client: HarnessClient, exe_override: str | None = None
) -> Callable[[str], str]:
    """Build a per-invocation address resolver that loads the symbol table at most once."""
    cached_table: list[Any] = []

    def _get_table() -> Any:
        if not cached_table:
            symbols_mod = _lazy_import("symbols")
            exe_path = _resolve_exe_path(client, exe_override)
            cached_table.append(symbols_mod.load(exe_path))
        return cached_table[0]

    def _resolve(addr_text: str) -> str:
        try:
            resolved = _symbols_helpers.resolve_address(addr_text, _get_table)
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        except LookupError as exc:
            raise HarnessError(str(exc)) from exc
        return f"0x{resolved:08x}"

    return _resolve


def _resolve_addr(
    addr_text: str, client: HarnessClient, exe_override: str | None = None
) -> str:
    """Resolve a decimal/hex address or ``symbol[+/-offset]`` to ``0x%08x``."""
    return _make_addr_resolver(client, exe_override)(addr_text)


# ---------------------------------------------------------------- handlers


def _cmd_raw(args: argparse.Namespace) -> dict[str, Any]:
    params: dict[str, Any] = {}
    if args.json_payload is not None:
        try:
            loaded = json.loads(args.json_payload)
        except json.JSONDecodeError as exc:
            raise _UsageError(f"invalid --json payload: {exc}") from exc
        if not isinstance(loaded, dict):
            raise _UsageError("--json payload must be a JSON object")
        params.update(loaded)

    for item in args.kv:
        if "=" not in item:
            raise _UsageError(f"expected key=value argument, got: {item!r}")
        key, val_text = item.split("=", 1)
        if not key:
            raise _UsageError(f"empty key in argument: {item!r}")
        params[key] = parse_raw_value(val_text)

    for reserved in ("cmd", "id"):
        if reserved in params:
            raise _UsageError(f"{reserved!r} cannot be passed as a raw argument")

    with _make_client(args) as client:
        return client.request(args.cmd_name, **params)


def _cmd_simple(cmd_name: str) -> Callable[[argparse.Namespace], dict[str, Any]]:
    def _handler(args: argparse.Namespace) -> dict[str, Any]:
        with _make_client(args) as client:
            return client.request(cmd_name)

    return _handler


def _cmd_pause(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("pause", timeout_ms=args.timeout_ms)


def _cmd_step(args: argparse.Namespace) -> dict[str, Any]:
    if args.ticks < 0:
        raise _UsageError("ticks must be >= 0")
    with _make_client(args) as client:
        return client.request("step", ticks=args.ticks, timeout_ms=args.timeout_ms)


def _cmd_wait(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request(
            "wait",
            ticks=args.ticks,
            frames=args.frames,
            until_tick=args.until_tick,
            until_frame=args.until_frame,
            timeout_ms=args.timeout_ms,
        )


def _cmd_shot(args: argparse.Namespace) -> dict[str, Any]:
    if args.png and args.bmp:
        raise _UsageError("--png and --bmp are mutually exclusive")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S_%fZ")
    default_dir = _repo_root() / "build" / "harness" / "shots"

    if args.bmp:
        want_png = False
    elif args.png:
        want_png = True
    elif args.out and args.out.lower().endswith(".bmp"):
        want_png = False
    else:
        want_png = True

    png_mod = _try_import("png") if want_png else None
    fallback_note: str | None = None
    if want_png and png_mod is None:
        want_png = False
        fallback_note = "png module unavailable; kept BMP"

    if args.out:
        requested = os.path.abspath(args.out)
    else:
        ext = ".png" if want_png else ".bmp"
        requested = str((default_dir / f"shot_{stamp}{ext}").resolve())

    if want_png:
        png_host_path = requested
        bmp_host_path = f"{requested}.tmp.bmp"
    else:
        png_host_path = None
        if fallback_note is not None and requested.lower().endswith(".png"):
            bmp_host_path = requested[:-4] + ".bmp"
        elif fallback_note is not None and not requested.lower().endswith(".bmp"):
            bmp_host_path = requested + ".bmp"
        else:
            bmp_host_path = requested

    parent = os.path.dirname(bmp_host_path)
    if parent:
        os.makedirs(parent, exist_ok=True)

    actual_bmp_path = bmp_host_path
    final_path = bmp_host_path
    try:
        with _make_client(args) as client:
            reply = client.request(
                "screenshot",
                path=harness_paths.to_game_path(bmp_host_path),
                timeout_ms=args.timeout_ms,
            )

        if not os.path.exists(bmp_host_path):
            reported = reply.get("path")
            if isinstance(reported, str) and reported:
                candidate = harness_paths.to_host_path(reported)
                if os.path.exists(candidate):
                    actual_bmp_path = candidate

        if want_png and png_mod is not None and png_host_path is not None:
            converted = png_mod.bmp_to_png(actual_bmp_path, png_host_path)
            final_path = os.path.abspath(converted)
        else:
            final_path = os.path.abspath(actual_bmp_path)
    finally:
        if want_png:
            for p in {bmp_host_path, actual_bmp_path}:
                try:
                    os.remove(p)
                except OSError:
                    pass

    out: dict[str, Any] = {
        "ok": True,
        "path": os.path.abspath(final_path),
        "width": reply.get("width"),
        "height": reply.get("height"),
        "frame": reply.get("frame"),
    }
    if fallback_note is not None:
        out["note"] = fallback_note
    return out


def _cmd_press(args: argparse.Namespace) -> dict[str, Any]:
    if args.ticks < 1:
        raise _UsageError("--ticks must be >= 1")
    script = f"0+{args.ticks}:{args.buttons}"
    with _make_client(args) as client:
        reply = client.request("pad", script=script, append=True)
        if args.wait:
            reply = client.advance(args.ticks + 2)
    out = dict(reply)
    out["script"] = script
    return out


def _cmd_hold(args: argparse.Namespace) -> dict[str, Any]:
    script = f"0+{_HOLD_TICKS}:{args.buttons}"
    with _make_client(args) as client:
        reply = client.request("pad", script=script, append=True)
    out = dict(reply)
    out["script"] = script
    return out


def _cmd_release(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("pad_clear")


def _cmd_pad(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("pad", script=args.script, append=args.append)


def _cmd_tap(args: argparse.Namespace) -> dict[str, Any]:
    script, total_ticks = compile_tap_sequence(
        args.sequence, default_ticks=args.default_ticks
    )
    with _make_client(args) as client:
        reply = client.request("pad", script=script, append=args.append)
        if args.wait:
            reply = client.advance(total_ticks + 2)
    out = dict(reply)
    out["script"] = script
    out["total_ticks"] = total_ticks
    return out


def _cmd_input_mode(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("input_mode", script_only=bool(args.script_only))


def _split_csv_items(items: list[str]) -> list[str]:
    out: list[str] = []
    for item in items:
        if item == ",":
            out.append(",")
            continue
        for part in item.split(","):
            s = part.strip()
            if s:
                out.append(s)
    return out


def _cmd_key(args: argparse.Namespace) -> dict[str, Any]:
    mode: str = args.mode
    if args.ticks is not None and args.frames is not None:
        raise _UsageError("specify either --ticks or --frames, not both")
    if args.default_ticks is not None and args.default_frames is not None:
        raise _UsageError("specify either --default-ticks or --default-frames, not both")

    if mode == "script":
        if len(args.items) != 1:
            raise _UsageError("key script expects exactly one SCRIPT argument")
        script = args.items[0]
        try:
            _input_inject.parse_raw_script(script, "key")
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        with _make_client(args) as client:
            return client.request("key", script=script, append=args.append)

    if mode == "tap":
        use_frames = args.default_frames is not None
        default_dur = args.default_frames if use_frames else (args.default_ticks if args.default_ticks is not None else 6)
        try:
            script, total = _input_inject.compile_raw_sequence(
                args.items, "key", default_duration=default_dur, use_frames=use_frames
            )
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        with _make_client(args) as client:
            reply = client.request("key", script=script, append=args.append)
            if args.wait:
                if use_frames:
                    reply = client.wait(frames=total + 2)
                else:
                    reply = client.advance(total + 2)
        out = dict(reply)
        out["script"] = script
        out["total_frames" if use_frames else "total_ticks"] = total
        return out

    if mode in ("clear", "state"):
        if args.items:
            raise _UsageError(f"key {mode} takes no key arguments")
        with _make_client(args) as client:
            return client.request("key", action=mode)

    keys = _split_csv_items(args.items)
    for k in keys:
        try:
            _input_inject.parse_key_token(k)
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc

    if mode == "release":
        req: dict[str, Any] = {"action": "release"}
        if keys:
            req["keys"] = keys
        with _make_client(args) as client:
            return client.request("key", **req)

    if mode == "hold":
        if not keys:
            raise _UsageError("key hold requires at least one key")
        with _make_client(args) as client:
            return client.request("key", action="hold", keys=keys)

    # mode == "press"
    if not keys:
        raise _UsageError("key press requires at least one key")
    if args.delay < 0:
        raise _UsageError("--delay must be >= 0")
    use_frames = args.frames is not None
    dur = args.frames if use_frames else (args.ticks if args.ticks is not None else 6)
    if dur < 1:
        raise _UsageError(f"{'--frames' if use_frames else '--ticks'} must be >= 1")
    req = {"action": "press", "keys": keys, "append": True}
    if use_frames:
        req["frames"] = dur
    else:
        req["ticks"] = dur
    if args.delay:
        req["delay"] = args.delay
    with _make_client(args) as client:
        reply = client.request("key", **req)
        if args.wait:
            if use_frames:
                reply = client.wait(frames=args.delay + dur + 2)
            else:
                reply = client.advance(args.delay + dur + 2)
    return dict(reply)


def _cmd_xpad(args: argparse.Namespace) -> dict[str, Any]:
    mode: str = args.mode
    if args.ticks is not None and args.frames is not None:
        raise _UsageError("specify either --ticks or --frames, not both")
    if args.default_ticks is not None and args.default_frames is not None:
        raise _UsageError("specify either --default-ticks or --default-frames, not both")

    if mode == "script":
        if len(args.items) != 1:
            raise _UsageError("xpad script expects exactly one SCRIPT argument")
        script = args.items[0]
        try:
            _input_inject.parse_raw_script(script, "xpad")
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        with _make_client(args) as client:
            return client.request("xpad", script=script, append=args.append)

    if mode == "tap":
        use_frames = args.default_frames is not None
        default_dur = args.default_frames if use_frames else (args.default_ticks if args.default_ticks is not None else 6)
        try:
            script, total = _input_inject.compile_raw_sequence(
                args.items, "xpad", default_duration=default_dur, use_frames=use_frames
            )
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        with _make_client(args) as client:
            reply = client.request("xpad", script=script, append=args.append)
            if args.wait:
                if use_frames:
                    reply = client.wait(frames=total + 2)
                else:
                    reply = client.advance(total + 2)
        out = dict(reply)
        out["script"] = script
        out["total_frames" if use_frames else "total_ticks"] = total
        return out

    if mode in ("clear", "state"):
        if args.items:
            raise _UsageError(f"xpad {mode} takes no input arguments")
        with _make_client(args) as client:
            return client.request("xpad", action=mode)

    tokens = _split_csv_items(args.items)
    if mode == "release":
        for t in tokens:
            try:
                _input_inject.parse_xpad_token(t, for_release=True)
            except ValueError as exc:
                raise _UsageError(str(exc)) from exc
        req: dict[str, Any] = {"action": "release"}
        if tokens:
            req["buttons"] = tokens
        with _make_client(args) as client:
            return client.request("xpad", **req)

    for t in tokens:
        try:
            _input_inject.parse_xpad_token(t)
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc

    analog: dict[str, int] = {}
    for name in ("lt", "rt"):
        val = getattr(args, name)
        if val is not None:
            if not (0 <= val <= 255):
                raise _UsageError(f"--{name} must be in 0..255")
            analog[name] = val
    for name in ("lx", "ly", "rx", "ry"):
        val = getattr(args, name)
        if val is not None:
            if not (-32768 <= val <= 32767):
                raise _UsageError(f"--{name} must be in -32768..32767")
            analog[name] = val

    req = {"action": mode, **analog}
    if tokens:
        req["buttons"] = tokens

    if mode in ("hold", "set"):
        if mode == "hold" and not tokens and not analog:
            raise _UsageError("xpad hold requires at least one button, trigger, or axis")
        with _make_client(args) as client:
            return client.request("xpad", **req)

    # mode == "press"
    if not tokens and not analog:
        raise _UsageError("xpad press requires at least one button, trigger, or axis")
    if args.delay < 0:
        raise _UsageError("--delay must be >= 0")
    use_frames = args.frames is not None
    dur = args.frames if use_frames else (args.ticks if args.ticks is not None else 6)
    if dur < 1:
        raise _UsageError(f"{'--frames' if use_frames else '--ticks'} must be >= 1")
    req["append"] = True
    if use_frames:
        req["frames"] = dur
    else:
        req["ticks"] = dur
    if args.delay:
        req["delay"] = args.delay
    with _make_client(args) as client:
        reply = client.request("xpad", **req)
        if args.wait:
            if use_frames:
                reply = client.wait(frames=args.delay + dur + 2)
            else:
                reply = client.advance(args.delay + dur + 2)
    return dict(reply)


def _cmd_settings(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        if args.name is None:
            return client.request("settings_get")
        if args.value is None:
            return client.request("settings_get", name=args.name)
        val: int | str
        try:
            val = int(args.value, 0)
        except ValueError:
            val = args.value
        return client.request("settings_set", name=args.name, value=val)


def _cmd_var(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        if args.name is None:
            return client.request("var_list")
        if args.value is None:
            return client.request("var_get", name=args.name)
        int_val = _parse_int_arg(args.value, "value")
        return client.request("var_set", name=args.name, value=int_val)


def _cmd_mem_read(args: argparse.Namespace) -> dict[str, Any]:
    length = _parse_int_arg(args.length, "LEN")
    if length < 0:
        raise _UsageError("LEN must be >= 0")
    with _make_client(args) as client:
        resolve = _make_addr_resolver(client, args.exe)
        addr = resolve(args.addr)
        reply = client.request("mem_read", addr=addr, len=length)

    if args.out:
        raw = bytes.fromhex(reply["hex"])
        out_path = os.path.abspath(args.out)
        parent = os.path.dirname(out_path)
        if parent:
            os.makedirs(parent, exist_ok=True)
        try:
            with open(out_path, "wb") as fh:
                fh.write(raw)
        except OSError as exc:
            raise HarnessError(f"failed to write {out_path}: {exc}") from exc
        return {
            "ok": True,
            "addr": reply.get("addr", addr),
            "len": len(raw),
            "out": out_path,
        }
    return reply


def _cmd_mem_write(args: argparse.Namespace) -> dict[str, Any]:
    spec: str = args.data
    if spec.startswith("@"):
        file_path = spec[1:]
        try:
            with open(file_path, "rb") as fh:
                hex_str = fh.read().hex()
        except OSError as exc:
            raise HarnessError(f"failed to read {file_path}: {exc}") from exc
    else:
        cleaned = "".join(spec.split())
        try:
            bytes.fromhex(cleaned)
        except ValueError as exc:
            raise _UsageError(f"invalid hex data: {exc}") from exc
        hex_str = cleaned

    with _make_client(args) as client:
        resolve = _make_addr_resolver(client, args.exe)
        addr = resolve(args.addr)
        return client.request("mem_write", addr=addr, hex=hex_str)


def _cmd_peek(args: argparse.Namespace) -> dict[str, Any]:
    if args.count < 1:
        raise _UsageError("--count must be >= 1")
    endian = "little" if args.little else "big"
    with _make_client(args) as client:
        resolve = _make_addr_resolver(client, args.exe)
        addr = resolve(args.addr)
        return client.request(
            "peek", addr=addr, type=args.type, count=args.count, endian=endian
        )


def _cmd_poke(args: argparse.Namespace) -> dict[str, Any]:
    endian = "little" if args.little else "big"
    type_name: str = args.type

    with _make_client(args) as client:
        resolve = _make_addr_resolver(client, args.exe)
        addr = resolve(args.addr)
        values: Any
        if type_name == "cstr":
            if len(args.values) != 1:
                raise _UsageError("cstr poke takes exactly one string value")
            values = args.values[0]
        elif type_name == "ptr":
            values = [resolve(v) for v in args.values]
        elif type_name in ("f32", "f64"):
            parsed_floats: list[float] = []
            for v in args.values:
                try:
                    parsed_floats.append(float(v))
                except ValueError as exc:
                    raise _UsageError(f"invalid float value: {v!r}") from exc
            values = parsed_floats
        else:
            values = [_parse_int_arg(v, "value") for v in args.values]

        return client.request(
            "poke", addr=addr, type=type_name, values=values, endian=endian
        )


def _cmd_call(args: argparse.Namespace) -> dict[str, Any]:
    if len(args.call_args) > 4:
        raise _UsageError("call accepts at most 4 arguments")
    with _make_client(args) as client:
        resolve = _make_addr_resolver(client, args.exe)
        addr = resolve(args.addr)
        parsed_args: list[int | str] = []
        for item in args.call_args:
            try:
                if item.strip().isascii():
                    parsed_args.append(int(item, 0))
                    continue
            except ValueError:
                pass
            parsed_args.append(resolve(item))
        return client.request("call", addr=addr, args=parsed_args, ret=args.ret)


def _cmd_logs(args: argparse.Namespace) -> dict[str, Any] | None:
    if not args.follow:
        with _make_client(args) as client:
            return client.request("log_tail", since=args.since, max=args.max)

    since = args.since
    with _make_client(args) as client:
        try:
            while True:
                reply = client.request("log_tail", since=since, max=args.max)
                for entry in reply.get("lines", []):
                    print(entry.get("text", ""), flush=True)
                next_seq = reply.get("next")
                if isinstance(next_seq, int):
                    since = next_seq
                time.sleep(0.2)
        except KeyboardInterrupt:
            return None


def _cmd_warp(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("hero_warp", x=args.x, y=args.y, z=args.z)


def _cmd_goto(args: argparse.Namespace) -> dict[str, Any]:
    from . import goto as _goto

    if args.level and args.snapshot:
        raise _UsageError("specify either LEVEL or --snapshot NAME, not both")
    with _make_client(args) as client:
        return _goto.goto(
            client,
            args.level,
            snapshot=args.snapshot,
            pos=args.pos,
            from_level=args.from_level,
            settle_frames=args.settle,
            shot=args.shot,
            timeout=args.wait_timeout,
            until=args.until,
        )


def _cmd_snapshot(args: argparse.Namespace) -> dict[str, Any]:
    from . import snapshot as _snapshot

    action = args.snapshot_action
    if action == "list":
        return _snapshot.list_snapshots(game=args.game)
    if action == "delete":
        if not args.name:
            raise _UsageError("snapshot delete requires NAME")
        return _snapshot.delete_snapshot(args.name, game=args.game)
    if action == "save":
        if not args.name:
            raise _UsageError("snapshot save requires NAME")
        with _make_client(args) as client:
            return _snapshot.save_snapshot(client, args.name, notes=args.notes or "", game=args.game)
    if action == "load":
        if not args.name:
            raise _UsageError("snapshot load requires NAME")
        with _make_client(args) as client:
            return _snapshot.load_snapshot(
                client,
                args.name,
                game=args.game,
                settle_frames=args.settle,
                shot=args.shot,
                timeout=args.wait_timeout,
            )
    if action == "rebuild":
        from . import snapshot_library as _snap_lib

        with _redirect_stdout_to_stderr():
            return _snap_lib.rebuild_library(
                game=args.game,
                only=args.only,
                host=args.host,
                port=resolve_port(args.port),
                timeout=args.wait_timeout,
                launch_timeout=args.launch_timeout,
                headless=args.headless,
                shots_dir=args.shots_dir,
            )
    raise _UsageError(f"unknown snapshot action: {action!r}")


def _cmd_upgrade(args: argparse.Namespace) -> dict[str, Any]:
    req: dict[str, Any] = {}
    for attr, wire in (
        ("blades", "blades"),
        ("lightning", "lightning"),
        ("poseidon", "poseidon"),
        ("medusa", "medusa"),
        ("euryale", "euryale"),
        ("thunderbolt", "thunderbolt"),
        ("zeus", "zeus"),
        ("raise_dead", "raise_dead"),
        ("hades", "hades"),
        ("berserk", "berserk"),
        ("artemis", "artemis"),
        ("cronos", "cronos"),
        ("electric", "electric"),
        ("typhon", "typhon"),
        ("wind", "wind"),
        ("atlas", "atlas"),
        ("earth", "earth"),
        ("spear", "spear"),
        ("bone", "bone"),
        ("hammer", "hammer"),
        ("olympus", "olympus"),
    ):
        val = getattr(args, attr, None)
        if val is not None:
            req[wire] = val
    if not req:
        raise _UsageError("specify at least one upgrade flag (e.g. --blades 2 --poseidon 1)")
    with _make_client(args) as client:
        return client.request("hero_upgrade", **req)


def _cmd_hero(args: argparse.Namespace) -> dict[str, Any]:
    if args.health is None and args.magic is None and args.red_orbs is None:
        raise _UsageError("specify at least one of --health, --magic, or --red-orbs")
    with _make_client(args) as client:
        return client.request(
            "hero_set",
            health=args.health,
            magic=args.magic,
            red_orbs=args.red_orbs,
        )


def _cmd_window(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request(
            "window",
            width=args.width,
            height=args.height,
            fullscreen=args.fullscreen,
        )


def _cmd_quit(args: argparse.Namespace) -> dict[str, Any]:
    with _make_client(args) as client:
        return client.request("quit", code=args.code)


# ---------------------------------------------------------------- sibling delegates


def _cmd_build(args: argparse.Namespace) -> dict[str, Any]:
    runner = _lazy_import("runner")
    targets = tuple(args.targets) if args.targets else ("gow1",)
    build_kwargs: dict[str, Any] = {"targets": targets, "jobs": args.jobs, "verbose": args.verbose}
    if getattr(args, "native", False):
        build_kwargs["native"] = True
    with _redirect_stdout_to_stderr():
        rc = int(runner.build(**build_kwargs))
    if rc != 0:
        msg = f"build failed with exit code {rc}"
        raise _SilentFail(
            {"ok": False, "error": msg, "targets": list(targets), "returncode": rc},
            msg,
            code=1,
        )
    return {"ok": True, "targets": list(targets), "returncode": 0}


def _cmd_launch(args: argparse.Namespace) -> dict[str, Any]:
    runner = _lazy_import("runner")
    env_map: dict[str, str] = {}
    for pair in args.env or []:
        if "=" not in pair:
            raise _UsageError(f"--env expects KEY=VALUE, got: {pair!r}")
        k, v = pair.split("=", 1)
        if not k:
            raise _UsageError(f"--env key must not be empty: {pair!r}")
        env_map[k] = v

    port = resolve_port(args.port)
    launch_kwargs: dict[str, Any] = {}
    if args.fps is not None:
        if args.fps < 0 or args.fps > 1000:
            raise _UsageError("--fps must be in 0..1000 (0: the game's own 60 FPS pacing)")
        launch_kwargs["fps"] = args.fps
    if args.audio:
        launch_kwargs["audio"] = True
    # runner.launch validates the "WxH" string; only pass size when asked so older runners still work.
    if args.size:
        launch_kwargs["size"] = args.size
    if getattr(args, "native", False):
        launch_kwargs["native"] = True
    info = runner.launch(
        game=args.game,
        port=port,
        env=env_map or None,
        headless=args.headless,
        visible=args.visible,
        level=args.level,
        paused=args.paused,
        fixed_step=args.fixed_step,
        wait=not args.no_wait,
        timeout=args.launch_timeout,
        **launch_kwargs,
    )
    out = dict(info) if isinstance(info, dict) else {"result": info}
    out.setdefault("ok", True)
    return out


def _cmd_stop(args: argparse.Namespace) -> dict[str, Any]:
    runner = _lazy_import("runner")
    port = resolve_port(args.port)
    stopped = bool(runner.stop(port=port, force=args.force))
    return {"ok": True, "stopped": stopped, "port": port}


def _cmd_running(args: argparse.Namespace) -> dict[str, Any]:
    runner = _lazy_import("runner")
    port = resolve_port(args.port)
    state = runner.running(port=port)
    if state is None:
        return {"ok": True, "running": False, "port": port}
    out = dict(state)
    out["ok"] = True
    out["running"] = bool(state.get("alive", True))
    return out


def _cmd_sym(args: argparse.Namespace) -> dict[str, Any]:
    modes = sum(
        1 for x in (args.name is not None, args.find is not None, args.addr is not None) if x
    )
    if modes != 1:
        raise _UsageError("specify exactly one of NAME, --find TEXT, or --addr ADDR")
    if args.find is not None and args.limit < 1:
        raise _UsageError("--limit must be >= 1")

    symbols_mod = _lazy_import("symbols")
    if args.exe:
        exe_path = os.path.abspath(args.exe)
    else:
        with _make_client(args) as client:
            exe_path = _resolve_exe_path(client, None)

    table = symbols_mod.load(exe_path)
    if args.find is not None:
        matches = table.find(args.find, limit=args.limit)
        return {
            "ok": True,
            "matches": [{"name": name, "addr": f"0x{addr:08x}"} for name, addr in matches],
        }

    if args.addr is not None:
        try:
            addr_int = _symbols_helpers.resolve_address(args.addr, lambda: table)
        except LookupError:
            try:
                addr_int = _symbols_helpers._parse_addr_arg(args.addr)
            except ValueError as exc:
                raise _UsageError(str(exc)) from exc
        except ValueError as exc:
            raise _UsageError(str(exc)) from exc
        found = table.nearest(addr_int)
        if found is None:
            raise HarnessError(f"no symbol near 0x{addr_int:08x}")
        sym_name, offset = found
        return {
            "ok": True,
            "addr": f"0x{addr_int:08x}",
            "symbol": sym_name,
            "offset": offset,
        }

    resolved = table.lookup(args.name)
    if resolved is None:
        raise HarnessError(f"symbol not found: {args.name}")
    return {"ok": True, "name": args.name, "addr": f"0x{int(resolved):08x}"}


def _parse_set_vars(items: list[str] | None) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for item in items or []:
        if "=" not in item:
            raise _UsageError(f"--set expects KEY=VALUE, got: {item!r}")
        k, v = item.split("=", 1)
        if not k or not k.replace("_", "").isalnum() or k[0].isdigit():
            raise _UsageError(f"--set invalid variable name: {k!r}")
        out[k] = parse_raw_value(v)
    return out


def _cmd_run(args: argparse.Namespace) -> dict[str, Any]:
    scenario_mod = _lazy_import("scenario")
    var_overrides = _parse_set_vars(args.set_vars)

    def _stderr_log(*parts: Any, **kwargs: Any) -> None:
        kwargs.setdefault("file", sys.stderr)
        print(*parts, **kwargs)

    run_kwargs: dict[str, Any] = {"log": _stderr_log}
    if args.out_dir is not None:
        run_kwargs["out_dir"] = args.out_dir
    if var_overrides:
        run_kwargs["vars"] = var_overrides

    client = _make_client(args)
    try:
        passed = bool(scenario_mod.run_file(args.scenario, client, **run_kwargs))
    finally:
        client.close()

    if not passed:
        msg = f"scenario failed: {args.scenario}"
        raise _SilentFail(
            {"ok": False, "passed": False, "scenario": args.scenario, "error": msg},
            msg,
            code=1,
        )
    return {"ok": True, "passed": True, "scenario": args.scenario}


def _cmd_suite(args: argparse.Namespace) -> dict[str, Any]:
    suite_mod = _lazy_import("suite")
    var_overrides = _parse_set_vars(args.set_vars)
    if args.parallel < 1:
        raise _UsageError("--parallel must be >= 1")
    base_port = args.base_port if args.base_port is not None else resolve_port(args.port)
    if not (1 <= base_port <= 65535):
        raise _UsageError("--base-port must be in 1..65535")

    try:
        report = suite_mod.run_suite(
            args.paths or None,
            parallel=args.parallel,
            base_port=base_port,
            vars=var_overrides or None,
            out_dir=args.out_dir,
            host=args.host,
            timeout=args.timeout,
        )
    except (FileNotFoundError, ValueError) as exc:
        raise _UsageError(str(exc)) from exc

    if not report["passed"]:
        summary = report["summary"]
        if report.get("interrupted"):
            msg = f"suite interrupted ({summary['passed']}/{summary['total']} passed)"
            raise _SilentFail(report, msg, code=130)
        msg = f"suite failed ({summary['failed']}/{summary['total']} failed)"
        raise _SilentFail(report, msg, code=1)
    return report


def _cmd_record(args: argparse.Namespace) -> dict[str, Any]:
    if args.frames < 1:
        raise _UsageError("--frames must be >= 1")
    if args.every < 1:
        raise _UsageError("--every must be >= 1")
    if args.fps is not None and args.fps <= 0:
        raise _UsageError("--fps must be > 0")
    if args.timeout_ms < 1:
        raise _UsageError("--timeout-ms must be >= 1")

    record_mod = _lazy_import("record")
    with _make_client(args) as client:
        return record_mod.record_frames(
            client,
            frames=args.frames,
            every=args.every,
            out_dir=args.out,
            mp4=args.mp4,
            fps=args.fps,
            timeout_ms=args.timeout_ms,
        )


def _cmd_env(args: argparse.Namespace) -> dict[str, Any]:
    catalog_path = _harness_dir() / "env_catalog.json"
    if not catalog_path.is_file():
        return {
            "ok": True,
            "entries": [],
            "note": f"{catalog_path.name} not found",
        }
    try:
        data = json.loads(catalog_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise HarnessError(f"failed to load {catalog_path}: {exc}") from exc

    if not isinstance(data, list):
        raise HarnessError(f"{catalog_path.name} must contain a JSON list")

    entries = data
    if args.grep:
        needle = args.grep.lower()
        entries = [
            entry
            for entry in data
            if isinstance(entry, dict)
            and any(needle in str(val).lower() for val in entry.values())
        ]
    return {"ok": True, "entries": entries}


# ---------------------------------------------------------------- parser table


def _add_raw(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("cmd_name", metavar="CMD", help="protocol command name")
    sub.add_argument(
        "kv",
        nargs="*",
        metavar="key=value",
        help="arguments (values parsed as JSON when valid, else strings)",
    )
    sub.add_argument(
        "--json",
        dest="json_payload",
        metavar="JSON",
        help="JSON object of additional arguments",
    )


def _add_pause(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--timeout-ms", type=int, default=None, help="park timeout in ms")


def _add_step(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("ticks", nargs="?", type=int, default=1, help="ticks to advance (default 1)")
    sub.add_argument("--timeout-ms", type=int, default=None, help="step timeout in ms")


def _add_wait(sub: argparse.ArgumentParser) -> None:
    grp = sub.add_mutually_exclusive_group(required=True)
    grp.add_argument("--ticks", type=int, default=None, help="wait N ticks from now")
    grp.add_argument("--frames", type=int, default=None, help="wait N frames from now")
    grp.add_argument("--until-tick", type=int, default=None, help="wait until tick >= N")
    grp.add_argument("--until-frame", type=int, default=None, help="wait until frame >= N")
    sub.add_argument("--timeout-ms", type=int, default=None, help="wait timeout in ms")


def _add_shot(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "-o",
        "--out",
        metavar="HOST_PATH",
        help="output path (default: build/harness/shots/shot_<utc>.png)",
    )
    sub.add_argument("--png", action="store_true", help="save as PNG (default)")
    sub.add_argument("--bmp", action="store_true", help="keep the raw 32-bit BMP")
    sub.add_argument("--timeout-ms", type=int, default=None, help="capture timeout in ms")


def _add_press(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("buttons", metavar="BUTTON[,BUTTON...]", help="PS3 buttons/sticks")
    sub.add_argument("--ticks", type=int, default=6, help="hold duration in ticks (default 6)")
    sub.add_argument("--wait", action="store_true", help="wait ticks+2 after queueing")


def _add_hold(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("buttons", metavar="BUTTON[,BUTTON...]", help="PS3 buttons/sticks to hold")


def _add_pad(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("script", metavar="SCRIPT", help="raw GOWC_PADSCRIPT string")
    sub.add_argument("--append", action="store_true", help="append to active pad steps")


def _add_tap(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "sequence",
        nargs="+",
        metavar="ITEM",
        help='sequence items: inputs[:ticks] or wait:N (e.g. "cross wait:30 ls_up:120")',
    )
    sub.add_argument(
        "--default-ticks",
        type=int,
        default=6,
        help="default press duration when :ticks is omitted (default 6)",
    )
    sub.add_argument("--append", action="store_true", help="append to active pad steps")
    sub.add_argument("--wait", action="store_true", help="wait for sequence completion")


def _add_input_mode(sub: argparse.ArgumentParser) -> None:
    grp = sub.add_mutually_exclusive_group(required=True)
    grp.add_argument(
        "--script-only",
        dest="script_only",
        action="store_true",
        help="ignore real keyboard/controller input (harness pad/key/xpad still delivered)",
    )
    grp.add_argument(
        "--all",
        dest="script_only",
        action="store_false",
        help="allow real keyboard/controller input alongside scripts",
    )


def _add_key(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "mode",
        choices=("press", "hold", "release", "clear", "script", "tap", "state"),
        help="raw keyboard action (press, hold, release, clear, script, tap, state)",
    )
    sub.add_argument(
        "items",
        nargs="*",
        metavar="KEY|SCRIPT",
        help="key name(s)/VK code(s), raw script string, or tap sequence items",
    )
    sub.add_argument("--ticks", type=int, default=None, help="hold duration in ticks for press (default 6)")
    sub.add_argument("--frames", type=int, default=None, help="hold duration in shown frames for press")
    sub.add_argument("--delay", type=int, default=0, help="delay before press in ticks/frames (default 0)")
    sub.add_argument("--default-ticks", type=int, default=None, help="default duration in ticks for tap (default 6)")
    sub.add_argument("--default-frames", type=int, default=None, help="default duration in frames for tap (f-steps)")
    sub.add_argument("--append", action="store_true", help="append to active key script steps")
    sub.add_argument("--wait", action="store_true", help="wait for press/tap completion")


def _add_xpad(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "mode",
        choices=("press", "hold", "set", "release", "clear", "script", "tap", "state"),
        help="raw XInput action (press, hold, set, release, clear, script, tap, state)",
    )
    sub.add_argument(
        "items",
        nargs="*",
        metavar="INPUT|SCRIPT",
        help="Xbox button/trigger/stick token(s), raw script string, or tap sequence items",
    )
    sub.add_argument("--lt", type=int, default=None, help="left trigger (0..255)")
    sub.add_argument("--rt", type=int, default=None, help="right trigger (0..255)")
    sub.add_argument("--lx", type=int, default=None, help="left stick X (-32768..32767)")
    sub.add_argument("--ly", type=int, default=None, help="left stick Y (-32768..32767, +up)")
    sub.add_argument("--rx", type=int, default=None, help="right stick X (-32768..32767)")
    sub.add_argument("--ry", type=int, default=None, help="right stick Y (-32768..32767, +up)")
    sub.add_argument("--ticks", type=int, default=None, help="hold duration in ticks for press (default 6)")
    sub.add_argument("--frames", type=int, default=None, help="hold duration in shown frames for press")
    sub.add_argument("--delay", type=int, default=0, help="delay before press in ticks/frames (default 0)")
    sub.add_argument("--default-ticks", type=int, default=None, help="default duration in ticks for tap (default 6)")
    sub.add_argument("--default-frames", type=int, default=None, help="default duration in frames for tap (f-steps)")
    sub.add_argument("--append", action="store_true", help="append to active xpad script steps")
    sub.add_argument("--wait", action="store_true", help="wait for press/tap completion")


def _add_settings(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("name", nargs="?", metavar="NAME", help="setting name (omit for all)")
    sub.add_argument("value", nargs="?", metavar="VALUE", help="new value (number or enum name)")


def _add_var(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("name", nargs="?", metavar="NAME", help="variable name (omit to list)")
    sub.add_argument("value", nargs="?", metavar="VALUE", help="new integer value")


def _add_mem_read(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("addr", metavar="ADDR", help="address: hex/decimal, a symbol name, or symbol+0xoffset")
    sub.add_argument("length", metavar="LEN", help="byte count (up to 65536)")
    sub.add_argument("--out", metavar="FILE", help="write raw bytes to FILE")
    sub.add_argument("--exe", metavar="PATH", help="exe path for symbol lookup")


def _add_mem_write(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("addr", metavar="ADDR", help="address: hex/decimal, a symbol name, or symbol+0xoffset")
    sub.add_argument("data", metavar="HEX|@FILE", help="hex string or @path to binary file")
    sub.add_argument("--exe", metavar="PATH", help="exe path for symbol lookup")


def _add_peek(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("addr", metavar="ADDR", help="address: hex/decimal, a symbol name, or symbol+0xoffset")
    sub.add_argument("type", choices=_PEEK_POKE_TYPES, help="value type")
    sub.add_argument("--count", type=int, default=1, help="element count (default 1)")
    sub.add_argument("--little", action="store_true", help="little-endian (default big)")
    sub.add_argument("--exe", metavar="PATH", help="exe path for symbol lookup")


def _add_poke(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("addr", metavar="ADDR", help="address: hex/decimal, a symbol name, or symbol+0xoffset")
    sub.add_argument("type", choices=_PEEK_POKE_TYPES, help="value type")
    sub.add_argument("values", nargs="+", metavar="VALUE", help="one or more values to write")
    sub.add_argument("--little", action="store_true", help="little-endian (default big)")
    sub.add_argument("--exe", metavar="PATH", help="exe path for symbol lookup")


def _add_call(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("addr", metavar="ADDR", help="function address: hex/decimal, a symbol name, or symbol+0xoffset")
    sub.add_argument("call_args", nargs="*", metavar="ARG", help="up to 4 integer/symbol args")
    sub.add_argument(
        "--ret",
        default="u64",
        choices=_CALL_RET_TYPES,
        help="return value type (default u64)",
    )
    sub.add_argument("--exe", metavar="PATH", help="exe path for symbol lookup")


def _add_logs(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--since", type=int, default=None, help="start from sequence number")
    sub.add_argument("--max", type=int, default=None, help="maximum lines per request")
    sub.add_argument(
        "-f",
        "--follow",
        action="store_true",
        help="poll and stream plain log lines until interrupted",
    )


def _add_warp(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("x", type=float, metavar="X", help="hero X coordinate")
    sub.add_argument("y", type=float, metavar="Y", help="hero Y coordinate")
    sub.add_argument("z", type=float, metavar="Z", help="hero Z coordinate")


def _add_goto(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("level", nargs="?", default=None, help="level WAD to load (omit: stay, just wait for ready)")
    sub.add_argument("--snapshot", default=None, metavar="NAME", help="load a saved snapshot instead of a fresh level")
    sub.add_argument("--pos", type=float, nargs=3, metavar=("X", "Y", "Z"), help="then warp the hero here")
    sub.add_argument("--from", dest="from_level", default=None, help="entry point: the level arrived from")
    sub.add_argument(
        "--settle", type=int, default=3, metavar="FRAMES", help="frames to let pass once ready (default 3)"
    )
    sub.add_argument("--shot", default=None, metavar="PNG", help="then save a screenshot here")
    sub.add_argument(
        "--until",
        choices=("ready", "playable"),
        default="playable",
        help="wait until game_state reports ready or playable (default playable when reported)",
    )
    sub.add_argument("--wait-timeout", type=float, default=120.0, metavar="S", help="seconds to wait for ready/playable")


def _add_snapshot(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "snapshot_action",
        choices=("save", "load", "list", "delete", "rebuild"),
        metavar="ACTION",
        help="snapshot operation: save, load, list, delete, or rebuild",
    )
    sub.add_argument("name", nargs="?", default=None, help="snapshot name (required for save, load, delete)")
    sub.add_argument("--game", default=None, choices=("gow1", "gow2"), help="game folder (default: auto-detect)")
    sub.add_argument("--only", nargs="+", default=None, metavar="NAME", help="rebuild only these snapshot names (rebuild only)")
    sub.add_argument("--notes", default="", help="notes stored in the JSON sidecar (save only)")
    sub.add_argument(
        "--settle", type=int, default=3, metavar="FRAMES", help="frames to let pass once ready (load only, default 3)"
    )
    sub.add_argument("--shot", default=None, metavar="PNG", help="capture a screenshot after loading (load only)")
    sub.add_argument("--shots-dir", dest="shots_dir", default=None, metavar="DIR", help="save verification PNGs here (rebuild only)")
    sub.add_argument("--headless", action="store_true", help="launch headless during rebuild (skips non-black frame check)")
    sub.add_argument(
        "--wait-timeout", type=float, default=120.0, metavar="S", help="seconds to wait for ready/playable (load/rebuild)"
    )
    sub.add_argument(
        "--launch-timeout", type=float, default=180.0, metavar="S", help="seconds to wait for game launch (rebuild only)"
    )


def _add_upgrade(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--blades", type=int, default=None, help="0-based blades level (0..5)")
    sub.add_argument("--lightning", type=int, default=None, help="GOW1/GOW2 Poseidon's Rage level (0..2; GOW2 clamped to 2)")
    sub.add_argument("--poseidon", type=int, default=None, help="alias for --lightning")
    sub.add_argument("--medusa", type=int, default=None, help="Medusa's Gaze / Head of Euryale level (0..2)")
    sub.add_argument("--euryale", type=int, default=None, help="GOW2 alias for --medusa")
    sub.add_argument("--thunderbolt", type=int, default=None, help="GOW1 Zeus' Fury level (0..2)")
    sub.add_argument("--zeus", type=int, default=None, help="GOW1 alias for --thunderbolt")
    sub.add_argument("--raise-dead", dest="raise_dead", type=int, default=None, help="GOW1 Army of Hades level (0..2)")
    sub.add_argument("--hades", type=int, default=None, help="GOW1 alias for --raise-dead")
    sub.add_argument("--berserk", type=int, default=None, help="GOW1 Blade of Artemis level (0..2)")
    sub.add_argument("--artemis", type=int, default=None, help="GOW1 alias for --berserk")
    sub.add_argument("--cronos", type=int, default=None, help="GOW2 Cronos' Rage level (0..2)")
    sub.add_argument("--electric", type=int, default=None, help="GOW2 alias for --cronos")
    sub.add_argument("--typhon", type=int, default=None, help="GOW2 Typhon's Bane level (0..2)")
    sub.add_argument("--wind", type=int, default=None, help="GOW2 alias for --typhon")
    sub.add_argument("--atlas", type=int, default=None, help="GOW2 Atlas Quake level (0..2)")
    sub.add_argument("--earth", type=int, default=None, help="GOW2 alias for --atlas")
    sub.add_argument("--spear", type=int, default=None, help="GOW2 Spear of Destiny level (0..2)")
    sub.add_argument("--bone", type=int, default=None, help="GOW2 alias for --spear")
    sub.add_argument("--hammer", type=int, default=None, help="GOW2 Barbarian Hammer level (0..2)")
    sub.add_argument("--olympus", type=int, default=None, help="GOW2 Blade of Olympus level (0..2)")


def _add_hero(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--health", type=float, default=None, help="hero health")
    sub.add_argument("--magic", type=float, default=None, help="hero magic")
    sub.add_argument("--red-orbs", dest="red_orbs", type=int, default=None, help="red orb count")


def _add_window(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--width", type=int, default=None, help="window client width")
    sub.add_argument("--height", type=int, default=None, help="window client height")
    sub.add_argument(
        "--fullscreen",
        type=int,
        choices=(0, 1),
        default=None,
        help="0 windowed, 1 borderless fullscreen",
    )


def _add_quit(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--code", type=int, default=0, help="exit code (default 0)")


def _add_build(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("targets", nargs="*", metavar="TARGET", help="build targets (default: gow1)")
    sub.add_argument("-j", "--jobs", type=int, default=None, help="parallel build jobs")
    sub.add_argument("-v", "--verbose", action="store_true", help="verbose build output")
    sub.add_argument(
        "--native",
        action="store_true",
        help="Linux only: build native ELF binaries via tools/linux/build_linux.py (instead of Windows podman cross-build)",
    )


def _add_launch(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "game",
        nargs="?",
        default="gow1",
        choices=("gow1", "gow2", "gamesel"),
        help="game to launch (default: gow1)",
    )
    sub.add_argument("--level", default=None, help="level name to boot into")
    sub.add_argument(
        "--env",
        action="append",
        metavar="K=V",
        help="extra environment variable (repeatable)",
    )
    sub.add_argument("--headless", action="store_true", help="use null video backend")
    sub.add_argument("--visible", action="store_true", help="show the game window")
    sub.add_argument(
        "--native",
        action="store_true",
        help="Linux only: launch native ELF binary from build/linux/ directly (no Wine/Proton)",
    )
    sub.add_argument("--paused", action="store_true", help="park the game thread at tick 1")
    sub.add_argument("--fixed-step", action="store_true", help="enable fixed 1/60s stepping")
    sub.add_argument(
        "--fps",
        type=int,
        default=None,
        help="frame rate limit (default 30 for rendered runs; 0: the game's own 60; headless runs are never limited)",
    )
    sub.add_argument("--audio", action="store_true", help="play sound through the speakers (default: muted)")
    sub.add_argument(
        "--size",
        default=None,
        metavar="WxH",
        help="off-screen output and game window size, e.g. 3440x1440 (default 1280x720)",
    )
    sub.add_argument("--no-wait", action="store_true", help="do not wait for harness TCP ready")
    sub.add_argument(
        "--launch-timeout",
        type=float,
        default=180.0,
        help="seconds to wait for launch readiness (default 180)",
    )


def _add_stop(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--force", action="store_true", help="force-kill the game process")


def _add_sym(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("name", nargs="?", metavar="NAME", help="symbol name to resolve")
    sub.add_argument("--find", metavar="TEXT", help="search symbols containing TEXT")
    sub.add_argument("--addr", metavar="ADDR", help="find nearest symbol for address")
    sub.add_argument("--limit", type=int, default=50, help="max matches for --find (default 50)")
    sub.add_argument("--exe", metavar="PATH", help="exe path (default: query running game)")


def _add_run(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("scenario", metavar="SCENARIO.json", help="scenario JSON file to run")
    sub.add_argument(
        "--set",
        dest="set_vars",
        action="append",
        metavar="KEY=VALUE",
        help="override a scenario variable (repeatable; JSON-parsed when valid, else string)",
    )
    sub.add_argument(
        "--out-dir",
        default=None,
        metavar="DIR",
        help="override scenario output directory for reports and screenshots",
    )


def _add_suite(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "paths",
        nargs="*",
        metavar="PATH_OR_DIR",
        help="scenario file(s) or directory (default: tools/harness/scenarios)",
    )
    sub.add_argument(
        "--parallel",
        type=int,
        default=1,
        metavar="N",
        help="maximum number of games to run concurrently (default: 1)",
    )
    sub.add_argument(
        "--base-port",
        type=int,
        default=None,
        metavar="P",
        help=f"first harness TCP port; scenario i runs on P+i (default: --port or {DEFAULT_PORT})",
    )
    sub.add_argument(
        "--set",
        dest="set_vars",
        action="append",
        metavar="KEY=VALUE",
        help="override a scenario variable for every scenario (repeatable)",
    )
    sub.add_argument(
        "--out-dir",
        default=None,
        metavar="DIR",
        help="output directory for report.json, report.md, and per-scenario artifacts",
    )


def _add_record(sub: argparse.ArgumentParser) -> None:
    sub.add_argument(
        "--frames",
        type=int,
        required=True,
        metavar="N",
        help="number of presented frames to cover",
    )
    sub.add_argument(
        "--every",
        type=int,
        default=1,
        metavar="K",
        help="capture one PNG every K frames (default: 1)",
    )
    sub.add_argument(
        "--out",
        default=None,
        metavar="DIR",
        help="output directory for numbered PNGs (and MP4)",
    )
    sub.add_argument(
        "--mp4",
        action="store_true",
        help="encode captured PNGs to recording.mp4 using ffmpeg when on PATH",
    )
    sub.add_argument(
        "--fps",
        type=float,
        default=None,
        metavar="FPS",
        help="override MP4 playback framerate (default: auto from fps_limit / every)",
    )
    sub.add_argument(
        "--timeout-ms",
        type=int,
        default=10000,
        metavar="MS",
        help="per-screenshot timeout in ms (default: 10000)",
    )


def _add_env(sub: argparse.ArgumentParser) -> None:
    sub.add_argument("--grep", metavar="TEXT", help="case-insensitive substring filter")


# Table of (name, help, extra_description, configure_fn, handler_fn)
_SUBCOMMANDS: list[
    tuple[
        str,
        str,
        str | None,
        Callable[[argparse.ArgumentParser], None] | None,
        Callable[[argparse.Namespace], dict[str, Any] | None],
    ]
] = [
    ("raw", "send any raw protocol command", None, _add_raw, _cmd_raw),
    ("ping", "check connectivity to the game", None, None, _cmd_simple("ping")),
    ("info", "query process, game, and protocol info", None, None, _cmd_simple("info")),
    ("status", "query tick, frame, pause, and window status", None, None, _cmd_simple("status")),
    (
        "help-commands",
        "list every command supported by the game",
        None,
        None,
        _cmd_simple("help"),
    ),
    ("pause", "pause and park the game thread", None, _add_pause, _cmd_pause),
    ("resume", "resume a paused game", None, None, _cmd_simple("resume")),
    ("step", "advance N ticks while paused", None, _add_step, _cmd_step),
    ("wait", "wait for ticks or frames to advance", None, _add_wait, _cmd_wait),
    ("shot", "capture a screenshot (PNG by default, or BMP)", None, _add_shot, _cmd_shot),
    ("press", "press button(s) for N ticks (default 6)", None, _add_press, _cmd_press),
    ("hold", "hold button(s) until release", None, _add_hold, _cmd_hold),
    ("release", "clear all active harness pad inputs", None, None, _cmd_release),
    ("pad", "send a raw pad script", None, _add_pad, _cmd_pad),
    ("tap", "compile and send a friendly input sequence", _TAP_HELP, _add_tap, _cmd_tap),
    ("input-mode", "toggle script-only vs all input", None, _add_input_mode, _cmd_input_mode),
    ("key", "inject raw keyboard input (flows through bindings and F1 menu)", None, _add_key, _cmd_key),
    ("xpad", "inject raw XInput controller input (flows through bindings and F1 menu)", None, _add_xpad, _cmd_xpad),
    ("settings", "read or modify PC settings", None, _add_settings, _cmd_settings),
    ("var", "list, read, or set debug variables", None, _add_var, _cmd_var),
    ("mem-read", "read raw memory bytes (hex or file)", None, _add_mem_read, _cmd_mem_read),
    ("mem-write", "write raw memory bytes from hex or @file", None, _add_mem_write, _cmd_mem_write),
    ("peek", "read typed values from game memory", None, _add_peek, _cmd_peek),
    ("poke", "write typed values to game memory", None, _add_poke, _cmd_poke),
    ("call", "invoke a native function in the game", None, _add_call, _cmd_call),
    ("logs", "fetch or follow recent game log lines", None, _add_logs, _cmd_logs),
    ("state", "query current level and hero game state", None, None, _cmd_simple("game_state")),
    ("warp", "teleport the hero to (X, Y, Z)", None, _add_warp, _cmd_warp),
    (
        "goto",
        "load a level or snapshot (and warp), wait until ready, optionally shoot",
        None,
        _add_goto,
        _cmd_goto,
    ),
    (
        "snapshot",
        "save, load, list, delete, or rebuild saved game snapshots",
        None,
        _add_snapshot,
        _cmd_snapshot,
    ),
    ("hero", "set hero health, magic, or red orbs", None, _add_hero, _cmd_hero),
    ("upgrade", "set hero blades and magic/weapon upgrade levels (0-based)", None, _add_upgrade, _cmd_upgrade),
    ("window", "query or resize the game window", None, _add_window, _cmd_window),
    ("quit", "ask the game to exit cleanly", None, _add_quit, _cmd_quit),
    ("build", "build game targets via runner", None, _add_build, _cmd_build),
    ("launch", "launch a game instance via runner", None, _add_launch, _cmd_launch),
    ("stop", "stop a launched game instance via runner", None, _add_stop, _cmd_stop),
    ("running", "show status of a launched game instance", None, None, _cmd_running),
    ("crash", "symbolized summary of the latest crash report", None, _crash.add_cli_arguments, _crash.cli_command),
    ("sym", "look up or search exe symbols", None, _add_sym, _cmd_sym),
    ("run", "execute a scripted scenario JSON file", None, _add_run, _cmd_run),
    ("suite", "run multiple scenarios on per-scenario ports with aggregate reports", None, _add_suite, _cmd_suite),
    ("record", "record a frame-accurate PNG sequence (and optional MP4)", None, _add_record, _cmd_record),
    (
        "benchmark",
        "run performance benchmark scenes, save baselines, or compare for regressions",
        None,
        _benchmark.add_cli_arguments,
        _benchmark.cli_command,
    ),
    ("env", "list GOWC_* environment variables from catalog", None, _add_env, _cmd_env),
    (
        "doctor",
        "check host setup for building, launching, and testing",
        None,
        _doctor.add_cli_arguments,
        _doctor.cli_command,
    ),
]


def build_parser() -> argparse.ArgumentParser:
    """Construct the top-level CLI argument parser."""
    parser = _HarnessArgumentParser(
        prog="gowc-harness",
        description="Drive a running God of War Collection PC build over the agent harness.",
        epilog=_EPILOG,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "--host",
        default="127.0.0.1",
        help="harness server host (default: 127.0.0.1)",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=None,
        help=f"harness TCP port (default: $GOWC_HARNESS_PORT or {DEFAULT_PORT})",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=30.0,
        help="default socket timeout in seconds (default: 30.0)",
    )
    parser.add_argument(
        "--pretty",
        action="store_true",
        help="pretty-print JSON output with indentation",
    )

    # Allow global flags after the subcommand as well as before it.
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--host", default=argparse.SUPPRESS, help=argparse.SUPPRESS)
    common.add_argument("--port", type=int, default=argparse.SUPPRESS, help=argparse.SUPPRESS)
    common.add_argument("--timeout", type=float, default=argparse.SUPPRESS, help=argparse.SUPPRESS)
    common.add_argument(
        "--pretty",
        action="store_true",
        default=argparse.SUPPRESS,
        help=argparse.SUPPRESS,
    )

    subparsers = parser.add_subparsers(
        dest="subcommand",
        title="subcommands",
        metavar="COMMAND",
        parser_class=_HarnessArgumentParser,
    )
    for name, help_text, description, configure, handler in _SUBCOMMANDS:
        sub = subparsers.add_parser(
            name,
            parents=[common],
            help=help_text,
            description=description or help_text,
            formatter_class=argparse.RawDescriptionHelpFormatter,
        )
        if configure is not None:
            configure(sub)
        sub.set_defaults(_handler=handler)

    return parser


def _crash_note(args: argparse.Namespace | None) -> dict[str, Any]:
    """PC harness: when a command fails because the game is gone, say if it crashed and where its report is."""
    if args is None or getattr(args, "subcommand", None) in ("crash", "build", "sym", "env", "launch", "stop", "doctor"):
        return {}
    try:
        runner = _lazy_import("runner")
        state = runner.running(port=resolve_port(getattr(args, "port", None)))
    except Exception:
        return {}
    if not isinstance(state, dict) or not state.get("crashed"):
        return {}
    return {k: state[k] for k in ("crashed", "crash", "crash_report", "crash_tick", "crash_hint") if k in state}


def main(argv: list[str] | None = None) -> int:
    """CLI entry point; returns 0 on success, 1 on failure, 2 on usage/module error."""
    parser = build_parser()
    pretty = False
    args: argparse.Namespace | None = None
    try:
        args = parser.parse_args(argv)
        pretty = bool(getattr(args, "pretty", False))
        handler = getattr(args, "_handler", None)
        if handler is None:
            raise _UsageError("a subcommand is required (try --help)")
        result = handler(args)
        if result is not None:
            print(_format_json(result, pretty))
        return 0
    except SystemExit as exc:
        code = exc.code
        return int(code) if isinstance(code, int) else 0
    except (_UsageError, _MissingModuleError) as exc:
        msg = str(exc)
        print(_format_json({"ok": False, "error": msg}, pretty))
        print(f"error: {msg}", file=sys.stderr)
        return 2
    except _SilentFail as exc:
        print(_format_json(exc.payload, pretty))
        print(f"error: {exc}", file=sys.stderr)
        return exc.code
    except HarnessError as exc:
        msg = str(exc)
        payload: dict[str, Any] = {"ok": False, "error": msg}
        payload.update(_crash_note(args))
        print(_format_json(payload, pretty))
        print(f"error: {msg}", file=sys.stderr)
        return 1
    except Exception as exc:
        msg = str(exc) or type(exc).__name__
        print(_format_json({"ok": False, "error": msg}, pretty))
        print(f"error: {msg}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
