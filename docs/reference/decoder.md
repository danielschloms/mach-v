# Decoder and instructions

`isa::decode()` maps an instruction word to its handler. Each handler
extracts its operands and calls the semantics of the instruction, which also
describe the instruction to the translator when a block is recorded. The
interpreter caches decoded instructions in the {cpp:struct}`DecodeCache`.

Integer instructions are built from shape helpers (namespace `shape`), F and D
instructions from functions on values (namespace `fpu`), V instructions from
softvector (namespace `vext`).

## Headers

- {doc}`decoder/decoder.hpp <../api/file_mach-v_include_decoder_decoder.hpp>`: access to the decode cache, jit_of()
- {doc}`decoder/decode_cache.hpp <../api/file_mach-v_include_decoder_decode_cache.hpp>`: {cpp:struct}`DecodeCache`, the storage of decoded instructions
- {doc}`decoder/dispatch.hpp <../api/file_mach-v_include_decoder_dispatch.hpp>`: threaded dispatch, `dispatch_next()`
- {doc}`decoder/decoder_util.hpp <../api/file_mach-v_isa_riscv_include_decoder_decoder_util.hpp>`: operand field extraction
- {doc}`isa/riscv/src/decoder/instructions_common.hpp <../api/file_mach-v_isa_riscv_src_decoder_instructions_common.hpp>`: shape helpers of the integer instructions
- {doc}`isa/riscv/src/decoder/instructions_float_common.hpp <../api/file_mach-v_isa_riscv_src_decoder_instructions_float_common.hpp>`: rounding modes, flags and exec_f() of F and D
- {doc}`isa/riscv/src/decoder/instructions_v_common.hpp <../api/file_mach-v_isa_riscv_src_decoder_instructions_v_common.hpp>`: V extension state, memory accesses and exec_v()
- {doc}`isa/riscv/src/decoder/vector_constraints.hpp <../api/file_mach-v_isa_riscv_src_decoder_vector_constraints.hpp>`: reserved SEW and registers of the V instructions
