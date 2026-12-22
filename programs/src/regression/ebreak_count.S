// ebreak and c.ebreak without the semihosting NOPs around them: ignored until
// traps exist (TASKS T5.1), but they count as instructions. Compiled code
// skipped them, so its instruction count was too low (_jit). Checked with
// INSTRUCTIONS: 7 (START) + 2 + 3 * 7 + 3 (up to the tohost store).

#include "test.h"

  .option norvc
START
  li s0, 0
  CASE_BEGIN(1)
  addi s0, s0, 1
  ebreak
  addi s0, s0, 1
  .option push
  .option rvc
  c.ebreak
  c.nop
  .option pop
  CASE_END(1)
  PASS
