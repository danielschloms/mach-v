#!/usr/bin/env bash
# Builds the instruction dictionaries scripts/codegen/instr_dict_rv32.json and
# scripts/codegen/instr_dict_rv64.json from riscv-opcodes. RV32 and RV64 have different
# instruction sets: RV64 adds the *w and doubleword instructions, has 6 bit
# shift amounts, and c.jal, c.flw, c.fsw, c.flwsp, c.fswsp become c.addiw,
# c.ld, c.sd, c.ldsp, c.sdsp.
# Needs the submodule tools/riscv-opcodes and python3.
set -euo pipefail

SCRIPTS_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
PROJECT_ROOT_DIR="$(dirname "$(dirname "$SCRIPTS_DIR")")"
TOOLS_DIR="$PROJECT_ROOT_DIR/tools"
OPCODES_DIR="$TOOLS_DIR/riscv-opcodes"

# Extensions of both
COMMON="rv_i rv_system rv_zicsr rv_zifencei"
COMMON+=" rv_m rv_a rv_c rv_f rv_d rv_c_d rv_v"

RV32="$COMMON rv32_i rv32_m rv32_c rv32_c_f"
RV64="$COMMON rv64_i rv64_m rv64_a rv64_c rv64_f rv64_d"

# The Python module writes into the current directory. Not started with the
# Makefile of riscv-opcodes, which needs uv or a "python" command.
WORK_DIR=$(mktemp -d)
trap 'rm -rf "$WORK_DIR"' EXIT
cd "$WORK_DIR"
# It also asks git for its own commit
export GIT_DIR="$OPCODES_DIR/.git"

for XLEN in 32 64; do
  EXTENSIONS="RV$XLEN"
  # shellcheck disable=SC2086 # one argument per extension
  PYTHONPATH="$OPCODES_DIR/src" python3 -m riscv_opcodes -c ${!EXTENSIONS}
  mv -f instr_dict.json "$SCRIPTS_DIR/instr_dict_rv$XLEN.json"
done
