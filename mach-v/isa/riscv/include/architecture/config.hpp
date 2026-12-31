/**
 * @file
 * @author Daniel Schloms
 * @brief The register widths of the simulated hart, fixed at build time.
 */

#pragma once

#include <bit>

// In bits, as macros for #if; elsewhere use isa::xlen etc.
// Guest programs must be built for the same XLEN and VLEN.
#ifndef MACHV_XLEN
/// XLEN: 32 or 64 (CMake option XLEN)
#define MACHV_XLEN 32
#endif
/// FLEN: 64, as the decoder has D. Single-precision values are NaN-boxed.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): used in #if
#define MACHV_FLEN 64
#ifndef MACHV_VLEN
/// VLEN (CMake option VLEN)
#define MACHV_VLEN 128
#endif

namespace isa {

inline constexpr unsigned xlen = MACHV_XLEN; ///< Integer register width
inline constexpr unsigned flen = MACHV_FLEN; ///< FP register width
inline constexpr unsigned vlen = MACHV_VLEN; ///< Vector register width

static_assert(xlen == 32 || xlen == 64, "XLEN must be 32 or 64");
static_assert(flen == 64, "The decoder has D, which needs FLEN 64");
static_assert(vlen >= 64 && vlen <= (1U << 16) && std::has_single_bit(vlen),
              "VLEN must be a power of 2 from 64 to 65536");

} // namespace isa
