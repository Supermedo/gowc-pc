"""Crash reports of gow1.exe / gow2.exe / gamesel.exe: find, symbolize and summarize them.

With the agent harness on (or GOWC_CRASHDUMP=1) a crashing game writes ``gowc_crash.json`` and a minidump
``gowc_crash.dmp`` beside its exe (``src/platform/crash_report.cpp``). For a harness instance that is the run
folder ``build/harness/run/<game>[-<port>]/``; ``runner.launch`` moves an earlier report into
``crashes/<time>-pid<pid>/`` there (with a hard link to the exe that crashed) before it starts the game again.

This module names every stack frame from the exe's COFF symbols (``symbols.py``), adds the function's PS3 address
tag (``// @gow1 0016670c``) and, when ``addr2line`` is installed, the source line and inlined calls from the exe's
DWARF. ``gowc-harness crash`` and the MCP tool ``gowc_crash`` print the result.

Standard library only; Python 3.9+.
"""
from __future__ import annotations

import json
import os
import shutil
import struct
import subprocess
import time
from pathlib import Path
from typing import Any, Dict, Iterable, List, Mapping, Optional, Sequence, Tuple

from . import symbols as _symbols

CRASH_JSON = "gowc_crash.json"
CRASH_DMP = "gowc_crash.dmp"
ARCHIVE_DIRNAME = "crashes"
KEEP_ARCHIVES = 10
GAMES = ("gow1", "gow2", "gamesel")
SCHEMA_PREFIX = "gowc-crash/"

_REPO_ROOT = Path(__file__).resolve().parents[3]
_SRC_ROOT = _REPO_ROOT / "src"
_CMAKE_DIR = _REPO_ROOT / "build" / "harness" / "cmake"
_LINUX_BUILD_DIR = _REPO_ROOT / "build" / "linux"
_ADDR2LINE_NAMES = ("addr2line", "llvm-addr2line", "x86_64-w64-mingw32-addr2line")


class CrashReportError(Exception):
    """A crash report is missing or unreadable."""


# ---------------------------------------------------------------- reading reports


def load_report(path: os.PathLike[str] | str) -> Dict[str, Any]:
    """Parse a gowc_crash.json (tolerates bytes that are not UTF-8)."""
    p = Path(path)
    try:
        text = p.read_bytes().decode("utf-8", errors="replace")
    except OSError as exc:
        raise CrashReportError(f"cannot read crash report {p}: {exc}") from exc
    try:
        data = json.loads(text)
    except json.JSONDecodeError as exc:
        raise CrashReportError(f"crash report {p} is not valid JSON: {exc}") from exc
    if not isinstance(data, dict) or not str(data.get("schema", "")).startswith(SCHEMA_PREFIX):
        raise CrashReportError(f"{p} is not a gowc crash report (no schema '{SCHEMA_PREFIX}N')")
    return data


def _hex(value: Any) -> Optional[int]:
    if isinstance(value, bool):
        return None
    if isinstance(value, int):
        return value
    if isinstance(value, str):
        try:
            return int(value, 0)
        except ValueError:
            return None
    return None


# ---------------------------------------------------------------- where reports are


def report_candidates(run_dir: os.PathLike[str] | str) -> List[Path]:
    """Every crash report of a run folder: the current one and the archived ones."""
    rdir = Path(run_dir)
    out: List[Path] = []
    cur = rdir / CRASH_JSON
    if cur.is_file():
        out.append(cur)
    arch = rdir / ARCHIVE_DIRNAME
    if arch.is_dir():
        out.extend(p for p in arch.glob(f"*/{CRASH_JSON}") if p.is_file())
    return out


def _mtime(p: Path) -> float:
    try:
        return p.stat().st_mtime
    except OSError:
        return 0.0


def latest_report(run_dirs: Iterable[os.PathLike[str] | str]) -> Optional[Path]:
    """The newest crash report (by file time) found in any of ``run_dirs``."""
    best: Optional[Path] = None
    for rdir in run_dirs:
        for cand in report_candidates(rdir):
            if best is None or _mtime(cand) > _mtime(best):
                best = cand
    return best


