#!/usr/bin/env bash

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$SCRIPTS_DIR")"
TOOLS_DIR="$PROJECT_ROOT_DIR/tools"
OPCODES_DIR="$TOOLS_DIR/riscv-opcodes"
BASE_EXTENSIONS="rv_i rv32_i rv_system rv_zicsr rv_zifencei"

EXTENSIONS="${BASE_EXTENSIONS}"
EXTENSIONS+=" rv_m rv32_m"
EXTENSIONS+=" rv_a"
EXTENSIONS+=" rv_c rv32_c"
EXTENSIONS+=" rv_f rv_d"
EXTENSIONS+=" rv32_c_f rv_c_d"
EXTENSIONS+=" rv_v"

cd $OPCODES_DIR
make encoding.out.h EXTENSIONS="$EXTENSIONS"
cp -f $OPCODES_DIR/instr_dict.json $SCRIPTS_DIR
