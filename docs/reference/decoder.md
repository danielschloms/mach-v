# Decoder and instructions

`decode()` maps an instruction word to its handler and runs it. Each handler
extracts its operands and calls the semantics of the instruction, which also
describe the instruction to the translator when a block is recorded. The
interpreter caches decoded instructions in the {cpp:struct}`DecodeCache`.

Integer instructions are built from shape helpers (namespace `shape`), F and D
instructions from the functions of `f_lib.hpp` (namespace `fpu`), V
instructions from softvector (namespace `vext`).

## Headers

- {doc}`decoder/decoder.hpp <../api/file_mach-v_include_decoder_decoder.hpp>`: decode(), the decode cache, jit_of()
- {doc}`decoder/decoder_util.hpp <../api/file_mach-v_include_decoder_decoder_util.hpp>`: operand field extraction
- {doc}`decoder/f_lib.hpp <../api/file_mach-v_include_decoder_f_lib.hpp>`: F extension semantics, also called by translated code
- {doc}`decoder/v_lib.hpp <../api/file_mach-v_include_decoder_v_lib.hpp>`: the parts of the V extension other extensions need
- {doc}`src/decoder/instructions_common.hpp <../api/file_mach-v_src_decoder_instructions_common.hpp>`: shape helpers of the integer instructions
- {doc}`src/decoder/instructions_float_common.hpp <../api/file_mach-v_src_decoder_instructions_float_common.hpp>`: rounding modes, flags and exec_f() of F and D
- {doc}`src/decoder/instructions_v_common.hpp <../api/file_mach-v_src_decoder_instructions_v_common.hpp>`: V extension state, memory accesses and exec_v()