def current_report(run_dir: os.PathLike[str] | str, started: Optional[float] = None) -> Optional[Path]:
    """The run folder's not-yet-archived report, if the run that started at ``started`` (time.time()) wrote it."""
    cur = Path(run_dir) / CRASH_JSON
    if not cur.is_file():
        return None
    if started is not None and _mtime(cur) < float(started) - 2.0:
        return None
    return cur


def archive_reports(run_dir: os.PathLike[str] | str, keep: int = KEEP_ARCHIVES) -> Optional[Path]:
    """Move the run folder's gowc_crash.json/.dmp into crashes/<time>-pid<pid>/ (with the exe that crashed).

    Called before a new launch, so the folder's current report always belongs to its latest run. Keeps the
    ``keep`` newest archives. Returns the archive folder, or None when there was nothing to move.
    """
    rdir = Path(run_dir)
    cur = rdir / CRASH_JSON
    if not cur.is_file():
        return None
    try:
        report = load_report(cur)
    except CrashReportError:
        report = {}
    stamp = time.strftime("%Y%m%d-%H%M%S", time.localtime(_mtime(cur)))
    pid = report.get("pid")
    name = f"{stamp}-pid{pid}" if isinstance(pid, int) else stamp
    arch_root = rdir / ARCHIVE_DIRNAME
    dest = arch_root / name
    n = 1
    while dest.exists():
        n += 1
        dest = arch_root / f"{name}-{n}"
    dest.mkdir(parents=True)
    os.replace(cur, dest / CRASH_JSON)
    dmp = rdir / CRASH_DMP
    if dmp.is_file():
        os.replace(dmp, dest / CRASH_DMP)
    # the exe that crashed, for symbols after the next build replaced it (a hard link costs no space)
    exe_name = (report.get("exe") or {}).get("name") if isinstance(report.get("exe"), dict) else None
    if isinstance(exe_name, str) and exe_name and "/" not in exe_name and "\\" not in exe_name:
        exe = rdir / exe_name
        if exe.is_file():
            try:
                os.link(exe, dest / exe_name)
            except OSError:
                pass
    # prune
    others = sorted((p for p in arch_root.iterdir() if p.is_dir() and p != dest), key=lambda p: (_mtime(p), p.name),
                    reverse=True)
    for old in others[max(keep, 1) - 1:]:
        shutil.rmtree(old, ignore_errors=True)
    return dest


# ---------------------------------------------------------------- the exe that crashed


def pe_identity(exe_path: os.PathLike[str] | str) -> Optional[Dict[str, int]]:
    """TimeDateStamp, SizeOfImage and ImageBase of a PE32+ file (what the report's "exe" holds)."""
    try:
        with open(exe_path, "rb") as fp:
            dos = fp.read(64)
            if len(dos) < 64 or dos[:2] != b"MZ":
                return None
            (e_lfanew,) = struct.unpack_from("<I", dos, 0x3C)
            fp.seek(e_lfanew)
            hdr = fp.read(24 + 64)
    except OSError:
        return None
    if len(hdr) < 24 + 64 or hdr[:4] != b"PE\0\0":
        return None
    (timestamp,) = struct.unpack_from("<I", hdr, 8)
    (magic,) = struct.unpack_from("<H", hdr, 24)
    if magic != 0x20B:
        return None
    (image_base,) = struct.unpack_from("<Q", hdr, 24 + 24)
    (size_of_image,) = struct.unpack_from("<I", hdr, 24 + 56)
    return {"timestamp": timestamp, "size_of_image": size_of_image, "image_base": image_base}


