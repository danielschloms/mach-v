/**
 * @file
 * @author Daniel Schloms
 * @brief RISC-V semihosting: host I/O and exit for guest programs.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>

/// @name Semihosting call sequence
/// An ebreak between these NOPs is a semihosting call:
/// `slli x0, x0, 0x1f; ebreak; srai x0, x0, 7`.
///@{
inline constexpr Instruction semihosting_entry_nop = 0x01f01013;
inline constexpr Instruction semihosting_exit_nop = 0x40705013;
///@}

/// Execute the semihosting call: operation in a0, argument block in a1, result
/// to a0
auto semihosting_call(CPU &cpu) -> void;