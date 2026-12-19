/**
 * @file
 * @author Daniel Schloms
 * @brief Floating point rounding modes and the F register types.
 */

#pragma once

#include "softfloat_types.h"
#include <cstdint>
#include <machine/config.hpp>

inline constexpr auto rm_rne = 0;
inline constexpr auto rm_rtz = 1;
inline constexpr auto rm_rdn = 2;
inline constexpr auto rm_rup = 3;
inline constexpr auto rm_rmm = 4;
inline constexpr auto rm_dyn = 7;

#if MACHV_FLEN == 64
using freg_t = uint64_t;
using float_flen_t = float64_t;
#else
using freg_t = uint32_t;
using float_flen_t = float32_t;
#endif