def elf_identity(exe_path: os.PathLike[str] | str) -> Optional[Dict[str, Any]]:
    """GNU build-id and file size of an ELF64 little-endian binary (what Linux crash reports record)."""
    try:
        st = os.stat(exe_path)
        with open(exe_path, "rb") as fp:
            ehdr = fp.read(64)
            if len(ehdr) < 64 or ehdr[:4] != b"\x7fELF" or ehdr[4] != 2 or ehdr[5] != 1:
                return None
            e_phoff = struct.unpack_from("<Q", ehdr, 32)[0]
            e_phentsize, e_phnum = struct.unpack_from("<HH", ehdr, 54)
            build_id: Optional[str] = None
            if e_phoff and e_phnum and e_phentsize >= 56:
                fp.seek(e_phoff)
                ph_bytes = fp.read(e_phnum * e_phentsize)
                for i in range(e_phnum):
                    off = i * e_phentsize
                    if off + 56 > len(ph_bytes):
                        break
                    p_type, _p_flags, p_offset, _p_vaddr, _p_paddr, p_filesz = struct.unpack_from(
                        "<IIQQQQ", ph_bytes, off
                    )
                    if p_type != 4 or p_filesz == 0 or p_filesz > (1 << 20):  # PT_NOTE
                        continue
                    fp.seek(p_offset)
                    note = fp.read(p_filesz)
                    pos = 0
                    while pos + 12 <= len(note):
                        n_namesz, n_descsz, n_type = struct.unpack_from("<III", note, pos)
                        pos += 12
                        name_pad = (n_namesz + 3) & ~3
                        desc_pad = (n_descsz + 3) & ~3
                        if pos + name_pad + desc_pad > len(note):
                            break
                        name = note[pos : pos + n_namesz]
                        desc = note[pos + name_pad : pos + name_pad + n_descsz]
                        if n_type == 3 and name == b"GNU\x00" and n_descsz > 0:  # NT_GNU_BUILD_ID
                            build_id = desc.hex()
                            break
                        pos += name_pad + desc_pad
                    if build_id:
                        break
            return {"build_id": build_id, "file_size": int(st.st_size)}
    except OSError:
        return None


def _exe_matches(report: Mapping[str, Any], exe_path: Path) -> Optional[bool]:
    exe = report.get("exe") if isinstance(report.get("exe"), dict) else {}
    ident = pe_identity(exe_path)
    if ident is not None:
        want_ts, want_size = _hex(exe.get("timestamp")), _hex(exe.get("size"))
        if want_ts is None:
            return None
        return ident["timestamp"] == want_ts and (want_size is None or ident["size_of_image"] == want_size)
    eident = elf_identity(exe_path)
    if eident is not None:
        want_bid = exe.get("build_id")
        if isinstance(want_bid, str) and want_bid and eident.get("build_id"):
            return str(eident["build_id"]).lower() == want_bid.lower()
        want_fsize = _hex(exe.get("file_size"))
        if want_fsize is not None:
            return eident["file_size"] == want_fsize
    return None


def find_exe(
    report: Mapping[str, Any], report_path: os.PathLike[str] | str, override: Optional[str] = None
) -> Tuple[Optional[Path], Optional[bool]]:
    """The exe to symbolize with, and whether it is the very build that crashed (None: cannot tell).

    Looks beside the report, in the run folder above an archive, in build/harness/cmake/ and build/linux/,
    and at report["exe"]["path"] when local; prefers a match.
    """
    if override:
        p = Path(override).expanduser()
        return (p, _exe_matches(report, p)) if p.is_file() else (None, None)
    exe = report.get("exe") if isinstance(report.get("exe"), dict) else {}
    name = exe.get("name") if isinstance(exe.get("name"), str) else None
    if not name:
        game = report.get("game")
        name = f"{game}.exe" if isinstance(game, str) and game else None
    if not name:
        return None, None
    rp = Path(report_path).resolve()
    cands: List[Path] = [rp.parent / name]
    if rp.parent.parent.name == ARCHIVE_DIRNAME:
        cands.append(rp.parent.parent.parent / name)
    cands.append(_CMAKE_DIR / name)
    cands.append(_LINUX_BUILD_DIR / name)
    raw_path = exe.get("path")
    if isinstance(raw_path, str) and raw_path.startswith("/"):
        cands.append(Path(raw_path))
    first: Optional[Tuple[Path, Optional[bool]]] = None
    for c in cands:
        if not c.is_file():
            continue
        m = _exe_matches(report, c)
        if m:
            return c, True
        if first is None:
            first = (c, m)
    return first if first else (None, None)


