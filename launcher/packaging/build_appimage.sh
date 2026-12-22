#!/usr/bin/env bash
# Stage a self-contained Linux AppDir and build a zsync-enabled AppImage for gowc-launcher (C++20/SDL2).
# All launcher UI assets (Cinzel.ttf, backdrop.png, icons) are embedded directly into the binary via .incbin.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJ_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
REPO_ROOT="$(cd "${PROJ_DIR}/.." && pwd)"

APP_ID="io.github.supermedo.gowc_pc"
APP_NAME="God_of_War_Collection"
ARCH="${ARCH:-x86_64}"
VERSION=""
REPO_SLUG="Supermedo/gowc-pc"
BUILD_DIR="${PROJ_DIR}/build-linux-release"
OUT_APPDIR=""
OUT_DIR=""
OUT_APPIMAGE=""
RUNTIME_FILE="${APPIMAGE_RUNTIME_FILE:-}"
WIN_DIR=""
NATIVE_DIR=""
UMU_DIR=""
UMU_CUSTOM_VERSION=""
UMU_CUSTOM_SOURCE_URL=""
BUNDLE_UMU="0"
UPDATE_INFO=""
NO_ZSYNC="0"
APPIMAGETOOL="${APPIMAGETOOL:-}"

usage() {
    cat <<'EOF'
Usage: build_appimage.sh [options]

Options:
  --version VER         Release version (default: parsed from CMakeLists.txt)
  --repo OWNER/REPO     GitHub repo for gh-releases-zsync metadata (default: Supermedo/gowc-pc)
  --build-dir DIR       CMake build directory containing gowc-launcher
  --out-appdir DIR      Staging AppDir path (default: <build-dir>/AppDir)
  --out-dir DIR         Output directory for .AppImage, .zsync, and .sha256
  --out-appimage FILE   Explicit output .AppImage path (overrides --out-dir naming)
  --runtime FILE        AppImage runtime-x86_64 binary for offline appimagetool packing
  --win-dir DIR         Bundle Windows game binaries (.exe/.dll) into usr/share/gowc/win
  --native-dir DIR      Bundle Native Linux Vulkan binaries (gow1/gow2 + lib/*.so*) into usr/share/gowc/native
  --umu-dir DIR         Bundle pre-staged umu-run directory into usr/share/gowc/umu
  --umu-version VER     Version label for custom --umu-dir GPL-3.0 notice
  --umu-source-url URL  Source archive URL for custom --umu-dir GPL-3.0 notice
  --bundle-umu          Download and SHA-256-verify pinned Open-Wine-Components/umu-launcher zipapp
  --update-info STR     Override embedded AppImage update information string
  --no-zsync            Skip embedding .upd_info and generating .zsync metadata
  -h, --help            Show this help message
EOF
}

POSITIONAL=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        --version)      VERSION="$2"; shift 2 ;;
        --repo)         REPO_SLUG="$2"; shift 2 ;;
        --build-dir)    BUILD_DIR="$2"; shift 2 ;;
        --out-appdir)   OUT_APPDIR="$2"; shift 2 ;;
        --out-dir)      OUT_DIR="$2"; shift 2 ;;
        --out-appimage) OUT_APPIMAGE="$2"; shift 2 ;;
        --runtime)      RUNTIME_FILE="$2"; shift 2 ;;
        --win-dir)        WIN_DIR="$2"; shift 2 ;;
        --native-dir)     NATIVE_DIR="$2"; shift 2 ;;
        --umu-dir)        UMU_DIR="$2"; shift 2 ;;
        --umu-version)    UMU_CUSTOM_VERSION="$2"; shift 2 ;;
        --umu-source-url) UMU_CUSTOM_SOURCE_URL="$2"; shift 2 ;;
        --bundle-umu)     BUNDLE_UMU="1"; shift ;;
        --update-info)  UPDATE_INFO="$2"; shift 2 ;;
        --no-zsync)     NO_ZSYNC="1"; shift ;;
        -h|--help)      usage; exit 0 ;;
        *)              POSITIONAL+=("$1"); shift ;;
    esac
done
if [[ ${#POSITIONAL[@]} -ge 1 ]]; then BUILD_DIR="${POSITIONAL[0]}"; fi
if [[ ${#POSITIONAL[@]} -ge 2 ]]; then OUT_APPDIR="${POSITIONAL[1]}"; fi

if [[ -z "${VERSION}" ]]; then
    if [[ -f "${REPO_ROOT}/CMakeLists.txt" ]]; then
        VERSION="$(sed -n 's/.*set(\s*GOWC_VERSION\s*"\([^"]*\)").*/\1/p' "${REPO_ROOT}/CMakeLists.txt" | head -n1)"
    fi
    VERSION="${VERSION:-0.1.15}"
fi
VERSION="${VERSION#v}"
VERSION="${VERSION#V}"

OUT_APPDIR="${OUT_APPDIR:-${BUILD_DIR}/AppDir}"

BIN_PATH="${BUILD_DIR}/gowc-launcher"
if [[ ! -x "${BIN_PATH}" ]]; then
    echo "[build_appimage] ERROR: built binary not found at ${BIN_PATH}" >&2
    exit 1
fi

TMP_WORK="$(mktemp -d "${TMPDIR:-/tmp}/gowc-appimage.XXXXXX")"
cleanup() { rm -rf "${TMP_WORK}"; }
trap cleanup EXIT

# Download & verify pinned umu-launcher zipapp if requested and no --umu-dir was supplied
UMU_VERSION="1.4.4"
UMU_ZIPAPP_URL="https://github.com/Open-Wine-Components/umu-launcher/releases/download/${UMU_VERSION}/umu-launcher-${UMU_VERSION}-zipapp.tar"
UMU_ZIPAPP_SHA256="eb590691841f7fad3fc3ad8fd5db4ccb87849fe7948e62b28ece7a4ee48cc851"

if [[ "${BUNDLE_UMU}" == "1" && -z "${UMU_DIR}" ]]; then
    echo "[build_appimage] Fetching pinned Open-Wine-Components/umu-launcher ${UMU_VERSION} zipapp..."
    UMU_STAGE="${TMP_WORK}/umu-stage"
    mkdir -p "${UMU_STAGE}"
    python3 - "${UMU_STAGE}" "${UMU_ZIPAPP_URL}" "${UMU_ZIPAPP_SHA256}" "${UMU_VERSION}" <<'PYEOF'
import hashlib, os, tarfile, urllib.request, sys
from pathlib import Path

dest = Path(sys.argv[1])
url = sys.argv[2]
expected_sha256 = sys.argv[3].lower()
umu_ver = sys.argv[4]
headers = {"User-Agent": "gowc-pc-appimage-builder"}
tok = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
if tok:
    headers["Authorization"] = f"Bearer {tok}"

tar_path = dest / f"umu-launcher-{umu_ver}-zipapp.tar"
with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=120) as resp:
    data = resp.read()

actual_sha256 = hashlib.sha256(data).hexdigest().lower()
if actual_sha256 != expected_sha256:
    raise SystemExit(
        f"ERROR: umu-launcher {umu_ver} SHA-256 mismatch: expected {expected_sha256}, got {actual_sha256}"
    )

tar_path.write_bytes(data)
out_bin = dest / "umu-run"
with tarfile.open(tar_path, "r") as tf:
    member = next((m for m in tf.getmembers() if m.isfile() and os.path.basename(m.name) == "umu-run"), None)
    if member is None:
        raise SystemExit("ERROR: umu-run not found inside zipapp tarball")
    with tf.extractfile(member) as src:
        out_bin.write_bytes(src.read())
out_bin.chmod(0o755)
tar_path.unlink(missing_ok=True)
print(f"[build_appimage] Verified umu-run {umu_ver} ({out_bin.stat().st_size} bytes, SHA-256 OK)")
PYEOF
    UMU_DIR="${UMU_STAGE}"
fi

echo "[build_appimage] Staging AppDir at ${OUT_APPDIR} for version ${VERSION}"
rm -rf "${OUT_APPDIR}"
mkdir -p \
    "${OUT_APPDIR}/usr/bin" \
    "${OUT_APPDIR}/usr/share/applications" \
    "${OUT_APPDIR}/usr/share/metainfo" \
    "${OUT_APPDIR}/usr/share/icons/hicolor/256x256/apps"

# Copy stripped native binary (all font, backdrop, and game icon assets are .incbin-embedded)
cp "${BIN_PATH}" "${OUT_APPDIR}/usr/bin/gowc-launcher"
strip --strip-all "${OUT_APPDIR}/usr/bin/gowc-launcher" 2>/dev/null || true

# Desktop entry, AppStream metadata (synced to release VERSION), and 256x256 application icon
cp "${SCRIPT_DIR}/${APP_ID}.desktop" "${OUT_APPDIR}/${APP_ID}.desktop"
cp "${SCRIPT_DIR}/${APP_ID}.desktop" "${OUT_APPDIR}/usr/share/applications/${APP_ID}.desktop"
sed "s/<release version=\"[^\"]*\"/<release version=\"${VERSION}\"/" \
    "${SCRIPT_DIR}/${APP_ID}.metainfo.xml" > "${OUT_APPDIR}/usr/share/metainfo/${APP_ID}.metainfo.xml"

# Third-party license notices (Cinzel SIL OFL 1.1; umu-launcher GPL-3.0 added below when bundled)
mkdir -p "${OUT_APPDIR}/usr/share/licenses/gowc-pc"
if [[ -f "${PROJ_DIR}/assets/fonts/OFL.txt" ]]; then
    cp "${PROJ_DIR}/assets/fonts/OFL.txt" "${OUT_APPDIR}/usr/share/licenses/gowc-pc/Cinzel-OFL-1.1.txt"
fi

if [[ -f "${REPO_ROOT}/res/gamesel_256.png" ]]; then
    cp "${REPO_ROOT}/res/gamesel_256.png" "${OUT_APPDIR}/${APP_ID}.png"
    cp "${REPO_ROOT}/res/gamesel_256.png" "${OUT_APPDIR}/usr/share/icons/hicolor/256x256/apps/${APP_ID}.png"
    ln -sf "${APP_ID}.png" "${OUT_APPDIR}/.DirIcon"
fi

# Bundle Windows port binaries (.exe / .dll / licenses) + version marker
if [[ -n "${WIN_DIR}" && -d "${WIN_DIR}" ]]; then
    mkdir -p "${OUT_APPDIR}/usr/share/gowc/win"
    cp -a "${WIN_DIR}/." "${OUT_APPDIR}/usr/share/gowc/win/"
    printf '%s\n' "${VERSION}" > "${OUT_APPDIR}/usr/share/gowc/win/.gowc_version"
    WIN_COUNT="$(find "${OUT_APPDIR}/usr/share/gowc/win" -type f ! -name '.gowc_version' | wc -l)"
    echo "[build_appimage] Bundled ${WIN_COUNT} Windows binary/support file(s)"
fi

# Bundle Native Linux Vulkan 1.3 binaries (gow1, gow2) and optional runtime libs (lib/*.so*)
if [[ -n "${NATIVE_DIR}" && -d "${NATIVE_DIR}" ]]; then
    mkdir -p "${OUT_APPDIR}/usr/share/gowc/native"
    for nbin in gow1 gow2; do
        if [[ -f "${NATIVE_DIR}/${nbin}" ]]; then
            cp -L "${NATIVE_DIR}/${nbin}" "${OUT_APPDIR}/usr/share/gowc/native/${nbin}"
            strip --strip-unneeded "${OUT_APPDIR}/usr/share/gowc/native/${nbin}" 2>/dev/null || true
            chmod 0755 "${OUT_APPDIR}/usr/share/gowc/native/${nbin}"
        fi
    done
    if [[ -d "${NATIVE_DIR}/lib" ]]; then
        mkdir -p "${OUT_APPDIR}/usr/share/gowc/native/lib"
        declare -A seen_native_libs=()
        while IFS= read -r -d '' nlib; do
            real_lib="$(readlink -f "${nlib}")"
            [[ -f "${real_lib}" ]] || continue
            if [[ -n "${seen_native_libs["${real_lib}"]:-}" ]]; then
                continue
            fi
            soname=""
            if command -v readelf >/dev/null 2>&1; then
                soname="$(readelf -d "${real_lib}" 2>/dev/null | sed -n 's/.*(SONAME).*Library soname: \[\([^]]*\)\].*/\1/p' | head -n1)"
            fi
            nbase="${soname:-$(basename "${nlib}")}"
            seen_native_libs["${real_lib}"]="${nbase}"
            cp -L "${real_lib}" "${OUT_APPDIR}/usr/share/gowc/native/lib/${nbase}"
            strip --strip-unneeded "${OUT_APPDIR}/usr/share/gowc/native/lib/${nbase}" 2>/dev/null || true
            chmod 0755 "${OUT_APPDIR}/usr/share/gowc/native/lib/${nbase}"
        done < <(find "${NATIVE_DIR}/lib" -maxdepth 1 \( -type f -o -type l \) -name '*.so*' -print0 | sort -z)
    fi
    if [[ -d "${NATIVE_DIR}/licenses" ]]; then
        mkdir -p "${OUT_APPDIR}/usr/share/gowc/native/licenses"
        cp -a "${NATIVE_DIR}/licenses/." "${OUT_APPDIR}/usr/share/gowc/native/licenses/"
    fi
    printf '%s\n' "${VERSION}" > "${OUT_APPDIR}/usr/share/gowc/native/.gowc_version"
    NATIVE_COUNT="$(find "${OUT_APPDIR}/usr/share/gowc/native" -type f ! -name '.gowc_version' | wc -l)"
    echo "[build_appimage] Bundled ${NATIVE_COUNT} Native Linux binary/support file(s)"
fi

# Bundle umu-launcher zipapp for Steamless GE-Proton execution
if [[ -n "${UMU_DIR}" && -d "${UMU_DIR}" ]]; then
    mkdir -p "${OUT_APPDIR}/usr/share/gowc/umu"
    if [[ -f "${UMU_DIR}/umu-run" ]]; then
        cp "${UMU_DIR}/umu-run" "${OUT_APPDIR}/usr/share/gowc/umu/umu-run"
        chmod 0755 "${OUT_APPDIR}/usr/share/gowc/umu/umu-run"
        if [[ "${BUNDLE_UMU}" == "1" ]]; then
            NOTICE_VER="${UMU_VERSION}"
            NOTICE_SRC="https://github.com/Open-Wine-Components/umu-launcher/archive/refs/tags/${UMU_VERSION}.tar.gz"
        else
            NOTICE_VER="${UMU_CUSTOM_VERSION:-custom pre-staged build}"
            NOTICE_SRC="${UMU_CUSTOM_SOURCE_URL:-https://github.com/Open-Wine-Components/umu-launcher/releases}"
        fi
        {
            cat <<EOF
umu-launcher (${NOTICE_VER}) — Unified Launcher for Windows Games on Linux
Licensed under the GNU General Public License v3.0 (GPL-3.0-only).
Source repository / matching release archive:
  ${NOTICE_SRC}

================================================================================

EOF
            if [[ -f "${PROJ_DIR}/assets/licenses/GPL-3.0.txt" ]]; then
                cat "${PROJ_DIR}/assets/licenses/GPL-3.0.txt"
            else
                echo "Full license text: https://www.gnu.org/licenses/gpl-3.0.txt"
            fi
        } > "${OUT_APPDIR}/usr/share/licenses/gowc-pc/umu-launcher-GPL-3.0.txt"
        echo "[build_appimage] Bundled umu-run into usr/share/gowc/umu/umu-run"
    else
        echo "[build_appimage] WARNING: --umu-dir set but umu-run not found in ${UMU_DIR}" >&2
    fi
fi

# Bundle libSDL2 only when dynamically linked (0 libs needed when built with static libSDL2.a)
is_excluded() {
    case "$1" in
        libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|libgcc_s.so*|libstdc++.so*|\
        ld-linux*|libX11.so*|libXext.so*|libXcursor.so*|libXfixes.so*|libXi.so*|\
        libXrandr.so*|libXss.so*|libXxf86vm.so*|libxcb*|libGL*.so*|libEGL*.so*|\
        libdrm.so*|libwayland*|libxkbcommon*|libasound.so*|libpulse*|libdbus-1.so*|\
        libudev.so*|libglib-2.0.so*|libgobject-2.0.so*|libgio-2.0.so*|libfontconfig.so*|\
        libfreetype.so*|libz.so*|libexpat.so*|libuuid.so*|libresolv.so*|libnss*|\
        libsystemd.so*|libcap.so*|libgcrypt.so*|libgpg-error.so*|liblzma.so*|liblz4.so*|\
        libzstd.so*|libbz2.so*|libpcre2*.so*|libbrotli*|libthai*|libdatrie*|\
        libharfbuzz.so*|libgraphite2.so*|libpng16.so*|libjpeg.so*|libtiff.so*|libwebp*.so*|\
        libdecor-0.so*|libgbm.so*|libpipewire*|libsndio*|libjack*|libsamplerate.so*|\
        libXau.so*|libXdmcp.so*|libXrender.so*|libX11-xcb.so*|libffi.so*|libapparmor.so*|\
        libbsd.so*|libmd.so*|libasyncns.so*|libFLAC.so*|libmp3lame.so*|libmpg123.so*|\
        libogg.so*|libopus.so*|libsndfile.so*|libvorbis*.so*)
            return 0 ;;
        *)
            return 1 ;;
    esac
}

