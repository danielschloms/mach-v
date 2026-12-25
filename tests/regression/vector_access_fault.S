// Vector loads and stores with an access fault: vstart and mtval belong to the
// element that failed, the elements before it are loaded or stored, and the
// instruction can be repeated from there. They were executed without a trap.

#include "test.h"

#define RAM_END 0x200000
#define LOAD_FAULT 5
#define STORE_FAULT 7
#define VALUE(n) (0x11111111 * (n))

  .option arch, +v

// The instruction runs 3 times (s11 from 3 to 1): with the address buffer (a0),
// and then with address, where the element vstart is the first one that fails.
// Not with a branch, as each iteration has to run the same blocks.
#define FAULT(n, cause, address, element, tval, ...)                           \
  la s0, 1f - 4;                                                               \
  li s1, cause;                                                                \
  li s2, tval;                                                                 \
  li s3, element;                                                              \
  li s5, address;                                                              \
  la s6, addresses;                                                            \
  SREG s5, 8(s6);                                                              \
  li s4, 0;                                                                    \
  CASE_BEGIN(n);                                                               \
  la a0, addresses;                                                            \
  slli a1, s11, 3;                                                             \
  add a0, a0, a1;                                                              \
  LREG a0, 0(a0);                                                              \
  li a2, 4;                                                                    \
  li a3, 0x77;                                                                 \
  vmv.v.i v4, 9;                                                               \
  vmv.v.i v5, 9;                                                               \
  addi a3, a3, 1;                                                              \
  __VA_ARGS__;                                                                 \
  1 : addi a3, a3, 1;                                                          \
  CHECK(a3, 0x79, n);                                                          \
  CASE_END(n);                                                                 \
  CHECK(s4, 1, n)

// Element i of a vector register
#define ELEMENT(n, reg, i, expected)                                           \
  vslidedown.vi v3, reg, i;                                                    \
  vmv.x.s a1, v3;                                                              \
  li a2, expected;                                                             \
  CHECK_REG(a1, a2, n)

// The last 16 bytes of the RAM
#define END (RAM_END - 16)

