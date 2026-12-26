// CSRs that have to exist, but have nothing behind them, read as 0: the
// performance counters 3 to 31, their event selectors, and mstatush. They kept
// every value that was written, so programs found counters that do not count,
// and could select big-endian accesses (MBE in mstatush).

#include "test.h"

// Writes have no effect, and rd gets 0
#define CHECK_ZERO(csr, n)                                                     \
  li a1, 1234;                                                                 \
  csrrw a1, csr, a2;                                                           \
  CHECK(a1, 0, n);                                                             \
  li a1, 1234;                                                                 \
  csrrs a1, csr, a2;                                                           \
  CHECK(a1, 0, n);                                                             \
  li a1, 1234;                                                                 \
  csrrwi a1, csr, 31;                                                          \
  CHECK(a1, 0, n);                                                             \
  li a1, 1234;                                                                 \
  csrr a1, csr;                                                                \
  CHECK(a1, 0, n)

START
  li a2, -1

  // The first and last of each group
  CASE_BEGIN(1)
  CHECK_ZERO(0xb03, 1) // mhpmcounter3
  CHECK_ZERO(0xb1f, 2) // mhpmcounter31
  CHECK_ZERO(0x323, 3) // mhpmevent3
  CHECK_ZERO(0x33f, 4) // mhpmevent31
  CASE_END(1)

#if __riscv_xlen == 32
  CASE_BEGIN(2)
  CHECK_ZERO(0x310, 5) // mstatush
  CHECK_ZERO(0xb83, 6) // mhpmcounter3h
  CHECK_ZERO(0xb9f, 7) // mhpmcounter31h
  CASE_END(2)
#endif

  // Their neighbor mscratch (0x340) is a normal CSR
  CASE_BEGIN(3)
  li a0, 1234
  csrw mscratch, a0
  csrr a1, mscratch
  CHECK_REG(a1, a0, 8)
  CASE_END(3)

  PASS
