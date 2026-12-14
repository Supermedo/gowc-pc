#!/usr/bin/env python3
"""Package native Linux gow1 & gow2 ELF binaries into an AppDir and runnable .AppImage.

If `appimagetool` is installed on PATH, builds a standard Type-2 FUSE AppImage.
Otherwise uses `mksquashfs` + a self-contained SquashFS launcher header (compatible
with `--appimage-extract` and direct execution via `unsquashfs` cache) so the
resulting `GoWC-x86_64.AppImage` works offline without FUSE or appimagetool.
"""
from __future__ import annotations

import os
import shutil
import stat
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
BUILD_DIR = REPO_ROOT / "build" / "linux"
APPDIR = BUILD_DIR / "GoWC-x86_64.AppDir"
APPIMAGE = BUILD_DIR / "GoWC-x86_64.AppImage"
SQUASHFS_TMP = BUILD_DIR / "GoWC-x86_64.squashfs"

APPRUN = r"""#!/usr/bin/env bash
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="${HERE}/usr/lib:${LD_LIBRARY_PATH:-}"

GAME="gow1"
if [[ "${1:-}" == "gow1" || "${1:-}" == "gow2" ]]; then
    GAME="$1"
    shift
fi

if [[ -z "${GOWC_DISC:-}" && ! -f "${PWD}/gowc.ini" && ! -f "${HERE}/usr/bin/gowc.ini" ]]; then
    echo "God of War Collection - Native Linux Shader-Hybrid Vulkan 1.3 + SDL3" >&2
    echo "Usage: GOWC_DISC=/path/to/BCUS98229 $0 [gow1|gow2]" >&2
    echo "Modes: default=Vulkan+SDL3 window | GOWC_VK_OFFSCREEN=1=offscreen GPU | GOWC_HEADLESS=1=null GPU" >&2
fi

if [[ -z "${GOWC_VK_SHADER_CACHE:-}" ]]; then
    export GOWC_VK_SHADER_CACHE="${XDG_CACHE_HOME:-${HOME}/.cache}/gowc-linux/vk_shader_cache"
fi
exec "${HERE}/usr/bin/${GAME}" "$@"
"""

DESKTOP = """[Desktop Entry]
Type=Application
Name=God of War Collection (Linux Native Vulkan)
Exec=AppRun
Icon=gowc
Categories=Game;ActionGame;
Terminal=false
Comment=Native Linux x86_64 Shader-Hybrid Vulkan 1.3 port of God of War Collection
"""

LAUNCHER_HEADER = r"""#!/usr/bin/env bash
# Self-contained SquashFS AppImage wrapper (local offline fallback when appimagetool is unavailable).
# Supports: --appimage-extract, --appimage-version, and direct execution [gow1|gow2].
set -euo pipefail
SELF="$(readlink -f "$0")"
MARKER="__GOWC_SQUASHFS_PAYLOAD__"
OFFSET=$(LC_ALL=C awk -v m="$MARKER" 'index($0, m) == 1 { print NR + 1; exit }' "$SELF")

if [[ "${1:-}" == "--appimage-version" ]]; then
    echo "gowc-pc 0.1.4-linux-native (squashfs offline AppImage)"
    exit 0
fi

if [[ "${1:-}" == "--appimage-extract" ]]; then
    OUT="${2:-squashfs-root}"
    TMP_SQ="$(mktemp /tmp/gowc-appimage.XXXXXX.sqfs)"
    trap 'rm -f "$TMP_SQ"' EXIT
    tail -n +"$OFFSET" "$SELF" > "$TMP_SQ"
    unsquashfs -no-xattrs -f -d "$OUT" "$TMP_SQ" >/dev/null
    echo "Extracted to $OUT"
    exit 0
fi

HASH="$(sha256sum "$SELF" | awk '{print substr($1,1,16)}')"
CACHE_ROOT="${XDG_CACHE_HOME:-${HOME}/.cache}/gowc-appimage/${HASH}"
if [[ ! -x "${CACHE_ROOT}/AppRun" ]]; then
    mkdir -p "${CACHE_ROOT}.tmp"
    TMP_SQ="$(mktemp /tmp/gowc-appimage.XXXXXX.sqfs)"
    trap 'rm -f "$TMP_SQ"' EXIT
    tail -n +"$OFFSET" "$SELF" > "$TMP_SQ"
    unsquashfs -no-xattrs -f -d "${CACHE_ROOT}.tmp" "$TMP_SQ" >/dev/null
    rm -rf "${CACHE_ROOT}"
    mv "${CACHE_ROOT}.tmp" "${CACHE_ROOT}"
    rm -f "$TMP_SQ"
    trap - EXIT
fi

exec "${CACHE_ROOT}/AppRun" "$@"
exit 0
__GOWC_SQUASHFS_PAYLOAD__
"""


