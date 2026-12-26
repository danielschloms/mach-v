// minstret and mcycle count, together with their views instret and cycle, and
// can be written. They were always 0. In a compiled block, which only adds its
// instructions to the count at the end, the values have to be exact as well.

#include "test.h"

START

  // Every instruction counts, a read does not count itself
  CASE_BEGIN(1)
  csrr a0, minstret
  csrr a1, minstret
  sub a1, a1, a0
  CHECK(a1, 1, 1)
  csrr a0, minstret
  nop
  nop
  nop
  csrr a1, minstret
  sub a1, a1, a0
  CHECK(a1, 4, 2)
  csrr a0, mcycle
  nop
  csrr a1, mcycle
  sub a1, a1, a0
  CHECK(a1, 2, 3)
  CASE_END(1)

  // A loop between the reads: 100 * 3 + 2
  CASE_BEGIN(2)
  csrr a0, minstret
  li a2, 100
1:
  addi a3, a3, 1
  addi a2, a2, -1
  bnez a2, 1b
  csrr a1, minstret
  sub a1, a1, a0
  CHECK(a1, 302, 4)
  CASE_END(2)

  // Reads in a loop: 5 instructions from one to the next
  CASE_BEGIN(3)
  li a2, 50
  csrr a0, minstret
  addi a0, a0, -3
1:
  csrr a1, minstret
  sub a3, a1, a0
  mv a0, a1
  addi a2, a2, -1
  bnez a2, 1b
  CHECK(a3, 5, 5)
  CASE_END(3)

  // The next instruction reads the value that was written
  CASE_BEGIN(4)
  li a0, 1000
  csrw minstret, a0
  csrr a1, minstret
  CHECK(a1, 1000, 6)
  csrw mcycle, a0
  nop
  csrr a1, mcycle
  CHECK(a1, 1001, 7)
  // Set and clear work on the value that rd gets
  li a0, 0x100
  csrw minstret, a0
  li a2, 0x100
  csrrc a1, minstret, a2
  csrr a3, minstret
  CHECK(a1, 0x101, 8)
  CHECK(a3, 1, 9)
  CASE_END(4)

  // The views, and both counters are independent of each other
  CASE_BEGIN(5)
  li a0, 5000
  csrw minstret, zero
  csrw mcycle, a0
  csrr a1, instret
  csrr a2, cycle
  CHECK(a1, 1, 10)
  CHECK(a2, 5001, 11)
  CASE_END(5)

  // The carry into the upper half (RV64: an overflow to 0)
  CASE_BEGIN(6)
  li a0, -1
#if __riscv_xlen == 32
  li a2, 7
  csrw minstret, a0
  csrw minstreth, a2
  csrr a1, minstret
  csrr a3, minstret
  csrr a4, minstreth
  csrr a5, instreth
  CHECK(a1, -1, 12)
  CHECK(a3, 0, 13)
  CHECK(a4, 8, 14)
  CHECK(a5, 8, 15)
  // A write of the lower half keeps the upper one
  csrw mcycleh, a2
  csrw mcycle, a0
  csrr a1, mcycleh
  csrr a3, cycleh
  CHECK(a1, 7, 16)
  CHECK(a3, 8, 17)
#else
  csrw minstret, a0
  csrr a1, minstret
  csrr a3, minstret
  CHECK(a1, -1, 12)
  CHECK(a3, 0, 13)
#endif
  CASE_END(6)

  PASS