# ---------------------------------------------------------------- source lines (optional: addr2line)


def _find_addr2line() -> Optional[str]:
    override = os.environ.get("GOWC_ADDR2LINE", "").strip()
    if override:
        return override if (os.path.isfile(override) or shutil.which(override)) else None
    for name in _ADDR2LINE_NAMES:
        found = shutil.which(name)
        if found:
            return found
    if os.name == "nt":
        # Windows hosts: MSYS2 CLANG64's addr2line, beside the clang++ a Windows build uses (not always on PATH)
        from . import runner as _runner

        bin_dir = _runner.find_windows_toolchain().get("bin_dir")
        for name in _ADDR2LINE_NAMES if bin_dir else ():
            found = shutil.which(name, path=bin_dir)
            if found:
                return found
    return None


def _repo_relative(path: str) -> str:
    p = path.replace("\\", "/")
    if p.startswith("/src/src/"):   # built in the podman container, which mounts the repo at /src
        return p[len("/src/"):]
    try:
        rel = os.path.relpath(p, str(_REPO_ROOT))
        if not rel.startswith(".."):
            return rel.replace("\\", "/")
    except ValueError:
        pass
    return p


def source_lines(exe_path: os.PathLike[str] | str, addrs: Sequence[int], timeout: float = 60.0) -> Dict[int, List[Dict[str, str]]]:
    """addr -> [{"function", "source"}, ...] from the exe's DWARF, innermost inlined call first.

    Empty when no addr2line is installed (GOWC_ADDR2LINE names one) or it fails.
    """
    tool = _find_addr2line()
    uniq = sorted(set(a for a in addrs if a > 0))
    if not tool or not uniq:
        return {}
    try:
        res = subprocess.run(
            [tool, "-e", str(exe_path), "-a", "-f", "-C", "-i"] + [f"0x{a:x}" for a in uniq],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=timeout,
            check=False,
        )
    except (OSError, subprocess.SubprocessError):
        return {}
    out: Dict[int, List[Dict[str, str]]] = {}
    cur: Optional[int] = None
    lines = res.stdout.decode("utf-8", errors="replace").splitlines()
    i = 0
    while i < len(lines):
        line = lines[i].strip()
        if line.startswith("0x") and " " not in line:
            try:
                cur = int(line, 16)
            except ValueError:
                cur = None
            i += 1
            continue
        if cur is None or i + 1 >= len(lines):
            i += 1
            continue
        func, loc = line, lines[i + 1].strip()
        i += 2
        if func == "??" and loc.startswith("??"):
            continue
        loc = loc.split(" (discriminator", 1)[0]
        out.setdefault(cur, []).append({"function": func, "source": _repo_relative(loc)})
    return out


# ---------------------------------------------------------------- symbolizing


class Symbolizer:
    """Names addresses of one exe: COFF symbol + offset, the PS3 address tags of that function, source lines."""

    def __init__(self, exe_path: Optional[Path], game: str, src_root: Optional[Path] = None,
                 table: Any = None, tags: Any = None) -> None:
        self.exe_path = exe_path
        self.game = game
        self.table = table
        if self.table is None and exe_path is not None:
            try:
                self.table = _symbols.load(str(exe_path))
            except (OSError, ValueError, struct.error):
                self.table = None
        self.tags = tags
        if self.tags is None:
            root = src_root if src_root is not None else _SRC_ROOT
            self.tags = _symbols.scan_tags(str(root)) if Path(root).is_dir() else _symbols.TagIndex([])

    @property
    def image_base(self) -> int:
        return int(getattr(self.table, "image_base", 0) or 0)

    def ps3_tags(self, function: str) -> List[Dict[str, Any]]:
        """The source tags of a function, this game's first: [{"tag": "@gow1 0016670c", "file", "line"}]."""
        if not function or self.tags is None:
            return []
        stripped = _symbols._strip_params_from_demangled(function)
        entries: List[Any] = []
        for key in (function, stripped):
            entries = self.tags.by_function(key)
            if entries:
                break
        seen = set()
        rows = []
        for e in sorted(entries, key=lambda e: (e.game != self.game, _symbols._KIND_PRIORITY.get(e.kind, 9))):
            if e.ps3_addr is None:
                tag = f"@sdk {e.tag_name or e.function}"
            else:
                kind = "" if e.kind in ("gow", "lib") else f"-{e.kind}"
                tag = f"@{e.game}{kind} {e.ps3_addr:08x}"
            if tag in seen:
                continue
            seen.add(tag)
            rows.append({"tag": tag, "file": _repo_relative(os.path.abspath(e.file)), "line": e.line})
        return rows

    def name(self, va: int) -> Optional[Tuple[str, int]]:
        if self.table is None:
            return None
        return self.table.nearest(va)


