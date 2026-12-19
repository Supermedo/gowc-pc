"""Scripted, repeatable scenario runner for the God of War Collection PC agent harness.

Implements the host-side scenario contract from ``docs/AGENT_HARNESS_PROTOCOL.md``:
- ``validate(scenario) -> list[str]``
- ``run(scenario, client, log=print, ...) -> bool``
- ``run_file(path, client, log=print, ...) -> bool``

Standard library only; compatible with Python 3.9+ on Linux and Windows.
"""
from __future__ import annotations

import argparse
import datetime
import importlib
import json
import operator
import os
import re
import shutil
import struct
import sys
import time
import zlib
from pathlib import Path
from typing import Any, Callable, Dict, List, Optional, Tuple

# Allow running directly as ``python3 tools/harness/gowc_harness/scenario.py ...``
if __package__ in (None, ""):
    _HARNESS_ROOT = str(Path(__file__).resolve().parents[1])
    if _HARNESS_ROOT not in sys.path:
        sys.path.insert(0, _HARNESS_ROOT)
    from gowc_harness import DEFAULT_PORT, input_inject, paths  # type: ignore[no-redef]
else:
    from . import DEFAULT_PORT, input_inject, paths

__all__ = [
    "DEFAULT_NOT_BLACK_LUMA",
    "ScenarioError",
    "decode_png",
    "compare_pngs",
    "compare_png_region",
    "image_mean_luma",
    "image_pixel_rgb",
    "png_mean_luma",
    "png_pixel",
    "parse_set_args",
    "parse_var_assignment",
    "load_scenario",
    "parse_jsonc",
    "run",
    "run_file",
    "strip_jsonc",
    "validate",
    "main",
]

# Repository root is three levels above this file:
# <repo>/tools/harness/gowc_harness/scenario.py
_REPO_ROOT = Path(__file__).resolve().parents[3]
_DEFAULT_OUT_DIR = _REPO_ROOT / "build" / "harness" / "scenarios"

_PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
DEFAULT_NOT_BLACK_LUMA = 2.0
_SIZE_STR_RE = re.compile(r"^(\d+)[xX](\d+)$")
_TEMPLATE_VAR_RE = re.compile(r"(\$\$?)\{([A-Za-z_][A-Za-z0-9_.\[\]-]*)\}")

EXPECT_OPS = frozenset(
    {
        "==",
        "!=",
        ">",
        ">=",
        "<",
        "<=",
        "in",
        "contains",
        "matches",
        "approx",
        "len",
    }
)

PEEK_TYPES = frozenset(
    {"u8", "s8", "u16", "s16", "u32", "s32", "u64", "f32", "f64", "ptr", "cstr"}
)

_WAIT_KEYS = ("ticks", "frames", "until_tick", "until_frame")

_TOP_LEVEL_KEYS = frozenset(
    {
        "name",
        "description",
        "game",
        "launch",
        "defaults",
        "vars",
        "steps",
        "finally",
        "stop",
        "out_dir",
    }
)

_LAUNCH_KEYS = frozenset(
    {
        "game",
        "port",
        "level",
        "headless",
        "visible",
        "native",
        "fixed_step",
        "fps",
        "audio",
        "paused",
        "env",
        "restart",
        "timeout",
        "wait",
        "size",
    }
)

_DEFAULTS_KEYS = frozenset(
    {"timeout_ms", "every_ms", "max_diff", "continue_on_fail"}
)

# Protocol commands that explicitly accept a timeout_ms argument.
_TIMEOUT_COMMANDS = frozenset(
    {
        "pause",
        "step",
        "wait",
        "screenshot",
        "mem_write",
        "poke",
        "call",
        "game_state",
        "hero_warp",
        "hero_set",
    }
)

_IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
_PATH_TOKEN_RE = re.compile(
    r"(?:\.([A-Za-z_][A-Za-z0-9_-]*)|\[(-?\d+)\]|^([A-Za-z_][A-Za-z0-9_-]*))"
)
_RESERVED_WIRE_KEYS = ("id", "cmd")
_HEX_RE = re.compile(r"^[0-9a-fA-F]*$")

StepHandler = Callable[["_RunContext", Dict[str, Any]], Tuple[str, Optional[Dict[str, Any]]]]
StepValidator = Callable[[Dict[str, Any], str], List[str]]


class ScenarioError(Exception):
    """Raised when a scenario step, expectation, or support operation fails."""


# =============================================================================
# Helpers: type checks, slugging, JSONC parsing
# =============================================================================


def _is_number(val: Any) -> bool:
    return isinstance(val, (int, float)) and not isinstance(val, bool)


def _is_int(val: Any) -> bool:
    return isinstance(val, int) and not isinstance(val, bool)


def _is_var_ref(val: Any) -> bool:
    return isinstance(val, str) and len(val) > 1 and val.startswith("$") and not val.startswith("$$")


def _has_template_var(val: Any) -> bool:
    return isinstance(val, str) and "${" in val


def parse_var_assignment(item: str) -> tuple[str, Any]:
    """Parse a CLI ``KEY=VALUE`` variable override (JSON-typed when valid, else str)."""
    if not isinstance(item, str) or "=" not in item:
        raise ValueError(f"expected KEY=VALUE, got {item!r}")
    key, raw_val = item.split("=", 1)
    if not key or not _IDENT_RE.match(key):
        raise ValueError(f"invalid variable name {key!r} in {item!r}")
    try:
        val = json.loads(raw_val)
    except json.JSONDecodeError:
        val = raw_val
    return key, val


def parse_set_args(items: list[str] | None) -> dict[str, Any]:
    """Parse repeatable ``--set KEY=VALUE`` arguments into a variable dictionary."""
    out: dict[str, Any] = {}
    for item in items or []:
        k, v = parse_var_assignment(item)
        out[k] = v
    return out


def _slugify(name: str) -> str:
    slug = re.sub(r"[^a-z0-9_-]+", "_", name.lower()).strip("_")
    return slug or "scenario"


def _env_truthy(name: str) -> bool:
    val = os.environ.get(name, "").strip().lower()
    return val in ("1", "true", "yes", "on")


def strip_jsonc(text: str) -> str:
    """Strip ``//`` and ``/* ... */`` comments and trailing commas outside strings."""
    # Pass 1: remove comments while preserving string literals and newlines.
    out: list[str] = []
    i = 0
    n = len(text)
    in_str = False
    while i < n:
        ch = text[i]
        if in_str:
            out.append(ch)
            if ch == "\\" and i + 1 < n:
                out.append(text[i + 1])
                i += 2
                continue
            if ch == '"':
                in_str = False
            i += 1
            continue

        if ch == '"':
            in_str = True
            out.append(ch)
            i += 1
            continue

        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            i += 2
            while i < n and text[i] != "\n":
                i += 1
            continue

        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            if i + 1 >= n:
                raise ValueError("unterminated block comment in scenario JSON")
            i += 2
            continue

        out.append(ch)
        i += 1

    no_comments = "".join(out)

    # Pass 2: remove trailing commas immediately preceding ']' or '}'.
    final: list[str] = []
    i = 0
    m = len(no_comments)
    in_str = False
    while i < m:
        ch = no_comments[i]
        if in_str:
            final.append(ch)
            if ch == "\\" and i + 1 < m:
                final.append(no_comments[i + 1])
                i += 2
                continue
            if ch == '"':
                in_str = False
            i += 1
            continue

        if ch == '"':
            in_str = True
            final.append(ch)
            i += 1
            continue

        if ch == ",":
            j = i + 1
            while j < m and no_comments[j] in " \t\r\n":
                j += 1
            if j < m and no_comments[j] in "}]":
                i += 1
                continue

        final.append(ch)
        i += 1

    return "".join(final)


def parse_jsonc(text: str) -> Any:
    """Parse JSON with ``//`` / ``/* */`` comments and trailing commas."""
    return json.loads(strip_jsonc(text))


def load_scenario(path: str | os.PathLike[str]) -> dict[str, Any]:
    """Read and parse a JSONC scenario file from disk."""
    p = Path(path)
    text = p.read_text(encoding="utf-8")
    data = parse_jsonc(text)
    if not isinstance(data, dict):
        raise ValueError(f"scenario root in {p} must be a JSON object")
    return data


# =============================================================================
# Path parsing, variable substitution, and expectation checking
# =============================================================================


def parse_path(path: str) -> list[str | int]:
    """Parse a dotted/indexed path like ``vars[0].name`` or ``hero_pos[2]``."""
    if not isinstance(path, str) or not path:
        raise ValueError(f"invalid empty path: {path!r}")

    tokens: list[str | int] = []
    pos = 0
    length = len(path)
    while pos < length:
        if pos == 0:
            if path[0] == ".":
                raise ValueError(f"invalid path (leading dot): {path!r}")
            m = _PATH_TOKEN_RE.match(path, pos)
        else:
            if path[pos] not in ".[":
                raise ValueError(f"invalid path syntax near index {pos} in {path!r}")
            m = _PATH_TOKEN_RE.match(path, pos)
            if m and m.group(3) is not None:
                raise ValueError(f"invalid path syntax near index {pos} in {path!r}")
        if not m:
            raise ValueError(f"invalid path syntax near index {pos} in {path!r}")
        if m.group(1) is not None:
            tokens.append(m.group(1))
        elif m.group(2) is not None:
            tokens.append(int(m.group(2)))
        elif m.group(3) is not None:
            tokens.append(m.group(3))
        pos = m.end()
    return tokens


def resolve_path(obj: Any, path: str) -> tuple[bool, Any]:
    """Resolve ``path`` against ``obj``.

    Returns ``(True, value)`` on success or ``(False, reason)`` if missing.
    """
    try:
        tokens = parse_path(path)
    except ValueError as exc:
        return False, str(exc)

    cur = obj
    for tok in tokens:
        if isinstance(tok, str):
            if not isinstance(cur, dict):
                return False, f"cannot access key {tok!r} on {type(cur).__name__}"
            if tok not in cur:
                return False, f"key {tok!r} not found"
            cur = cur[tok]
        else:
            if not isinstance(cur, (list, tuple, str)):
                return False, f"cannot index {type(cur).__name__} with [{tok}]"
            if tok < -len(cur) or tok >= len(cur):
                return False, f"index [{tok}] out of range (len={len(cur)})"
            cur = cur[tok]
    return True, cur


def substitute_vars(value: Any, saved_vars: dict[str, Any]) -> Any:
    """Recursively resolve ``$var`` / ``${var}`` references and ``$$`` escapes.

    A whole-string ``"$var"`` (or ``"$var[0].field"``) preserves the resolved
    value's JSON type. Strings containing ``"${var}"`` interpolate each match as
    text; ``"$$foo"`` and ``"$${var}"`` escape a literal dollar sign.
    """
    if isinstance(value, str):
        if "${" in value:
            def _repl(match: re.Match[str]) -> str:
                prefix, ref = match.group(1), match.group(2)
                if prefix == "$$":
                    return "${" + ref + "}"
                ok, resolved = resolve_path(saved_vars, ref)
                if not ok:
                    raise ScenarioError(f"failed to resolve variable '${{{ref}}}': {resolved}")
                return str(resolved)

            return _TEMPLATE_VAR_RE.sub(_repl, value)
        if value.startswith("$$"):
            return value[1:]
        if value.startswith("$") and len(value) > 1:
            ref = value[1:]
            ok, resolved = resolve_path(saved_vars, ref)
            if not ok:
                raise ScenarioError(f"failed to resolve variable {value!r}: {resolved}")
            return resolved
        return value
    if isinstance(value, list):
        return [substitute_vars(item, saved_vars) for item in value]
    if isinstance(value, dict):
        return {k: substitute_vars(v, saved_vars) for k, v in value.items()}
    return value


def _json_equal(a: Any, b: Any) -> bool:
    """JSON-aware equality where booleans never equal integers."""
    if isinstance(a, bool) != isinstance(b, bool):
        return False
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(_json_equal(x, y) for x, y in zip(a, b))
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(_json_equal(a[k], b[k]) for k in a)
    return bool(a == b)


def _check_single_op(
    path: str,
    actual: Any,
    op: str,
    raw_operand: Any,
    saved_vars: dict[str, Any],
) -> str | None:
    """Evaluate one operator against ``actual``; return failure reason or None."""
    if op == "len":
        if not isinstance(actual, (list, tuple, str, dict)):
            return f"{path}: cannot take len of {type(actual).__name__} ({actual!r})"
        actual_len = len(actual)
        if isinstance(raw_operand, dict):
            for sub_op, sub_val in raw_operand.items():
                err = _check_single_op(f"len({path})", actual_len, sub_op, sub_val, saved_vars)
                if err:
                    return err
            return None
        expected_len = substitute_vars(raw_operand, saved_vars)
        if not _is_int(expected_len):
            return f"{path}: len operand must resolve to int, got {expected_len!r}"
        if actual_len != expected_len:
            return f"{path}: len is {actual_len}, expected {expected_len}"
        return None

    operand = substitute_vars(raw_operand, saved_vars)

    if op == "==":
        if not _json_equal(actual, operand):
            return f"{path}: actual {actual!r} != expected {operand!r}"
        return None

    if op == "!=":
        if _json_equal(actual, operand):
            return f"{path}: actual {actual!r} expected != {operand!r}"
        return None

    if op in (">", ">=", "<", "<="):
        comparable = (
            (_is_number(actual) and _is_number(operand))
            or (isinstance(actual, str) and isinstance(operand, str))
        )
        if not comparable:
            return (
                f"{path}: cannot compare actual {actual!r} ({type(actual).__name__}) "
                f"{op} {operand!r} ({type(operand).__name__})"
            )
        cmp_ok = {
            ">": actual > operand,
            ">=": actual >= operand,
            "<": actual < operand,
            "<=": actual <= operand,
        }[op]
        if not cmp_ok:
            return f"{path}: actual {actual!r} failed {op} {operand!r}"
        return None

    if op == "in":
        if isinstance(operand, (list, tuple)):
            found = any(_json_equal(actual, item) for item in operand)
        elif isinstance(operand, str) and isinstance(actual, str):
            found = actual in operand
        elif isinstance(operand, dict):
            found = actual in operand
        else:
            return f"{path}: 'in' requires list/str/dict operand, got {operand!r}"
        if not found:
            return f"{path}: actual {actual!r} not in {operand!r}"
        return None

    if op == "contains":
        if isinstance(actual, str) and isinstance(operand, str):
            ok = operand in actual
        elif isinstance(actual, (list, tuple)):
            ok = any(_json_equal(item, operand) for item in actual)
        elif isinstance(actual, dict):
            ok = operand in actual
        else:
            return (
                f"{path}: 'contains' not applicable to actual {actual!r} "
                f"with operand {operand!r}"
            )
        if not ok:
            return f"{path}: actual {actual!r} does not contain {operand!r}"
        return None

    if op == "matches":
        if not isinstance(actual, str):
            return f"{path}: 'matches' requires string actual, got {actual!r}"
        if not isinstance(operand, str):
            return f"{path}: 'matches' requires string pattern, got {operand!r}"
        try:
            matched = re.search(operand, actual) is not None
        except re.error as exc:
            return f"{path}: invalid regex {operand!r}: {exc}"
        if not matched:
            return f"{path}: actual {actual!r} does not match /{operand}/"
        return None

    if op == "approx":
        if not isinstance(operand, (list, tuple)) or len(operand) != 2:
            return f"{path}: 'approx' requires [value, tolerance], got {operand!r}"
        target, tol = operand[0], operand[1]
        if not (_is_number(actual) and _is_number(target) and _is_number(tol)):
            return (
                f"{path}: 'approx' requires numeric actual/target/tolerance, "
                f"got actual={actual!r}, target={target!r}, tol={tol!r}"
            )
        if not (tol >= 0):
            return f"{path}: 'approx' tolerance must be >= 0, got {tol!r}"
        if not (abs(actual - target) <= tol):
            return f"{path}: actual {actual!r} not within {tol!r} of {target!r}"
        return None

    return f"{path}: unknown expectation operator {op!r}"


def check_expect(
    expect: dict[str, Any],
    data: dict[str, Any],
    saved_vars: dict[str, Any],
) -> list[str]:
    """Evaluate all expectations in ``expect`` against ``data``; return failure messages."""
    failures: list[str] = []
    for path, rule in expect.items():
        ok, actual = resolve_path(data, path)
        if not ok:
            failures.append(f"{path}: missing ({actual}), expected {rule!r}")
            continue
        if isinstance(rule, dict):
            for op, raw_operand in rule.items():
                err = _check_single_op(path, actual, op, raw_operand, saved_vars)
                if err:
                    failures.append(err)
        else:
            err = _check_single_op(path, actual, "==", rule, saved_vars)
            if err:
                failures.append(err)
    return failures


# =============================================================================
# Pure-Python PNG decoder & pixel comparison (all 5 PNG filter types)
# =============================================================================


