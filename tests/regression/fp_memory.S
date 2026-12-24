// Loads and stores of f registers in compiled code: the ends of the memory
// that is accessed directly, NaN-boxing, unaligned addresses, and an access
// that leaves the direct path. For the latter, the last case stores to RAM in
// all iterations but the last, which writes to tohost, without a branch, so
// that the block that runs compiled is the one that exits (exit_compiled.S).

#include "test.h"

#define RAM_END 0x00200000

START
  la s0, buffer
  la s1, value

  // The last 8 and 4 bytes of the RAM. flw NaN-boxes the value.
  CASE_BEGIN(1)
  li s2, RAM_END
  fld fa1, 0(s1)
  fsd fa1, -8(s2)
  flw fa2, -4(s2)
  fsd fa2, 0(s0)
  lw a0, 0(s0)
  CHECK(a0, 0x55667788, 1)
  lw a0, 4(s0)
  CHECK(a0, -1, 2)
  fsw fa1, -4(s2)
  lw a0, -4(s2)
  CHECK(a0, 0x11223344, 3)
  lw a0, -8(s2)
  CHECK(a0, 0x11223344, 4)
  CASE_END(1)

  // Unaligned
  CASE_BEGIN(2)
  fld fa1, 0(s1)
  fsd fa1, 3(s0)
  fld fa3, 3(s0)
  fsd fa3, 16(s0)
  lw a0, 16(s0)
  CHECK(a0, 0x11223344, 5)
  lw a0, 20(s0)
  CHECK(a0, 0x55667788, 6)
  CASE_END(2)

  // The first bytes of the ROM: loads only
  CASE_BEGIN(3)
  fld fa1, 0(zero)
  fsd fa1, 0(s0)
  lw a0, 0(s0)
  lw a1, 0(zero)
  CHECK_REG(a0, a1, 7)
  lw a0, 4(s0)
  lw a1, 4(zero)
  CHECK_REG(a0, a1, 8)
  CASE_END(3)

  la t0, buffer
  li t5, TOHOST
  la t6, exit_value
  li s0, 100
1:
  addi s0, s0, -1
  seqz t1, s0
  neg t1, t1
  xor t2, t0, t5
  and t2, t2, t1
  xor t2, t2, t0       // s0 == 0 ? tohost : buffer
  fld fa0, 0(t6)
  fsd fa0, 0(t2)
  j 1b

  .data
  .balign 16
value:
  .word 0x11223344, 0x55667788
// (0 << 1) | 1: exit code 0
exit_value:
  .word 1, 0
buffer:
  .zero 32
