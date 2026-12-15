#!/usr/bin/env bash
# Configure and build gowc-pc Windows x86_64 targets inside the gowc-harness-builder podman container.
#
# Usage:
#   tools/harness/build/build.sh [options] [target ...]
#
# Options:
#   -j, --jobs N          Parallel build jobs (default: nproc)
#   -v, --verbose         Pass --verbose to cmake --build
#   --build-type TYPE     CMake build type (default: RelWithDebInfo)
#   --build-image         Only ensure/build the container image and exit
#   --rebuild-image       Force rebuilding the container image before building
#   --reconfigure         Force re-running cmake configure
#   --clean               Remove build/harness/cmake before configuring
#   -h, --help            Show this help message
#
# Environment overrides:
#   GOWC_HARNESS_IMAGE       Container image name (default: gowc-harness-builder)
#   GOWC_HARNESS_BASE_IMAGE  Base image for Containerfile (default: localhost/gowc-cpp-builder if present, else ubuntu:24.04)

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/../../.." && pwd)"
IMAGE_NAME="${GOWC_HARNESS_IMAGE:-gowc-harness-builder}"
BUILD_DIR_REL="build/harness/cmake"
TOOLCHAIN_REL="tools/harness/build/llvm-mingw-toolchain.cmake"

JOBS=""
VERBOSE=0
BUILD_TYPE="RelWithDebInfo"
ONLY_IMAGE=0
REBUILD_IMAGE=0
RECONFIGURE=0
CLEAN=0
TARGETS=()

usage() {
    sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -j|--jobs)
            [[ $# -ge 2 ]] || { echo "error: $1 requires an argument" >&2; exit 2; }
            JOBS="$2"
            shift 2
            ;;
        -j*)
            JOBS="${1#-j}"
            shift
            ;;
        -v|--verbose)
            VERBOSE=1
            shift
            ;;
        --build-type)
            [[ $# -ge 2 ]] || { echo "error: $1 requires an argument" >&2; exit 2; }
            BUILD_TYPE="$2"
            shift 2
            ;;
        --build-image)
            ONLY_IMAGE=1
            shift
            ;;
        --rebuild-image)
            REBUILD_IMAGE=1
            shift
            ;;
        --reconfigure)
            RECONFIGURE=1
            shift
            ;;
        --clean)
            CLEAN=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            TARGETS+=("$@")
            break
            ;;
        -*)
            echo "error: unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
        *)
            TARGETS+=("$1")
            shift
            ;;
    esac
done

if [[ ${#TARGETS[@]} -eq 0 ]]; then
    TARGETS=("gow1")
fi

if [[ -z "${JOBS}" ]]; then
    JOBS="$(nproc 2>/dev/null || echo 4)"
fi

if ! command -v podman >/dev/null 2>&1; then
    echo "error: podman is required on Linux to run the gowc-harness-builder container" >&2
    exit 1
fi

ensure_image() {
    if [[ "${REBUILD_IMAGE}" -eq 0 ]] && podman image exists "${IMAGE_NAME}"; then
        return 0
    fi

    local base_image="${GOWC_HARNESS_BASE_IMAGE:-}"
    if [[ -z "${base_image}" ]]; then
        if podman image exists "localhost/gowc-cpp-builder"; then
            base_image="localhost/gowc-cpp-builder"
        else
            base_image="ubuntu:24.04"
        fi
    fi

    echo "[gowc-harness] building container image '${IMAGE_NAME}' (BASE_IMAGE=${base_image})..." >&2
    podman build \
        --build-arg "BASE_IMAGE=${base_image}" \
        -t "${IMAGE_NAME}" \
        -f "${SCRIPT_DIR}/Containerfile" \
        "${SCRIPT_DIR}"
}

ensure_image

if [[ "${ONLY_IMAGE}" -eq 1 ]]; then
    exit 0
fi

if [[ "${CLEAN}" -eq 1 ]]; then
    rm -rf "${REPO_ROOT}/${BUILD_DIR_REL}"
fi

mkdir -p "${REPO_ROOT}/${BUILD_DIR_REL}"

# Build the in-container shell command carefully without relying on host env expansion.
BUILD_ARGS=("--build" "/src/${BUILD_DIR_REL}" "--target" "${TARGETS[@]}" "-j" "${JOBS}")
if [[ "${VERBOSE}" -eq 1 ]]; then
    BUILD_ARGS+=("--verbose")
fi

# Quote cmake --build args safely for the container bash invocation.
QUOTED_BUILD_ARGS=""
for arg in "${BUILD_ARGS[@]}"; do
    printf -v q "%q" "$arg"
    QUOTED_BUILD_ARGS+=" ${q}"
done

printf -v Q_BUILD_TYPE "%q" "${BUILD_TYPE}"

CONTAINER_CMD="set -euo pipefail
if [[ ${RECONFIGURE} -eq 1 || ! -f /src/${BUILD_DIR_REL}/build.ninja ]]; then
    cmake -S /src -B /src/${BUILD_DIR_REL} -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=/src/${TOOLCHAIN_REL} \
        -DCMAKE_BUILD_TYPE=${Q_BUILD_TYPE}
fi
cmake${QUOTED_BUILD_ARGS}
"

exec podman run --rm \
    --security-opt label=disable \
    -v "${REPO_ROOT}:/src" \
    -w /src \
    "${IMAGE_NAME}" \
    bash -c "${CONTAINER_CMD}"