def _frame(addr: Optional[int], module: Optional[str], offset: Optional[int]) -> Dict[str, Any]:
    f: Dict[str, Any] = {}
    if addr is not None:
        f["addr"] = f"0x{addr:x}"
    if module:
        f["module"] = module
    if offset is not None:
        f["offset"] = f"0x{offset:x}"
        if module:
            f["where"] = f"{module}+0x{offset:x}"
    return f


def symbolize_frames(
    raw_frames: Sequence[Mapping[str, Any]],
    exe_name: str,
    sym: Symbolizer,
    *,
    return_addresses: bool = True,
    lines: Optional[Dict[int, List[Dict[str, str]]]] = None,
) -> List[Dict[str, Any]]:
    """Name each {"addr","module","offset"} frame of the exe; other modules keep module+offset only.

    ``return_addresses``: frames after the first are return addresses (their call is the byte before), which is
    what the source line is looked up for.
    """
    out = []
    for i, raw in enumerate(raw_frames):
        addr, off = _hex(raw.get("addr")), _hex(raw.get("offset"))
        module = raw.get("module") if isinstance(raw.get("module"), str) else None
        f = _frame(addr, module, off)
        f["index"] = i
        if module and off is not None and module.lower() == exe_name.lower() and sym.table is not None:
            va = sym.image_base + off
            f["va"] = f"0x{va:x}"
            named = sym.name(va)
            if named:
                f["function"], f["function_offset"] = named[0], named[1]
                tags = sym.ps3_tags(named[0])
                if tags:
                    f["ps3"] = [t["tag"] for t in tags]
                    f["defined_at"] = f"{tags[0]['file']}:{tags[0]['line']}"
            if lines is not None:
                look = va - 1 if (return_addresses and i > 0) else va
                chain = lines.get(look)
                if chain:
                    # addr2line -i lists the innermost inlined call first and the real (COFF) function last
                    f["source"] = chain[-1]["source"]
                    if len(chain) > 1:
                        f["inlined"] = [
                            f"{short_name(_symbols._strip_params_from_demangled(c['function']))} ({c['source']})"
                            for c in chain[:-1]
                        ]
        out.append(f)
    return out


def _line_addrs(frames: Sequence[Mapping[str, Any]], exe_name: str, base: int, return_addresses: bool) -> List[int]:
    out = []
    for i, raw in enumerate(frames):
        off = _hex(raw.get("offset"))
        module = raw.get("module")
        if off is None or not isinstance(module, str) or module.lower() != exe_name.lower():
            continue
        out.append(base + off - (1 if (return_addresses and i > 0) else 0))
    return out


def short_name(name: str, limit: int = 100) -> str:
    """A C++ name cut down for one line: template arguments and [abi:..] tags dropped when it is long."""
    if len(name) <= limit:
        return name
    out, depth, i = [], 0, 0
    while i < len(name):
        ch = name[i]
        if name.startswith("[abi:", i):
            end = name.find("]", i)
            if end != -1:
                i = end + 1
                continue
        if ch == "<" and not name.startswith("<lambda", i):
            if depth == 0:
                out.append("<…>")
            depth += 1
        elif ch == ">" and depth > 0:
            depth -= 1
        elif depth == 0:
            out.append(ch)
        i += 1
    text = "".join(out).replace("std::__1::", "std::")
    return text if len(text) <= limit * 2 else text[: limit * 2] + "…"


