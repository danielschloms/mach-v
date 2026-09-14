/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for RISC-V semihosting functionality.
 */

#pragma once

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>

// Semihosting call instruction sequence
// slli x0, x0, 0x1f - 0x01f01013 - Entry NOP
// ebreak            - 0x00100073 - Break to debugger
// srai x0, x0, 7    - 0x40705013 - Exit NOP
inline constexpr Instruction semihosting_entry_nop = 0x01f01013;
inline constexpr Instruction semihosting_exit_nop = 0x40705013;

auto semihosting_call(CPU &cpu) -> void;