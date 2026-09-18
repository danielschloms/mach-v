#!/usr/bin/env bash

PROJECT_ROOT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"
GCC_WIDTH="64"
ARCH="rv32im_zicsr"
ABI="ilp32"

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
  -* | --*)
    >&2 echo "Unknown option $1"
    exit 1
    ;;
  *)
    POSITIONAL_ARGS+=("$1") # save positional arg
    shift                   # past argument
    ;;
  esac
done

GCC_PREFIX="riscv${GCC_WIDTH}-unknown-elf-"
CMAKE_OPTS="-DRISCV_GCC_PREFIX=${GCC_PREFIX}"
CMAKE_OPTS+=" -DRISCV_ARCH=${ARCH}"
CMAKE_OPTS+=" -DRISCV_ABI=${ABI}"

cmake -S $PROGRAMS_DIR -B $PROGRAMS_BUILD_DIR $CMAKE_OPTS
cmake --build $PROGRAMS_BUILD_DIR --clean-first

riscv${GCC_WIDTH}-unknown-elf-objdump -D $PROGRAMS_BUILD_DIR/src/simple >$PROGRAMS_DIR/dumps/simple.dump
riscv${GCC_WIDTH}-unknown-elf-objdump -D $PROGRAMS_BUILD_DIR/src/print >$PROGRAMS_DIR/dumps/print.dump
riscv${GCC_WIDTH}-unknown-elf-objdump -D $PROGRAMS_BUILD_DIR/src/simple_asm >$PROGRAMS_DIR/dumps/simple_asm.dump
