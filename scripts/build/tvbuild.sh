#!/usr/bin/env bash
# Configure and build the simulators (mach-v, mach-v-interpreted).
set -euo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
PERF_MODELS_DIR="$PROJECT_ROOT_DIR/processor-models"

# Empty: build/, or build-perf/ with a performance model
BUILD_DIR=""
BUILD_TYPE="Release"
GENERATOR="Ninja"
CC="clang"
CXX="clang++"
PRINT_ASM="OFF"
PRINT_RW="OFF"
NO_MMU="OFF"
VIDEO="OFF"
# XLEN of the simulated hart: 32 (build/) or 64 (build-rv64/)
XLEN="32"
# When set (via --vlen), pass -DVLEN=<bits> to CMake, else keep the cached value
VLEN=""
# When set (via --pgo), pass -DPGO=<mode> to CMake. When empty, leave the
# cached PGO value untouched so a staged PGO workflow isn't clobbered.
PGO=""
# Performance estimation (cmake/perf.cmake): description, variant, trace
PERF_MODEL=""
PERF_VARIANT=""
PERF_TRACE="OFF"
PERF_DEFINES=""
ETISS_LAYOUT=0

usage() {
    cat <<EOF
Usage: scripts/build/tvbuild.sh [options]

Build options:
  -d                    Debug build
  -p                    Print executed instructions (PRINT_ASM)
  -pp                   Also print register reads/writes (PRINT_RW)
  -g, --generator <g>   CMake generator (default: Ninja)
  -B, --build-dir <dir> Build directory (default: build, build-rv64 with
                        --xlen 64, build-perf with --perf)
  --xlen <bits>         XLEN: 32 (default, RV32) or 64 (RV64)
  --vlen <bits>         VLEN of the V extension
  --pgo <mode>          Profile-guided optimization: OFF, GENERATE or USE
  --no_mmu              No virtual addressing, simple access checking
  --video               Video and keyboard devices in a raylib window

Performance estimation:
  --perf <model>        Build with a performance model: a name from
                        processor-models/<model>/ (case-insensitive, e.g.
                        cv32e40p, cv32e40x_vicuna2) or a .corePerfDsl file
  --perf-variant <name> Variant (CorePerfModel) of the description
  --perf-define <N=V>   Preprocessor definition for the description and its
                        C++ models, e.g. VLANE_W=64 (repeatable)
  --perf-trace          Write per-instruction stage times to the CSV file in
                        the environment variable MACHV_PERF_TRACE
  --etiss-layout        Memory layout of ETISS programs (ROM 0x100000, RAM
                        0x200000), to run reference ELFs

  -h, --help            Show this help
EOF
}

# Descriptions that define a model (CorePerfModel), not only included parts
perf_models() {
    # Descriptions with a model, or that include one (e.g. a configuration of it)
    grep -lE '^CorePerfModel|^#include "[^"]*\.corePerfDsl"$' "$PERF_MODELS_DIR"/*/*.corePerfDsl
}

# Resolve a model name or path to a .corePerfDsl file
resolve_perf_model() {
    local model="$1"
    if [[ -f "$model" ]]; then
        realpath "$model"
        return
    fi
    local file
    for file in $(perf_models); do
        local name
        name=$(basename "$file" .corePerfDsl)
        if [[ "${name,,}" == "${model,,}" ]]; then
            echo "$file"
            return
        fi
    done
    >&2 echo "Unknown performance model '$model'. Available:"
    for file in $(perf_models); do
        >&2 echo "  $(basename "$file" .corePerfDsl)"
    done
    exit 1
}

while [[ $# -gt 0 ]]; do
    case $1 in
        -d)
            BUILD_TYPE="Debug"
            shift
            ;;
        -p)
            PRINT_ASM="ON"
            shift
            ;;
        -pp)
            PRINT_ASM="ON"
            PRINT_RW="ON"
            shift
            ;;
        -g | --generator)
            GENERATOR="$2"
            shift 2
            ;;
        -B | --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --pgo)
            PGO="${2^^}"
            shift 2
            ;;
        --xlen)
            XLEN="$2"
            shift 2
            ;;
        --vlen)
            VLEN="$2"
            shift 2
            ;;
        --no_mmu)
            NO_MMU="ON"
            shift
            ;;
        --video)
            VIDEO="ON"
            shift
            ;;
        --perf)
            PERF_MODEL=$(resolve_perf_model "$2")
            shift 2
            ;;
        --perf-variant)
            PERF_VARIANT="$2"
            shift 2
            ;;
        --perf-trace)
            PERF_TRACE="ON"
            shift
            ;;
        --perf-define)
            PERF_DEFINES="${PERF_DEFINES:+$PERF_DEFINES;}$2"
            shift 2
            ;;
        --etiss-layout)
            ETISS_LAYOUT=1
            shift
            ;;
        -h | --help)
            usage
            exit 0
            ;;
        *)
            >&2 echo "Unknown option $1"
            usage >&2
            exit 1
            ;;
    esac
done

if [[ -z "$PERF_MODEL" && ( -n "$PERF_VARIANT" || "$PERF_TRACE" == "ON" ) ]]; then
    >&2 echo "--perf-variant and --perf-trace require --perf"
    exit 1
fi

if [[ "$XLEN" != "32" && "$XLEN" != "64" ]]; then
    >&2 echo "--xlen must be 32 or 64"
    exit 1
fi

if [[ -z "$BUILD_DIR" ]]; then
    if [[ -n "$PERF_MODEL" ]]; then
        BUILD_DIR="$PROJECT_ROOT_DIR/build-perf"
    elif [[ "$XLEN" == "64" ]]; then
        BUILD_DIR="$PROJECT_ROOT_DIR/build-rv64"
    else
        BUILD_DIR="$PROJECT_ROOT_DIR/build"
    fi
fi

CMAKE_ARGS=(
    -G "$GENERATOR"
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
    -DCMAKE_C_COMPILER="$CC"
    -DCMAKE_CXX_COMPILER="$CXX"
    -DPRINT_ASM="$PRINT_ASM"
    -DPRINT_RW="$PRINT_RW"
    -DNO_MMU="$NO_MMU"
    -DVIDEO="$VIDEO"
    -DXLEN="$XLEN"
    # Always passed, so a build directory never keeps a model from the cache
    -DPERF_MODEL="$PERF_MODEL"
    -DPERF_VARIANT="$PERF_VARIANT"
    -DPERF_TRACE="$PERF_TRACE"
    -DPERF_DEFINES="$PERF_DEFINES"
)

if [[ -n "$VLEN" ]]; then
    CMAKE_ARGS+=(-DVLEN="$VLEN")
fi

if [[ "$ETISS_LAYOUT" -eq 1 ]]; then
    CMAKE_ARGS+=(-DMEMORY_ROM_BASE=0x100000 -DMEMORY_RAM_BASE=0x200000)
else
    CMAKE_ARGS+=(-DMEMORY_ROM_BASE=0x0 -DMEMORY_RAM_BASE=0x100000)
fi

if [[ -n "$PGO" ]]; then
    case "$PGO" in
        OFF | GENERATE | USE)
            CMAKE_ARGS+=(-DPGO="$PGO")
            ;;
        *)
            >&2 echo "Invalid --pgo value '$PGO' (expected OFF, GENERATE, or USE)"
            exit 1
            ;;
    esac
fi

cmake -S "$PROJECT_ROOT_DIR" -B "$BUILD_DIR" "${CMAKE_ARGS[@]}"
cmake --build "$BUILD_DIR" -j"$(nproc)"
