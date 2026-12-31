/**
 * @file
 * @author Daniel Schloms
 * @brief Floating point rounding modes and the F register types.
 */

#pragma once

#include "softfloat_types.h"
#include <architecture/config.hpp>
#include <cstdint>

/// @name Rounding modes (rm field and frm)
///@{
inline constexpr auto rm_rne = 0;
inline constexpr auto rm_rtz = 1;
inline constexpr auto rm_rdn = 2;
inline constexpr auto rm_rup = 3;
inline constexpr auto rm_rmm = 4;
inline constexpr auto rm_dyn = 7; ///< Use frm
///@}

/// A floating-point register (FLEN bits)
#if MACHV_FLEN == 64
using freg_t = uint64_t;
/// Upper half of a NaN-boxed single-precision value in a 64-bit register
inline constexpr freg_t f32_box = 0xffffffff00000000U;
#else
using freg_t = uint32_t;
#endif

/// @name Canonical NaNs
///@{
inline constexpr uint32_t f32_canonical_nan = 0x7fc00000U;
inline constexpr uint64_t f64_canonical_nan = 0x7ff8000000000000U;
///@}
