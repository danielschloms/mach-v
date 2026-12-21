#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"
GCC_WIDTH="64"
# ARCH="rv32im_zicsr_zifencei_zve32x_zvl128b"
ARCH="rv32gc_zicsr_zifencei"
ABI="ilp32"
QEMU=0
# --xlen 64: RV64 programs (RV64_ARCH and lp64d unless --arch is given) in
# programs/build-rv64, tested on
# build-rv64 (scripts/build/tvbuild.sh --xlen 64)
XLEN=32
ARCH_GIVEN=0
RV64_ARCH="rv64imafdc_zicsr_zifencei"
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
    ARCH_GIVEN=1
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
  --xlen)
    XLEN="$2"
    shift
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

# GCC_PREFIX="${HOME}/opt/rv32im_zve32x/bin/riscv${GCC_WIDTH}-unknown-elf-"
GCC_PREFIX="riscv${GCC_WIDTH}-unknown-elf-"
SIMULATOR_BUILD_DIR="$PROJECT_ROOT_DIR/build"
if [[ "${XLEN}" -eq 64 ]]; then
    if [[ "${ARCH_GIVEN}" -eq 0 ]]; then
        ARCH="${RV64_ARCH}"
        ABI="lp64d"
    fi
    PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build-rv64"
    SIMULATOR_BUILD_DIR="$PROJECT_ROOT_DIR/build-rv64"
elif [[ "${XLEN}" -ne 32 ]]; then
    >&2 echo "--xlen must be 32 or 64"
    exit 1
fi
CMAKE_OPTS="-DRISCV_GCC_PREFIX=${GCC_PREFIX}"
CMAKE_OPTS+=" -DSIMULATOR_BUILD_DIR=${SIMULATOR_BUILD_DIR}"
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
