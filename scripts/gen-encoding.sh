#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
THIRDPARTY_DIR="$PROJECT_ROOT_DIR/thirdparty"
OPCODES_DIR="$THIRDPARTY_DIR/riscv-opcodes"
BASE_EXTENSIONS="rv_i rv32_i rv_system"

EXTENSIONS="${BASE_EXTENSIONS}"
EXTENSIONS+=" rv_m rv32_m"
EXTENSIONS+=" rv_zicsr"
# EXTENSIONS+=" rv_c rv32_c"

cd $OPCODES_DIR
make encoding.out.h EXTENSIONS="$EXTENSIONS"
cp -f $OPCODES_DIR/instr_dict.json $SCRIPTS_DIR
