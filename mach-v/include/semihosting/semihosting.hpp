/**
 * @file
 * @author Daniel Schloms
 * @brief Semihosting: host I/O and exit for guest programs. The operations are
 * those of ARM, how a guest calls them is up to the ISA.
 */

#pragma once

#include <architecture/riscv.hpp>

namespace semihosting {

/// Execute the operation @a op_number with @a param, its argument or the
/// address of its parameter block. Returns the result for the guest.
auto call(reg_t op_number, reg_t param) -> reg_t;

} // namespace semihosting
