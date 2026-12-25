// ebreak and c.ebreak without both semihosting NOPs around them are breakpoint
// traps, with the address of the instruction in mepc and mtval. They were
// ignored, and before that, compiled code skipped them, so its instruction
// count was too low (_jit, checked with INSTRUCTIONS).

#include "test.h"

#define CAUSE_BREAKPOINT 3

  .option norvc
START
  la t0, .Lhandler
  csrw mtvec, t0

  // s0: the address of the breakpoint, s1: its length, s2: number of traps
  CASE_BEGIN(1)
  li s2, 0
  la s0, .Lplain
  li s1, 4
.Lplain:
  ebreak

  la s0, .Lcompressed
  li s1, 2
  .option push
  .option rvc
.Lcompressed:
  c.ebreak
  c.nop
  .option pop

  // Only one of the semihosting NOPs
  la s0, .Lentry_only
  li s1, 4
  slli x0, x0, 0x1f
.Lentry_only:
  ebreak
  nop
  la s0, .Lexit_only
.Lexit_only:
  ebreak
  srai x0, x0, 7
  CHECK(s2, 4, 2)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a0, mcause
  CHECK(a0, CAUSE_BREAKPOINT, 3)
  csrr a0, mepc
  CHECK_REG(a0, s0, 4)
  csrr a0, mtval
  CHECK_REG(a0, s0, 5)
  addi s2, s2, 1
  // Return behind the breakpoint
  add a0, s0, s1
  csrw mepc, a0
  mret