def _frame_label(f: Mapping[str, Any]) -> str:
    where = f.get("where") or f.get("addr") or "?"
    if "function" in f:
        text = f"{where}  {short_name(f['function'])}+0x{int(f.get('function_offset', 0)):x}"
    else:
        text = str(where)
    if f.get("ps3"):
        text += "  [" + ", ".join(f["ps3"]) + "]"
    if f.get("source"):
        text += f"  {f['source']}"
    elif f.get("defined_at"):
        text += f"  (defined at {f['defined_at']})"
    return text


def _exception_line(report: Mapping[str, Any]) -> str:
    exc = report.get("exception") if isinstance(report.get("exception"), dict) else {}
    name, code = exc.get("name", "?"), exc.get("code", "?")
    text = f"{name} ({code})"
    access = exc.get("access")
    if access:
        verb = {"read": "reading", "write": "writing", "execute": "executing"}.get(access, access)
        text += f" {verb} {exc.get('target', '?')}"
        if exc.get("target_kind"):
            text += f" ({exc['target_kind']})"
        if exc.get("target_module"):
            text += f" in {exc['target_module']}+{exc.get('target_offset', '?')}"
    return text


def summarize(
    report_path: os.PathLike[str] | str,
    *,
    exe: Optional[str] = None,
    src_root: Optional[Path] = None,
    max_log: int = 20,
    max_commands: int = 30,
    max_scan: int = 12,
    use_addr2line: bool = True,
    symbolizer: Optional[Symbolizer] = None,
) -> Dict[str, Any]:
    """Read a crash report and return its symbolized summary (JSON-ready), with "text": the compact form."""
    rpath = Path(report_path).resolve()
    report = load_report(rpath)
    exe_info = report.get("exe") if isinstance(report.get("exe"), dict) else {}
    game = str(report.get("game") or "")
    exe_name = str(exe_info.get("name") or (f"{game}.exe" if game else ""))
    exe_path, exe_match = find_exe(report, rpath, exe)
    sym = symbolizer or Symbolizer(exe_path, game, src_root=src_root)

    raw_stack = [f for f in report.get("stack", []) if isinstance(f, dict)]
    unwound = {(_hex(f.get("addr"))) for f in raw_stack}
    raw_scan: List[Dict[str, Any]] = []
    seen = set()
    for f in report.get("stack_scan", []):
        if not isinstance(f, dict):
            continue
        a = _hex(f.get("addr"))
        if a is None or a in unwound or a in seen:
            continue
        seen.add(a)
        raw_scan.append(f)

    lines: Dict[int, List[Dict[str, str]]] = {}
    if use_addr2line and exe_path is not None and sym.table is not None:
        want = _line_addrs(raw_stack, exe_name, sym.image_base, True)
        want += _line_addrs([{}] + raw_scan[:max_scan], exe_name, sym.image_base, True)
        lines = source_lines(exe_path, want)

    stack = symbolize_frames(raw_stack, exe_name, sym, lines=lines)
    # scanned words are all return addresses: index them from 1 so the line lookup uses the call
    scan = symbolize_frames([{}] + raw_scan[:max_scan], exe_name, sym, lines=lines)[1:]
    for i, f in enumerate(scan):
        f["index"] = i

    exc = report.get("exception") if isinstance(report.get("exception"), dict) else {}
    at = _frame(_hex(exc.get("address")), exc.get("module"), _hex(exc.get("offset")))
    if stack and stack[0].get("addr") == at.get("addr"):
        at = dict(stack[0])
    elif exc.get("module") and str(exc.get("module")).lower() == exe_name.lower():
        at = symbolize_frames([{"addr": exc.get("address"), "module": exc.get("module"), "offset": exc.get("offset")}],
                              exe_name, sym, lines=lines)[0]
    at.pop("index", None)

    harness = report.get("harness") if isinstance(report.get("harness"), dict) else {}
    thread = report.get("thread") if isinstance(report.get("thread"), dict) else {}
    commands = [c for c in report.get("commands", []) if isinstance(c, dict)][-max_commands:]
    log_tail = [str(x) for x in report.get("log_tail", [])][-max_log:] if max_log > 0 else []
    dump = report.get("minidump") if isinstance(report.get("minidump"), dict) else {}
    dump_file = dump.get("file")
    dmp_path = (rpath.parent / str(dump_file)) if isinstance(dump_file, str) and dump_file else None

    summary: Dict[str, Any] = {
        "report": str(rpath),
        "game": game,
        "time_utc": report.get("time_utc"),
        "pid": report.get("pid"),
        "uptime_ms": report.get("uptime_ms"),
        "exception": exc,
        "crash_at": at,
        "thread": thread,
        "harness": harness,
        "stack": stack,
        "stack_scan": scan,
        "registers": report.get("registers", {}),
        "commands": commands,
        "log_tail": log_tail,
        "minidump": str(dmp_path) if (dmp_path is not None and dmp_path.is_file()) else None,
        "minidump_state": dump.get("state"),
        "exe": str(exe_path) if exe_path else None,
        "exe_matches_crash": exe_match,
        "source_lines": bool(lines),
    }
    summary["text"] = format_text(summary)
    return summary


