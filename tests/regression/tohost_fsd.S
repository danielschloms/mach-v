// tohost copied the whole store into an XLEN wide variable: an 8 byte store
// overflowed the stack on RV32. The upper half must be ignored.

#include "test.h"

START
  la t0, value
  li t5, TOHOST
  fld ft0, 0(t0)
  fsd ft0, 0(t5)
1:
  j 1b

  .data
  .balign 8
// (0 << 1) | 1 in the low word: exit code 0 (RV64 uses all 64 bits)
value:
#if XLEN == 32
  .word 1, 0x5a5a5a5a
#else
  .word 1, 0
#endif