def main() -> int:
    gow1 = BUILD_DIR / "gow1"
    gow2 = BUILD_DIR / "gow2"
    if not gow1.is_file() or not gow2.is_file():
        print("Error: build/linux/gow1 and build/linux/gow2 must be built first.", file=sys.stderr)
        return 1

    if APPDIR.exists():
        shutil.rmtree(APPDIR)
    (APPDIR / "usr" / "bin").mkdir(parents=True)
    (APPDIR / "usr" / "lib").mkdir(parents=True)

    for name, src in (("gow1", gow1), ("gow2", gow2)):
        dst = APPDIR / "usr" / "bin" / name
        shutil.copy2(src, dst)
        subprocess.run(["strip", "--strip-unneeded", str(dst)], check=True)
        print(f"[appdir] {name}: {src.stat().st_size / (1024*1024):.1f} MiB -> stripped {dst.stat().st_size / (1024*1024):.1f} MiB")

    # Bundle portable runtime libraries (zlib, SDL3, shaderc + SPIRV-Tools); keep glibc/libstdc++/libvulkan from host.
    for soname in (
        "libz.so.1",
        "libSDL3.so.0",
        "libshaderc_shared.so.1",
        "libSPIRV-Tools.so",
        "libSPIRV-Tools-opt.so",
    ):
        src_lib = Path("/usr/lib64") / soname
        if src_lib.exists():
            dst_lib = APPDIR / "usr" / "lib" / soname
            shutil.copy2(src_lib.resolve(), dst_lib)
            print(f"[appdir] bundled {soname} ({dst_lib.stat().st_size / (1024*1024):.2f} MiB)")

    apprun = APPDIR / "AppRun"
    apprun.write_text(APPRUN, encoding="utf-8")
    apprun.chmod(apprun.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

    (APPDIR / "gowc.desktop").write_text(DESKTOP, encoding="utf-8")
    icon_src = REPO_ROOT / "res" / "gamesel_256.png"
    if icon_src.is_file():
        shutil.copy2(icon_src, APPDIR / "gowc.png")
        os.symlink("gowc.png", APPDIR / ".DirIcon")

    appimagetool = shutil.which("appimagetool")
    if appimagetool:
        env = os.environ.copy()
        env["ARCH"] = "x86_64"
        subprocess.run([appimagetool, str(APPDIR), str(APPIMAGE)], env=env, check=True)
        print(f"[appimage] Built Type-2 AppImage via appimagetool: {APPIMAGE}")
    else:
        if SQUASHFS_TMP.exists():
            SQUASHFS_TMP.unlink()
        subprocess.run(
            ["mksquashfs", str(APPDIR), str(SQUASHFS_TMP), "-comp", "zstd", "-no-xattrs", "-noappend", "-quiet"],
            check=True,
        )
        with open(APPIMAGE, "wb") as out:
            out.write(LAUNCHER_HEADER.encode("utf-8"))
            with open(SQUASHFS_TMP, "rb") as sq:
                shutil.copyfileobj(sq, out)
        SQUASHFS_TMP.unlink()
        APPIMAGE.chmod(APPIMAGE.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        print(f"[appimage] Built self-contained zstd SquashFS AppImage: {APPIMAGE} ({APPIMAGE.stat().st_size / (1024*1024):.1f} MiB)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
