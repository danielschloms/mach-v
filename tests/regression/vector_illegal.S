// Vector instructions with an illegal vtype (vill), reserved registers or a
// vstart that they do not support
// are illegal instructions, also in compiled code. They are not executed, so
// they do not count (INSTRUCTIONS). Before that, they were ignored.

#include "test.h"

#define CAUSE_ILLEGAL 2

// vtype
#define E8_M1 0x00
#define E8_M4 0x02
#define E8_M8 0x03
#define E32_M1 0x10
#define E32_M2 0x11
#define E32_M4 0x12
#define E64_M1 0x18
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

// The instruction is illegal with every vtype
#define ALWAYS_ILLEGAL(n, ...)                                                 \
  la s0, 1f;                                                                   \
  li s4, 0;                                                                    \
  vsetivli zero, 1, e32, m1, ta, ma;                                           \
  CASE_BEGIN(n);                                                               \
  li a3, 0x78;                                                                 \
  1 : __VA_ARGS__;                                                             \
  CASE_END(n);                                                                 \
  CHECK(s4, 3, n)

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

  // Registers that are not a multiple of EMUL: data, fields and index
  ILLEGAL(23, E32_M1, E32_M2, vle32.v v3, (a0))
  ILLEGAL(24, E32_M1, E32_M2, vse32.v v3, (a0))
  ILLEGAL(25, E32_M1, E32_M2, vlse32.v v3, (a0), zero)
  ILLEGAL(26, E32_M1, E32_M2, vle32ff.v v3, (a0))
  ILLEGAL(27, E32_M1, E32_M2, vlseg2e32.v v3, (a0))
  ILLEGAL(28, E32_M1, E32_M2, vluxei32.v v4, (a0), v3)

  // The data overlap the index (v6-v7, v9) in a reserved way
  ILLEGAL(29, E32_M1, E32_M2, vluxseg2ei32.v v4, (a0), v6)
  ILLEGAL(30, E32_M1, E32_M4, vluxei8.v v8, (a0), v9)

  // v0 is the destination and the mask: vle32.v v0, (a0), v0.t
  ALWAYS_ILLEGAL(31, .4byte 0x00056007)
#if __riscv_xlen == 32
  // An index with more bits than an address: vluxei64.v v4, (a0), v2
  ALWAYS_ILLEGAL(32, .4byte 0x06257207)
#endif

  // Legal: the index is the highest part of the data, the same registers for
  // data and index, and a masked store of v0. A trap fails with code 50.
  la s0, buffer
  CASE_BEGIN(33)
  vsetivli zero, 1, e32, m4, ta, ma
  vmv.v.i v8, 0
  vluxei8.v v8, (a0), v11
  vsetivli zero, 1, e32, m1, ta, ma
  vmv.v.i v4, 0
  vluxei32.v v4, (a0), v4
  vse32.v v0, (a0), v0.t
  CASE_END(33)

  // Arithmetic: registers that are not a multiple of EMUL
  ILLEGAL(34, E32_M1, E32_M2, vadd.vv v3, v4, v8)
  ILLEGAL(35, E32_M1, E32_M2, vadd.vv v4, v3, v8)
  ILLEGAL(36, E32_M1, E32_M2, vadd.vv v4, v8, v3)
  // vmv4r.v v31, v4: wrote after v31
  ALWAYS_ILLEGAL(37, .4byte 0x9e41bfd7)

  // vd overlaps a source in a reserved way: the lowest part of a wider vd, the
  // highest part of a wider source (the mask vd = v5 is in v4-v5), or at all
  ALWAYS_ILLEGAL(38, vwadd.vv v4, v8, v4)
  ALWAYS_ILLEGAL(39, vnsrl.wi v5, v4, 0)
  ILLEGAL(40, E32_M1, E32_M2, vmseq.vv v5, v4, v8)
  ALWAYS_ILLEGAL(41, vslideup.vi v4, v4, 1)
  ALWAYS_ILLEGAL(42, vrgatherei16.vv v4, v8, v4)
  ALWAYS_ILLEGAL(43, vcompress.vm v4, v8, v4)
  ALWAYS_ILLEGAL(44, viota.m v4, v4)

  // v0 is the destination and the mask: vadd.vi v0, v4, 1, v0.t
  ALWAYS_ILLEGAL(45, .4byte 0x0040b057)

  // SEW without a FP format, EEW = 128, EEW = 4
  ILLEGAL(46, E32_M1, E8_M1, vfadd.vv v4, v2, v3)
  ILLEGAL(47, E32_M1, E64_M1, vwadd.vv v4, v2, v3)
  ILLEGAL(48, E32_M1, E8_M1, vzext.vf2 v4, v2)

  // Legal: the other parts, and masks and elements in v0. A trap fails with
  // code 50.
  la s0, buffer
  CASE_BEGIN(49)
  vsetivli zero, 1, e32, m1, ta, ma
  vwadd.vv v4, v5, v8
  vnsrl.wi v4, v4, 0
  vmseq.vv v4, v4, v8
  vmseq.vi v0, v4, 0, v0.t
  vsetivli zero, 1, e32, m2, ta, ma
  vredsum.vs v0, v4, v7, v0.t
  CASE_END(49)

  // Instructions that can not be continued, with vstart = 1. They do not change
  // vstart.
#define VSTART(n, ...)                                                         \
  la s0, 1f;                                                                   \
  li s4, 0;                                                                    \
  vsetivli zero, 4, e32, m1, ta, ma;                                           \
  CASE_BEGIN(n);                                                               \
  li a3, 0x78;                                                                 \
  csrwi vstart, 1;                                                             \
  1 : __VA_ARGS__;                                                             \
  csrr a5, vstart;                                                             \
  csrwi vstart, 0;                                                             \
  CHECK(a5, 1, n);                                                             \
  CASE_END(n);                                                                 \
  CHECK(s4, 3, n)
  VSTART(54, vredsum.vs v4, v2, v3)
  VSTART(55, vwredsumu.vs v4, v2, v3)
  VSTART(56, vfredosum.vs v4, v2, v3)
  VSTART(57, vfwredusum.vs v4, v2, v3)
  VSTART(58, vcpop.m a5, v2)
  VSTART(59, vfirst.m a5, v2)
  VSTART(60, vmsbf.m v4, v2)
  VSTART(61, vmsif.m v4, v2)
  VSTART(62, vmsof.m v4, v2)
  VSTART(63, viota.m v4, v2)
  VSTART(64, vcompress.vm v4, v2, v3)

  // Others continue at element 1
  CASE_BEGIN(65)
  vsetivli zero, 4, e32, m1, ta, ma
  vmv.v.i v4, 5
  csrwi vstart, 1
  vmv.v.i v4, 9
  vmv.x.s a1, v4
  CHECK(a1, 5, 65)
  vslidedown.vi v5, v4, 1
  vmv.x.s a1, v5
  CHECK(a1, 9, 66)
  CASE_END(65)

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
