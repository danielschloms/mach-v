// CSR instructions with rd == rs1. Open bug (TASKS T2.2): the JIT assigns rd
// before the CSR write, whose value it computes from rs1 afterwards, so
// csrrs/csrrc write the old CSR value back. Fails with -s -t 1 (_jit).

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

  PASS
