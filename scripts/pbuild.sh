#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"
GCC_WIDTH="64"
ARCH="rv32im_zicsr_zifencei_zve32x_zvl128b"
# ARCH="rv32imfcv_zicsr_zifencei"
ABI="ilp32"
QEMU=0
# riscv-vector-tests (slow, needs go and spike): --vector-tests
VECTOR_TESTS="OFF"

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
  --vector-tests)
    VECTOR_TESTS="ON"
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

GCC_PREFIX="${HOME}/opt/rv32im_zve32x/bin/riscv${GCC_WIDTH}-unknown-elf-"
# GCC_PREFIX="riscv${GCC_WIDTH}-unknown-elf-"
CMAKE_OPTS="-DRISCV_GCC_PREFIX=${GCC_PREFIX}"
CMAKE_OPTS+=" -DRISCV_ARCH=${ARCH}"
CMAKE_OPTS+=" -DRISCV_ABI=${ABI}"
# Always passed, so a build directory does not keep it from an earlier run
CMAKE_OPTS+=" -DVECTOR_TESTS=${VECTOR_TESTS}"

if [[ "${QEMU}" -eq 1 ]]; then
    PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build-qemu"
    CMAKE_OPTS+=" -DQEMU=ON"
fi

cmake -S $PROGRAMS_DIR -B $PROGRAMS_BUILD_DIR $CMAKE_OPTS
cmake --build $PROGRAMS_BUILD_DIR -j$(nproc) # --clean-first
