// Floating-point instructions with a reserved rounding mode are illegal
// instructions: rm = 5 or 6, or a dynamic one with frm = 5, 6 or 7, also in
// compiled code. Those of V always use frm. They were executed and rounded to
// nearest.

#include "test.h"

#define CAUSE_ILLEGAL 2

  .option norvc
  .option arch, +v

// Execute an instruction that traps and changes neither the registers nor
// fflags. s0: its address, s1: number of traps
#define ILLEGAL(...)                                                           \
  la s0, 1f;                                                                   \
  1 : __VA_ARGS__

// The instruction runs 3 times (s11 from 3 to 1), only the last time with a
// reserved frm. Not with a branch, as each iteration has to run the same
// blocks. frm is written in the block of the instruction, which leaves its
// compiled code there.
#define RESERVED_FRM(n, reserved, ...)                                         \
  la s0, 1f;                                                                   \
  la s6, modes;                                                                \
  li s5, reserved;                                                             \
  sw s5, 4(s6);                                                                \
  li s1, 0;                                                                    \
  CASE_BEGIN(n);                                                               \
  li a1, 42;                                                                   \
  fmv.w.x fa1, a1;                                                             \
  LOAD_MODE(a2);                                                               \
  li a3, 0x77;                                                                 \
  fsrm a4, a2;                                                                 \
  addi a3, a3, 1;                                                              \
  1 : __VA_ARGS__;                                                             \
  addi a3, a3, 1;                                                              \
  CHECK(a3, 0x79, n);                                                          \
  frrm a4;                                                                     \
  CHECK_REG(a4, a2, n);                                                        \
  CASE_END(n);                                                                 \
  CHECK(s1, 1, n);                                                             \
  fsrmi 0

// The frm of this iteration
#define LOAD_MODE(reg)                                                         \
  slli reg, s11, 2;                                                            \
  add reg, reg, s6;                                                            \
  lw reg, 0(reg)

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

  // Dynamic (the default of the assembler)
  RESERVED_FRM(7, 5, fadd.s fa0, fa1, fa1)
  RESERVED_FRM(8, 6, fdiv.s fa0, fa1, fa1)
  RESERVED_FRM(9, 7, fmadd.s fa0, fa1, fa1, fa1)
  RESERVED_FRM(10, 5, fcvt.w.s a1, fa1)
  RESERVED_FRM(11, 5, fcvt.s.w fa0, a1)
  RESERVED_FRM(12, 5, fmul.d fa0, fa1, fa1)

  // Those of V, also if they do not round
  vsetivli zero, 1, e32, m1, ta, ma
  RESERVED_FRM(13, 5, vfadd.vv v4, v5, v6)
  RESERVED_FRM(14, 6, vfmv.v.f v4, fa1)
  RESERVED_FRM(15, 7, vmfeq.vv v4, v5, v6)

  // The block of the instruction is compiled, and frm is reserved when it is
  // entered. A function, so that it is not the block that writes frm.
  la s0, .Ladd_instruction
  la s6, modes
  la s7, .Ladd
  li s1, 0
  CASE_BEGIN(16)
  LOAD_MODE(a2)
  slli a2, a2, 5
  csrw fcsr, a2
  jalr s7
  CHECK(a3, 0x79, 16)
  CASE_END(16)
  CHECK(s1, 1, 16)

  // Not affected by a reserved frm: a static rounding mode, instructions
  // without one, and vfirst.m, which is an integer instruction
  li s1, 0
  CASE_BEGIN(17)
  fsrmi a1, 7
  li a0, 0x3f800000
  fmv.w.x fa1, a0
  fadd.s fa0, fa1, fa1, rne
  fmin.s fa0, fa0, fa1
  fsgnj.s fa0, fa0, fa1
  feq.s a1, fa0, fa1
  CHECK(a1, 1, 17)
  vmv.v.i v4, 1
  vfirst.m a1, v4
  CHECK(a1, 0, 18)
  // fflags can be written, and frm keeps its value
  csrrwi a1, fflags, 1
  csrrsi a1, fcsr, 2
  CHECK(a1, 0xe1, 19)
  csrrci a1, frm, 7
  CHECK(a1, 7, 20)
  csrr a1, fcsr
  CHECK(a1, 3, 21)
  CASE_END(17)
  CHECK(s1, 0, 22)

  PASS

.Ladd:
  li a3, 0x77
  addi a3, a3, 1
.Ladd_instruction:
  fadd.s fa0, fa1, fa1
  addi a3, a3, 1
  ret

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

  .data
  .balign 4
// By s11: the last iteration has a reserved mode
modes:
  .word 0, 5, 1, 2