START
  la t0, .Lhandler
  csrw mtvec, t0
  vsetivli zero, 4, e32, m1, ta, ma
  // The end of the RAM contains 1, 2, 3, 4 (times 0x11111111)
  li a0, END
  la a1, numbers
  vle32.v v1, (a1)
  vse32.v v1, (a0)
  // Offsets 0, 4, 8, 12 for indexed accesses
  la a1, offsets
  vle32.v v2, (a1)

  // Unit-stride: elements 0 and 1 are loaded, the others are not
  FAULT(1, LOAD_FAULT, RAM_END - 8, 2, RAM_END, vle32.v v4, (a0))
  ELEMENT(2, v4, 0, VALUE(3))
  ELEMENT(2, v4, 1, VALUE(4))
  ELEMENT(2, v4, 2, 9)
  ELEMENT(2, v4, 3, 9)
  // The first element, and one that is only partly accessible
  FAULT(3, LOAD_FAULT, RAM_END, 0, RAM_END, vle32.v v4, (a0))
  FAULT(4, LOAD_FAULT, RAM_END - 6, 1, RAM_END, vle32.v v4, (a0))
  // Strided, indexed, a segment, a whole register, a mask
  FAULT(5, LOAD_FAULT, RAM_END - 4, 1, RAM_END, vlse32.v v4, (a0), a2)
  FAULT(6, LOAD_FAULT, RAM_END - 12, 3, RAM_END, vluxei32.v v4, (a0), v2)
  FAULT(7, LOAD_FAULT, RAM_END - 12, 1, RAM_END, vlseg2e32.v v4, (a0))
  FAULT(8, LOAD_FAULT, RAM_END - 8, 1, RAM_END, vl1re64.v v4, (a0))
  FAULT(9, LOAD_FAULT, RAM_END, 0, RAM_END, vlm.v v4, (a0))

  // Stores: the elements before the one that failed are written
  FAULT(10, STORE_FAULT, RAM_END - 8, 2, RAM_END, vse32.v v1, (a0))
  li a0, RAM_END
  lw a1, -8(a0)
  li a2, VALUE(1)
  CHECK_REG(a1, a2, 11)
  lw a1, -4(a0)
  li a2, VALUE(2)
  CHECK_REG(a1, a2, 11)
  FAULT(12, STORE_FAULT, RAM_END - 4, 1, RAM_END, vsse32.v v1, (a0), a2)
  FAULT(13, STORE_FAULT, RAM_END - 12, 3, RAM_END, vsoxei32.v v1, (a0), v2)
  FAULT(14, STORE_FAULT, RAM_END - 8, 1, RAM_END, vsseg2e32.v v4, (a0))
  FAULT(15, STORE_FAULT, RAM_END - 4, 4, RAM_END, vs1r.v v1, (a0))
  FAULT(16, STORE_FAULT, RAM_END, 0, RAM_END, vsm.v v1, (a0))
  // ROM can not be written
  FAULT(17, STORE_FAULT, 0x1000, 0, 0x1000, vse32.v v1, (a0))

  // Fault-only-first: a trap for element 0 only
  FAULT(18, LOAD_FAULT, RAM_END, 0, RAM_END, vle32ff.v v4, (a0))
  li s4, 0
  li a0, RAM_END - 8
  CASE_BEGIN(19)
  vsetivli zero, 4, e32, m1, ta, ma
  vle32ff.v v4, (a0)
  csrr a1, vl
  CHECK(a1, 2, 19)
  csrr a1, vstart
  CHECK(a1, 0, 19)
  CASE_END(19)
  vsetivli zero, 4, e32, m1, ta, ma

  // Masked elements do not fail
  vmv.v.i v0, 3
  li a0, RAM_END - 8
  CASE_BEGIN(20)
  vle32.v v4, (a0), v0.t
  vse32.v v4, (a0), v0.t
  CASE_END(20)
  CHECK(s4, 0, 20)

  // The handler corrects the address, and the instruction is repeated: elements
  // 0 and 1 are from the first address, 2 and 3 from the second one
  la t0, .Lhandler_repeat
  csrw mtvec, t0
  la s5, numbers
  CASE_BEGIN(21)
  li a0, RAM_END - 8
  sw zero, 0(a0)
  sw s11, 4(a0)
  vle32.v v4, (a0)
  csrr a1, vstart
  CHECK(a1, 0, 21)
  ELEMENT(22, v4, 0, 0)
  vslidedown.vi v3, v4, 1
  vmv.x.s a1, v3
  CHECK_REG(a1, s11, 22)
  ELEMENT(22, v4, 2, VALUE(3))
  ELEMENT(22, v4, 3, VALUE(4))
  CASE_END(21)
  CHECK(s4, 3, 23)

  PASS

  .balign 4
.Lhandler:
  csrr a4, mepc
  CHECK_REG(a4, s0, 50)
  csrr a5, mcause
  CHECK_REG(a5, s1, 51)
  csrr a5, mtval
  CHECK_REG(a5, s2, 52)
  csrr a5, vstart
  CHECK_REG(a5, s3, 53)
  // Only the last iteration, with the registers from before the instruction
  CHECK(s11, 1, 54)
  CHECK(a3, 0x78, 55)
  csrw vstart, zero
  addi s4, s4, 1
  addi a4, a4, 4
  csrw mepc, a4
  mret

  .balign 4
.Lhandler_repeat:
  csrr a5, vstart
  CHECK(a5, 2, 56)
  mv a0, s5
  addi s4, s4, 1
  mret

  .data
  .balign 16
numbers:
  .word VALUE(1), VALUE(2), VALUE(3), VALUE(4)
offsets:
  .word 0, 4, 8, 12
buffer:
  .space 64
// By s11
addresses:
  .dword 0, 0, buffer, buffer
