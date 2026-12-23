// fmsub.s returned c instead of -c if the product was zero or c infinite: both
// simulators used an operation of softfloat that does not negate c there. Also
// the other fused operations with the same operands.

#include "test.h"

#define ZERO 0x00000000
#define NEG_ZERO 0x80000000
#define ONE 0x3f800000
#define TWO 0x40000000
#define THREE 0x40400000
#define NEG_ONE 0xbf800000
#define NEG_THREE 0xc0400000
#define INF 0x7f800000
#define NEG_INF 0xff800000

// Case n: op(a, b, c) == expected (bit patterns)
#define FUSED(n, op, a, b, c, expected)                                        \
  CASE_BEGIN(n);                                                               \
  li t0, a;                                                                    \
  fmv.w.x ft0, t0;                                                             \
  li t0, b;                                                                    \
  fmv.w.x ft1, t0;                                                             \
  li t0, c;                                                                    \
  fmv.w.x ft2, t0;                                                             \
  op ft3, ft0, ft1, ft2;                                                       \
  fmv.x.w a0, ft3;                                                             \
  li a1, expected;                                                             \
  /* fmv.x.w sign extends on RV64 */                                           \
  slli a1, a1, XLEN - 32;                                                      \
  srai a1, a1, XLEN - 32;                                                      \
  CHECK_REG(a0, a1, n);                                                        \
  CASE_END(n)

START

  // a * b - c: c infinite
  FUSED(1, fmsub.s, ONE, TWO, INF, NEG_INF)
  FUSED(2, fmsub.s, ONE, TWO, NEG_INF, INF)
  // Product zero, c not
  FUSED(3, fmsub.s, ZERO, TWO, THREE, NEG_THREE)
  FUSED(4, fmsub.s, ONE, NEG_ZERO, NEG_THREE, THREE)
  // Both zero: -0 only if both terms are -0
  FUSED(5, fmsub.s, ZERO, ONE, ZERO, ZERO)
  FUSED(6, fmsub.s, ZERO, ONE, NEG_ZERO, ZERO)
  FUSED(7, fmsub.s, NEG_ZERO, ONE, ZERO, NEG_ZERO)
  FUSED(8, fmsub.s, NEG_ZERO, ONE, NEG_ZERO, ZERO)
  // The ordinary path
  FUSED(9, fmsub.s, ONE, TWO, THREE, NEG_ONE)

  // a * b + c
  FUSED(10, fmadd.s, ONE, TWO, INF, INF)
  FUSED(11, fmadd.s, ZERO, TWO, THREE, THREE)
  // -(a * b) - c
  FUSED(12, fnmadd.s, ONE, TWO, INF, NEG_INF)
  FUSED(13, fnmadd.s, ZERO, TWO, THREE, NEG_THREE)
  // -(a * b) + c
  FUSED(14, fnmsub.s, ONE, TWO, INF, INF)
  FUSED(15, fnmsub.s, ZERO, TWO, THREE, THREE)

  PASS
