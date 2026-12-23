#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"
QEMU=0
# --xlen 64: RV64 programs in programs/build-rv64, tested on build-rv64
# (scripts/build/tvbuild.sh --xlen 64)
XLEN=32
# --gccw: riscv<GCC_WIDTH>-unknown-elf-gcc. A riscv64 multilib toolchain builds
# programs for both XLENs
GCC_WIDTH="64"
# Defaults that depend on XLEN, see below
ARCH=""      # --arch, e.g. rv32im_zicsr_zifencei_zve32x_zvl128b
ABI=""       # --abi
# riscv-vector-tests (slow, needs go and spike): --vector-tests
VECTOR_TESTS="OFF"
# riscv-arch-test (needs uv and tests/arch-test/get-sail.sh): --arch-tests
ARCH_TESTS="OFF"
# Also its vector tests (large, for VLEN 128): --arch-vector-tests
ARCH_VECTOR_TESTS="OFF"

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
  --xlen)
    XLEN="$2"
    shift
    shift
    ;;
  --vector-tests)
    VECTOR_TESTS="ON"
    shift
    ;;
  --arch-tests)
    ARCH_TESTS="ON"
    shift
    ;;
  --arch-vector-tests)
    ARCH_TESTS="ON"
    ARCH_VECTOR_TESTS="ON"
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

SIMULATOR_BUILD_DIR="$PROJECT_ROOT_DIR/build"
# The defaults of the RISC-V GNU toolchain, so any build of it fits
DEFAULT_ABI="ilp32d"
if [[ "${XLEN}" -eq 64 ]]; then
    DEFAULT_ABI="lp64d"
    PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build-rv64"
    SIMULATOR_BUILD_DIR="$PROJECT_ROOT_DIR/build-rv64"
elif [[ "${XLEN}" -ne 32 ]]; then
    >&2 echo "--xlen must be 32 or 64"
    exit 1
fi
ARCH="${ARCH:-rv${XLEN}gc_zicsr_zifencei}"
ABI="${ABI:-$DEFAULT_ABI}"
GCC_PREFIX="riscv${GCC_WIDTH}-unknown-elf-"
CMAKE_OPTS="-DRISCV_GCC_PREFIX=${GCC_PREFIX}"
CMAKE_OPTS+=" -DSIMULATOR_BUILD_DIR=${SIMULATOR_BUILD_DIR}"
CMAKE_OPTS+=" -DRISCV_ARCH=${ARCH}"
CMAKE_OPTS+=" -DRISCV_ABI=${ABI}"
# Always passed, so a build directory does not keep it from an earlier run
CMAKE_OPTS+=" -DVECTOR_TESTS=${VECTOR_TESTS}"
CMAKE_OPTS+=" -DARCH_TESTS=${ARCH_TESTS}"
CMAKE_OPTS+=" -DARCH_VECTOR_TESTS=${ARCH_VECTOR_TESTS}"

if [[ "${QEMU}" -eq 1 ]]; then
    PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build-qemu"
    CMAKE_OPTS+=" -DQEMU=ON"
fi

cmake -S $PROGRAMS_DIR -B $PROGRAMS_BUILD_DIR $CMAKE_OPTS
cmake --build $PROGRAMS_BUILD_DIR -j$(nproc) # --clean-first