def _paeth_predictor(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png(path: str | os.PathLike[str]) -> tuple[int, int, int, bytes]:
    """Decode a non-interlaced 8-bit PNG file (RGB, RGBA, or Grayscale).

    Supports all five standard PNG scanline filter types (None, Sub, Up,
    Average, Paeth). Returns ``(width, height, channels, pixel_bytes)``.
    """
    raw_file = Path(path).read_bytes()
    if len(raw_file) < 8 or raw_file[:8] != _PNG_SIGNATURE:
        raise ScenarioError(f"not a valid PNG file: {path}")

    pos = 8
    total_len = len(raw_file)
    width = height = channels = 0
    ihdr_seen = False
    idat_parts: list[bytes] = []

    while pos < total_len:
        if pos + 12 > total_len:
            raise ScenarioError(f"truncated PNG chunk in {path}")
        chunk_len = struct.unpack(">I", raw_file[pos : pos + 4])[0]
        ctype = raw_file[pos + 4 : pos + 8]
        data_start = pos + 8
        data_end = data_start + chunk_len
        crc_end = data_end + 4
        if crc_end > total_len:
            raise ScenarioError(f"truncated PNG chunk {ctype!r} in {path}")
        chunk_data = raw_file[data_start:data_end]
        expected_crc = struct.unpack(">I", raw_file[data_end:crc_end])[0]
        actual_crc = zlib.crc32(ctype + chunk_data) & 0xFFFFFFFF
        if actual_crc != expected_crc:
            raise ScenarioError(f"PNG CRC mismatch in chunk {ctype!r} of {path}")
        pos = crc_end

        if ctype == b"IHDR":
            if chunk_len != 13:
                raise ScenarioError(f"invalid IHDR length {chunk_len} in {path}")
            (
                width,
                height,
                bit_depth,
                color_type,
                compression,
                filter_method,
                interlace,
            ) = struct.unpack(">IIBBBBB", chunk_data)
            if width <= 0 or height <= 0:
                raise ScenarioError(f"invalid PNG dimensions {width}x{height} in {path}")
            if bit_depth != 8:
                raise ScenarioError(f"unsupported PNG bit depth {bit_depth} in {path} (expected 8)")
            if color_type == 2:
                channels = 3
            elif color_type == 6:
                channels = 4
            elif color_type == 0:
                channels = 1
            else:
                raise ScenarioError(
                    f"unsupported PNG color type {color_type} in {path} (expected 8-bit RGB/RGBA/Gray)"
                )
            if compression != 0 or filter_method != 0:
                raise ScenarioError(f"unsupported PNG compression/filter method in {path}")
            if interlace != 0:
                raise ScenarioError(f"interlaced PNG not supported: {path}")
            ihdr_seen = True
        elif ctype == b"IDAT":
            if not ihdr_seen:
                raise ScenarioError(f"IDAT before IHDR in {path}")
            idat_parts.append(chunk_data)
        elif ctype == b"IEND":
            break

    if not ihdr_seen or not idat_parts:
        raise ScenarioError(f"incomplete PNG (missing IHDR or IDAT): {path}")

    try:
        decompressed = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise ScenarioError(f"PNG zlib decompression failed for {path}: {exc}") from exc

    stride = width * channels
    expected_size = height * (1 + stride)
    if len(decompressed) != expected_size:
        raise ScenarioError(
            f"PNG decompressed size mismatch in {path}: got {len(decompressed)}, expected {expected_size}"
        )

    bpp = channels
    prev = bytes(stride)
    pixels = bytearray(height * stride)
    src_off = 0
    dst_off = 0

    for row in range(height):
        ftype = decompressed[src_off]
        src_off += 1
        line = decompressed[src_off : src_off + stride]
        src_off += stride

        if ftype == 0:
            cur = bytearray(line)
        elif ftype == 1:
            cur = bytearray(stride)
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + left) & 0xFF
        elif ftype == 2:
            cur = bytearray(stride)
            for i in range(stride):
                cur[i] = (line[i] + prev[i]) & 0xFF
        elif ftype == 3:
            cur = bytearray(stride)
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            cur = bytearray(stride)
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                up = prev[i]
                up_left = prev[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + _paeth_predictor(left, up, up_left)) & 0xFF
        else:
            raise ScenarioError(f"unsupported PNG filter type {ftype} at row {row} in {path}")

        pixels[dst_off : dst_off + stride] = cur
        dst_off += stride
        prev = cur

    return width, height, channels, bytes(pixels)


def compare_pngs(
    actual_path: str | os.PathLike[str],
    ref_path: str | os.PathLike[str],
) -> float:
    """Return mean absolute per-channel difference as a fraction in ``[0.0, 1.0]``."""
    w1, h1, c1, px1 = decode_png(actual_path)
    w2, h2, c2, px2 = decode_png(ref_path)
    if (w1, h1, c1) != (w2, h2, c2):
        raise ScenarioError(
            f"image geometry mismatch: actual is {w1}x{h1}x{c1}, reference is {w2}x{h2}x{c2}"
        )
    total_abs = sum(map(abs, map(operator.sub, px1, px2)))
    return total_abs / (len(px1) * 255.0)


def image_mean_luma(width: int, height: int, channels: int, pixels: bytes) -> float:
    """Return mean Rec. 601 luma in ``[0.0, 255.0]`` from decoded 8-bit pixel bytes."""
    count = width * height
    if count <= 0:
        return 0.0
    if channels == 1:
        return sum(pixels) / float(count)
    r_sum = sum(pixels[0::channels])
    g_sum = sum(pixels[1::channels])
    b_sum = sum(pixels[2::channels])
    return (0.299 * r_sum + 0.587 * g_sum + 0.114 * b_sum) / float(count)


def png_mean_luma(path: str | os.PathLike[str]) -> float:
    """Decode ``path`` and return its mean luma in ``[0.0, 255.0]``."""
    w, h, ch, px = decode_png(path)
    return image_mean_luma(w, h, ch, px)


def image_pixel_rgb(
    width: int,
    height: int,
    channels: int,
    pixels: bytes,
    x: int,
    y: int,
) -> tuple[int, int, int]:
    """Return ``(r, g, b)`` at ``(x, y)`` from decoded 8-bit pixel bytes."""
    if not (0 <= x < width and 0 <= y < height):
        raise ScenarioError(
            f"pixel ({x}, {y}) out of bounds for {width}x{height} image"
        )
    if channels == 1:
        v = pixels[y * width + x]
        return (v, v, v)
    off = (y * width + x) * channels
    return (pixels[off], pixels[off + 1], pixels[off + 2])


def png_pixel(path: str | os.PathLike[str], x: int, y: int) -> tuple[int, int, int]:
    """Decode ``path`` and return the ``(r, g, b)`` tuple at ``(x, y)``."""
    w, h, ch, px = decode_png(path)
    return image_pixel_rgb(w, h, ch, px, x, y)


def _crop_pixels(
    width: int,
    height: int,
    channels: int,
    pixels: bytes,
    x: int,
    y: int,
    w: int,
    h: int,
) -> bytes:
    """Extract a ``w x h`` rectangular region starting at ``(x, y)``."""
    if x < 0 or y < 0 or w < 1 or h < 1 or x + w > width or y + h > height:
        raise ScenarioError(
            f"region ({x}, {y}, {w}x{h}) out of bounds for {width}x{height} image"
        )
    row_stride = width * channels
    crop_stride = w * channels
    out = bytearray(h * crop_stride)
    dst = 0
    for row in range(y, y + h):
        src = row * row_stride + x * channels
        out[dst : dst + crop_stride] = pixels[src : src + crop_stride]
        dst += crop_stride
    return bytes(out)


def _encode_png(width: int, height: int, channels: int, pixels: bytes) -> bytes:
    """Encode decoded 8-bit Gray/RGB/RGBA pixels to PNG bytes (filter 0)."""
    color_type = {1: 0, 3: 2, 4: 6}.get(channels)
    if color_type is None:
        raise ScenarioError(f"unsupported channel count for PNG encode: {channels}")

    def _chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    stride = width * channels
    raw = bytearray(height * (1 + stride))
    for row in range(height):
        dst = row * (1 + stride)
        raw[dst] = 0
        raw[dst + 1 : dst + 1 + stride] = pixels[row * stride : (row + 1) * stride]
    ihdr = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=6)
    return _PNG_SIGNATURE + _chunk(b"IHDR", ihdr) + _chunk(b"IDAT", idat) + _chunk(b"IEND", b"")


def _compare_region_decoded(
    actual: tuple[int, int, int, bytes],
    ref_path: str | os.PathLike[str],
    x: int,
    y: int,
    w: int,
    h: int,
) -> float:
    """Compare region ``(x, y, w, h)`` of an already-decoded image against ``ref_path``.

    Accepts either a pre-cropped ``w x h`` reference PNG or a full-frame
    ``actual_w x actual_h`` reference PNG (cropping the same rectangle from it).
    """
    w1, h1, c1, px1 = actual
    crop1 = _crop_pixels(w1, h1, c1, px1, x, y, w, h)
    w2, h2, c2, px2 = decode_png(ref_path)
    if c1 != c2:
        raise ScenarioError(
            f"region reference channel mismatch: actual has {c1}, reference has {c2}"
        )
    if (w2, h2) == (w, h):
        crop2 = px2
    elif (w2, h2) == (w1, h1):
        crop2 = _crop_pixels(w2, h2, c2, px2, x, y, w, h)
    else:
        raise ScenarioError(
            f"region reference geometry mismatch: reference is {w2}x{h2}, "
            f"expected crop {w}x{h} or full frame {w1}x{h1}"
        )
    total_abs = sum(map(abs, map(operator.sub, crop1, crop2)))
    return total_abs / (len(crop1) * 255.0)


def compare_png_region(
    actual_path: str | os.PathLike[str],
    ref_path: str | os.PathLike[str],
    x: int,
    y: int,
    w: int,
    h: int,
) -> float:
    """Return mean absolute per-channel difference in ``[0.0, 1.0]`` for region ``(x, y, w, h)``."""
    return _compare_region_decoded(decode_png(actual_path), ref_path, x, y, w, h)


# =============================================================================
# Validation
# =============================================================================


def _validate_expect(expect: Any, loc: str) -> list[str]:
    errors: list[str] = []
    if not isinstance(expect, dict) or not expect:
        return [f"{loc}: 'expect' must be a non-empty object"]

    for path, rule in expect.items():
        if not isinstance(path, str):
            errors.append(f"{loc}: expectation key must be a string, got {path!r}")
            continue
        try:
            parse_path(path)
        except ValueError as exc:
            errors.append(f"{loc}: {exc}")
            continue
        if isinstance(rule, dict):
            if not rule:
                errors.append(f"{loc}.{path}: expectation operator object cannot be empty")
                continue
            for op, operand in rule.items():
                errors.extend(_validate_expect_op(op, operand, f"{loc}.{path}"))
        elif _is_var_ref(rule):
            try:
                parse_path(rule[1:])
            except ValueError as exc:
                errors.append(f"{loc}.{path}: bad variable reference {rule!r}: {exc}")
    return errors


def _validate_expect_op(op: Any, operand: Any, loc: str) -> list[str]:
    errors: list[str] = []
    if op not in EXPECT_OPS:
        return [f"{loc}: unknown expectation operator {op!r}"]

    if _is_var_ref(operand):
        try:
            parse_path(operand[1:])
        except ValueError as exc:
            errors.append(f"{loc}[{op!r}]: bad variable reference {operand!r}: {exc}")
        return errors

    if op == "approx":
        if not isinstance(operand, list) or len(operand) != 2:
            errors.append(f"{loc}['approx']: must be [value, tolerance]")
        else:
            val, tol = operand
            if not (_is_number(val) or _is_var_ref(val)):
                errors.append(f"{loc}['approx'][0]: target must be numeric or $var")
            if not (_is_number(tol) or _is_var_ref(tol)):
                errors.append(f"{loc}['approx'][1]: tolerance must be numeric or $var")
            elif _is_number(tol) and not (tol >= 0):
                errors.append(f"{loc}['approx'][1]: tolerance must be >= 0")
    elif op == "matches":
        if not isinstance(operand, str):
            errors.append(f"{loc}['matches']: pattern must be a string")
        else:
            try:
                re.compile(operand)
            except re.error as exc:
                errors.append(f"{loc}['matches']: invalid regex {operand!r}: {exc}")
    elif op == "in":
        if not isinstance(operand, (list, str, dict)):
            errors.append(f"{loc}['in']: operand must be a list, string, or object")
    elif op == "len":
        if isinstance(operand, dict):
            if not operand:
                errors.append(f"{loc}['len']: nested operator object cannot be empty")
            for sub_op, sub_val in operand.items():
                if sub_op == "len":
                    errors.append(f"{loc}['len']: cannot nest 'len' inside 'len'")
                else:
                    errors.extend(_validate_expect_op(sub_op, sub_val, f"{loc}['len']"))
        elif not _is_int(operand) or operand < 0:
            errors.append(f"{loc}['len']: operand must be a non-negative int or operator object")
    elif op in (">", ">=", "<", "<="):
        if not (_is_number(operand) or isinstance(operand, str)):
            errors.append(f"{loc}[{op!r}]: operand must be a number, string, or $var")
    return errors


def _validate_save(save: Any, loc: str) -> list[str]:
    errors: list[str] = []
    if not isinstance(save, dict) or not save:
        return [f"{loc}: 'save' must be a non-empty object"]
    for var_name, path in save.items():
        if not isinstance(var_name, str) or not _IDENT_RE.match(var_name):
            errors.append(f"{loc}.save: invalid variable name {var_name!r}")
        if not isinstance(path, str):
            errors.append(f"{loc}.save.{var_name}: path must be a string")
        else:
            try:
                parse_path(path)
            except ValueError as exc:
                errors.append(f"{loc}.save.{var_name}: {exc}")
    return errors


def _validate_common_step_fields(
    step: dict[str, Any],
    loc: str,
    allowed_keys: set[str],
    *,
    allow_expect: bool = False,
    allow_save: bool = False,
    allow_errors: bool = False,
    allow_timeout: bool = False,
) -> list[str]:
    errors: list[str] = []
    full_allowed = set(allowed_keys) | {"label", "continue_on_fail"}
    if allow_expect:
        full_allowed.add("expect")
    if allow_save:
        full_allowed.add("save")
    if allow_errors:
        full_allowed |= {"allow_error", "expect_error"}
    if allow_timeout:
        full_allowed.add("timeout_ms")

    for k in step:
        if k not in full_allowed:
            errors.append(f"{loc}: unexpected field {k!r}")

    if "label" in step and not isinstance(step["label"], str):
        errors.append(f"{loc}: 'label' must be a string")
    if "continue_on_fail" in step and not isinstance(step["continue_on_fail"], bool):
        errors.append(f"{loc}: 'continue_on_fail' must be a boolean")
    if allow_expect and "expect" in step:
        errors.extend(_validate_expect(step["expect"], f"{loc}.expect"))
    if allow_save and "save" in step:
        errors.extend(_validate_save(step["save"], loc))
    if allow_errors:
        if "allow_error" in step and not isinstance(step["allow_error"], bool):
            errors.append(f"{loc}: 'allow_error' must be a boolean")
        if "expect_error" in step and (
            not isinstance(step["expect_error"], str) or not step["expect_error"]
        ):
            errors.append(f"{loc}: 'expect_error' must be a non-empty string")
    if allow_timeout and "timeout_ms" in step:
        if not _is_number(step["timeout_ms"]) or not (step["timeout_ms"] > 0):
            errors.append(f"{loc}: 'timeout_ms' must be a positive number")
    return errors


def _validate_cmd_args(args_val: Any, loc: str) -> list[str]:
    if not isinstance(args_val, dict):
        return [f"{loc}: must be an object"]
    errors: list[str] = []
    for rk in _RESERVED_WIRE_KEYS:
        if rk in args_val:
            errors.append(f"{loc}: reserved wire field {rk!r} is not allowed in args")
    return errors


def _validate_addr(addr: Any, loc: str) -> list[str]:
    if _is_int(addr):
        if addr < 0:
            return [f"{loc}: address must be >= 0"]
        return []
    if isinstance(addr, str) and addr.strip():
        return []
    return [f"{loc}: 'addr' must be a non-empty string or non-negative integer"]


def _val_cmd(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"cmd", "args"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
        allow_timeout=True,
    )
    if not isinstance(step["cmd"], str) or not step["cmd"].strip():
        errors.append(f"{loc}: 'cmd' must be a non-empty string")
    if "args" in step:
        errors.extend(_validate_cmd_args(step["args"], f"{loc}.args"))
    return errors


