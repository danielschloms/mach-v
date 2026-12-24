/**
 * @file
 * @author Daniel Schloms
 * @brief Types for the numbers of guest registers.
 */

#pragma once

#include <architecture/riscv.hpp>

/// x register n
struct XReg {
  reg_t n;
};
/// f register n
struct FReg {
  reg_t n;
};