BUNDLED_LIBS=0
while read -r lib_path; do
    [[ -z "${lib_path}" || ! -f "${lib_path}" ]] && continue
    base="$(basename "${lib_path}")"
    if [[ "${base}" == libSDL2* ]] || ! is_excluded "${base}"; then
        mkdir -p "${OUT_APPDIR}/usr/lib"
        cp -L "${lib_path}" "${OUT_APPDIR}/usr/lib/${base}"
        strip --strip-unneeded "${OUT_APPDIR}/usr/lib/${base}" 2>/dev/null || true
        BUNDLED_LIBS=$((BUNDLED_LIBS + 1))
    fi
done < <(ldd "${BIN_PATH}" | awk '/=> \// {print $3}')

cat > "${OUT_APPDIR}/AppRun" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
export APPDIR="${HERE}"
export GOWC_ORIG_PATH="${PATH:-}"
export GOWC_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}"
export GOWC_ORIG_XDG_DATA_DIRS="${XDG_DATA_DIRS:-}"
export GOWC_ORIG_SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-}"
export PATH="${HERE}/usr/bin:${PATH:-}"
if [[ -d "${HERE}/usr/lib" ]]; then
    export LD_LIBRARY_PATH="${HERE}/usr/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
fi
exec "${HERE}/usr/bin/gowc-launcher" "$@"
EOF
chmod 0755 "${OUT_APPDIR}/AppRun"

