// Vector instructions and accesses to their CSRs are illegal while mstatus.VS is
// off, the floating-point instructions also while FS is off. They were executed.

#include "test.h"

#define MSTATUS_VS 0x600
#define MSTATUS_FS 0x6000
#define CAUSE_ILLEGAL 2

  .option arch, +v
  .option norvc

START
  la t0, .Lhandler
  csrw mtvec, t0
  li s5, MSTATUS_VS
  li s7, MSTATUS_FS

  // VS off. s2 counts the traps.
  CASE_BEGIN(1)
  li s2, 0
  la a1, .Ldata
  vsetivli zero, 2, e32, m1, ta, ma
  vmv.v.i v1, 5
  csrc mstatus, s5
  vsetivli zero, 1, e32, m1, ta, ma
  vadd.vi v1, v1, 1
  vfadd.vv v1, v1, v1
  vle32.v v1, (a1)
  vse32.v v1, (a1)
  vmv.x.s a2, v1
  vmv1r.v v1, v2
  csrs mstatus, s5
  CHECK(s2, 7, 1)
  vmv.x.s a2, v1
  CHECK(a2, 5, 2)
  csrr a2, vl
  CHECK(a2, 2, 3)
  lw a2, 0(a1)
  CHECK(a2, 0, 4)
  CASE_END(1)

  // FS off: only the floating-point instructions trap
  CASE_BEGIN(5)
  li s2, 0
  vsetivli zero, 2, e32, m1, ta, ma
  vmv.v.i v1, 5
  csrc mstatus, s7
  vadd.vi v1, v1, 1
  vfadd.vv v1, v1, v1
  vfmv.f.s ft0, v1
  vfmv.v.f v1, ft0
  vmfeq.vv v2, v1, v1
  csrs mstatus, s7
  CHECK(s2, 4, 5)
  vmv.x.s a2, v1
  CHECK(a2, 6, 6)
  CASE_END(5)

  // The same code with VS on, off, on, ...: v1 counts up while it is on.
  // Repeated, so that the blocks run compiled from all PCs they are entered at.
  CASE_BEGIN(7)
  li s8, 20
4:
  li s2, 0
  li s3, 6
  vsetivli zero, 2, e32, m1, ta, ma
  vmv.v.i v1, 0
1:
  vadd.vi v1, v1, 1
  addi s3, s3, -1
  andi a1, s3, 1
  beqz a1, 2f
  csrc mstatus, s5
  j 3f
2:
  csrs mstatus, s5
3:
  bnez s3, 1b
  CHECK(s2, 3, 7)
  vmv.x.s a2, v1
  CHECK(a2, 3, 8)
  addi s8, s8, -1
  bnez s8, 4b
  CASE_END(7)

  // The CSRs
  CASE_BEGIN(10)
  li s2, 0
  csrwi vcsr, 0
  csrc mstatus, s5
  csrwi vstart, 1
  csrwi vxrm, 1
  csrwi vxsat, 1
  csrwi vcsr, 1
  csrr a1, vl
  csrr a1, vtype
  csrr a1, vlenb
  csrs mstatus, s5
  CHECK(s2, 7, 10)
  csrr a1, vcsr
  CHECK(a1, 0, 11)
  csrr a1, vstart
  CHECK(a1, 0, 12)
  CASE_END(10)

  // The same access with VS on, off, on, ... (vl is read inline)
  CASE_BEGIN(13)
  li s8, 20
4:
  li s2, 0
  li s3, 6
1:
  csrr a2, vl
  addi s3, s3, -1
  andi a1, s3, 1
  beqz a1, 2f
  csrc mstatus, s5
  j 3f
2:
  csrs mstatus, s5
3:
  bnez s3, 1b
  CHECK(s2, 3, 13)
  addi s8, s8, -1
  bnez s8, 4b
  CASE_END(13)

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
  .word 0
  .word 0
