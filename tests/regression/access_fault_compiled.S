// A load and a store that are compiled with a valid address, and fault later:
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
  PASS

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
// By s11
addresses:
  .dword 0, UNMAPPED, value, value
