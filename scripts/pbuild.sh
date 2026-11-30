#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"
GCC_WIDTH="64"
ARCH="rv32imfcv_zicsr_zifencei"
ABI="ilp32"
QEMU=0

while [[ $# -gt 0 ]]; do
  case $1 in
  --gccw)
    GCC_WIDTH="$2"
    shift
    shift
    ;;
  --arch)
    ARCH="$2"
    shift
    shift
    ;;
  --abi)
    ABI="$2"
    shift
    shift
    ;;
  --qemu)
    QEMU=1
    shift
    ;;
  -* | --*)
    >&2 echo "Unknown option $1"
    exit 1
    ;;
  *)
    POSITIONAL_ARGS+=("$1")
    shift
    ;;
  esac
done

GCC_PREFIX="riscv${GCC_WIDTH}-unknown-elf-"
CMAKE_OPTS="-DRISCV_GCC_PREFIX=${GCC_PREFIX}"
CMAKE_OPTS+=" -DRISCV_ARCH=${ARCH}"
CMAKE_OPTS+=" -DRISCV_ABI=${ABI}"

if [[ "${QEMU}" -eq 1 ]]; then
    PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build-qemu"
    CMAKE_OPTS+=" -DQEMU=ON"
fi

cmake -S $PROGRAMS_DIR -B $PROGRAMS_BUILD_DIR $CMAKE_OPTS
cmake --build $PROGRAMS_BUILD_DIR -j$(nproc) # --clean-first
