#!/usr/bin/env bash
# Regenerates all generated sources of the simulator: the instruction
# dictionaries, the decoders of RV32 and RV64 with the declarations of the
# instruction semantics, and the semantics of the V extension. The same input
# gives the same output, so without changes to the generators, riscv-opcodes or
# softvector.h, git shows no difference afterwards.
#
# Needs the submodules tools/riscv-opcodes and mach-v/thirdparty/softvector,
# python3, a C++ compiler (the preprocessor) and clang-format.
set -euo pipefail

CODEGEN_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)

"$CODEGEN_DIR/gen-encoding.sh"
python3 "$CODEGEN_DIR/gen-decoder.py"
python3 "$CODEGEN_DIR/gen-instructions-v.py"
