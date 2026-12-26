// Floating-point instructions and accesses to their CSRs are illegal while
// mstatus.FS is off. They were executed. In compiled code, FS is only checked when a block is entered, so it
// has to be checked again after it changed.

#include "test.h"

#define MSTATUS_FS 0x6000
#define CAUSE_ILLEGAL 2

  .option arch, +f
  .option norvc

START
  la t0, .Lhandler
  csrw mtvec, t0
  li s5, MSTATUS_FS

  // Every kind of instruction. s2 counts the traps.
  CASE_BEGIN(1)
  li s2, 0
  la a1, .Ldata
  csrc mstatus, s5
  fadd.s ft0, ft1, ft2
  fmadd.s ft0, ft1, ft2, ft3
  flw ft0, 0(a1)
  fsw ft0, 4(a1)
  fsgnj.s ft0, ft1, ft2
  fmv.w.x ft0, a1
  fmv.x.w a2, ft0
  feq.s a2, ft0, ft1
  csrs mstatus, s5
  CHECK(s2, 8, 1)
  lw a2, 4(a1)
  CHECK(a2, 0, 2)
  CASE_END(1)

  // The same code with FS on, off, on, ...: ft0 counts up while it is on.
  // Repeated, so that the blocks run compiled from all PCs they are entered at.
  CASE_BEGIN(3)
  li s7, 20
4:
  li s2, 0
  li s3, 6
  csrs mstatus, s5
  fcvt.s.w ft0, zero
  li a1, 1
  fcvt.s.w ft1, a1
1:
  fadd.s ft0, ft0, ft1
  addi s3, s3, -1
  andi a1, s3, 1
  beqz a1, 2f
  csrc mstatus, s5
  j 3f
2:
  csrs mstatus, s5
3:
  bnez s3, 1b
  csrs mstatus, s5
  fcvt.w.s a1, ft0
  CHECK(s2, 3, 3)
  CHECK(a1, 3, 4)
  addi s7, s7, -1
  bnez s7, 4b
  CASE_END(3)

  // The instruction after the one that turns FS off is the first of its block
  // Repeated, so that the blocks run compiled from all PCs they are entered at.
  CASE_BEGIN(5)
  li s7, 20
4:
  li s2, 0
  li s3, 5
  j 2f
1:
  csrc mstatus, s5
2:
  fadd.s ft0, ft0, ft1
  addi s3, s3, -1
  bnez s3, 1b
  csrs mstatus, s5
  CHECK(s2, 4, 5)
  addi s7, s7, -1
  bnez s7, 4b
  CASE_END(5)

  // The CSRs
  CASE_BEGIN(6)
  li s2, 0
  csrwi fcsr, 0
  csrc mstatus, s5
  csrwi fcsr, 1
  csrwi frm, 1
  csrsi fflags, 2
  csrr a1, fcsr
  csrr a1, frm
  csrr a1, fflags
  csrs mstatus, s5
  CHECK(s2, 6, 6)
  csrr a1, fcsr
  CHECK(a1, 0, 7)
  CASE_END(6)

  // The same access with FS on, off, on, ..., in blocks without other
  // floating-point instructions
  CASE_BEGIN(8)
  li s7, 20
4:
  li s2, 0
  li s3, 6
1:
  csrwi fflags, 1
  addi s3, s3, -1
  andi a1, s3, 1
  beqz a1, 2f
  csrc mstatus, s5
  j 3f
2:
  csrs mstatus, s5
3:
  bnez s3, 1b
  CHECK(s2, 3, 8)
  addi s7, s7, -1
  bnez s7, 4b
  CASE_END(8)

  PASS

  // Skip the instruction
  .balign 4
.Lhandler:
  csrr s4, mcause
  li s6, CAUSE_ILLEGAL
  bne s4, s6, 1f
  addi s2, s2, 1
  csrr s4, mepc
  addi s4, s4, 4
  csrw mepc, s4
  mret
1:
  FAIL(9)

  .data
  .balign 4
.Ldata:
  .word 0x3f800000
  .word 0