echo "[build_appimage] Staged AppDir (bundled shared libs: ${BUNDLED_LIBS})"
du -sh "${OUT_APPDIR}"

# Determine output AppImage target if --out-dir or --out-appimage was specified
if [[ -n "${OUT_DIR}" && -z "${OUT_APPIMAGE}" ]]; then
    mkdir -p "${OUT_DIR}"
    OUT_APPIMAGE="${OUT_DIR}/${APP_NAME}-${VERSION}-${ARCH}.AppImage"
fi

if [[ -n "${OUT_APPIMAGE}" ]]; then
    # Resolve all paths to absolute before changing directory into OUT_PARENT so relative --build-dir / --runtime work.
    OUT_APPDIR="$(python3 -c 'import os,sys; print(os.path.abspath(sys.argv[1]))' "${OUT_APPDIR}")"
    OUT_APPIMAGE="$(python3 -c 'import os,sys; print(os.path.abspath(sys.argv[1]))' "${OUT_APPIMAGE}")"
    OUT_PARENT="$(dirname "${OUT_APPIMAGE}")"
    mkdir -p "${OUT_PARENT}"

    if [[ -z "${APPIMAGETOOL}" ]]; then
        APPIMAGETOOL="$(command -v appimagetool || command -v appimagetool-x86_64.AppImage || true)"
    fi

    if [[ -z "${APPIMAGETOOL}" ]]; then
        echo "[build_appimage] ERROR: appimagetool not found in PATH (set APPIMAGETOOL=...)" >&2
        exit 1
    fi
    if [[ "${APPIMAGETOOL}" == */* ]]; then
        APPIMAGETOOL="$(python3 -c 'import os,sys; print(os.path.abspath(sys.argv[1]))' "${APPIMAGETOOL}")"
    fi
    if [[ -n "${RUNTIME_FILE}" && -f "${RUNTIME_FILE}" ]]; then
        RUNTIME_FILE="$(python3 -c 'import os,sys; print(os.path.abspath(sys.argv[1]))' "${RUNTIME_FILE}")"
    fi

    OWNER="${REPO_SLUG%%/*}"
    REPO="${REPO_SLUG#*/}"
    if [[ -z "${UPDATE_INFO}" && "${NO_ZSYNC}" != "1" ]]; then
        UPDATE_INFO="gh-releases-zsync|${OWNER}|${REPO}|latest|${APP_NAME}-*${ARCH}.AppImage.zsync"
    fi

    TOOL_ARGS=(--comp zstd)
    if [[ -n "${RUNTIME_FILE}" && -f "${RUNTIME_FILE}" ]]; then
        TOOL_ARGS+=(--runtime-file "${RUNTIME_FILE}")
    fi
    if [[ "${NO_ZSYNC}" != "1" && -n "${UPDATE_INFO}" ]]; then
        TOOL_ARGS+=(-u "${UPDATE_INFO}")
        echo "[build_appimage] Building $(basename "${OUT_APPIMAGE}") with update info: ${UPDATE_INFO}"
    else
        echo "[build_appimage] Building $(basename "${OUT_APPIMAGE}") without zsync update info"
    fi

    rm -f "${OUT_APPIMAGE}" "${OUT_APPIMAGE}.zsync" "${OUT_APPIMAGE}.sha256"
    (
        cd "${OUT_PARENT}"
        ARCH="${ARCH}" APPIMAGE_EXTRACT_AND_RUN=1 "${APPIMAGETOOL}" "${TOOL_ARGS[@]}" "${OUT_APPDIR}" "${OUT_APPIMAGE}"
    )

    chmod +x "${OUT_APPIMAGE}"

    # Verify embedded .upd_info non-destructively using readelf
    if [[ "${NO_ZSYNC}" != "1" && -n "${UPDATE_INFO}" ]] && command -v readelf >/dev/null 2>&1; then
        echo "[build_appimage] Verifying embedded .upd_info section"
        UPD_DUMP="$(readelf -p .upd_info "${OUT_APPIMAGE}" 2>&1 || true)"
        if ! printf '%s\n' "${UPD_DUMP}" | grep -Fq "${UPDATE_INFO}"; then
            echo "[build_appimage] ERROR: Embedded .upd_info mismatch:" >&2
            printf '%s\n' "${UPD_DUMP}" >&2
            exit 1
        fi
        echo "[build_appimage] Verified .upd_info: ${UPDATE_INFO}"
    fi

    # Generate SHA-256 checksum
    (
        cd "${OUT_PARENT}"
        sha256sum "$(basename "${OUT_APPIMAGE}")" > "$(basename "${OUT_APPIMAGE}").sha256"
    )

    echo "[build_appimage] Artifacts created:"
    echo "  AppImage: ${OUT_APPIMAGE} ($(du -h "${OUT_APPIMAGE}" | awk '{print $1}'))"
    if [[ -f "${OUT_APPIMAGE}.zsync" ]]; then
        echo "  zsync:    ${OUT_APPIMAGE}.zsync"
    fi
    echo "  SHA-256:  ${OUT_APPIMAGE}.sha256"
fi
