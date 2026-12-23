// Read-only CSRs (number bits [11:10] == 0b11) keep their value (later an
// illegal instruction trap, TASKS T5.2). Every CSR was writable, e.g. vlenb then
// read the written value while softvector kept the real VLEN. The writes are
// encoded with .insn, as the assembler refuses them.

#include "test.h"

// csrrw x0, csr, rs1
// (the immediate field is signed: CSR numbers from 0x800 on are negative)
#define CSRW_RAW(csr, rs1) .insn i SYSTEM, 1, x0, rs1, (csr) - 0x1000
// csrrw, csrrs, csrrc, csrrwi, csrrsi, csrrci (funct3 1, 2, 3, 5, 6, 7); src is
// a register, for the immediate forms the one with the number zimm
#define CSR_RAW(funct3, rd, csr, src)                                          \
  .insn i SYSTEM, funct3, rd, src, (csr) - 0x1000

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

  // The other operations: no write, and rd gets the value
  CASE_BEGIN(3)
  csrr a0, 0xc22
  li t0, -1
  CSR_RAW(2, a1, 0xc22, t0)
  CHECK_REG(a1, a0, 3)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 4)
  CSR_RAW(3, a1, 0xc22, t0)
  CHECK_REG(a1, a0, 5)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 6)
  CSR_RAW(5, a1, 0xc22, x31)
  CHECK_REG(a1, a0, 7)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 8)
  CSR_RAW(6, a1, 0xc22, x15)
  CHECK_REG(a1, a0, 9)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 10)
  CSR_RAW(7, a1, 0xc22, x31)
  CHECK_REG(a1, a0, 11)
  csrr a1, 0xc22
  CHECK_REG(a1, a0, 12)
  CASE_END(3)

  // mscratch (0x340) has neither of the 2 bits set, tselect (0x7a0) only bit
  // 10: both stay writable
  CASE_BEGIN(4)
  li t0, 1234
  csrw mscratch, t0
  csrr a1, mscratch
  CHECK_REG(a1, t0, 13)
  csrw 0x7a0, t0
  csrr a1, 0x7a0
  CHECK_REG(a1, t0, 14)
  CASE_END(4)

  PASS
