#!/usr/bin/env bash

PROJECT_ROOT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
EXE="$PROJECT_ROOT_DIR/build/src/toy-v"
PROGRAMS_DIR="$PROJECT_ROOT_DIR/programs"
PROGRAMS_BIN_DIR="$PROGRAMS_DIR/build/src"

PROGRAM="$PROGRAMS_BIN_DIR/simple_asm_32"

$EXE $PROGRAM