def _cap(items: Sequence[str], n: int = 4) -> List[str]:
    """The innermost ``n`` inlined calls, and how many more there are."""
    items = list(items)
    return items if len(items) <= n else items[:n] + [f"(+{len(items) - n} more inlined calls)"]


def format_text(s: Mapping[str, Any]) -> str:
    """The compact, readable form of a summary()."""
    out: List[str] = []
    exc_line = _exception_line({"exception": s.get("exception") or {}})
    out.append(f"{s.get('game') or 'game'} crashed: {exc_line}")
    at = s.get("crash_at") or {}
    exc = s.get("exception") or {}
    if exc.get("access") == "execute" and _hex(exc.get("address")) == 0:
        out.append("  at 0x0: a call through a null function pointer (frame #1 made the call)")
    else:
        out.append(f"  at {_frame_label(at)}")
        for chain in _cap(at.get("inlined", [])):
            out.append(f"     in inlined {chain}")
    th = s.get("thread") or {}
    hz = s.get("harness") or {}
    bits = [f"thread {th.get('id', '?')}" + (f" \"{th['name']}\"" if th.get("name") else "") + (" (main)" if th.get("main") else "")]
    if hz:
        bits.append(f"tick {hz.get('tick', '?')} frame {hz.get('frame', '?')}")
        if hz.get("paused"):
            bits.append("paused")
    if isinstance(s.get("uptime_ms"), int):
        bits.append(f"after {s['uptime_ms'] / 1000:.1f} s")
    if s.get("time_utc"):
        bits.append(str(s["time_utc"]))
    out.append("  " + ", ".join(bits))
    archived = Path(str(s.get("report"))).parent.parent.name == ARCHIVE_DIRNAME
    out.append(f"  report {s.get('report')}" + ("  (archived: an earlier run's crash)" if archived else ""))
    if s.get("minidump"):
        out.append(f"  minidump {s['minidump']}")
    if s.get("exe"):
        match = s.get("exe_matches_crash")
        note = "" if match else ("  (WARNING: not the build that crashed: names may be wrong)" if match is False else "  (cannot tell if it is the build that crashed)")
        out.append(f"  symbols from {s['exe']}{note}")
    else:
        out.append("  no exe found for symbols: frames are module+offset only (pass --exe)")
    out.append("stack (unwound from the exception context):")
    for f in s.get("stack") or []:
        out.append(f"  #{f.get('index')} {_frame_label(f)}")
        for chain in _cap(f.get("inlined", [])):
            out.append(f"       in inlined {chain}")
    if s.get("stack_scan"):
        out.append("other return addresses found on the stack (may be stale; useful when the unwind is short):")
        for f in s["stack_scan"]:
            out.append(f"  ? {_frame_label(f)}")
    regs = s.get("registers") or {}
    if regs:
        names = [k for k in regs]
        for i in range(0, len(names), 6):
            out.append("  " + "  ".join(f"{k}={regs[k]}" for k in names[i:i + 6]))
    cmds = s.get("commands") or []
    if cmds:
        out.append(f"last harness commands ({len(cmds)}, oldest first; 'running' = no reply yet):")
        for c in cmds:
            count = f" x{c['count']}" if isinstance(c.get("count"), int) and c["count"] > 1 else ""
            out.append(f"  #{c.get('seq')} tick {c.get('tick')} frame {c.get('frame')} {c.get('state')}{count}: {c.get('request')}")
    tail = s.get("log_tail") or []
    if tail:
        out.append(f"log tail (last {len(tail)} lines):")
        out.extend(f"  {line}" for line in tail)
    return "\n".join(out)


