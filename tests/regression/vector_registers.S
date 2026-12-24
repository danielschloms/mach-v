// Vector instructions in compiled code read and write the current values of
// the x and f registers: compiled code keeps these in locals, and only
// exchanges the ones an instruction uses with it.

#include "test.h"

  // The programs are compiled without V by default
  .option arch, +v

// The registers change right before the instruction reads them, and in every
// iteration (s11), so that an old value is not the right one by chance
START
  la s0, data
  la s1, buffer

  // rd and rs1 of vsetvli, vsetvl and vsetivli
  CASE_BEGIN(1)
  addi a1, s11, 0
  vsetvli a0, a1, e32, m1, ta, ma
  CHECK_REG(a0, s11, 1)
  li a2, 0xd0                   // e32, m1, ta, ma
  addi a1, a1, -1
  vsetvl a0, a1, a2
  addi a0, a0, 1
  CHECK_REG(a0, s11, 2)
  vsetivli a0, 4, e32, m1, ta, ma
  CHECK(a0, 4, 3)
  CASE_END(1)

  // Addresses and strides of loads and stores, a scalar operand, vmv.x.s
  CASE_BEGIN(2)
  vsetivli zero, 4, e32, m1, ta, ma
  slli a3, s11, 2
  add a1, s0, a3
  vle32.v v1, (a1)
  addi a4, a3, 5
  vadd.vx v2, v1, a4
  addi a2, s1, 16
  vse32.v v2, (a2)
  vmv.x.s a0, v2
  lw a5, 0(a1)
  add a5, a5, a4
  CHECK_REG(a0, a5, 4)
  lw a0, 16(s1)
  CHECK_REG(a0, a5, 5)
  addi a1, s0, 4
  addi a2, a3, 0
  vlse32.v v3, (a1), a2         // Element 1: the word at 4 + 4 * s11
  vslidedown.vi v3, v3, 1
  vmv.x.s a0, v3
  add a1, a1, a2
  lw a5, 0(a1)
  CHECK_REG(a0, a5, 6)
  CASE_END(2)

  // vcpop.m and vfirst.m: 4 - s11 elements are less than s11
  CASE_BEGIN(3)
  vsetivli zero, 4, e32, m1, ta, ma
  vid.v v1
  addi a1, s11, 0
  vmslt.vx v0, v1, a1
  vcpop.m a0, v0
  CHECK_REG(a0, a1, 7)
  vmseq.vx v0, v1, a1
  vfirst.m a0, v0
  CHECK_REG(a0, a1, 8)
  // x0 stays 0
  vcpop.m zero, v0
  vmv.x.s zero, v1
  CHECK(zero, 0, 9)
  CASE_END(3)

  // f registers as scalar operand and as destination
  CASE_BEGIN(4)
  vsetivli zero, 4, e32, m1, ta, ma
  vmv.v.i v1, 0
  fcvt.s.w fa0, s11
  vfadd.vf v2, v1, fa0
  vfmv.f.s fa1, v2
  fadd.s fa1, fa1, fa0
  fcvt.w.s a0, fa1
  add a5, s11, s11
  CHECK_REG(a0, a5, 10)
  fadd.s fa0, fa1, fa1
  vfmv.s.f v3, fa0
  vmv.x.s a0, v3
  fmv.x.w a5, fa0
  CHECK_REG(a0, a5, 11)
  vfmv.v.f v4, fa1
  vmv.x.s a0, v4
  fmv.x.w a5, fa1
  CHECK_REG(a0, a5, 12)
  CASE_END(4)

  // Vector CSRs: source and destination
  CASE_BEGIN(5)
  addi a1, s11, 0
  csrw vxrm, a1
  csrr a0, vxrm
  CHECK_REG(a0, a1, 13)
  csrrwi a0, vxrm, 0
  CHECK_REG(a0, a1, 14)
  csrr a0, vxrm
  CHECK(a0, 0, 15)
  CASE_END(5)

  // Registers that no instruction names keep their value around the calls
  CASE_BEGIN(6)
  addi a3, s11, 100
  fcvt.s.w fa2, a3
  vsetivli zero, 4, e32, m1, ta, ma
  vid.v v1
  vadd.vv v1, v1, v1
  addi a3, a3, 1
  vadd.vi v1, v1, 1
  fcvt.w.s a0, fa2
  addi a0, a0, 1
  CHECK_REG(a0, a3, 16)
  CASE_END(6)

  PASS

  .data
  .balign 8
data:
  .word 11, 22, 33, 44, 55, 66, 77, 88
buffer:
  .space 32
