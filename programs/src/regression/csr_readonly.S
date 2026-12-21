// Read-only CSRs (number bits [11:10] == 0b11) keep their value. Open bug
// (TASKS T2.5, later an illegal instruction trap with T5.2): every CSR is
// writable, e.g. vlenb then reads the written value while softvector keeps
// the real VLEN. The writes are encoded with .insn, as the assembler refuses
// them.

#include "test.h"

// csrrw x0, csr, rs1
// (the immediate field is signed: CSR numbers from 0x800 on are negative)
#define CSRW_RAW(csr, rs1) .insn i SYSTEM, 1, x0, rs1, (csr) - 0x1000

START

  // vlenb (0xc22)
  CASE_BEGIN(1)
  csrr a0, 0xc22
  li t0, 1234
  CSRW_RAW(0xc22, t0)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 1)
  CASE_END(1)

  // mhartid (0xf14)
  CASE_BEGIN(2)
  csrr a0, 0xf14
  li t0, 5
  CSRW_RAW(0xf14, t0)
  csrr a1, 0xf14
  CHECK_REG(a1, a0, 2)
  CASE_END(2)

  PASS