# ---------------------------------------------------------------- instances


def run_dirs_for_port(port: int, game: Optional[str] = None) -> List[Path]:
    """The run folders an instance on ``port`` uses (one per game, or just ``game``)."""
    from . import runner  # late: runner pulls in process helpers the tests may stub

    games = (game,) if game else GAMES
    return [runner._run_dir(g, int(port)) for g in games]


def find_report_for_port(port: int, game: Optional[str] = None) -> Optional[Path]:
    """The latest crash report of the instance on ``port``: its current run folder first, else any game's."""
    from . import runner

    state = runner._read_state(int(port))
    if game is None and isinstance(state, dict) and isinstance(state.get("run_dir"), str):
        found = latest_report([state["run_dir"]])
        if found is not None:
            return found
    return latest_report(run_dirs_for_port(port, game))


def brief(report_path: os.PathLike[str] | str) -> Dict[str, Any]:
    """A few fields of a report for status lines (no symbol work): exception, where, tick."""
    try:
        r = load_report(report_path)
    except CrashReportError as exc:
        return {"crash_report": str(report_path), "crash": str(exc)}
    exc = r.get("exception") if isinstance(r.get("exception"), dict) else {}
    where = f"{exc.get('module')}+{exc.get('offset')}" if exc.get("module") else exc.get("address")
    out: Dict[str, Any] = {
        "crash_report": str(report_path),
        "crash": f"{_exception_line(r)} at {where}",
    }
    hz = r.get("harness") if isinstance(r.get("harness"), dict) else {}
    if "tick" in hz:
        out["crash_tick"] = hz.get("tick")
    out["crash_hint"] = "run `gowc-harness crash` (MCP: gowc_crash) for the symbolized stack"
    return out


# ---------------------------------------------------------------- CLI (gowc-harness crash)


def add_cli_arguments(sub: Any) -> None:
    sub.add_argument("report", nargs="?", default=None, metavar="REPORT.json",
                     help="a crash report file (default: the latest one of the instance on --port)")
    sub.add_argument("--game", choices=GAMES, default=None, help="look only in this game's run folder")
    sub.add_argument("--exe", metavar="PATH", default=None, help="exe to take symbols from (default: the one that crashed)")
    sub.add_argument("--text", action="store_true", help="print the compact text summary instead of JSON")
    sub.add_argument("--log-lines", type=int, default=20, metavar="N", help="log tail lines to show (default 20)")
    sub.add_argument("--no-lines", action="store_true", help="skip addr2line source lines (faster)")


def cli_command(args: Any) -> Optional[Dict[str, Any]]:
    from .client import HarnessError, resolve_port

    if args.report:
        path: Optional[Path] = Path(args.report).expanduser()
        if not path.is_file():
            raise HarnessError(f"crash report not found: {path}")
    else:
        port = resolve_port(args.port)
        path = find_report_for_port(port, args.game)
        if path is None:
            raise HarnessError(
                f"no crash report for port {port} (looked in {', '.join(str(p) for p in run_dirs_for_port(port, args.game))})"
            )
    try:
        summary = summarize(path, exe=args.exe, max_log=max(0, args.log_lines), use_addr2line=not args.no_lines)
    except CrashReportError as exc:
        raise HarnessError(str(exc)) from exc
    if args.text:
        print(summary["text"])
        return None
    out = {"ok": True}
    out.update(summary)
    return out
