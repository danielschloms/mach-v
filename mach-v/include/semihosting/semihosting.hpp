/**
 * @file
 * @author Daniel Schloms
 * @brief Semihosting: host I/O and exit for guest programs. The operations are
 * those of ARM, how a guest calls them is up to the ISA.
 */

#pragma once

#include <isa/traits.hpp>

namespace semihosting {

/// Execute the operation @a op_number with @a param, its argument or the
/// address of its parameter block. Returns the result for the guest.
auto call(isa::reg_t op_number, isa::reg_t param) -> isa::reg_t;

} // namespace semihosting
