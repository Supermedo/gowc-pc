#!/usr/bin/env python3
"""Native Linux x86_64 builder for God of War Collection PC (gow1 / gow2).

Compiles directly with the host Linux C++20 compiler (g++ / clang++), mirroring
CMakeLists.txt's source selection (work/quarantine.txt, src/gow2/shared_files.txt)
without requiring CMake or Ninja. Produces non-PIE ELF binaries mapped below 4 GB
so 32-bit PS3 pointers (bep<T>, bfn<F>, addr_of) work natively on Linux x86_64.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
BUILD_DIR = REPO_ROOT / "build" / "linux"


def glob_cpp(sub: str) -> list[Path]:
    base = REPO_ROOT / sub
    if not base.exists():
        return []
    return sorted(base.rglob("*.cpp"))


def apply_quarantine(gow1_srcs: list[Path]) -> list[Path]:
    qpath = REPO_ROOT / "work" / "quarantine.txt"
    if not qpath.is_file():
        return gow1_srcs
    srcs = list(gow1_srcs)
    keep: list[Path] = []
    for raw in qpath.read_text(encoding="utf-8", errors="replace").splitlines():
        q = raw.strip()
        if not q or (not q.startswith("src/") and not q.startswith("!src/")):
            continue
        if q.startswith("!"):
            p = (REPO_ROOT / q[1:]).resolve()
            if p.exists():
                keep.append(p)
        elif q.endswith("/"):
            prefix = str((REPO_ROOT / q).resolve()) + os.sep
            srcs = [s for s in srcs if not str(s.resolve()).startswith(prefix)]
        else:
            target = (REPO_ROOT / q).resolve()
            srcs = [s for s in srcs if s.resolve() != target]
    seen = {s.resolve() for s in srcs}
    for k in keep:
        if k not in seen:
            srcs.append(k)
            seen.add(k)
    return sorted(srcs)


def collect_gow2_shared() -> list[Path]:
    spath = REPO_ROOT / "src" / "gow2" / "shared_files.txt"
    if not spath.is_file():
        return []
    out: list[Path] = []
    for raw in spath.read_text(encoding="utf-8", errors="replace").splitlines():
        s = raw.strip()
        if not s.startswith("src/"):
            continue
        p = REPO_ROOT / s
        if p.exists():
            out.append(p)
    return out


def obj_path(obj_dir: Path, src: Path, extra_key: str) -> Path:
    rel = src.relative_to(REPO_ROOT).as_posix()
    h = hashlib.sha1((extra_key + ":" + rel).encode()).hexdigest()[:10]
    safe = rel.replace("/", "__")
    return obj_dir / f"{safe}.{h}.o"


def needs_rebuild(src: Path, obj: Path) -> bool:
    if not obj.exists():
        return True
    dep = obj.with_suffix(".d")
    obj_mtime = obj.stat().st_mtime
    if src.stat().st_mtime > obj_mtime:
        return True
    if dep.is_file():
        text = dep.read_text(encoding="utf-8", errors="replace")
        text = text.replace("\\\n", " ")
        if ":" in text:
            deps = text.split(":", 1)[1].split()
            for d in deps:
                dp = Path(d)
                if not dp.is_absolute():
                    dp = REPO_ROOT / dp
                if not dp.exists() or dp.stat().st_mtime > obj_mtime:
                    return True
    return False


def compile_one(args: tuple[str, list[str], Path, Path]) -> tuple[Path, int, str]:
    cxx, flags, src, obj = args
    if not needs_rebuild(src, obj):
        return src, 0, ""
    obj.parent.mkdir(parents=True, exist_ok=True)
    dep = obj.with_suffix(".d")
    cmd = [cxx, *flags, "-MMD", "-MF", str(dep), "-c", str(src), "-o", str(obj)]
    p = subprocess.run(cmd, cwd=REPO_ROOT, capture_output=True, text=True)
    return src, p.returncode, p.stderr


def build_platform(cxx: str, base_flags: list[str], jobs: int) -> list[Path]:
    srcs = glob_cpp("src/platform") + glob_cpp("src/sdk")
    obj_dir = BUILD_DIR / "obj" / "platform"
    tasks = [(cxx, base_flags, s, obj_path(obj_dir, s, "plat")) for s in srcs]
    return run_compile("platform+sdk", tasks, jobs)


def build_game(game: int, cxx: str, base_flags: list[str], plat_objs: list[Path], jobs: int) -> Path:
    engine_srcs = glob_cpp("src/engine")
    if game == 1:
        game_srcs = apply_quarantine(glob_cpp("src/gow1"))
    else:
        game_srcs = glob_cpp("src/gow2") + collect_gow2_shared()
        # Deduplicate while preserving order
        seen = set()
        dedup = []
        for s in game_srcs:
            r = s.resolve()
            if r not in seen:
                seen.add(r)
                dedup.append(s)
        game_srcs = dedup

    flags = [*base_flags, f"-DGOWC_GAME={game}"]
    obj_dir = BUILD_DIR / "obj" / f"gow{game}"
    all_srcs = engine_srcs + game_srcs
    tasks = [(cxx, flags, s, obj_path(obj_dir, s, f"gow{game}")) for s in all_srcs]
    objs = run_compile(f"gow{game}", tasks, jobs)

    out_bin = BUILD_DIR / f"gow{game}"
    t0 = time.monotonic()
    print(f"[link] gow{game} ({len(objs) + len(plat_objs)} objects) -> {out_bin}", flush=True)
    rsp = BUILD_DIR / f"gow{game}.rsp"
    rsp.write_text("\n".join(str(o) for o in [*objs, *plat_objs]) + "\n", encoding="utf-8")
    link_cmd = [
        cxx,
        "-no-pie",
        "-rdynamic",
        "-Wl,-rpath,$ORIGIN/lib",
        f"@{rsp}",
        "-o",
        str(out_bin),
        "-lz",
        "-lpthread",
        "-ldl",
    ]
    p = subprocess.run(link_cmd, cwd=REPO_ROOT, capture_output=True, text=True)
    dt = time.monotonic() - t0
    if p.returncode != 0:
        print(f"[link] FAILED ({dt:.1f}s):\n{p.stderr}", file=sys.stderr)
        sys.exit(p.returncode)
    size_mb = out_bin.stat().st_size / (1024 * 1024)
    print(f"[link] gow{game} OK ({size_mb:.1f} MiB, {dt:.1f}s)", flush=True)
    return out_bin


def run_compile(label: str, tasks: list[tuple[str, list[str], Path, Path]], jobs: int) -> list[Path]:
    t0 = time.monotonic()
    to_build = sum(1 for _, _, s, o in tasks if needs_rebuild(s, o))
    print(f"[cc] {label}: {len(tasks)} TUs ({to_build} to compile, -j{jobs})", flush=True)
    failed = []
    done = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        for src, rc, err in ex.map(compile_one, tasks):
            done += 1
            if rc != 0:
                failed.append((src, err))
                if len(failed) <= 10:
                    print(f"FAIL {src.relative_to(REPO_ROOT)}:\n{err}", file=sys.stderr)
            elif err.strip():
                print(f"WARN {src.relative_to(REPO_ROOT)}:\n{err}", file=sys.stderr)
    dt = time.monotonic() - t0
    if failed:
        print(f"[cc] {label}: {len(failed)}/{len(tasks)} FAILED ({dt:.1f}s)", file=sys.stderr)
        sys.exit(1)
    print(f"[cc] {label}: OK ({dt:.1f}s)", flush=True)
    return [o for _, _, _, o in tasks]


def main() -> int:
    ap = argparse.ArgumentParser(description="Build native Linux gow1/gow2 ELF binaries.")
    ap.add_argument("targets", nargs="*", default=["gow1"], choices=["gow1", "gow2"])
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 8)
    ap.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    ap.add_argument("--opt", default="-O2", help="Optimization flag (default -O2)")
    ap.add_argument("--clean", action="store_true")
    args = ap.parse_args()

    if args.clean and BUILD_DIR.exists():
        shutil.rmtree(BUILD_DIR)
    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    is_clang = "clang" in os.path.basename(args.cxx).lower()
    base_flags = [
        "-std=c++20",
        args.opt,
        "-g",
        "-fno-pie",
        "-mcmodel=small",
        "-fno-strict-aliasing",
        "-fno-strict-overflow",
        "-fno-toplevel-reorder",
        "-fstack-reuse=none",
        *([] if is_clang else ["-fno-tree-dse", "-fno-dse", "-fno-aggressive-loop-optimizations"]),
        "-Wall",
        "-Wno-unused-variable",
        "-Wno-unused-function",
        "-Wno-unknown-pragmas",
        "-Wno-invalid-offsetof",
        "-Wno-sign-compare",
        "-Wno-class-memaccess",
        "-Iinclude",
        "-Isrc",
    ]

    t_all = time.monotonic()
    plat_objs = build_platform(args.cxx, base_flags, args.jobs)
    for t in args.targets:
        build_game(1 if t == "gow1" else 2, args.cxx, base_flags, plat_objs, args.jobs)
    print(f"[done] total {time.monotonic() - t_all:.1f}s", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
