// misa describes XLEN and the extensions, and writes have no effect, as no
// extension can be turned off. It was 0 and kept every value that was written.

#include "test.h"

// Extension letters as bits: A, C, D, F, I, M
#define EXTENSIONS 0x112d
#define V_BIT 0x200000

START

  // MXL (upper 2 bits): 1 is RV32, 2 is RV64
  CASE_BEGIN(1)
  csrr a0, misa
  srli a1, a0, __riscv_xlen - 2
  CHECK(a1, __riscv_xlen / 32, 1)
  // The extensions. V depends on VLEN, which is not checked here.
  slli a1, a0, 2
  srli a1, a1, 2
  li t0, V_BIT
  or a1, a1, t0
  CHECK(a1, EXTENSIONS | V_BIT, 2)
  CASE_END(1)

  // Writes: no effect, and rd gets the value
  CASE_BEGIN(2)
  csrr a0, misa
  csrrw a1, misa, zero
  CHECK_REG(a1, a0, 3)
  li t0, -1
  csrrw a1, misa, t0
  CHECK_REG(a1, a0, 4)
  csrrc a1, misa, t0
  CHECK_REG(a1, a0, 5)
  csrrs a1, misa, t0
  CHECK_REG(a1, a0, 6)
  csrrci a1, misa, 4
  CHECK_REG(a1, a0, 7)
  csrrsi a1, misa, 2
  CHECK_REG(a1, a0, 8)
  csrrwi a1, misa, 31
  CHECK_REG(a1, a0, 9)
  csrr a1, misa
  CHECK_REG(a1, a0, 10)
  CASE_END(2)

  PASS
