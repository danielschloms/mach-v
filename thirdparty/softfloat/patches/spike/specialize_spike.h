/*
 * PATCH: 16-bit integer conversion results of the RISC-V specialization of
 * spike's softfloat, which Berkeley SoftFloat 3e's RISCV/specialize.h lacks.
 */
#pragma once

#define ui16_fromPosOverflow 0xFFFF
#define ui16_fromNegOverflow 0
#define ui16_fromNaN 0xFFFF
#define i16_fromPosOverflow 0x7FFF
#define i16_fromNegOverflow (-0x7FFF - 1)
#define i16_fromNaN 0x7FFF
