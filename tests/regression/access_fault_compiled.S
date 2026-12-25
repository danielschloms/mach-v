// Loads and stores that are compiled with a valid address, and fault later:
// compiled code ignored the fault. The registers have to be the ones before the
// instruction. memory_access_fault.S has the faults of interpreted ones.

#include "test.h"

#define UNMAPPED 0x50000000

START
  la t0, .Lhandler
  csrw mtvec, t0

  // s1: sum of the loaded values, s4: number of traps
  li s4, 0
  li s1, 0

  CASE_BEGIN(1)
  // s11 counts from 3 to 1: only the last iteration faults. Not with a branch,
  // as each iteration has to run the same blocks.
  la a0, addresses
  slli a1, s11, 3
  add a0, a0, a1
  LREG a0, 0(a0)
  li a1, 0x123
  li a3, 0x77
  addi a3, a3, 1
  .option push
  .option norvc
.Lload:
  lw a1, 0(a0)
  addi a3, a3, 1
.Lstore:
  sw a3, 4(a0)
  addi a3, a3, 1
  .option pop
  CHECK(a3, 0x7a, 2)
  add s1, s1, a1
  CASE_END(1)
  CHECK(s4, 2, 3)
  li a0, 0x123 + 5 + 5
  CHECK_REG(s1, a0, 4)

  // The same for fld and fsd
  li s4, 0
  la t0, .Lhandler_fp
  csrw mtvec, t0
  la a2, fp_value
  CASE_BEGIN(20)
  la a0, addresses
  slli a1, s11, 3
  add a0, a0, a1
  LREG a0, 0(a0)
  fld fa0, 0(a2)
  fmv.d fa1, fa0
  .option push
  .option norvc
.Lfld:
  fld fa0, 0(a0)
  fadd.d fa1, fa1, fa1
.Lfsd:
  fsd fa1, 8(a0)
  fadd.d fa1, fa1, fa1
  .option pop
  CASE_END(20)
  CHECK(s4, 2, 21)
  // The last fld did not write fa0, fa1 = 4 * 1.0
  la a2, buffer
  fsd fa0, 0(a2)
  lw a1, 4(a2)
  CHECK(a1, 0x3ff00000, 22)
  fsd fa1, 0(a2)
  lw a1, 4(a2)
  CHECK(a1, 0x40100000, 23)

  PASS

  .balign 4
.Lhandler_fp:
  csrr a4, mepc
  csrr a5, mcause
  csrr a6, mtval
  bne s4, x0, 1f
  la a7, .Lfld
  CHECK_REG(a4, a7, 24)
  CHECK(a5, 5, 25)
  li a7, UNMAPPED
  CHECK_REG(a6, a7, 26)
  j 2f
1:
  la a7, .Lfsd
  CHECK_REG(a4, a7, 27)
  CHECK(a5, 7, 28)
  li a7, UNMAPPED + 8
  CHECK_REG(a6, a7, 29)
  // The fadd.d before it was executed, the one behind it not: 2.0
  la a7, buffer
  fsd fa1, 0(a7)
  lw a7, 4(a7)
  CHECK(a7, 0x40000000, 30)
2:
  addi s4, s4, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret

  .balign 4
.Lhandler:
  csrr a4, mepc
  la a5, .Lload
  bne s4, x0, 1f
  CHECK_REG(a4, a5, 5)
  CHECK(a1, 0x123, 6)
  CHECK(a3, 0x78, 7)
  csrr a5, mcause
  CHECK(a5, 5, 8)
  li a5, UNMAPPED
  j 2f
1:
  la a5, .Lstore
  CHECK_REG(a4, a5, 9)
  CHECK(a3, 0x79, 10)
  csrr a5, mcause
  CHECK(a5, 7, 11)
  li a5, UNMAPPED + 4
2:
  csrr a6, mtval
  CHECK_REG(a5, a6, 12)
  addi s4, s4, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret

  .data
  .balign 8
value:
  .word 5, 0
  .dword 0
fp_value:
  .word 0, 0x3ff00000
buffer:
  .dword 0
// By s11
addresses:
  .dword 0, UNMAPPED, value, value
