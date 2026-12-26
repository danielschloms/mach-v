// Writes to read-only CSRs (number bits [11:10] == 0b11) are illegal
// instructions, without an effect on the CSR or rd. Every CSR was writable,
// e.g. vlenb then read the written value while softvector kept the real VLEN;
// later the writes were ignored. The writes are encoded with .insn, as the
// assembler refuses them.

#include "test.h"

#define CAUSE_ILLEGAL 2

// csrrw, csrrs, csrrc, csrrwi, csrrsi, csrrci (funct3 1, 2, 3, 5, 6, 7); src is
// a register, for the immediate forms the one with the number zimm
// (the immediate field is signed: CSR numbers from 0x800 on are negative)
#define CSR_RAW(funct3, rd, csr, src)                                          \
  .insn i SYSTEM, funct3, rd, src, (csr) - 0x1000

// The write traps (s2 counts the traps), and rd and the CSR keep their values
#define CHECK_ILLEGAL_WRITE(funct3, csr, src, n)                               \
  csrr a0, csr;                                                                \
  li a1, 1234;                                                                 \
  li s2, 0;                                                                    \
  CSR_RAW(funct3, a1, csr, src);                                               \
  CHECK(s2, 1, n);                                                             \
  CHECK(a1, 1234, n);                                                          \
  csrr a1, csr;                                                                \
  CHECK_REG(a1, a0, n)

START
  la t0, .Lhandler
  csrw mtvec, t0
  li a2, -1

  // vlenb (0xc22), all operations
  CASE_BEGIN(1)
  CHECK_ILLEGAL_WRITE(1, 0xc22, a2, 1)
  CHECK_ILLEGAL_WRITE(2, 0xc22, a2, 2)
  CHECK_ILLEGAL_WRITE(3, 0xc22, a2, 3)
  CHECK_ILLEGAL_WRITE(5, 0xc22, x31, 4)
  CHECK_ILLEGAL_WRITE(6, 0xc22, x15, 5)
  CHECK_ILLEGAL_WRITE(7, 0xc22, x31, 6)
  CASE_END(1)

  // mhartid (0xf14). csrrw and csrrwi also write with x0 and 0, and set and
  // clear with a register that contains 0.
  CASE_BEGIN(2)
  li a3, 0
  CHECK_ILLEGAL_WRITE(1, 0xf14, x0, 7)
  CHECK_ILLEGAL_WRITE(5, 0xf14, x0, 8)
  CHECK_ILLEGAL_WRITE(2, 0xf14, a3, 9)
  CHECK_ILLEGAL_WRITE(3, 0xf14, a3, 10)
  CASE_END(2)

  // Set and clear with x0 and 0 only read
  CASE_BEGIN(3)
  csrr a0, 0xc22
  li s2, 0
  CSR_RAW(2, a1, 0xc22, x0)
  CHECK_REG(a1, a0, 11)
  li a1, 0
  CSR_RAW(3, a1, 0xc22, x0)
  CHECK_REG(a1, a0, 12)
  li a1, 0
  CSR_RAW(6, a1, 0xc22, x0)
  CHECK_REG(a1, a0, 13)
  li a1, 0
  CSR_RAW(7, a1, 0xc22, x0)
  CHECK_REG(a1, a0, 14)
  CHECK(s2, 0, 15)
  CASE_END(3)

  PASS

  // Counts the trap, checks mtval and skips the instruction
  .balign 4
.Lhandler:
  csrr s3, mcause
  CHECK(s3, CAUSE_ILLEGAL, 20)
  csrr s3, mepc
  // In halves, as the instruction may be aligned to 2 bytes only
  lhu s4, 2(s3)
  slli s4, s4, 16
  lhu s5, 0(s3)
  or s4, s4, s5
  csrr s5, mtval
  CHECK_REG(s4, s5, 21)
  addi s3, s3, 4
  csrw mepc, s3
  addi s2, s2, 1
  mret
