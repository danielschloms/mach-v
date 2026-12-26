// Vector instructions with an illegal vtype (vill) or a reserved register group
// are illegal instructions, also in compiled code. They are not executed, so
// they do not count (INSTRUCTIONS). Before that, they were ignored.

#include "test.h"

#define CAUSE_ILLEGAL 2

// vtype
#define E8_M1 0x00
#define E8_M4 0x02
#define E8_M8 0x03
#define E32_M1 0x10
#define E32_M4 0x12
// SEW is reserved: vsetvl sets vill
#define ILL 0x38

  .option arch, +v

// The instruction runs 3 times (s11 from 3 to 1), only the last time with the
// vtype bad. Not with a branch, as each iteration has to run the same blocks.
#define ILLEGAL(n, good, bad, ...)                                             \
  la s0, 1f - 4;                                                               \
  la s6, vtypes;                                                               \
  li s5, bad;                                                                  \
  sw s5, 4(s6);                                                                \
  li s5, good;                                                                 \
  sw s5, 8(s6);                                                                \
  sw s5, 12(s6);                                                               \
  li s4, 0;                                                                    \
  CASE_BEGIN(n);                                                               \
  la a0, buffer;                                                               \
  slli a1, s11, 2;                                                             \
  add a1, a1, s6;                                                              \
  lw a1, 0(a1);                                                                \
  li a2, 1;                                                                    \
  vsetvl a4, a2, a1;                                                           \
  li a3, 0x77;                                                                 \
  addi a3, a3, 1;                                                              \
  __VA_ARGS__;                                                                 \
  1 : addi a3, a3, 1;                                                          \
  CHECK(a3, 0x79, n);                                                          \
  CASE_END(n);                                                                 \
  CHECK(s4, 1, n)

START
  la t0, .Lhandler
  csrw mtvec, t0

  // vtype is illegal
  ILLEGAL(1, E32_M1, ILL, vadd.vv v4, v2, v3)
  ILLEGAL(2, E32_M1, ILL, vadd.vx v4, v2, a2)
  ILLEGAL(3, E32_M1, ILL, vmv.v.i v4, 1)
  ILLEGAL(4, E32_M1, ILL, vmv.x.s a5, v4)
  ILLEGAL(5, E32_M1, ILL, vfadd.vv v4, v2, v3)
  ILLEGAL(6, E32_M1, ILL, vredsum.vs v4, v2, v3)
  ILLEGAL(7, E32_M1, ILL, vcpop.m a5, v4)
  ILLEGAL(8, E32_M1, ILL, vmv1r.v v4, v2)
  ILLEGAL(9, E32_M1, ILL, vle32.v v4, (a0))
  ILLEGAL(10, E32_M1, ILL, vse32.v v4, (a0))
  ILLEGAL(11, E32_M1, ILL, vle32ff.v v4, (a0))
  ILLEGAL(12, E32_M1, ILL, vluxei32.v v4, (a0), v2)
  ILLEGAL(13, E32_M1, ILL, vlm.v v4, (a0))

  // EMUL = 16, for the data and for the index
  ILLEGAL(14, E8_M1, E8_M8, vle16.v v8, (a0))
  ILLEGAL(15, E8_M1, E8_M8, vse16.v v8, (a0))
  ILLEGAL(16, E8_M1, E8_M4, vluxei32.v v8, (a0), v16)
  // A segment of 4 * 4 registers, and a group that exceeds v31
  ILLEGAL(17, E32_M1, E32_M4, vlseg4e32.v v8, (a0))
  ILLEGAL(18, E32_M1, E32_M4, vlseg2e32.v v28, (a0))

  // An illegal instruction has no effect. Whole register loads and stores do
  // not depend on vtype.
  vsetivli zero, 1, e32, m1, ta, ma
  la a0, buffer
  la s0, 1f
  li a1, 42
  sw a1, 0(a0)
  vmv.v.i v4, 5
  li s4, 0
  CASE_BEGIN(19)
  li a3, 0x78
  li a5, 7
  li a1, ILL
  vsetvl zero, a2, a1
  vl1re32.v v5, (a0)
  vs1r.v v5, (a0)
  1: vmv.v.i v4, 9
  CASE_END(19)
  CHECK(s4, 3, 19)
  vsetivli zero, 1, e32, m1, ta, ma
  vmv.x.s a1, v4
  CHECK(a1, 5, 20)
  vmv.x.s a1, v5
  CHECK(a1, 42, 21)

  // vl2re32.v v3, (a0): v3 is not a multiple of 2
  la s0, 1f
  li s4, 0
  CASE_BEGIN(22)
  li a3, 0x78
  1: .4byte 0x22856187
  CASE_END(22)
  CHECK(s4, 3, 22)

  PASS

  .balign 4
.Lhandler:
  csrr a4, mepc
  CHECK_REG(a4, s0, 50)
  csrr a5, mcause
  CHECK(a5, CAUSE_ILLEGAL, 51)
  // mtval is the instruction
  csrr a5, mtval
  lhu s1, 0(s0)
  lhu s2, 2(s0)
  slli s2, s2, 16
  or s1, s1, s2
#if __riscv_xlen == 64
  // zero-extended
  slli s1, s1, 32
  srli s1, s1, 32
#endif
  CHECK_REG(a5, s1, 52)
  // The registers from before the instruction
  CHECK(a3, 0x78, 53)
  addi s4, s4, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret

  .data
  .balign 16
buffer:
  .space 256
// By s11
vtypes:
  .word 0, 0, 0, 0
