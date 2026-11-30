#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
BUILD_DIR=$PROJECT_ROOT_DIR/build

PRINT_ASM="Off"
PRINT_RW="Off"
NO_MMU="Off"
# When set (via --vlen), pass -DVLEN=<bits> to CMake, else keep the cached value
VLEN=""
BUILD_TYPE="Release"
GENERATOR="Ninja"
CC="clang"
CXX="clang++"
# When set (via --pgo), pass -DPGO=<mode> to CMake. When empty, leave the
# cached PGO value untouched so a staged PGO workflow isn't clobbered.
PGO=""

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
        --generator | -g)
            GENERATOR="$2"
            shift
            shift
            ;;
        --pgo)
            PGO="$2"
            shift
            shift
            ;;
        --vlen)
            VLEN="$2"
            shift
            shift
            ;;
        --no_mmu)
            NO_MMU="ON"
            shift
            ;;
        -* | --*)
            >&2 echo "Unknown option $1"
            exit 1
            ;;
    esac
done

CMAKE_ARGS="-DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
CMAKE_ARGS+=" -DCMAKE_C_COMPILER=${CC}"
CMAKE_ARGS+=" -DCMAKE_CXX_COMPILER=${CXX}"
CMAKE_ARGS+=" -G ${GENERATOR}"
CMAKE_ARGS+=" -DPRINT_ASM=${PRINT_ASM}"
CMAKE_ARGS+=" -DPRINT_RW=${PRINT_RW}"
CMAKE_ARGS+=" -DNO_MMU=${NO_MMU}"
if [[ -n "${VLEN}" ]]; then
    CMAKE_ARGS+=" -DVLEN=${VLEN}"
fi

if [[ -n "${PGO}" ]]; then
    PGO="${PGO^^}"
    case "${PGO}" in
        OFF | GENERATE | USE)
            CMAKE_ARGS+=" -DPGO=${PGO}"
            ;;
        *)
            >&2 echo "Invalid --pgo value '${PGO}' (expected OFF, GENERATE, or USE)"
            exit 1
            ;;
    esac
fi

cmake -S $PROJECT_ROOT_DIR -B $BUILD_DIR $CMAKE_ARGS
cmake --build $BUILD_DIR -j$(nproc)
