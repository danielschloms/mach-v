#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BUILD_DIR="$PROGRAMS_DIR/build"

cmake -S $PROGRAMS_DIR -B $PROGRAMS_BUILD_DIR -DRISCV_GCC_PREFIX="riscv32-unknown-elf"
cmake --build $PROGRAMS_BUILD_DIR

# riscv32-unknown-elf-objdump -D $PROGRAMS_BUILD_DIR/src/simple > $PROGRAMS_DIR/dumps/simple.dump