def _val_wait(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"wait", "allow_timeout"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    if "allow_timeout" in step and not isinstance(step["allow_timeout"], bool):
        errors.append(f"{loc}: 'allow_timeout' must be a boolean")
    cfg = step["wait"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'wait' must be an object")
        return errors
    allowed = set(_WAIT_KEYS) | {"timeout_ms"}
    for k in cfg:
        if k not in allowed:
            errors.append(f"{loc}.wait: unexpected field {k!r}")
    present = [k for k in _WAIT_KEYS if k in cfg]
    if len(present) != 1:
        errors.append(
            f"{loc}.wait: must specify exactly one of {', '.join(_WAIT_KEYS)}"
        )
    else:
        val = cfg[present[0]]
        if not (_is_var_ref(val) or (_is_int(val) and val >= 0)):
            errors.append(f"{loc}.wait.{present[0]}: must be a non-negative integer or $var")
    if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
        errors.append(f"{loc}.wait.timeout_ms: must be a positive number")
    return errors


def _val_step(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"step"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    cfg = step["step"]
    if isinstance(cfg, dict):
        for k in cfg:
            if k not in ("ticks", "timeout_ms"):
                errors.append(f"{loc}.step: unexpected field {k!r}")
        ticks = cfg.get("ticks", 1)
        if not (_is_var_ref(ticks) or (_is_int(ticks) and ticks >= 1)):
            errors.append(f"{loc}.step.ticks: must be an integer >= 1 or $var")
        if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
            errors.append(f"{loc}.step.timeout_ms: must be a positive number")
    elif not (_is_var_ref(cfg) or (_is_int(cfg) and cfg >= 1)):
        errors.append(f"{loc}: 'step' must be an integer >= 1, $var, or object")
    return errors


def _val_pause(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"pause"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    cfg = step["pause"]
    if isinstance(cfg, dict):
        for k in cfg:
            if k != "timeout_ms":
                errors.append(f"{loc}.pause: unexpected field {k!r}")
        if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
            errors.append(f"{loc}.pause.timeout_ms: must be a positive number")
    elif cfg is not True:
        errors.append(f"{loc}: 'pause' must be true or an object")
    return errors


def _val_resume(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"resume"},
        allow_expect=True,
        allow_save=True,
    )
    cfg = step["resume"]
    if isinstance(cfg, dict):
        if cfg:
            errors.append(f"{loc}.resume: unexpected fields {list(cfg)}")
    elif cfg is not True:
        errors.append(f"{loc}: 'resume' must be true or an empty object")
    return errors


def _val_press(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"press", "ticks", "delay", "wait", "append"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    btns = step["press"]
    if isinstance(btns, str):
        if not btns.strip():
            errors.append(f"{loc}: 'press' button string cannot be empty")
    elif isinstance(btns, list) and btns:
        for i, b in enumerate(btns):
            if not isinstance(b, str) or not b.strip():
                errors.append(f"{loc}.press[{i}]: button must be a non-empty string")
    else:
        errors.append(f"{loc}: 'press' must be a non-empty string or list of button strings")
    if "ticks" in step and not (_is_var_ref(step["ticks"]) or (_is_int(step["ticks"]) and step["ticks"] >= 1)):
        errors.append(f"{loc}: 'ticks' must be an integer >= 1")
    if "delay" in step and not (_is_var_ref(step["delay"]) or (_is_int(step["delay"]) and step["delay"] >= 0)):
        errors.append(f"{loc}: 'delay' must be an integer >= 0")
    if "wait" in step and not isinstance(step["wait"], bool):
        errors.append(f"{loc}: 'wait' must be a boolean")
    if "append" in step and not isinstance(step["append"], bool):
        errors.append(f"{loc}: 'append' must be a boolean")
    return errors


def _val_tap(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"tap", "ticks", "gap", "wait", "append"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    seq = step["tap"]
    if not isinstance(seq, list) or not seq:
        errors.append(f"{loc}: 'tap' must be a non-empty list of buttons/entries")
    else:
        for i, item in enumerate(seq):
            if isinstance(item, str):
                if not item.strip():
                    errors.append(f"{loc}.tap[{i}]: button string cannot be empty")
            elif isinstance(item, list) and item:
                if not all(isinstance(b, str) and b.strip() for b in item):
                    errors.append(f"{loc}.tap[{i}]: buttons must be non-empty strings")
            elif isinstance(item, dict):
                for k in item:
                    if k not in ("buttons", "ticks", "gap"):
                        errors.append(f"{loc}.tap[{i}]: unexpected field {k!r}")
                b = item.get("buttons")
                valid_b = (isinstance(b, str) and bool(b.strip())) or (
                    isinstance(b, list) and bool(b) and all(isinstance(x, str) and x.strip() for x in b)
                )
                if not valid_b:
                    errors.append(f"{loc}.tap[{i}].buttons: must be non-empty string or list of strings")
                if "ticks" in item and (not _is_int(item["ticks"]) or item["ticks"] < 1):
                    errors.append(f"{loc}.tap[{i}].ticks: must be int >= 1")
                if "gap" in item and (not _is_int(item["gap"]) or item["gap"] < 0):
                    errors.append(f"{loc}.tap[{i}].gap: must be int >= 0")
            else:
                errors.append(f"{loc}.tap[{i}]: expected button string, list, or object")
    if "ticks" in step and (not _is_int(step["ticks"]) or step["ticks"] < 1):
        errors.append(f"{loc}: 'ticks' must be an integer >= 1")
    if "gap" in step and (not _is_int(step["gap"]) or step["gap"] < 0):
        errors.append(f"{loc}: 'gap' must be an integer >= 0")
    if "wait" in step and not isinstance(step["wait"], bool):
        errors.append(f"{loc}: 'wait' must be a boolean")
    if "append" in step and not isinstance(step["append"], bool):
        errors.append(f"{loc}: 'append' must be a boolean")
    return errors


def _val_pad(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"pad", "append"},
        allow_expect=True,
        allow_save=True,
    )
    cfg = step["pad"]
    if isinstance(cfg, dict):
        for k in cfg:
            if k not in ("script", "append"):
                errors.append(f"{loc}.pad: unexpected field {k!r}")
        if not isinstance(cfg.get("script"), str) or not cfg["script"].strip():
            errors.append(f"{loc}.pad.script: must be a non-empty string")
        if "append" in cfg and not isinstance(cfg["append"], bool):
            errors.append(f"{loc}.pad.append: must be a boolean")
    elif not isinstance(cfg, str) or not cfg.strip():
        errors.append(f"{loc}: 'pad' must be a non-empty script string or object")
    if "append" in step and not isinstance(step["append"], bool):
        errors.append(f"{loc}: 'append' must be a boolean")
    return errors


def _val_compare(cmp_cfg: Any, loc: str) -> list[str]:
    errors: list[str] = []
    if not isinstance(cmp_cfg, dict):
        return [f"{loc}: 'compare' must be an object"]
    for k in cmp_cfg:
        if k not in ("to", "max_diff", "update"):
            errors.append(f"{loc}: unexpected field {k!r}")
    if not isinstance(cmp_cfg.get("to"), str) or not cmp_cfg["to"].strip():
        errors.append(f"{loc}.to: must be a non-empty path string")
    if "max_diff" in cmp_cfg:
        md = cmp_cfg["max_diff"]
        if not _is_number(md) or not (0 <= md <= 1):
            errors.append(f"{loc}.max_diff: must be a number between 0 and 1")
    if "update" in cmp_cfg and not isinstance(cmp_cfg["update"], bool):
        errors.append(f"{loc}.update: must be a boolean")
    return errors


def _val_shot_size(val: Any, loc: str) -> list[str]:
    if _is_var_ref(val):
        try:
            parse_path(val[1:])
        except ValueError as exc:
            return [f"{loc}: bad variable reference {val!r}: {exc}"]
        return []
    if isinstance(val, str):
        if _has_template_var(val) or _SIZE_STR_RE.fullmatch(val.strip()):
            return []
        return [f"{loc}: must be [w, h] or \"WxH\" string, got {val!r}"]
    if isinstance(val, list) and len(val) == 2:
        errs: list[str] = []
        for idx, dim in enumerate(val):
            if _is_var_ref(dim):
                try:
                    parse_path(dim[1:])
                except ValueError as exc:
                    errs.append(f"{loc}[{idx}]: bad variable reference {dim!r}: {exc}")
            elif not _is_int(dim) or dim < 1:
                errs.append(f"{loc}[{idx}]: must be an integer >= 1 or $var")
        return errs
    return [f"{loc}: must be [w, h], \"WxH\" string, or $var"]


def _val_shot_retry(val: Any, loc: str) -> list[str]:
    if not isinstance(val, dict):
        return [f"{loc}: 'retry' must be an object"]
    errs: list[str] = []
    for k in val:
        if k not in ("times", "wait_frames"):
            errs.append(f"{loc}: unexpected field {k!r}")
    if "times" in val and not (_is_var_ref(val["times"]) or (_is_int(val["times"]) and val["times"] >= 0)):
        errs.append(f"{loc}.times: must be an integer >= 0 or $var")
    if "wait_frames" in val and not (
        _is_var_ref(val["wait_frames"]) or (_is_int(val["wait_frames"]) and val["wait_frames"] >= 0)
    ):
        errs.append(f"{loc}.wait_frames: must be an integer >= 0 or $var")
    return errs


def _val_shot_pixel_one(probe: Any, loc: str) -> list[str]:
    if not isinstance(probe, dict):
        return [f"{loc}: pixel probe must be an object"]
    errs: list[str] = []
    for k in probe:
        if k not in ("x", "y", "rgb", "tol"):
            errs.append(f"{loc}: unexpected field {k!r}")
    for axis in ("x", "y"):
        v = probe.get(axis)
        if not (_is_var_ref(v) or (_is_int(v) and v >= 0)):
            errs.append(f"{loc}.{axis}: must be an integer >= 0 or $var")
    rgb = probe.get("rgb")
    if _is_var_ref(rgb):
        try:
            parse_path(rgb[1:])
        except ValueError as exc:
            errs.append(f"{loc}.rgb: bad variable reference {rgb!r}: {exc}")
    elif isinstance(rgb, list) and len(rgb) == 3:
        for i, ch in enumerate(rgb):
            if not (_is_var_ref(ch) or (_is_int(ch) and 0 <= ch <= 255)):
                errs.append(f"{loc}.rgb[{i}]: must be an integer in 0..255 or $var")
    else:
        errs.append(f"{loc}.rgb: must be [r, g, b] or $var")
    if "tol" in probe:
        tol = probe["tol"]
        if not (_is_var_ref(tol) or (_is_number(tol) and tol >= 0)):
            errs.append(f"{loc}.tol: must be a non-negative number or $var")
    return errs


def _val_shot_region_one(reg: Any, loc: str) -> list[str]:
    if not isinstance(reg, dict):
        return [f"{loc}: region must be an object"]
    errs: list[str] = []
    allowed = {"x", "y", "w", "h", "rect", "to", "max_diff", "tol", "update"}
    for k in reg:
        if k not in allowed:
            errs.append(f"{loc}: unexpected field {k!r}")
    has_rect = "rect" in reg
    has_xywh = any(k in reg for k in ("x", "y", "w", "h"))
    if has_rect and has_xywh:
        errs.append(f"{loc}: use either 'rect' or 'x'/'y'/'w'/'h', not both")
    elif has_rect:
        rect = reg["rect"]
        if _is_var_ref(rect):
            try:
                parse_path(rect[1:])
            except ValueError as exc:
                errs.append(f"{loc}.rect: bad variable reference {rect!r}: {exc}")
        elif isinstance(rect, list) and len(rect) == 4:
            for i, (field, min_v) in enumerate((("x", 0), ("y", 0), ("w", 1), ("h", 1))):
                v = rect[i]
                if not (_is_var_ref(v) or (_is_int(v) and v >= min_v)):
                    errs.append(f"{loc}.rect[{i}] ({field}): must be an integer >= {min_v} or $var")
        else:
            errs.append(f"{loc}.rect: must be [x, y, w, h] or $var")
    else:
        for field, min_v in (("x", 0), ("y", 0), ("w", 1), ("h", 1)):
            v = reg.get(field)
            if not (_is_var_ref(v) or (_is_int(v) and v >= min_v)):
                errs.append(f"{loc}.{field}: must be an integer >= {min_v} or $var")

    if not isinstance(reg.get("to"), str) or not reg["to"].strip():
        errs.append(f"{loc}.to: must be a non-empty path string")
    if "max_diff" in reg and "tol" in reg:
        errs.append(f"{loc}: specify at most one of 'max_diff' or 'tol'")
    for tk in ("max_diff", "tol"):
        if tk in reg:
            tv = reg[tk]
            if not (_is_var_ref(tv) or (_is_number(tv) and 0 <= tv <= 1)):
                errs.append(f"{loc}.{tk}: must be a number between 0 and 1 or $var")
    if "update" in reg and not isinstance(reg["update"], bool):
        errs.append(f"{loc}.update: must be a boolean")
    return errs


def _val_shot_assertions(container: dict[str, Any], loc: str) -> list[str]:
    errs: list[str] = []
    if "expect_brightness" in container:
        eb = container["expect_brightness"]
        if isinstance(eb, dict):
            if not eb:
                errs.append(f"{loc}.expect_brightness: operator object cannot be empty")
            for op, operand in eb.items():
                errs.extend(_validate_expect_op(op, operand, f"{loc}.expect_brightness"))
        elif not (_is_number(eb) or _is_var_ref(eb)):
            errs.append(f"{loc}.expect_brightness: must be an operator object, number, or $var")
    if "not_black" in container:
        nb = container["not_black"]
        if not (isinstance(nb, bool) or _is_var_ref(nb) or (_is_number(nb) and nb >= 0)):
            errs.append(f"{loc}.not_black: must be a boolean, non-negative number, or $var")
    if "retry" in container:
        errs.extend(_val_shot_retry(container["retry"], f"{loc}.retry"))
    if "size" in container:
        errs.extend(_val_shot_size(container["size"], f"{loc}.size"))
    if "pixel" in container:
        px = container["pixel"]
        if isinstance(px, list):
            if not px:
                errs.append(f"{loc}.pixel: list cannot be empty")
            for i, item in enumerate(px):
                errs.extend(_val_shot_pixel_one(item, f"{loc}.pixel[{i}]"))
        else:
            errs.extend(_val_shot_pixel_one(px, f"{loc}.pixel"))
    if "region" in container:
        rg = container["region"]
        if isinstance(rg, list):
            if not rg:
                errs.append(f"{loc}.region: list cannot be empty")
            for i, item in enumerate(rg):
                errs.extend(_val_shot_region_one(item, f"{loc}.region[{i}]"))
        else:
            errs.extend(_val_shot_region_one(rg, f"{loc}.region"))
    return errs


_SHOT_ASSERTION_KEYS = frozenset(
    {"expect_brightness", "not_black", "retry", "size", "pixel", "region"}
)


def _val_shot(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"shot", "compare", "keep_bmp"} | set(_SHOT_ASSERTION_KEYS),
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    cfg = step["shot"]
    name: Any = cfg
    if isinstance(cfg, dict):
        allowed_inner = {"name", "compare", "timeout_ms", "keep_bmp"} | set(_SHOT_ASSERTION_KEYS)
        for k in cfg:
            if k not in allowed_inner:
                errors.append(f"{loc}.shot: unexpected field {k!r}")
        name = cfg.get("name")
        if "compare" in cfg:
            errors.extend(_val_compare(cfg["compare"], f"{loc}.shot.compare"))
        if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
            errors.append(f"{loc}.shot.timeout_ms: must be a positive number")
        if "keep_bmp" in cfg and not isinstance(cfg["keep_bmp"], bool):
            errors.append(f"{loc}.shot.keep_bmp: must be a boolean")
        errors.extend(_val_shot_assertions(cfg, f"{loc}.shot"))

    if not isinstance(name, str) or not name.strip():
        errors.append(f"{loc}: shot name must be a non-empty string")
    elif not _is_var_ref(name) and (".." in Path(name).parts or os.path.isabs(name)):
        errors.append(f"{loc}: shot name must be a relative name without '..': {name!r}")

    if "compare" in step:
        errors.extend(_val_compare(step["compare"], f"{loc}.compare"))
    if "keep_bmp" in step and not isinstance(step["keep_bmp"], bool):
        errors.append(f"{loc}: 'keep_bmp' must be a boolean")
    errors.extend(_val_shot_assertions(step, loc))
    return errors


def _val_record(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"record"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    cfg = step["record"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'record' must be an object")
        return errors
    allowed = {"name", "frames", "every", "out", "mp4", "fps", "timeout_ms"}
    for k in cfg:
        if k not in allowed:
            errors.append(f"{loc}.record: unexpected field {k!r}")
    frames = cfg.get("frames")
    if not (_is_var_ref(frames) or (_is_int(frames) and frames >= 1)):
        errors.append(f"{loc}.record.frames: must be an integer >= 1 or $var")
    if "every" in cfg:
        ev = cfg["every"]
        if not (_is_var_ref(ev) or (_is_int(ev) and ev >= 1)):
            errors.append(f"{loc}.record.every: must be an integer >= 1 or $var")
    if "mp4" in cfg and not (isinstance(cfg["mp4"], bool) or _is_var_ref(cfg["mp4"])):
        errors.append(f"{loc}.record.mp4: must be a boolean or $var")
    if "fps" in cfg and cfg["fps"] is not None:
        fps = cfg["fps"]
        if not (_is_var_ref(fps) or (_is_number(fps) and fps > 0)):
            errors.append(f"{loc}.record.fps: must be a positive number or $var")
    if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
        errors.append(f"{loc}.record.timeout_ms: must be a positive number")
    for pk in ("name", "out"):
        if pk in cfg:
            pv = cfg[pk]
            if not isinstance(pv, str) or not pv.strip():
                errors.append(f"{loc}.record.{pk}: must be a non-empty string")
            elif not _is_var_ref(pv) and (".." in Path(pv).parts or os.path.isabs(pv)):
                errors.append(f"{loc}.record.{pk}: must be a relative path without '..': {pv!r}")
    return errors


def _val_until(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"until", "every_ms"},
        allow_expect=True,
        allow_save=True,
        allow_timeout=True,
    )
    if "every_ms" in step and (not _is_number(step["every_ms"]) or step["every_ms"] <= 0):
        errors.append(f"{loc}: 'every_ms' must be a positive number")
    cfg = step["until"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'until' must be an object")
        return errors
    for k in cfg:
        if k not in ("cmd", "args", "expect", "allow_error", "timeout_ms"):
            errors.append(f"{loc}.until: unexpected field {k!r}")
    if not isinstance(cfg.get("cmd"), str) or not cfg["cmd"].strip():
        errors.append(f"{loc}.until.cmd: must be a non-empty string")
    if "args" in cfg:
        errors.extend(_validate_cmd_args(cfg["args"], f"{loc}.until.args"))
    if "allow_error" in cfg and not isinstance(cfg["allow_error"], bool):
        errors.append(f"{loc}.until.allow_error: must be a boolean")
    if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
        errors.append(f"{loc}.until.timeout_ms: must be a positive number")
    has_inner = "expect" in cfg
    has_outer = "expect" in step
    if has_inner:
        errors.extend(_validate_expect(cfg["expect"], f"{loc}.until.expect"))
    if not has_inner and not has_outer:
        errors.append(f"{loc}: 'until' requires an 'expect' object")
    return errors


def _val_peek(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"peek"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
    )
    cfg = step["peek"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'peek' must be an object")
        return errors
    for k in cfg:
        if k not in ("addr", "type", "count", "endian"):
            errors.append(f"{loc}.peek: unexpected field {k!r}")
    errors.extend(_validate_addr(cfg.get("addr"), f"{loc}.peek"))
    if cfg.get("type") not in PEEK_TYPES:
        errors.append(f"{loc}.peek.type: must be one of {sorted(PEEK_TYPES)}")
    if "count" in cfg and not (_is_var_ref(cfg["count"]) or (_is_int(cfg["count"]) and cfg["count"] >= 1)):
        errors.append(f"{loc}.peek.count: must be an integer >= 1")
    if "endian" in cfg and cfg["endian"] not in ("big", "little"):
        errors.append(f"{loc}.peek.endian: must be 'big' or 'little'")
    return errors


def _val_poke(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"poke"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
        allow_timeout=True,
    )
    cfg = step["poke"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'poke' must be an object")
        return errors
    for k in cfg:
        if k not in ("addr", "type", "values", "value", "endian", "timeout_ms"):
            errors.append(f"{loc}.poke: unexpected field {k!r}")
    errors.extend(_validate_addr(cfg.get("addr"), f"{loc}.poke"))
    if cfg.get("type") not in PEEK_TYPES:
        errors.append(f"{loc}.poke.type: must be one of {sorted(PEEK_TYPES)}")
    if "values" not in cfg and "value" not in cfg:
        errors.append(f"{loc}.poke: requires 'values' (or 'value')")
    if "endian" in cfg and cfg["endian"] not in ("big", "little"):
        errors.append(f"{loc}.poke.endian: must be 'big' or 'little'")
    if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
        errors.append(f"{loc}.poke.timeout_ms: must be a positive number")
    return errors


def _val_mem(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"mem"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
        allow_timeout=True,
    )
    cfg = step["mem"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'mem' must be an object")
        return errors
    for k in cfg:
        if k not in ("addr", "len", "hex", "timeout_ms"):
            errors.append(f"{loc}.mem: unexpected field {k!r}")
    errors.extend(_validate_addr(cfg.get("addr"), f"{loc}.mem"))
    has_len = "len" in cfg
    has_hex = "hex" in cfg
    if has_len == has_hex:
        errors.append(f"{loc}.mem: must specify exactly one of 'len' (read) or 'hex' (write)")
    elif has_len:
        length = cfg["len"]
        if not (_is_var_ref(length) or (_is_int(length) and 1 <= length <= 65536)):
            errors.append(f"{loc}.mem.len: must be an integer between 1 and 65536")
    else:
        hx = cfg["hex"]
        if not isinstance(hx, str) or not hx:
            errors.append(f"{loc}.mem.hex: must be a non-empty hex string")
        elif not _is_var_ref(hx):
            clean = hx.replace(" ", "")
            if len(clean) % 2 != 0 or not _HEX_RE.match(clean):
                errors.append(f"{loc}.mem.hex: must contain an even number of hex digits")
    if "timeout_ms" in cfg and (not _is_number(cfg["timeout_ms"]) or cfg["timeout_ms"] <= 0):
        errors.append(f"{loc}.mem.timeout_ms: must be a positive number")
    return errors


def _val_set(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"set"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
    )
    cfg = step["set"]
    if not isinstance(cfg, dict) or not cfg:
        errors.append(f"{loc}: 'set' must be a non-empty object of setting: value")
        return errors
    for k, v in cfg.items():
        if not isinstance(k, str) or not k.strip():
            errors.append(f"{loc}.set: setting name must be a non-empty string")
        if not (_is_number(v) or isinstance(v, str)):
            errors.append(f"{loc}.set.{k}: value must be a number or string")
    return errors


def _val_var(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"var"},
        allow_expect=True,
        allow_save=True,
        allow_errors=True,
    )
    cfg = step["var"]
    if not isinstance(cfg, dict) or not cfg:
        errors.append(f"{loc}: 'var' must be a non-empty object of name: int")
        return errors
    for k, v in cfg.items():
        if not isinstance(k, str) or not k.strip():
            errors.append(f"{loc}.var: variable name must be a non-empty string")
        if not (_is_int(v) or _is_var_ref(v)):
            errors.append(f"{loc}.var.{k}: value must be an integer or $var")
    return errors


def _val_log(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(
        step,
        loc,
        {"log", "text", "pattern", "since_start", "since_last", "since", "max"},
        allow_expect=True,
        allow_save=True,
    )
    mode = step["log"]
    if mode not in ("contains", "not_contains", "regex", "mark"):
        errors.append(f"{loc}: 'log' must be one of 'contains', 'not_contains', 'regex', 'mark'")
    elif mode in ("contains", "not_contains"):
        if not isinstance(step.get("text"), str) or not step["text"]:
            errors.append(f"{loc}: 'log' {mode!r} requires non-empty 'text'")
    elif mode == "regex":
        pat = step.get("pattern", step.get("text"))
        if not isinstance(pat, str) or not pat:
            errors.append(f"{loc}: 'log' 'regex' requires non-empty 'pattern' (or 'text')")
        elif not _is_var_ref(pat):
            try:
                re.compile(pat)
            except re.error as exc:
                errors.append(f"{loc}: invalid regex {pat!r}: {exc}")

    if "since_start" in step and not isinstance(step["since_start"], bool):
        errors.append(f"{loc}: 'since_start' must be a boolean")
    if "since_last" in step and not isinstance(step["since_last"], bool):
        errors.append(f"{loc}: 'since_last' must be a boolean")
    if "since" in step and not (_is_var_ref(step["since"]) or (_is_int(step["since"]) and step["since"] >= 0)):
        errors.append(f"{loc}: 'since' must be a non-negative integer or $var")
    if step.get("since_start") and step.get("since_last"):
        errors.append(f"{loc}: cannot set both 'since_start' and 'since_last'")
    if "since" in step and (step.get("since_start") or step.get("since_last")):
        errors.append(f"{loc}: cannot combine 'since' with 'since_start'/'since_last'")
    if "max" in step and (not _is_int(step["max"]) or step["max"] < 1):
        errors.append(f"{loc}: 'max' must be an integer >= 1")
    return errors


def _val_sleep_ms(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(step, loc, {"sleep_ms"})
    ms = step["sleep_ms"]
    if not (_is_var_ref(ms) or (_is_number(ms) and ms >= 0)):
        errors.append(f"{loc}: 'sleep_ms' must be a non-negative number or $var")
    return errors


def _val_repeat(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(step, loc, {"repeat"})
    cfg = step["repeat"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'repeat' must be an object")
        return errors
    for k in cfg:
        if k not in ("times", "steps", "as"):
            errors.append(f"{loc}.repeat: unexpected field {k!r}")
    times = cfg.get("times")
    if not (_is_var_ref(times) or (_is_int(times) and times >= 0)):
        errors.append(f"{loc}.repeat.times: must be a non-negative integer or $var")
    if "as" in cfg and (not isinstance(cfg["as"], str) or not _IDENT_RE.match(cfg["as"])):
        errors.append(f"{loc}.repeat.as: must be a valid variable identifier")
    substeps = cfg.get("steps")
    if not isinstance(substeps, list) or not substeps:
        errors.append(f"{loc}.repeat.steps: must be a non-empty list of steps")
    else:
        for i, sub in enumerate(substeps):
            errors.extend(_validate_step(sub, f"{loc}.repeat.steps[{i}]"))
    return errors


def _val_if(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(step, loc, {"if", "then", "else"})
    cond = step["if"]
    if not isinstance(cond, dict):
        errors.append(f"{loc}: 'if' must be an object")
    else:
        for k in cond:
            if k not in ("cmd", "args", "expect", "allow_error", "save", "timeout_ms"):
                errors.append(f"{loc}.if: unexpected field {k!r}")
        if "cmd" not in cond and "expect" not in cond:
            errors.append(f"{loc}.if: must contain 'cmd' and/or 'expect'")
        if "cmd" in cond and (not isinstance(cond["cmd"], str) or not cond["cmd"].strip()):
            errors.append(f"{loc}.if.cmd: must be a non-empty string")
        if "args" in cond:
            errors.extend(_validate_cmd_args(cond["args"], f"{loc}.if.args"))
        if "expect" in cond:
            errors.extend(_validate_expect(cond["expect"], f"{loc}.if.expect"))
        if "allow_error" in cond and not isinstance(cond["allow_error"], bool):
            errors.append(f"{loc}.if.allow_error: must be a boolean")
        if "save" in cond:
            errors.extend(_validate_save(cond["save"], f"{loc}.if"))
        if "timeout_ms" in cond and (not _is_number(cond["timeout_ms"]) or cond["timeout_ms"] <= 0):
            errors.append(f"{loc}.if.timeout_ms: must be a positive number")

    if "then" not in step or not isinstance(step["then"], list):
        errors.append(f"{loc}: 'if' requires a 'then' list of steps")
    else:
        for i, sub in enumerate(step["then"]):
            errors.extend(_validate_step(sub, f"{loc}.then[{i}]"))

    if "else" in step:
        if not isinstance(step["else"], list):
            errors.append(f"{loc}: 'else' must be a list of steps")
        else:
            for i, sub in enumerate(step["else"]):
                errors.extend(_validate_step(sub, f"{loc}.else[{i}]"))
    return errors


def _val_comment(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(step, loc, {"comment"})
    if not isinstance(step["comment"], str):
        errors.append(f"{loc}: 'comment' must be a string")
    return errors


def _val_key(step: dict[str, Any], loc: str) -> list[str]:
    return input_inject.val_key_step(step, loc, _validate_common_step_fields)


def _val_xpad(step: dict[str, Any], loc: str) -> list[str]:
    return input_inject.val_xpad_step(step, loc, _validate_common_step_fields)


def _val_snapshot(step: dict[str, Any], loc: str) -> list[str]:
    errors = _validate_common_step_fields(step, loc, {"snapshot"}, allow_expect=True, allow_save=True)
    cfg = step["snapshot"]
    if not isinstance(cfg, dict):
        errors.append(f"{loc}: 'snapshot' must be an object (e.g. {{\"load\": \"NAME\"}})")
        return errors
    allowed = {"load", "save", "game", "notes", "settle_frames", "timeout", "pos", "root"}
    for k in cfg:
        if k not in allowed:
            errors.append(f"{loc}.snapshot: unexpected field {k!r}")
    has_load = "load" in cfg
    has_save = "save" in cfg
    if has_load == has_save:
        errors.append(f"{loc}.snapshot: specify exactly one of 'load' or 'save'")
    if has_load and (not isinstance(cfg["load"], str) or not cfg["load"].strip()):
        errors.append(f"{loc}.snapshot.load: must be a non-empty string")
    if has_save and (not isinstance(cfg["save"], str) or not cfg["save"].strip()):
        errors.append(f"{loc}.snapshot.save: must be a non-empty string")
    if "game" in cfg and (not isinstance(cfg["game"], str) or cfg["game"].lower() not in ("gow1", "gow2")):
        errors.append(f"{loc}.snapshot.game: must be 'gow1' or 'gow2'")
    if "notes" in cfg and not isinstance(cfg["notes"], str):
        errors.append(f"{loc}.snapshot.notes: must be a string")
    if "settle_frames" in cfg and (not _is_int(cfg["settle_frames"]) or cfg["settle_frames"] < 0):
        errors.append(f"{loc}.snapshot.settle_frames: must be an integer >= 0")
    if "timeout" in cfg and (not _is_number(cfg["timeout"]) or cfg["timeout"] <= 0):
        errors.append(f"{loc}.snapshot.timeout: must be a positive number")
    if "pos" in cfg:
        pos = cfg["pos"]
        if not isinstance(pos, list) or len(pos) != 3 or not all(_is_number(v) for v in pos):
            errors.append(f"{loc}.snapshot.pos: must be [x, y, z] numbers")
    if "root" in cfg and (not isinstance(cfg["root"], str) or not cfg["root"].strip()):
        errors.append(f"{loc}.snapshot.root: must be a non-empty string")
    return errors


_STEP_VALIDATORS: dict[str, StepValidator] = {
    "cmd": _val_cmd,
    "wait": _val_wait,
    "step": _val_step,
    "pause": _val_pause,
    "resume": _val_resume,
    "press": _val_press,
    "tap": _val_tap,
    "pad": _val_pad,
    "key": _val_key,
    "xpad": _val_xpad,
    "shot": _val_shot,
    "record": _val_record,
    "until": _val_until,
    "peek": _val_peek,
    "poke": _val_poke,
    "mem": _val_mem,
    "set": _val_set,
    "var": _val_var,
    "log": _val_log,
    "sleep_ms": _val_sleep_ms,
    "repeat": _val_repeat,
    "if": _val_if,
    "comment": _val_comment,
    "snapshot": _val_snapshot,
}

STEP_KINDS = frozenset(_STEP_VALIDATORS.keys())


def _identify_step_kind(step: dict[str, Any]) -> tuple[str | None, list[str]]:
    # Note: 'wait' is a modifier key on 'press'/'tap'/'key'/'xpad', not a second step kind.
    found = [k for k in step if k in STEP_KINDS]
    if "wait" in found and any(k in found for k in ("press", "tap", "key", "xpad")):
        found.remove("wait")
    if len(found) == 1:
        return found[0], []
    if not found:
        return None, [f"unknown or missing step kind (keys: {sorted(step.keys())})"]
    return None, [f"ambiguous step with multiple kinds: {found}"]


def _validate_step(step: Any, loc: str) -> list[str]:
    if not isinstance(step, dict):
        return [f"{loc}: step must be an object, got {type(step).__name__}"]
    kind, kind_errors = _identify_step_kind(step)
    if kind is None:
        return [f"{loc}: {e}" for e in kind_errors]
    return _STEP_VALIDATORS[kind](step, loc)


def validate(scenario: dict[str, Any]) -> list[str]:
    """Validate a scenario dictionary without running it.

    Returns a list of human-readable problem descriptions (empty when valid).
    """
    if not isinstance(scenario, dict):
        return [f"scenario must be a JSON object, got {type(scenario).__name__}"]

    errors: list[str] = []
    for k in scenario:
        if k not in _TOP_LEVEL_KEYS:
            errors.append(f"unknown top-level field {k!r}")

    if "name" in scenario and (not isinstance(scenario["name"], str) or not scenario["name"].strip()):
        errors.append("'name' must be a non-empty string")
    if "description" in scenario and not isinstance(scenario["description"], str):
        errors.append("'description' must be a string")
    if "game" in scenario and (not isinstance(scenario["game"], str) or not scenario["game"].strip()):
        errors.append("'game' must be a non-empty string")
    if "stop" in scenario and not isinstance(scenario["stop"], bool):
        errors.append("'stop' must be a boolean")
    if "out_dir" in scenario and (not isinstance(scenario["out_dir"], str) or not scenario["out_dir"].strip()):
        errors.append("'out_dir' must be a non-empty string")

    if "vars" in scenario:
        if not isinstance(scenario["vars"], dict):
            errors.append("'vars' must be an object")
        else:
            for vk in scenario["vars"]:
                if not isinstance(vk, str) or not _IDENT_RE.match(vk):
                    errors.append(f"vars: invalid variable name {vk!r}")

    if "launch" in scenario:
        lc = scenario["launch"]
        if not isinstance(lc, dict):
            errors.append("'launch' must be an object")
        else:
            for k in lc:
                if k not in _LAUNCH_KEYS:
                    errors.append(f"launch: unknown field {k!r}")
            if "game" in lc and (not isinstance(lc["game"], str) or not lc["game"].strip()):
                errors.append("launch.game: must be a non-empty string")
            if "port" in lc and not (
                _is_var_ref(lc["port"]) or (_is_int(lc["port"]) and 1 <= lc["port"] <= 65535)
            ):
                errors.append("launch.port: must be an integer in 1..65535 or $var")
            if "level" in lc and lc["level"] is not None and not isinstance(lc["level"], str):
                errors.append("launch.level: must be a string or null")
            for bk in ("headless", "visible", "native", "fixed_step", "paused", "restart", "wait", "audio"):
                if bk in lc and not (isinstance(lc[bk], bool) or _is_var_ref(lc[bk])):
                    errors.append(f"launch.{bk}: must be a boolean or $var")
            if "timeout" in lc and not (
                _is_var_ref(lc["timeout"]) or (_is_number(lc["timeout"]) and lc["timeout"] > 0)
            ):
                errors.append("launch.timeout: must be a positive number or $var")
            if "fps" in lc and not (
                _is_var_ref(lc["fps"]) or (_is_int(lc["fps"]) and 0 <= lc["fps"] <= 1000)
            ):
                errors.append("launch.fps: must be an integer in 0..1000 or $var")
            if "size" in lc and lc["size"] is not None:
                sv = lc["size"]
                if not isinstance(sv, str) or (
                    not _is_var_ref(sv)
                    and not _has_template_var(sv)
                    and not _SIZE_STR_RE.fullmatch(sv.strip())
                ):
                    errors.append("launch.size: must be a string like \"3440x1440\" or $var")
            if "env" in lc and lc["env"] is not None and not _is_var_ref(lc["env"]):
                if not isinstance(lc["env"], dict):
                    errors.append("launch.env: must be an object or $var")
                else:
                    for ek, ev in lc["env"].items():
                        if not isinstance(ek, str) or not ek:
                            errors.append(f"launch.env: key must be a non-empty string, got {ek!r}")
                        if not isinstance(ev, (str, int, float)) or isinstance(ev, bool):
                            errors.append(f"launch.env.{ek}: value must be a string or number")

    if "defaults" in scenario:
        df = scenario["defaults"]
        if not isinstance(df, dict):
            errors.append("'defaults' must be an object")
        else:
            for k in df:
                if k not in _DEFAULTS_KEYS:
                    errors.append(f"defaults: unknown field {k!r}")
            if "timeout_ms" in df and (not _is_number(df["timeout_ms"]) or df["timeout_ms"] <= 0):
                errors.append("defaults.timeout_ms: must be a positive number")
            if "every_ms" in df and (not _is_number(df["every_ms"]) or df["every_ms"] <= 0):
                errors.append("defaults.every_ms: must be a positive number")
            if "max_diff" in df and (not _is_number(df["max_diff"]) or not (0 <= df["max_diff"] <= 1)):
                errors.append("defaults.max_diff: must be a number between 0 and 1")
            if "continue_on_fail" in df and not isinstance(df["continue_on_fail"], bool):
                errors.append("defaults.continue_on_fail: must be a boolean")

    if "steps" not in scenario:
        errors.append("missing required field 'steps'")
    elif not isinstance(scenario["steps"], list):
        errors.append("'steps' must be a list")
    elif not scenario["steps"]:
        errors.append("'steps' must not be empty")
    else:
        for i, st in enumerate(scenario["steps"]):
            errors.extend(_validate_step(st, f"steps[{i}]"))

    if "finally" in scenario:
        fin = scenario["finally"]
        if not isinstance(fin, list):
            errors.append("'finally' must be a list")
        else:
            for i, st in enumerate(fin):
                errors.extend(_validate_step(st, f"finally[{i}]"))

    return errors


# =============================================================================
# Execution context & lazy module loaders
# =============================================================================


def _lazy_import(mod_name: str, feature: str) -> Any:
    """Lazily import a sibling harness module with a clear error if absent."""
    pkg = __package__ if __package__ else "gowc_harness"
    full_name = f"{pkg}.{mod_name}"
    try:
        return importlib.import_module(full_name)
    except ImportError as exc:
        raise ScenarioError(
            f"cannot run {feature}: optional module '{full_name}' is not available ({exc})"
        ) from exc


class _RunContext:
    """Mutable state for one scenario execution."""

    def __init__(
        self,
        scenario: dict[str, Any],
        client: Any,
        log: Callable[[str], Any],
        *,
        runner: Any = None,
        png: Any = None,
        symbols: Any = None,
        base_dir: str | os.PathLike[str] | None = None,
        out_dir: str | os.PathLike[str] | None = None,
        vars: dict[str, Any] | None = None,
        port_override: int | None = None,
        slug_override: str | None = None,
        clock: Callable[[], float] | None = None,
        sleep: Callable[[float], None] | None = None,
    ) -> None:
        self.scenario = scenario
        self.client = client
        self.log = log
        self._runner = runner
        self._png = png
        self._symbols = symbols
        self.base_dir = Path(base_dir).resolve() if base_dir is not None else Path.cwd()
        self.clock = clock or time.monotonic
        self.sleep = sleep or time.sleep

        self.defaults: dict[str, Any] = dict(scenario.get("defaults") or {})
        self.vars: dict[str, Any] = dict(scenario.get("vars") or {})
        if vars:
            self.vars.update(vars)

        raw_name = scenario.get("name") or "scenario"
        try:
            self.name: str = str(substitute_vars(raw_name, self.vars))
        except ScenarioError:
            self.name = str(raw_name)
        self.slug: str = _slugify(slug_override) if slug_override else _slugify(self.name)

        # Resolve output directory precedence:
        # explicit out_dir kwarg > scenario["out_dir"] > $GOWC_SCENARIO_OUT > default
        if out_dir is not None:
            resolved_out = Path(out_dir)
        elif "out_dir" in scenario:
            raw_out_str = str(substitute_vars(scenario["out_dir"], self.vars))
            raw_out = Path(raw_out_str)
            resolved_out = raw_out if raw_out.is_absolute() else (self.base_dir / raw_out)
        elif os.environ.get("GOWC_SCENARIO_OUT"):
            resolved_out = Path(os.environ["GOWC_SCENARIO_OUT"])
        else:
            resolved_out = _DEFAULT_OUT_DIR

        self.out_dir: Path = resolved_out.resolve()
        self.run_dir: Path = self.out_dir / self.slug
        self.report_path: Path = self.run_dir / "report.json"

        self.port_override: int | None = int(port_override) if port_override is not None else None
        self.port: int = self._resolve_port()
        self.log_cursor: int | None = None
        self._info_cache: dict[str, Any] | None = None
        self._symtab_cache: dict[str, Any] = {}

        self.step_records: list[dict[str, Any]] = []
        self.finally_records: list[dict[str, Any]] = []
        self.failures: list[dict[str, Any]] = []
        self.shots: list[dict[str, Any]] = []
        self.recordings: list[dict[str, Any]] = []

    def _resolve_port(self) -> int:
        if self.port_override is not None:
            return self.port_override
        launch_cfg = self.scenario.get("launch")
        if isinstance(launch_cfg, dict) and "port" in launch_cfg:
            raw_port = launch_cfg["port"]
            if _is_int(raw_port):
                return int(raw_port)
            if _is_var_ref(raw_port):
                try:
                    resolved = substitute_vars(raw_port, self.vars)
                    if _is_int(resolved):
                        return int(resolved)
                except ScenarioError:
                    pass
        client_port = getattr(self.client, "port", None)
        if client_port is not None:
            return int(client_port)
        return DEFAULT_PORT

    def get_runner(self) -> Any:
        if self._runner is None:
            self._runner = _lazy_import("runner", "launch/stop")
        return self._runner

    def get_png(self) -> Any:
        if self._png is None:
            self._png = _lazy_import("png", "shot (BMP->PNG conversion)")
        return self._png

    def get_symbols(self) -> Any:
        if self._symbols is None:
            self._symbols = _lazy_import("symbols", "symbol address resolution")
        return self._symbols

    def default_timeout_ms(self, explicit: Any = None) -> int | float | None:
        if explicit is not None:
            return explicit
        return self.defaults.get("timeout_ms")

    def request(self, cmd: str, **args: Any) -> dict[str, Any]:
        for rk in _RESERVED_WIRE_KEYS:
            if rk in args:
                raise ScenarioError(f"reserved wire field {rk!r} is not allowed in command args")
        clean_args = {k: v for k, v in args.items() if v is not None}
        return self.client.request(cmd, **clean_args)

    def _load_symtab(self) -> Any:
        if self._info_cache is None:
            self._info_cache = self.request("info")
        exe_game = self._info_cache.get("exe")
        if not isinstance(exe_game, str) or not exe_game:
            raise ScenarioError("cannot resolve symbol: game 'info' reply did not include 'exe'")
        exe_host = paths.to_host_path(exe_game)

        symtab = self._symtab_cache.get(exe_host)
        if symtab is None:
            symbols_mod = self.get_symbols()
            symtab = symbols_mod.load(exe_host)
            self._symtab_cache[exe_host] = symtab
        return symtab

    def resolve_addr(self, raw_addr: Any) -> str:
        """Resolve an integer, hex string, ``$var[+/-offset]``, or ``symbol[+/-offset]`` to a hex address."""
        symbols_mod = self.get_symbols()
        try:
            base, offset = symbols_mod.parse_address_spec(raw_addr)
        except ValueError as exc:
            raise ScenarioError(f"invalid address {raw_addr!r}: {exc}") from exc

        if isinstance(base, str) and _is_var_ref(base):
            resolved_left = substitute_vars(base, self.vars)
            try:
                base_addr = symbols_mod.resolve_address(resolved_left, self._load_symtab)
            except (ValueError, LookupError) as exc:
                raise ScenarioError(
                    f"variable {base!r} did not resolve to a valid address ({resolved_left!r}): {exc}"
                ) from exc
            addr = base_addr + offset
        else:
            try:
                addr = symbols_mod.resolve_address(raw_addr, self._load_symtab)
            except (ValueError, LookupError) as exc:
                raise ScenarioError(f"failed to resolve address {raw_addr!r}: {exc}") from exc

        if addr < 0:
            raise ScenarioError(f"negative resolved address for {raw_addr!r}: {addr}")
        return f"0x{addr:08x}"

    def apply_save(self, save_map: dict[str, str] | None, reply: dict[str, Any]) -> None:
        if not save_map:
            return
        for var_name, path in save_map.items():
            ok, val = resolve_path(reply, path)
            if not ok:
                raise ScenarioError(f"save {var_name!r} from {path!r} failed: {val}")
            self.vars[var_name] = val

    def apply_expect_and_save(self, step: dict[str, Any], reply: dict[str, Any]) -> None:
        if "expect" in step:
            errs = check_expect(step["expect"], reply, self.vars)
            if errs:
                raise ScenarioError("; ".join(errs))
        self.apply_save(step.get("save"), reply)

    def advance_ticks(self, ticks: int, timeout_ms: int | float | None = None) -> dict[str, Any]:
        """Advance ``ticks`` ticks: uses ``step`` if paused, otherwise ``wait``."""
        eff_timeout = self.default_timeout_ms(timeout_ms)
        st = self.request("status")
        if st.get("paused"):
            return self.request("step", ticks=ticks, timeout_ms=eff_timeout)
        reply = self.request("wait", ticks=ticks, timeout_ms=eff_timeout)
        if reply.get("timed_out"):
            raise ScenarioError(f"wait for {ticks} ticks timed out (tick={reply.get('tick')})")
        return reply

    def handle_caught_error(
        self,
        step: dict[str, Any],
        exc: Exception,
    ) -> dict[str, Any]:
        """Apply ``expect_error`` / ``allow_error`` policy to an already-caught exception."""
        allow_error = bool(step.get("allow_error", False))
        expect_error = step.get("expect_error")
        if expect_error is not None:
            expect_error = str(substitute_vars(expect_error, self.vars))

        err_text = str(exc)
        if expect_error is not None:
            if expect_error not in err_text:
                raise ScenarioError(
                    f"expected error containing {expect_error!r}, got {err_text!r}"
                ) from exc
            reply = {"ok": False, "error": err_text}
            self.apply_expect_and_save(step, reply)
            return reply
        if allow_error:
            reply = {"ok": False, "error": err_text}
            self.apply_expect_and_save(step, reply)
            return reply
        raise ScenarioError(err_text) from exc

    def run_command_with_error_policy(
        self,
        step: dict[str, Any],
        cmd: str,
        args: dict[str, Any],
    ) -> dict[str, Any]:
        """Run ``cmd`` honoring ``allow_error`` and ``expect_error``."""
        expect_error = step.get("expect_error")
        if expect_error is not None:
            expect_error = str(substitute_vars(expect_error, self.vars))

        try:
            reply = self.request(cmd, **args)
        except Exception as exc:
            return self.handle_caught_error(step, exc)

        if expect_error is not None:
            raise ScenarioError(
                f"expected error containing {expect_error!r}, but '{cmd}' succeeded"
            )
        self.apply_expect_and_save(step, reply)
        return reply


# =============================================================================
# Step Handlers Table
# =============================================================================


def _check_reserved_cmd_args(args: dict[str, Any]) -> None:
    for rk in _RESERVED_WIRE_KEYS:
        if rk in args:
            raise ScenarioError(f"reserved wire field {rk!r} is not allowed in command args")


def _step_cmd(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cmd = step["cmd"]
    raw_args = step.get("args") or {}
    args = substitute_vars(raw_args, ctx.vars)
    _check_reserved_cmd_args(args)
    if "timeout_ms" in step and "timeout_ms" not in args:
        args["timeout_ms"] = step["timeout_ms"]
    elif cmd in _TIMEOUT_COMMANDS and "timeout_ms" not in args:
        default_t = ctx.default_timeout_ms()
        if default_t is not None:
            args["timeout_ms"] = default_t
    reply = ctx.run_command_with_error_policy(step, cmd, args)
    return f"cmd {cmd}", reply


def _step_wait(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["wait"]
    args: dict[str, Any] = {}
    desc_parts: list[str] = []
    for k in _WAIT_KEYS:
        if k in cfg:
            val = substitute_vars(cfg[k], ctx.vars)
            if not _is_int(val) or val < 0:
                raise ScenarioError(f"wait.{k} must resolve to non-negative int, got {val!r}")
            args[k] = val
            desc_parts.append(f"{k}={val}")
    timeout_ms = ctx.default_timeout_ms(cfg.get("timeout_ms", step.get("timeout_ms")))
    if timeout_ms is not None:
        args["timeout_ms"] = timeout_ms

    reply = ctx.request("wait", **args)
    allow_timeout = bool(step.get("allow_timeout", False))
    explicit_timeout_expect = isinstance(step.get("expect"), dict) and "timed_out" in step["expect"]
    if reply.get("timed_out") and not allow_timeout and not explicit_timeout_expect:
        raise ScenarioError(
            f"wait ({', '.join(desc_parts)}) timed out at tick={reply.get('tick')} frame={reply.get('frame')}"
        )
    ctx.apply_expect_and_save(step, reply)
    return f"wait {' '.join(desc_parts)}", reply


def _step_step(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["step"]
    if isinstance(cfg, dict):
        raw_ticks = cfg.get("ticks", 1)
        explicit_timeout = cfg.get("timeout_ms", step.get("timeout_ms"))
    else:
        raw_ticks = cfg
        explicit_timeout = step.get("timeout_ms")
    ticks = substitute_vars(raw_ticks, ctx.vars)
    if not _is_int(ticks) or ticks < 1:
        raise ScenarioError(f"step ticks must resolve to int >= 1, got {ticks!r}")
    timeout_ms = ctx.default_timeout_ms(explicit_timeout)
    reply = ctx.request("step", ticks=ticks, timeout_ms=timeout_ms)
    ctx.apply_expect_and_save(step, reply)
    return f"step {ticks}", reply


def _step_pause(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["pause"]
    explicit_timeout = cfg.get("timeout_ms") if isinstance(cfg, dict) else step.get("timeout_ms")
    timeout_ms = ctx.default_timeout_ms(explicit_timeout)
    reply = ctx.request("pause", timeout_ms=timeout_ms)
    ctx.apply_expect_and_save(step, reply)
    return "pause", reply


def _step_resume(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    reply = ctx.request("resume")
    ctx.apply_expect_and_save(step, reply)
    return "resume", reply


def _step_press(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    raw_btns = step["press"]
    buttons = [raw_btns] if isinstance(raw_btns, str) else list(raw_btns)
    buttons = [str(substitute_vars(b, ctx.vars)) for b in buttons]

    ticks = substitute_vars(step.get("ticks", 6), ctx.vars)
    delay = substitute_vars(step.get("delay", 0), ctx.vars)
    if not _is_int(ticks) or ticks < 1:
        raise ScenarioError(f"press ticks must resolve to int >= 1, got {ticks!r}")
    if not _is_int(delay) or delay < 0:
        raise ScenarioError(f"press delay must resolve to int >= 0, got {delay!r}")

    script = f"{delay}+{ticks}:{','.join(buttons)}"
    pad_args: dict[str, Any] = {
        "script": script,
        "append": bool(step.get("append", True)),
    }
    reply = ctx.request("pad", **pad_args)

    if step.get("wait", True):
        reply = ctx.advance_ticks(delay + ticks + 2, step.get("timeout_ms"))

    ctx.apply_expect_and_save(step, reply)
    return f"press {','.join(buttons)} ({ticks}t)", reply


def _step_tap(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    default_ticks = int(step.get("ticks", 4))
    default_gap = int(step.get("gap", 6))
    parts: list[str] = []
    cursor = 0
    last_end = 0
    labels: list[str] = []

    for item in step["tap"]:
        if isinstance(item, str):
            btns = [str(substitute_vars(item, ctx.vars))]
            hold = default_ticks
            gap = default_gap
        elif isinstance(item, list):
            btns = [str(substitute_vars(b, ctx.vars)) for b in item]
            hold = default_ticks
            gap = default_gap
        else:
            raw_b = item["buttons"]
            b_list = [raw_b] if isinstance(raw_b, str) else list(raw_b)
            btns = [str(substitute_vars(b, ctx.vars)) for b in b_list]
            hold = int(item.get("ticks", default_ticks))
            gap = int(item.get("gap", default_gap))
        joined = ",".join(btns)
        parts.append(f"{cursor}+{hold}:{joined}")
        labels.append(joined)
        last_end = cursor + hold
        cursor = last_end + gap

    total_ticks = last_end
    script = ";".join(parts)
    pad_args: dict[str, Any] = {"script": script}
    if step.get("append"):
        pad_args["append"] = True
    reply = ctx.request("pad", **pad_args)

    if step.get("wait", True):
        reply = ctx.advance_ticks(total_ticks + 2, step.get("timeout_ms"))

    ctx.apply_expect_and_save(step, reply)
    return f"tap {' -> '.join(labels)}", reply


def _step_pad(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["pad"]
    if isinstance(cfg, dict):
        script = str(substitute_vars(cfg["script"], ctx.vars))
        append = bool(cfg.get("append", step.get("append", False)))
    else:
        script = str(substitute_vars(cfg, ctx.vars))
        append = bool(step.get("append", False))
    args: dict[str, Any] = {"script": script}
    if append:
        args["append"] = True
    reply = ctx.request("pad", **args)
    ctx.apply_expect_and_save(step, reply)
    return f"pad {script}", reply


def _parse_expected_size(raw: Any, saved_vars: dict[str, Any]) -> tuple[int, int]:
    val = substitute_vars(raw, saved_vars)
    if isinstance(val, str):
        m = _SIZE_STR_RE.fullmatch(val.strip())
        if not m:
            raise ScenarioError(f"shot.size must be [w, h] or \"WxH\", got {val!r}")
        w, h = int(m.group(1)), int(m.group(2))
        if w < 1 or h < 1:
            raise ScenarioError(f"shot.size dimensions must be >= 1, got {val!r}")
        return w, h
    if isinstance(val, (list, tuple)) and len(val) == 2:
        w, h = val[0], val[1]
        if not (_is_int(w) and _is_int(h) and w >= 1 and h >= 1):
            raise ScenarioError(f"shot.size elements must be positive integers, got {val!r}")
        return int(w), int(h)
    raise ScenarioError(f"shot.size must resolve to [w, h] or \"WxH\", got {val!r}")


def _wait_frames_for_retry(ctx: _RunContext, frames: int, timeout_ms: int | float | None) -> None:
    if frames <= 0:
        return
    eff_timeout = ctx.default_timeout_ms(timeout_ms)
    try:
        st = ctx.request("status")
        is_paused = bool(st.get("paused"))
    except Exception:
        is_paused = False
    if is_paused:
        ctx.request("step", ticks=frames, timeout_ms=eff_timeout)
    else:
        reply = ctx.request("wait", frames=frames, timeout_ms=eff_timeout)
        if reply.get("timed_out"):
            raise ScenarioError(
                f"shot retry wait for {frames} frame(s) timed out (frame={reply.get('frame')})"
            )


def _evaluate_shot_assertions(
    ctx: _RunContext,
    stem: str,
    out_png: str,
    shot_record: dict[str, Any],
    *,
    cmp_cfg: dict[str, Any] | None,
    expect_brightness: Any,
    not_black: Any,
    expected_size: Any,
    pixel_cfg: Any,
    region_cfg: Any,
) -> tuple[list[str], float | None]:
    """Run all picture assertions against ``out_png``; return ``(failures, brightness)``."""
    failures: list[str] = []
    need_decode = any(
        x is not None
        for x in (expect_brightness, not_black, expected_size, pixel_cfg, region_cfg)
    )
    decoded: tuple[int, int, int, bytes] | None = None
    brightness: float | None = None

    if need_decode:
        decoded = decode_png(out_png)
        img_w, img_h, img_ch, img_px = decoded
        shot_record["width"] = img_w
        shot_record["height"] = img_h

        if expected_size is not None:
            exp_w, exp_h = _parse_expected_size(expected_size, ctx.vars)
            size_ok = (img_w, img_h) == (exp_w, exp_h)
            shot_record["size_check"] = {
                "expected": [exp_w, exp_h],
                "actual": [img_w, img_h],
                "ok": size_ok,
            }
            if not size_ok:
                failures.append(
                    f"shot {stem!r}: size is {img_w}x{img_h}, expected {exp_w}x{exp_h}"
                )

        if expect_brightness is not None or not_black is not None:
            brightness = image_mean_luma(img_w, img_h, img_ch, img_px)
            shot_record["brightness"] = round(brightness, 3)

        if not_black is not None:
            nb_val = substitute_vars(not_black, ctx.vars)
            if isinstance(nb_val, bool):
                if nb_val:
                    min_luma = DEFAULT_NOT_BLACK_LUMA
                    nb_ok = brightness is not None and brightness > min_luma
                    shot_record["not_black"] = {
                        "min_luma": min_luma,
                        "brightness": round(brightness or 0.0, 3),
                        "ok": nb_ok,
                    }
                    if not nb_ok:
                        failures.append(
                            f"shot {stem!r}: frame is black "
                            f"(mean luma {(brightness or 0.0):.3f} <= {min_luma:g})"
                        )
            elif _is_number(nb_val) and nb_val >= 0:
                min_luma = float(nb_val)
                nb_ok = brightness is not None and brightness > min_luma
                shot_record["not_black"] = {
                    "min_luma": min_luma,
                    "brightness": round(brightness or 0.0, 3),
                    "ok": nb_ok,
                }
                if not nb_ok:
                    failures.append(
                        f"shot {stem!r}: frame is black "
                        f"(mean luma {(brightness or 0.0):.3f} <= {min_luma:g})"
                    )
            else:
                raise ScenarioError(f"shot.not_black must resolve to bool or number >= 0, got {nb_val!r}")

        if expect_brightness is not None:
            eb_errs = check_expect({"brightness": expect_brightness}, {"brightness": brightness}, ctx.vars)
            shot_record["expect_brightness"] = {
                "brightness": round(brightness or 0.0, 3),
                "ok": len(eb_errs) == 0,
            }
            for e in eb_errs:
                failures.append(f"shot {stem!r}: {e}")

        if pixel_cfg is not None:
            probes = pixel_cfg if isinstance(pixel_cfg, list) else [pixel_cfg]
            pixel_results: list[dict[str, Any]] = []
            for idx, probe in enumerate(probes):
                px_x = substitute_vars(probe["x"], ctx.vars)
                px_y = substitute_vars(probe["y"], ctx.vars)
                px_rgb = substitute_vars(probe["rgb"], ctx.vars)
                px_tol = substitute_vars(probe.get("tol", 0), ctx.vars)
                if not (_is_int(px_x) and _is_int(px_y) and px_x >= 0 and px_y >= 0):
                    raise ScenarioError(f"shot.pixel[{idx}]: x/y must be non-negative ints, got ({px_x!r}, {px_y!r})")
                if (
                    not isinstance(px_rgb, (list, tuple))
                    or len(px_rgb) != 3
                    or not all(_is_int(c) and 0 <= c <= 255 for c in px_rgb)
                ):
                    raise ScenarioError(f"shot.pixel[{idx}]: rgb must be [r, g, b] in 0..255, got {px_rgb!r}")
                if not _is_number(px_tol) or px_tol < 0:
                    raise ScenarioError(f"shot.pixel[{idx}]: tol must be >= 0, got {px_tol!r}")

                actual_rgb = image_pixel_rgb(img_w, img_h, img_ch, img_px, int(px_x), int(px_y))
                exp_rgb = (int(px_rgb[0]), int(px_rgb[1]), int(px_rgb[2]))
                tol_f = float(px_tol)
                diffs = tuple(abs(a - e) for a, e in zip(actual_rgb, exp_rgb))
                px_ok = all(d <= tol_f for d in diffs)
                pixel_results.append(
                    {
                        "x": int(px_x),
                        "y": int(px_y),
                        "expected": list(exp_rgb),
                        "actual": list(actual_rgb),
                        "tol": tol_f,
                        "ok": px_ok,
                    }
                )
                if not px_ok:
                    failures.append(
                        f"shot {stem!r}: pixel ({px_x}, {px_y}) is rgb{actual_rgb}, "
                        f"expected rgb{exp_rgb} within tol={tol_f:g}"
                    )
            shot_record["pixels"] = pixel_results

        if region_cfg is not None:
            regions = region_cfg if isinstance(region_cfg, list) else [region_cfg]
            region_results: list[dict[str, Any]] = []
            for idx, reg in enumerate(regions):
                if "rect" in reg:
                    rect = substitute_vars(reg["rect"], ctx.vars)
                    if (
                        not isinstance(rect, (list, tuple))
                        or len(rect) != 4
                        or not all(_is_int(v) for v in rect)
                    ):
                        raise ScenarioError(f"shot.region[{idx}].rect must resolve to [x, y, w, h], got {rect!r}")
                    rx, ry, rw, rh = (int(v) for v in rect)
                else:
                    rx = substitute_vars(reg["x"], ctx.vars)
                    ry = substitute_vars(reg["y"], ctx.vars)
                    rw = substitute_vars(reg["w"], ctx.vars)
                    rh = substitute_vars(reg["h"], ctx.vars)
                    if not all(_is_int(v) for v in (rx, ry, rw, rh)):
                        raise ScenarioError(
                            f"shot.region[{idx}]: x/y/w/h must resolve to ints, got ({rx!r}, {ry!r}, {rw!r}, {rh!r})"
                        )
                    rx, ry, rw, rh = int(rx), int(ry), int(rw), int(rh)
                if rx < 0 or ry < 0 or rw < 1 or rh < 1:
                    raise ScenarioError(
                        f"shot.region[{idx}]: invalid geometry x={rx}, y={ry}, w={rw}, h={rh}"
                    )

                raw_ref = str(substitute_vars(reg["to"], ctx.vars))
                ref_path = Path(raw_ref)
                if not ref_path.is_absolute():
                    ref_path = (ctx.base_dir / ref_path).resolve()

                raw_tol = reg["max_diff"] if "max_diff" in reg else reg.get("tol", ctx.defaults.get("max_diff", 0.0))
                max_diff_val = substitute_vars(raw_tol, ctx.vars)
                if not _is_number(max_diff_val) or not (0 <= max_diff_val <= 1):
                    raise ScenarioError(
                        f"shot.region[{idx}]: tolerance must be in 0..1, got {max_diff_val!r}"
                    )
                max_diff = float(max_diff_val)
                allow_update = bool(reg.get("update", False)) or _env_truthy("GOWC_SCENARIO_UPDATE")

                if not ref_path.exists():
                    if allow_update:
                        crop = _crop_pixels(img_w, img_h, img_ch, img_px, rx, ry, rw, rh)
                        ref_path.parent.mkdir(parents=True, exist_ok=True)
                        ref_path.write_bytes(_encode_png(rw, rh, img_ch, crop))
                        region_results.append(
                            {
                                "rect": [rx, ry, rw, rh],
                                "reference": str(ref_path),
                                "max_diff": max_diff,
                                "diff": 0.0,
                                "updated": True,
                                "ok": True,
                            }
                        )
                    else:
                        region_results.append(
                            {
                                "rect": [rx, ry, rw, rh],
                                "reference": str(ref_path),
                                "max_diff": max_diff,
                                "updated": False,
                                "ok": False,
                            }
                        )
                        failures.append(
                            f"shot {stem!r}: region reference missing: {ref_path} "
                            f"(set region.update=true or GOWC_SCENARIO_UPDATE=1 to create it)"
                        )
                else:
                    diff = _compare_region_decoded(decoded, ref_path, rx, ry, rw, rh)
                    reg_ok = diff <= max_diff
                    region_results.append(
                        {
                            "rect": [rx, ry, rw, rh],
                            "reference": str(ref_path),
                            "max_diff": max_diff,
                            "diff": round(diff, 6),
                            "updated": False,
                            "ok": reg_ok,
                        }
                    )
                    if not reg_ok:
                        failures.append(
                            f"shot {stem!r}: region ({rx},{ry},{rw}x{rh}) differs from {ref_path}: "
                            f"mean_diff={diff:.6f} > max_diff={max_diff:.6f}"
                        )
            shot_record["regions"] = region_results

    if cmp_cfg is not None:
        raw_ref = str(substitute_vars(cmp_cfg["to"], ctx.vars))
        ref_path = Path(raw_ref)
        if not ref_path.is_absolute():
            ref_path = (ctx.base_dir / ref_path).resolve()
        max_diff = float(cmp_cfg.get("max_diff", ctx.defaults.get("max_diff", 0.0)))
        allow_update = bool(cmp_cfg.get("update", False)) or _env_truthy("GOWC_SCENARIO_UPDATE")

        if not ref_path.exists():
            if allow_update:
                ref_path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(out_png, ref_path)
                shot_record["compare"] = {
                    "reference": str(ref_path),
                    "max_diff": max_diff,
                    "diff": 0.0,
                    "updated": True,
                    "ok": True,
                }
            else:
                shot_record["compare"] = {
                    "reference": str(ref_path),
                    "max_diff": max_diff,
                    "updated": False,
                    "ok": False,
                }
                failures.append(
                    f"reference screenshot missing: {ref_path} "
                    f"(set compare.update=true or GOWC_SCENARIO_UPDATE=1 to create it)"
                )
        else:
            diff = compare_pngs(out_png, ref_path)
            cmp_ok = diff <= max_diff
            shot_record["compare"] = {
                "reference": str(ref_path),
                "max_diff": max_diff,
                "diff": round(diff, 6),
                "updated": False,
                "ok": cmp_ok,
            }
            if not cmp_ok:
                failures.append(
                    f"screenshot {stem!r} differs from {ref_path}: "
                    f"mean_diff={diff:.6f} > max_diff={max_diff:.6f}"
                )

    return failures, brightness


def _step_shot(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["shot"]

    def _opt(key: str, default: Any = None) -> Any:
        if isinstance(cfg, dict) and key in cfg:
            return cfg[key]
        return step.get(key, default)

    if isinstance(cfg, dict):
        raw_name = str(substitute_vars(cfg["name"], ctx.vars))
    else:
        raw_name = str(substitute_vars(cfg, ctx.vars))

    if not raw_name.strip() or ".." in Path(raw_name).parts or os.path.isabs(raw_name):
        raise ScenarioError(f"shot name must be a relative name without '..': {raw_name!r}")

    cmp_cfg = _opt("compare")
    explicit_timeout = _opt("timeout_ms")
    keep_bmp = bool(_opt("keep_bmp", False))
    expect_brightness = _opt("expect_brightness")
    not_black = _opt("not_black")
    retry_cfg = _opt("retry")
    expected_size = _opt("size")
    pixel_cfg = _opt("pixel")
    region_cfg = _opt("region")

    max_retries = 0
    wait_frames = 5
    if retry_cfg is not None:
        raw_times = substitute_vars(retry_cfg.get("times", 3), ctx.vars)
        raw_wf = substitute_vars(retry_cfg.get("wait_frames", 5), ctx.vars)
        if not _is_int(raw_times) or raw_times < 0:
            raise ScenarioError(f"shot.retry.times must resolve to int >= 0, got {raw_times!r}")
        if not _is_int(raw_wf) or raw_wf < 0:
            raise ScenarioError(f"shot.retry.wait_frames must resolve to int >= 0, got {raw_wf!r}")
        max_retries = int(raw_times)
        wait_frames = int(raw_wf)

    stem = raw_name[:-4] if raw_name.lower().endswith(".png") else raw_name
    png_path = ctx.run_dir / f"{stem}.png"
    bmp_path = ctx.run_dir / f"{stem}.bmp"
    png_path.parent.mkdir(parents=True, exist_ok=True)

    game_bmp = paths.to_game_path(str(bmp_path))
    timeout_ms = ctx.default_timeout_ms(explicit_timeout)

    reply: dict[str, Any] = {}
    out_png = str(png_path)
    shot_record: dict[str, Any] = {}
    brightness: float | None = None
    attempts_used = 0

    for attempt in range(1, max_retries + 2):
        attempts_used = attempt
        src_bmp = str(bmp_path)
        try:
            reply = ctx.request("screenshot", path=game_bmp, timeout_ms=timeout_ms)

            # Convert BMP -> PNG via lazily imported/injected png module.
            if not os.path.exists(src_bmp) and isinstance(reply.get("path"), str):
                candidate = paths.to_host_path(reply["path"])
                if os.path.exists(candidate):
                    src_bmp = candidate

            png_mod = ctx.get_png()
            out_png = png_mod.bmp_to_png(src_bmp, str(png_path)) or str(png_path)
        finally:
            if not keep_bmp:
                for candidate_bmp in (src_bmp, str(bmp_path)):
                    try:
                        os.remove(candidate_bmp)
                    except OSError:
                        pass

        shot_record = {
            "name": stem,
            "path": str(out_png),
            "frame": reply.get("frame"),
            "width": reply.get("width"),
            "height": reply.get("height"),
        }
        if retry_cfg is not None or attempt > 1:
            shot_record["attempts"] = attempt

        failures, brightness = _evaluate_shot_assertions(
            ctx,
            stem,
            out_png,
            shot_record,
            cmp_cfg=cmp_cfg,
            expect_brightness=expect_brightness,
            not_black=not_black,
            expected_size=expected_size,
            pixel_cfg=pixel_cfg,
            region_cfg=region_cfg,
        )
        if not failures:
            break
        if attempt <= max_retries:
            ctx.log(
                f"  [shot retry {attempt}/{max_retries}] {stem}: {'; '.join(failures)}"
            )
            _wait_frames_for_retry(ctx, wait_frames, explicit_timeout)
            continue

        ctx.shots.append(shot_record)
        raise ScenarioError("; ".join(failures))

    ctx.shots.append(shot_record)
    enriched_reply = dict(reply)
    enriched_reply["png_path"] = str(out_png)
    if brightness is not None:
        enriched_reply["brightness"] = round(brightness, 3)
    if retry_cfg is not None or attempts_used > 1:
        enriched_reply["attempts"] = attempts_used
    ctx.apply_expect_and_save(step, enriched_reply)
    return f"shot {stem}", enriched_reply


def _step_record(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["record"]
    frames = substitute_vars(cfg["frames"], ctx.vars)
    if not _is_int(frames) or frames < 1:
        raise ScenarioError(f"record.frames must resolve to int >= 1, got {frames!r}")
    every = substitute_vars(cfg.get("every", 1), ctx.vars)
    if not _is_int(every) or every < 1:
        raise ScenarioError(f"record.every must resolve to int >= 1, got {every!r}")
    mp4 = substitute_vars(cfg.get("mp4", False), ctx.vars)
    if not isinstance(mp4, bool):
        raise ScenarioError(f"record.mp4 must resolve to bool, got {mp4!r}")
    fps_raw = cfg.get("fps")
    fps: float | None = None
    if fps_raw is not None:
        fps_val = substitute_vars(fps_raw, ctx.vars)
        if not _is_number(fps_val) or fps_val <= 0:
            raise ScenarioError(f"record.fps must resolve to positive number, got {fps_val!r}")
        fps = float(fps_val)

    raw_out = cfg.get("out", cfg.get("name"))
    if raw_out is not None:
        rel_out = str(substitute_vars(raw_out, ctx.vars))
        if not rel_out.strip() or ".." in Path(rel_out).parts or os.path.isabs(rel_out):
            raise ScenarioError(f"record output must be a relative path without '..': {rel_out!r}")
        rec_name = rel_out
    else:
        rec_name = f"record_{len(ctx.recordings) + 1}"

    out_dir = ctx.run_dir / rec_name
    timeout_ms = ctx.default_timeout_ms(cfg.get("timeout_ms", step.get("timeout_ms")))
    record_mod = _lazy_import("record", "record")
    result = record_mod.record_frames(
        ctx.client,
        frames=int(frames),
        every=int(every),
        out_dir=str(out_dir),
        mp4=bool(mp4),
        fps=fps,
        timeout_ms=int(timeout_ms) if timeout_ms is not None else 10000,
        png_mod=ctx.get_png(),
    )
    ctx.recordings.append(
        {
            "name": rec_name,
            "out_dir": result["out_dir"],
            "count": result["count"],
            "frames_requested": result["frames_requested"],
            "every": result["every"],
            "mp4": result.get("mp4"),
            "first_frame": result.get("first_frame"),
            "last_frame": result.get("last_frame"),
        }
    )
    ctx.apply_expect_and_save(step, result)
    return f"record {rec_name} ({result['count']} frames)", result


def _step_until(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["until"]
    cmd = cfg["cmd"]
    expect: dict[str, Any] = {}
    if "expect" in cfg:
        expect.update(cfg["expect"])
    if "expect" in step:
        expect.update(step["expect"])
    allow_error = bool(cfg.get("allow_error", False))
    timeout_ms = float(ctx.default_timeout_ms(step.get("timeout_ms")) or 30000.0)
    every_ms = float(step.get("every_ms", ctx.defaults.get("every_ms", 250.0)))

    deadline = ctx.clock() + (timeout_ms / 1000.0)
    every_s = every_ms / 1000.0
    attempts = 0
    last_reason = "no reply received"

    while True:
        attempts += 1
        args = substitute_vars(cfg.get("args") or {}, ctx.vars)
        _check_reserved_cmd_args(args)
        if "timeout_ms" in cfg and "timeout_ms" not in args:
            args["timeout_ms"] = cfg["timeout_ms"]
        try:
            reply = ctx.request(cmd, **args)
        except Exception as exc:
            if not allow_error:
                raise ScenarioError(f"until {cmd}: {exc}") from exc
            last_reason = f"error: {exc}"
        else:
            errs = check_expect(expect, reply, ctx.vars)
            if not errs:
                ctx.apply_save(step.get("save"), reply)
                return f"until {cmd} ({attempts}x)", reply
            last_reason = "; ".join(errs)

        remaining = deadline - ctx.clock()
        if remaining <= 0:
            raise ScenarioError(
                f"until {cmd} timed out after {int(timeout_ms)} ms "
                f"({attempts} attempts); last: {last_reason}"
            )
        ctx.sleep(min(every_s, remaining))


def _step_peek(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["peek"]
    addr = ctx.resolve_addr(cfg["addr"])
    args: dict[str, Any] = {
        "addr": addr,
        "type": cfg["type"],
    }
    if "count" in cfg:
        count = substitute_vars(cfg["count"], ctx.vars)
        if not _is_int(count) or count < 1:
            raise ScenarioError(f"peek.count must resolve to int >= 1, got {count!r}")
        args["count"] = count
    if "endian" in cfg:
        args["endian"] = cfg["endian"]

    reply = ctx.run_command_with_error_policy(step, "peek", args)
    return f"peek {cfg['addr']} ({cfg['type']})", reply


def _step_poke(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["poke"]
    addr = ctx.resolve_addr(cfg["addr"])
    raw_vals = cfg["values"] if "values" in cfg else cfg["value"]
    vals = substitute_vars(raw_vals, ctx.vars)
    args: dict[str, Any] = {
        "addr": addr,
        "type": cfg["type"],
        "values": vals,
    }
    if "endian" in cfg:
        args["endian"] = cfg["endian"]
    timeout_ms = ctx.default_timeout_ms(cfg.get("timeout_ms", step.get("timeout_ms")))
    if timeout_ms is not None:
        args["timeout_ms"] = timeout_ms

    reply = ctx.run_command_with_error_policy(step, "poke", args)
    return f"poke {cfg['addr']} ({cfg['type']})", reply


def _step_mem(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["mem"]
    addr = ctx.resolve_addr(cfg["addr"])
    if "len" in cfg:
        length = substitute_vars(cfg["len"], ctx.vars)
        if not _is_int(length) or not (1 <= length <= 65536):
            raise ScenarioError(f"mem.len must resolve to int in 1..65536, got {length!r}")
        reply = ctx.run_command_with_error_policy(step, "mem_read", {"addr": addr, "len": length})
        return f"mem_read {cfg['addr']} ({length}B)", reply

    hx = str(substitute_vars(cfg["hex"], ctx.vars)).replace(" ", "")
    if not hx or len(hx) % 2 != 0 or not _HEX_RE.match(hx):
        raise ScenarioError(f"mem.hex resolved to invalid hex string: {hx!r}")
    args: dict[str, Any] = {"addr": addr, "hex": hx}
    timeout_ms = ctx.default_timeout_ms(cfg.get("timeout_ms", step.get("timeout_ms")))
    if timeout_ms is not None:
        args["timeout_ms"] = timeout_ms
    reply = ctx.run_command_with_error_policy(step, "mem_write", args)
    return f"mem_write {cfg['addr']} ({len(hx) // 2}B)", reply


def _step_set(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["set"]
    results: dict[str, Any] = {}
    last_reply: dict[str, Any] = {}
    keys = list(cfg.keys())
    for k, raw_val in cfg.items():
        val = substitute_vars(raw_val, ctx.vars)
        try:
            r = ctx.request("settings_set", name=k, value=val)
        except Exception as exc:
            if step.get("expect_error") is not None or step.get("allow_error"):
                r = ctx.handle_caught_error(step, exc)
                return f"set {', '.join(keys)}", r
            raise ScenarioError(f"settings_set {k}={val!r}: {exc}") from exc
        results[k] = r.get("value", val)
        last_reply = r

    if step.get("expect_error") is not None:
        raise ScenarioError(
            f"expected error containing {step['expect_error']!r}, but 'settings_set' succeeded"
        )
    combined = dict(last_reply)
    combined["settings"] = results
    ctx.apply_expect_and_save(step, combined)
    return f"set {', '.join(keys)}", combined


def _step_var(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["var"]
    results: dict[str, Any] = {}
    last_reply: dict[str, Any] = {}
    keys = list(cfg.keys())
    for k, raw_val in cfg.items():
        val = substitute_vars(raw_val, ctx.vars)
        if not _is_int(val):
            raise ScenarioError(f"var {k!r} value must resolve to int, got {val!r}")
        try:
            r = ctx.request("var_set", name=k, value=val)
        except Exception as exc:
            if step.get("expect_error") is not None or step.get("allow_error"):
                r = ctx.handle_caught_error(step, exc)
                return f"var {', '.join(keys)}", r
            raise ScenarioError(f"var_set {k}={val!r}: {exc}") from exc
        results[k] = r.get("value", val)
        last_reply = r

    if step.get("expect_error") is not None:
        raise ScenarioError(
            f"expected error containing {step['expect_error']!r}, but 'var_set' succeeded"
        )
    combined = dict(last_reply)
    combined["vars"] = results
    ctx.apply_expect_and_save(step, combined)
    return f"var {', '.join(keys)}", combined


def _step_log(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    mode = step["log"]
    req_args: dict[str, Any] = {}
    if "max" in step:
        req_args["max"] = step["max"]
    if "since" in step:
        since_val = substitute_vars(step["since"], ctx.vars)
        if not _is_int(since_val) or since_val < 0:
            raise ScenarioError(f"log.since must resolve to non-negative int, got {since_val!r}")
        req_args["since"] = since_val
    elif step.get("since_start"):
        # log_tail without 'since' returns the LAST 'max' lines; pass since=0 to read from start.
        req_args["since"] = 0
        req_args.setdefault("max", 2000)
    else:
        # Default / since_last: resume from the tracked sequence cursor if available.
        if ctx.log_cursor is not None:
            req_args["since"] = ctx.log_cursor

    reply = ctx.request("log_tail", **req_args)
    lines = reply.get("lines") or []
    if "next" in reply and _is_int(reply["next"]):
        ctx.log_cursor = reply["next"]
    elif lines:
        seqs = [ln["seq"] for ln in lines if isinstance(ln, dict) and _is_int(ln.get("seq"))]
        if seqs:
            ctx.log_cursor = max(seqs) + 1

    joined = "\n".join(
        str(ln.get("text", "")) if isinstance(ln, dict) else str(ln) for ln in lines
    )

    if mode == "mark":
        ctx.apply_expect_and_save(step, reply)
        return f"log mark (cursor={ctx.log_cursor})", reply

    if mode == "contains":
        needle = str(substitute_vars(step["text"], ctx.vars))
        if needle not in joined:
            raise ScenarioError(
                f"log did not contain {needle!r} (checked {len(lines)} line(s))"
            )
        desc = f"log contains {needle!r}"
    elif mode == "not_contains":
        needle = str(substitute_vars(step["text"], ctx.vars))
        if needle in joined:
            raise ScenarioError(f"log unexpectedly contained {needle!r}")
        desc = f"log not_contains {needle!r}"
    elif mode == "regex":
        raw_pat = step.get("pattern", step.get("text"))
        pattern = str(substitute_vars(raw_pat, ctx.vars))
        try:
            matched = re.search(pattern, joined, re.MULTILINE) is not None
        except re.error as exc:
            raise ScenarioError(f"invalid regex {pattern!r}: {exc}") from exc
        if not matched:
            raise ScenarioError(
                f"log did not match /{pattern}/ (checked {len(lines)} line(s))"
            )
        desc = f"log regex /{pattern}/"
    else:
        raise ScenarioError(f"unknown log mode {mode!r}")

    ctx.apply_expect_and_save(step, reply)
    return desc, reply


def _step_sleep_ms(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    ms = substitute_vars(step["sleep_ms"], ctx.vars)
    if not _is_number(ms) or ms < 0:
        raise ScenarioError(f"sleep_ms must resolve to non-negative number, got {ms!r}")
    ctx.sleep(ms / 1000.0)
    return f"sleep_ms {ms}", None


def _step_repeat(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cfg = step["repeat"]
    times = substitute_vars(cfg["times"], ctx.vars)
    if not _is_int(times) or times < 0:
        raise ScenarioError(f"repeat.times must resolve to non-negative int, got {times!r}")
    loop_var = cfg.get("as")
    substeps = cfg["steps"]

    for iteration in range(times):
        if loop_var:
            ctx.vars[loop_var] = iteration
        ok = _run_substeps(ctx, substeps, prefix=f"repeat[{iteration + 1}/{times}]")
        if not ok:
            raise ScenarioError(f"repeat failed on iteration {iteration + 1}/{times}")
    return f"repeat {times}x", None


def _step_if(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    cond = step["if"]
    cond_ok = True
    if "cmd" in cond:
        args = substitute_vars(cond.get("args") or {}, ctx.vars)
        _check_reserved_cmd_args(args)
        if "timeout_ms" in cond and "timeout_ms" not in args:
            args["timeout_ms"] = cond["timeout_ms"]
        try:
            reply = ctx.request(cond["cmd"], **args)
        except Exception as exc:
            if cond.get("allow_error", False):
                cond_ok = False
                reply = {}
            else:
                raise ScenarioError(f"if {cond['cmd']}: {exc}") from exc
        else:
            if "expect" in cond:
                cond_ok = len(check_expect(cond["expect"], reply, ctx.vars)) == 0
            if cond_ok:
                ctx.apply_save(cond.get("save"), reply)
    else:
        cond_ok = len(check_expect(cond["expect"], ctx.vars, ctx.vars)) == 0

    branch_name = "then" if cond_ok else "else"
    branch_steps = step.get(branch_name) or []
    if branch_steps:
        ok = _run_substeps(ctx, branch_steps, prefix=f"if->{branch_name}")
        if not ok:
            raise ScenarioError(f"if '{branch_name}' branch failed")
    return f"if -> {branch_name}", None


def _step_comment(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    return f"comment: {step['comment']}", None


def _step_key(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    return input_inject.step_key(ctx, step, substitute_vars, ScenarioError)


def _step_xpad(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    return input_inject.step_xpad(ctx, step, substitute_vars, ScenarioError)


def _step_snapshot(ctx: _RunContext, step: dict[str, Any]) -> tuple[str, dict[str, Any] | None]:
    from . import snapshot as _snapshot

    cfg = substitute_vars(step["snapshot"], ctx.vars)
    game = cfg.get("game")
    root = cfg.get("root")
    if "load" in cfg:
        name = str(cfg["load"])
        settle = int(cfg.get("settle_frames", 3))
        timeout = float(cfg.get("timeout", 120.0))
        pos = cfg.get("pos")
        reply = _snapshot.load_snapshot(
            ctx.client,
            name,
            game=game,
            pos=pos,
            settle_frames=settle,
            timeout=timeout,
            root=root,
        )
        ctx.apply_expect_and_save(step, reply)
        return f"snapshot load {name}", reply
    name = str(cfg["save"])
    notes = str(cfg.get("notes", ""))
    reply = _snapshot.save_snapshot(ctx.client, name, notes=notes, game=game, root=root)
    ctx.apply_expect_and_save(step, reply)
    return f"snapshot save {name}", reply


_STEP_HANDLERS: dict[str, StepHandler] = {
    "cmd": _step_cmd,
    "wait": _step_wait,
    "step": _step_step,
    "pause": _step_pause,
    "resume": _step_resume,
    "press": _step_press,
    "tap": _step_tap,
    "pad": _step_pad,
    "key": _step_key,
    "xpad": _step_xpad,
    "shot": _step_shot,
    "record": _step_record,
    "until": _step_until,
    "peek": _step_peek,
    "poke": _step_poke,
    "mem": _step_mem,
    "set": _step_set,
    "var": _step_var,
    "log": _step_log,
    "sleep_ms": _step_sleep_ms,
    "repeat": _step_repeat,
    "if": _step_if,
    "comment": _step_comment,
    "snapshot": _step_snapshot,
}


# =============================================================================
# Step execution & report writing
# =============================================================================


def _describe_step_fallback(step: dict[str, Any], kind: str) -> str:
    if isinstance(step.get("label"), str) and step["label"]:
        return step["label"]
    if kind == "cmd":
        return f"cmd {step.get('cmd', '')}"
    if kind == "shot":
        cfg = step["shot"]
        name = cfg.get("name", "") if isinstance(cfg, dict) else cfg
        return f"shot {name}"
    if kind == "until":
        return f"until {step['until'].get('cmd', '')}"
    if kind == "snapshot":
        cfg = step.get("snapshot")
        if isinstance(cfg, dict):
            if "load" in cfg:
                return f"snapshot load {cfg['load']}"
            if "save" in cfg:
                return f"snapshot save {cfg['save']}"
    return kind


def _run_one_step(
    ctx: _RunContext,
    step: dict[str, Any],
    *,
    tag: str,
    record_list: list[dict[str, Any]],
    step_index: int,
    fatal: bool = True,
) -> bool:
    kind, _ = _identify_step_kind(step)
    assert kind is not None
    handler = _STEP_HANDLERS[kind]
    t0 = ctx.clock()
    label = step.get("label")
    try:
        desc, _reply = handler(ctx, step)
    except Exception as exc:
        elapsed_ms = int(round((ctx.clock() - t0) * 1000))
        desc = label or _describe_step_fallback(step, kind)
        err_msg = str(exc)
        status_word = "FAIL" if fatal else "WARN"
        ctx.log(f"{tag} {status_word:<4} {desc} ({elapsed_ms} ms): {err_msg}")
        record_list.append(
            {
                "index": step_index,
                "kind": kind,
                "description": desc,
                "ok": False,
                "duration_ms": elapsed_ms,
                "error": err_msg,
            }
        )
        if fatal:
            ctx.failures.append(
                {"step": step_index, "description": desc, "error": err_msg}
            )
        return False

    elapsed_ms = int(round((ctx.clock() - t0) * 1000))
    display_desc = label or desc
    ctx.log(f"{tag} ok   {display_desc} ({elapsed_ms} ms)")
    record_list.append(
        {
            "index": step_index,
            "kind": kind,
            "description": display_desc,
            "ok": True,
            "duration_ms": elapsed_ms,
            "error": None,
        }
    )
    return True


def _run_substeps(ctx: _RunContext, steps: list[dict[str, Any]], prefix: str) -> bool:
    all_ok = True
    total = len(steps)
    for i, sub in enumerate(steps, start=1):
        tag = f"  [{prefix} {i}/{total}]"
        ok = _run_one_step(
            ctx,
            sub,
            tag=tag,
            record_list=ctx.step_records,
            step_index=len(ctx.step_records) + 1,
            fatal=True,
        )
        if not ok:
            all_ok = False
            cont = sub.get("continue_on_fail", ctx.defaults.get("continue_on_fail", False))
            if not cont:
                return False
    return all_ok


def _resolve_launch_config(ctx: _RunContext, raw_launch: dict[str, Any]) -> dict[str, Any]:
    """Substitute ``$var`` / ``${var}`` references in ``launch`` and validate resolved types."""
    lc = substitute_vars(raw_launch, ctx.vars)
    if not isinstance(lc, dict):
        raise ScenarioError("launch block must resolve to an object")

    raw_game = lc.get("game")
    if raw_game is None and "game" in ctx.scenario:
        raw_game = substitute_vars(ctx.scenario["game"], ctx.vars)
    game = raw_game or "gow1"
    if not isinstance(game, str) or not game.strip():
        raise ScenarioError(f"launch.game must resolve to a non-empty string, got {game!r}")

    if "port" in lc:
        port_val = lc["port"]
        if not _is_int(port_val) or not (1 <= port_val <= 65535):
            raise ScenarioError(f"launch.port must resolve to an int in 1..65535, got {port_val!r}")
        if ctx.port_override is None:
            ctx.port = int(port_val)

    for bk in ("headless", "visible", "fixed_step", "paused", "restart", "wait", "audio"):
        if bk in lc and not isinstance(lc[bk], bool):
            raise ScenarioError(f"launch.{bk} must resolve to a boolean, got {lc[bk]!r}")

    if "timeout" in lc and (not _is_number(lc["timeout"]) or lc["timeout"] <= 0):
        raise ScenarioError(f"launch.timeout must resolve to a positive number, got {lc['timeout']!r}")

    if "fps" in lc and lc["fps"] is not None:
        if not _is_int(lc["fps"]) or not (0 <= lc["fps"] <= 1000):
            raise ScenarioError(f"launch.fps must resolve to an int in 0..1000, got {lc['fps']!r}")

    if "level" in lc and lc["level"] is not None and not isinstance(lc["level"], str):
        raise ScenarioError(f"launch.level must resolve to a string or null, got {lc['level']!r}")

    if "size" in lc and lc["size"] is not None:
        sv = lc["size"]
        if not isinstance(sv, str) or not _SIZE_STR_RE.fullmatch(sv.strip()):
            raise ScenarioError(f"launch.size must resolve to \"WxH\", got {sv!r}")

    if "env" in lc and lc["env"] is not None:
        if not isinstance(lc["env"], dict):
            raise ScenarioError(f"launch.env must resolve to an object, got {lc['env']!r}")
        for ek, ev in lc["env"].items():
            if not isinstance(ek, str) or not ek:
                raise ScenarioError(f"launch.env key must be a non-empty string, got {ek!r}")
            if isinstance(ev, bool) or not isinstance(ev, (str, int, float)):
                raise ScenarioError(f"launch.env.{ek} must resolve to a string or number, got {ev!r}")

    resolved = dict(lc)
    resolved["game"] = game
    return resolved


def _handle_launch_or_attach(ctx: _RunContext) -> None:
    raw_launch = ctx.scenario.get("launch")
    if raw_launch is not None:
        launch_cfg = _resolve_launch_config(ctx, raw_launch)
        runner_mod = ctx.get_runner()
        game = launch_cfg["game"]
        restart = bool(launch_cfg.get("restart", False))

        # Ensure ctx.client targets ctx.port (e.g. when launch.port differs from client.port).
        # Leave fake clients without a 'port' attribute untouched.
        client_closed = False
        if hasattr(ctx.client, "port") and getattr(ctx.client, "port") != ctx.port:
            if hasattr(ctx.client, "close"):
                try:
                    ctx.client.close()
                except Exception:
                    pass
                client_closed = True
            ctx.client.port = ctx.port

        if restart:
            need_launch = True
        else:
            existing = runner_mod.running(port=ctx.port)
            same_game = (
                isinstance(existing, dict)
                and existing.get("game") == game
                and bool(existing.get("responding", True))
            )
            need_launch = not same_game

        if need_launch:
            t0 = ctx.clock()
            runner_mod.stop(port=ctx.port)
            if not client_closed and hasattr(ctx.client, "close"):
                try:
                    ctx.client.close()
                except Exception:
                    pass
            launch_kwargs: dict[str, Any] = {
                "game": game,
                "port": ctx.port,
                "headless": bool(launch_cfg.get("headless", False)),
                "visible": bool(launch_cfg.get("visible", False)),
                "paused": bool(launch_cfg.get("paused", False)),
                "fixed_step": bool(launch_cfg.get("fixed_step", False)),
                "wait": bool(launch_cfg.get("wait", True)),
                "timeout": float(launch_cfg.get("timeout", 180.0)),
            }
            if launch_cfg.get("level") is not None:
                launch_kwargs["level"] = launch_cfg["level"]
            if launch_cfg.get("fps") is not None:
                launch_kwargs["fps"] = int(launch_cfg["fps"])
            if launch_cfg.get("audio"):
                launch_kwargs["audio"] = True
            if launch_cfg.get("size") is not None:
                launch_kwargs["size"] = launch_cfg["size"].strip()
            if launch_cfg.get("native"):
                launch_kwargs["native"] = True
            if launch_cfg.get("env") is not None:
                launch_kwargs["env"] = {
                    str(k): str(v) for k, v in launch_cfg["env"].items()
                }
            runner_mod.launch(**launch_kwargs)
            ctx._info_cache = None
            elapsed_ms = int(round((ctx.clock() - t0) * 1000))
            ctx.log(f"[init] ok   launch {game} on port {ctx.port} ({elapsed_ms} ms)")
        else:
            ctx.log(f"[init] ok   reusing running {game} on port {ctx.port}")
    else:
        # No launch block: attach to an already-running game and fail clearly if none answers.
        try:
            ctx.request("ping")
        except Exception as exc:
            raise ScenarioError(
                f"no running game answered on port {ctx.port} "
                f"(scenario has no 'launch' block): {exc}"
            ) from exc


def _write_report(
    ctx: _RunContext,
    *,
    passed: bool,
    started_iso: str,
    total_ms: int,
) -> None:
    report: dict[str, Any] = {
        "name": ctx.name,
        "slug": ctx.slug,
        "passed": passed,
        "started_at": started_iso,
        "duration_ms": total_ms,
        "steps": ctx.step_records,
        "finally": ctx.finally_records,
        "failures": ctx.failures,
        "shots": ctx.shots,
        "vars": ctx.vars,
    }
    if ctx.recordings:
        report["recordings"] = ctx.recordings
    try:
        ctx.run_dir.mkdir(parents=True, exist_ok=True)
        ctx.report_path.write_text(
            json.dumps(report, indent=2, default=str) + "\n",
            encoding="utf-8",
        )
    except OSError as exc:
        ctx.log(f"[warn] could not write report {ctx.report_path}: {exc}")


# =============================================================================
# Public entry points: run, run_file, main
# =============================================================================


def run(
    scenario: dict[str, Any],
    client: Any,
    log: Callable[[str], Any] = print,
    *,
    runner: Any = None,
    png: Any = None,
    symbols: Any = None,
    base_dir: str | os.PathLike[str] | None = None,
    out_dir: str | os.PathLike[str] | None = None,
    vars: dict[str, Any] | None = None,
    port_override: int | None = None,
    slug_override: str | None = None,
    clock: Callable[[], float] | None = None,
    sleep: Callable[[float], None] | None = None,
) -> bool:
    """Validate and execute a scenario dictionary.

    Returns ``True`` when every step passes, ``False`` on validation or step failure.
    Always runs ``finally`` steps (after successful launch/attach) and stops the
    game when ``stop: true``.
    """
    validation_errors = validate(scenario)
    if validation_errors:
        log(f"FAIL invalid scenario ({len(validation_errors)} error(s)):")
        for err in validation_errors:
            log(f"  - {err}")
        return False

    ctx = _RunContext(
        scenario,
        client,
        log,
        runner=runner,
        png=png,
        symbols=symbols,
        base_dir=base_dir,
        out_dir=out_dir,
        vars=vars,
        port_override=port_override,
        slug_override=slug_override,
        clock=clock,
        sleep=sleep,
    )

    started_iso = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    t_start = ctx.clock()
    ctx.log(f"=== scenario: {ctx.name} ===")

    passed = True
    attached = False
    try:
        try:
            _handle_launch_or_attach(ctx)
            attached = True
        except Exception as exc:
            passed = False
            msg = str(exc)
            ctx.log(f"[init] FAIL {msg}")
            ctx.failures.append({"step": 0, "description": "launch/attach", "error": msg})

        if attached:
            steps = scenario["steps"]
            total = len(steps)
            width = max(2, len(str(total)))
            for idx, step in enumerate(steps, start=1):
                tag = f"[{idx:>{width}}/{total}]"
                ok = _run_one_step(
                    ctx,
                    step,
                    tag=tag,
                    record_list=ctx.step_records,
                    step_index=idx,
                    fatal=True,
                )
                if not ok:
                    passed = False
                    cont = step.get(
                        "continue_on_fail", ctx.defaults.get("continue_on_fail", False)
                    )
                    if not cont:
                        break
    finally:
        if attached:
            fin_steps = scenario.get("finally") or []
            fin_total = len(fin_steps)
            for idx, fstep in enumerate(fin_steps, start=1):
                _run_one_step(
                    ctx,
                    fstep,
                    tag=f"[fin {idx}/{fin_total}]",
                    record_list=ctx.finally_records,
                    step_index=idx,
                    fatal=False,
                )

        if scenario.get("stop"):
            try:
                runner_mod = ctx.get_runner()
                runner_mod.stop(port=ctx.port)
                ctx.log(f"[stop] ok   stopped game on port {ctx.port}")
            except Exception as exc:
                ctx.log(f"[stop] WARN failed to stop game on port {ctx.port}: {exc}")

    total_ms = int(round((ctx.clock() - t_start) * 1000))
    _write_report(ctx, passed=passed, started_iso=started_iso, total_ms=total_ms)

    verdict = "PASS" if passed else "FAIL"
    ctx.log(
        f"--- {verdict} {ctx.name} "
        f"({len(ctx.step_records)} steps, {len(ctx.failures)} failures, {total_ms} ms) "
        f"report: {ctx.report_path}"
    )
    return passed


def run_file(
    path: str | os.PathLike[str],
    client: Any,
    log: Callable[[str], Any] = print,
    *,
    runner: Any = None,
    png: Any = None,
    symbols: Any = None,
    base_dir: str | os.PathLike[str] | None = None,
    out_dir: str | os.PathLike[str] | None = None,
    vars: dict[str, Any] | None = None,
    port_override: int | None = None,
    slug_override: str | None = None,
    clock: Callable[[], float] | None = None,
    sleep: Callable[[float], None] | None = None,
) -> bool:
    """Load a JSON/JSONC scenario file and run it."""
    p = Path(path).resolve()
    try:
        scenario = load_scenario(p)
    except Exception as exc:
        log(f"FAIL failed to load scenario {p}: {exc}")
        return False

    if "name" not in scenario:
        scenario = dict(scenario)
        scenario["name"] = p.stem

    eff_base = p.parent if base_dir is None else base_dir
    return run(
        scenario,
        client,
        log=log,
        runner=runner,
        png=png,
        symbols=symbols,
        base_dir=eff_base,
        out_dir=out_dir,
        vars=vars,
        port_override=port_override,
        slug_override=slug_override,
        clock=clock,
        sleep=sleep,
    )


def main(argv: list[str] | None = None) -> int:
    """Command-line entry point: validate or run one or more scenario files."""
    parser = argparse.ArgumentParser(
        description="Run or validate God of War Collection PC harness scenarios."
    )
    parser.add_argument("files", nargs="+", help="Scenario JSON/JSONC file(s)")
    parser.add_argument(
        "--port",
        type=int,
        default=None,
        help=f"Harness TCP port (default: $GOWC_HARNESS_PORT or {DEFAULT_PORT})",
    )
    parser.add_argument(
        "--validate-only",
        action="store_true",
        help="Validate scenario files without connecting to or launching the game",
    )
    parser.add_argument(
        "--out-dir",
        default=None,
        help="Override scenario output directory for reports and screenshots",
    )
    parser.add_argument(
        "--set",
        dest="set_vars",
        action="append",
        metavar="KEY=VALUE",
        help="Override a scenario variable (repeatable; JSON-parsed when valid, else string)",
    )
    args = parser.parse_args(argv)

    try:
        var_overrides = parse_set_args(args.set_vars)
    except ValueError as exc:
        print(f"error: --set: {exc}", file=sys.stderr)
        return 2

    all_ok = True
    if args.validate_only:
        for file_path in args.files:
            try:
                data = load_scenario(file_path)
            except Exception as exc:
                print(f"FAIL {file_path}: {exc}")
                all_ok = False
                continue
            errs = validate(data)
            if errs:
                print(f"FAIL {file_path} ({len(errs)} error(s)):")
                for e in errs:
                    print(f"  - {e}")
                all_ok = False
            else:
                print(f"OK   {file_path}")
        return 0 if all_ok else 1

    client_mod = _lazy_import("client", "CLI scenario execution")
    for file_path in args.files:
        client = client_mod.HarnessClient(port=args.port)
        try:
            ok = run_file(
                file_path,
                client,
                out_dir=args.out_dir,
                vars=var_overrides or None,
            )
            if not ok:
                all_ok = False
        finally:
            client.close()
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
