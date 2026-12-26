// ecall traps, so it does not retire: it was counted as an executed
// instruction. The ecall is entered alternately at the instruction before it and
// directly, where a compiled block then executes no instruction that counts.

#include "test.h"

  .text
  .option norelax
  .globl _start
_start:
  la t0, .Lhandler      // 4 instructions
  csrw mtvec, t0
  li s0, 20
.Lblock:                // 10 * 1 instruction
  addi s1, s1, 1
.Lecall:                // 20 times, not counted
  ecall

  .balign 4
.Lhandler:              // s0 = 19 to 1: 10 * 10 (odd), 9 * 8 (even); 0: 2
  addi s0, s0, -1
  beqz s0, .Ldone
  la t1, .Lblock
  andi t2, s0, 1
  beqz t2, 1f
  la t1, .Lecall
1:
  csrw mepc, t1
  mret

.Ldone:                 // 3 instructions
  li t5, TOHOST
  li t6, 1
  sw t6, 0(t5)
2:
  j 2b
