#pragma once

#include "softfloat_types.h"

inline constexpr auto rm_rne = 0;
inline constexpr auto rm_rtz = 1;
inline constexpr auto rm_rdn = 2;
inline constexpr auto rm_rup = 3;
inline constexpr auto rm_rmm = 4;
inline constexpr auto rm_dyn = 7;

#ifdef RV64
using freg_t = float64_t;
#else
using freg_t = float32_t;
#endif
