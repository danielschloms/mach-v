// Floating-point instructions with a reserved rounding mode (rm = 5 or 6) are
// illegal instructions. They were executed and rounded to nearest.

#include "test.h"

#define CAUSE_ILLEGAL 2

  .option norvc

// Execute an instruction that traps and changes neither the registers nor
// fflags. s0: its address, s1: number of traps
#define ILLEGAL(...)                                                           \
  la s0, 1f;                                                                   \
  1 : __VA_ARGS__

START
  la t0, .Lhandler
  csrw mtvec, t0

  CASE_BEGIN(1)
  li s1, 0
  csrw fcsr, zero
  li a0, 0x3f800001
  fmv.w.x fa0, a0
  fmv.w.x fa1, a0
  fmv.w.x fa2, a0
  li a1, 42
  // fadd.s, fdiv.s, fsqrt.s, fmadd.s
  ILLEGAL(.insn r OP_FP, 5, 0x00, fa0, fa1, fa2)
  ILLEGAL(.insn r OP_FP, 6, 0x00, fa0, fa1, fa2)
  ILLEGAL(.insn r OP_FP, 5, 0x0c, fa0, fa1, fa2)
  ILLEGAL(.insn r OP_FP, 6, 0x2c, fa0, fa1, f0)
  ILLEGAL(.insn r4 MADD, 5, 0, fa0, fa1, fa2, fa1)
  // fcvt.w.s, fcvt.s.w
  ILLEGAL(.insn r OP_FP, 5, 0x60, a1, fa1, f0)
  ILLEGAL(.insn r OP_FP, 6, 0x68, fa0, a1, f0)
  // fadd.d, and fcvt.d.w, which does not round
  ILLEGAL(.insn r OP_FP, 5, 0x01, fa0, fa1, fa2)
  ILLEGAL(.insn r OP_FP, 5, 0x69, fa0, a1, f0)
  CHECK(s1, 9, 2)
  CHECK(a1, 42, 3)
  fmv.x.w a2, fa0
  CHECK_REG(a2, a0, 4)
  csrr a2, fflags
  CHECK(a2, 0, 5)
  // The same bits (funct3) are not a rounding mode in fle.s
  fle.s a2, fa0, fa1
  CHECK(a2, 1, 6)
  CASE_END(1)

  PASS

  .balign 4
.Lhandler:
  csrr a4, mcause
  CHECK(a4, CAUSE_ILLEGAL, 50)
  csrr a4, mepc
  CHECK_REG(a4, s0, 51)
  // mtval is the instruction
  csrr a5, mtval
  lw s2, 0(s0)
#if __riscv_xlen == 64
  // zero-extended
  slli s2, s2, 32
  srli s2, s2, 32
#endif
  CHECK_REG(a5, s2, 52)
  addi s1, s1, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret
