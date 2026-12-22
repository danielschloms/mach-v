// CSR instructions with rd == rs1. The JIT assigned rd before the CSR write,
// whose value it computed from rs1 afterwards, so csrrs/csrrc wrote the old CSR
// value back in compiled code (_jit). Also the immediate forms, x0 and 0 as
// operands, and frm, which is translated differently.

#include "test.h"

START

  // csrrs: mscratch 2 | 5 = 7, t0 = old mscratch
  CASE_BEGIN(1)
  li t1, 2
  csrw mscratch, t1
  li t0, 5
  csrrs t0, mscratch, t0
  CHECK(t0, 2, 1)
  csrr a0, mscratch
  CHECK(a0, 7, 2)
  CASE_END(1)

  // csrrc: mscratch 7 & ~5 = 2
  CASE_BEGIN(3)
  li t1, 7
  csrw mscratch, t1
  li t0, 5
  csrrc t0, mscratch, t0
  CHECK(t0, 7, 3)
  csrr a0, mscratch
  CHECK(a0, 2, 4)
  CASE_END(3)

  // csrrw: swaps
  CASE_BEGIN(5)
  li t1, 2
  csrw mscratch, t1
  li t0, 5
  csrrw t0, mscratch, t0
  CHECK(t0, 2, 5)
  csrr a0, mscratch
  CHECK(a0, 5, 6)
  CASE_END(5)

  // csrrwi, csrrsi, csrrci: 5, 5 | 10 = 15, 15 & ~6 = 9
  CASE_BEGIN(7)
  li t1, 2
  csrw mscratch, t1
  csrrwi t0, mscratch, 5
  CHECK(t0, 2, 7)
  csrrsi t0, mscratch, 10
  CHECK(t0, 5, 8)
  csrrci t0, mscratch, 6
  CHECK(t0, 15, 9)
  csrr a0, mscratch
  CHECK(a0, 9, 10)
  CASE_END(7)

  // rd = x0: only the CSR changes
  CASE_BEGIN(11)
  li t1, 6
  csrrw x0, mscratch, t1
  li t0, 9
  csrrs x0, mscratch, t0
  csrr a0, mscratch
  CHECK(a0, 15, 11)
  li t0, 3
  csrrc x0, mscratch, t0
  csrr a0, mscratch
  CHECK(a0, 12, 12)
  CHECK(x0, 0, 13)
  CASE_END(11)

  // Source x0 or 0: only csrrw/csrrwi change the CSR
  CASE_BEGIN(14)
  li t1, 6
  csrw mscratch, t1
  csrrs t0, mscratch, x0
  CHECK(t0, 6, 14)
  csrrc t0, mscratch, x0
  CHECK(t0, 6, 15)
  csrrsi t0, mscratch, 0
  CHECK(t0, 6, 16)
  csrrci t0, mscratch, 0
  CHECK(t0, 6, 17)
  csrrw t0, mscratch, x0
  CHECK(t0, 6, 18)
  csrr a0, mscratch
  CHECK(a0, 0, 19)
  CASE_END(14)

  // frm, a view of fcsr: 2 | 1 = 3, 3 & ~2 = 1
  CASE_BEGIN(20)
  csrwi frm, 2
  li t0, 1
  csrrs t0, frm, t0
  CHECK(t0, 2, 20)
  li t0, 2
  csrrc t0, frm, t0
  CHECK(t0, 3, 21)
  csrrwi t0, frm, 0
  CHECK(t0, 1, 22)
  CASE_END(20)

  PASS
