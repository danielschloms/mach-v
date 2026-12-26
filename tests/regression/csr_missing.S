// Accesses to CSRs that do not exist are illegal instructions, also if they
// only read. Every CSR number was a CSR that kept what was written, so programs
// found features that are missing, e.g. debug triggers.

#include "test.h"

#define CAUSE_ILLEGAL 2

// Read, write and set trap (s2 counts the traps), and rd keeps its value
#define CHECK_MISSING(csr, n)                                                  \
  li a1, 1234;                                                                 \
  li s2, 0;                                                                    \
  csrr a1, csr;                                                                \
  CHECK(s2, 1, n);                                                             \
  csrrw a1, csr, a2;                                                           \
  CHECK(s2, 2, n);                                                             \
  csrrsi a1, csr, 1;                                                           \
  CHECK(s2, 3, n);                                                             \
  CHECK(a1, 1234, n)

// Reading does not trap
#define CHECK_EXISTS(csr, n)                                                   \
  li s2, 0;                                                                    \
  csrr a1, csr;                                                                \
  CHECK(s2, 0, n)

START
  la t0, .Lhandler
  csrw mtvec, t0
  li a2, -1

  // Triggers, physical memory protection
  CASE_BEGIN(1)
  CHECK_MISSING(0x7a0, 1) // tselect
  CHECK_MISSING(0x7a1, 2) // tdata1
  CHECK_MISSING(0x3a0, 3) // pmpcfg0
  CHECK_MISSING(0x3b0, 4) // pmpaddr0
  CASE_END(1)

  // Supervisor and user mode
  CASE_BEGIN(2)
  CHECK_MISSING(0x180, 5) // satp
  CHECK_MISSING(0x302, 6) // medeleg
  CHECK_MISSING(0x306, 7) // mcounteren
  CASE_END(2)

  // Numbers without a CSR, next to existing ones
  CASE_BEGIN(3)
  CHECK_MISSING(0x000, 8)
  CHECK_MISSING(0x004, 9)
  CHECK_MISSING(0xb01, 10)
  CHECK_MISSING(0x7c0, 11)
  CASE_END(3)

  // The first and last counters and event selectors
  CASE_BEGIN(4)
  CHECK_EXISTS(0xb00, 12) // mcycle
  CHECK_EXISTS(0xb03, 13) // mhpmcounter3
  CHECK_EXISTS(0xb1f, 14) // mhpmcounter31
  CHECK_EXISTS(0x323, 15) // mhpmevent3
  CHECK_EXISTS(0x33f, 16) // mhpmevent31
  CHECK_EXISTS(0xc00, 17) // cycle
  CASE_END(4)

  // The upper halves only exist on RV32
  CASE_BEGIN(5)
#if __riscv_xlen == 32
  CHECK_EXISTS(0x310, 18) // mstatush
  CHECK_EXISTS(0xb80, 19) // mcycleh
  CHECK_EXISTS(0xb9f, 20) // mhpmcounter31h
  CHECK_EXISTS(0xc80, 21) // cycleh
#else
  CHECK_MISSING(0x310, 18)
  CHECK_MISSING(0xb80, 19)
  CHECK_MISSING(0xb9f, 20)
  li s2, 0
  csrr a1, 0xc80
  CHECK(s2, 1, 21)
#endif
  CASE_END(5)

  PASS

  // Counts the trap and skips the instruction
  .balign 4
.Lhandler:
  csrr s3, mcause
  CHECK(s3, CAUSE_ILLEGAL, 30)
  csrr s3, mepc
  addi s3, s3, 4
  csrw mepc, s3
  addi s2, s2, 1
  mret
