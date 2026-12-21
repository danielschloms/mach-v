/**
 * @file
 * @author Daniel Schloms
 * @brief RISC-V types and constants: registers, ABI names, and trap causes.
 */

#pragma once

#include <array>
#include <cstdint>
#include <libgccjit.h>
#include <machine/config.hpp>
#include <string>
#include <type_traits>

/// An encoded instruction (compressed ones in the low 16 bits)
using Instruction = uint32_t;

/// Integer register, XLEN bits (machine/config.hpp)
using reg_t = machine::xlen_uint;
/// Integer register, as signed value
using signed_reg_t = std::make_signed_t<reg_t>;

/// @name Twice as wide as a register, for the high half of products
///@{
#if MACHV_XLEN == 64
using wide_reg_t = __uint128_t;
#else
using wide_reg_t = uint64_t;
#endif
using wide_signed_reg_t = std::make_signed_t<wide_reg_t>;
///@}

/// @name libgccjit types of the register types
///@{
#if MACHV_XLEN == 64
inline constexpr auto jit_reg_type = GCC_JIT_TYPE_UINT64_T;
inline constexpr auto jit_signed_reg_type = GCC_JIT_TYPE_INT64_T;
inline constexpr auto jit_wide_reg_type = GCC_JIT_TYPE_UINT128_T;
inline constexpr auto jit_wide_signed_reg_type = GCC_JIT_TYPE_INT128_T;
#else
inline constexpr auto jit_reg_type = GCC_JIT_TYPE_UINT32_T;
inline constexpr auto jit_signed_reg_type = GCC_JIT_TYPE_INT32_T;
inline constexpr auto jit_wide_reg_type = GCC_JIT_TYPE_UINT64_T;
inline constexpr auto jit_wide_signed_reg_type = GCC_JIT_TYPE_INT64_T;
#endif
///@}

/// Privilege levels: user, supervisor, hypervisor, machine
enum class PrivLevel : uint8_t { u = 0, s = 1, h = 2, m = 3 };

/// A reg_t literal, e.g. 1_reg
constexpr auto operator""_reg(unsigned long long val) -> reg_t {
  return static_cast<reg_t>(val);
}

/// @name Integer register numbers by ABI name
///@{
inline constexpr auto zero = 0;
inline constexpr auto ra = 1;
inline constexpr auto sp = 2;
inline constexpr auto gp = 3;
inline constexpr auto tp = 4;
inline constexpr auto t0 = 5;
inline constexpr auto t1 = 6;
inline constexpr auto t2 = 7;
inline constexpr auto s0 = 8;
inline constexpr auto fp = 8;
inline constexpr auto s1 = 9;
inline constexpr auto a0 = 10;
inline constexpr auto a1 = 11;
inline constexpr auto a2 = 12;
inline constexpr auto a3 = 13;
inline constexpr auto a4 = 14;
inline constexpr auto a5 = 15;
inline constexpr auto a6 = 16;
inline constexpr auto a7 = 17;
inline constexpr auto s2 = 18;
inline constexpr auto s3 = 19;
inline constexpr auto s4 = 20;
inline constexpr auto s5 = 21;
inline constexpr auto s6 = 22;
inline constexpr auto s7 = 23;
inline constexpr auto s8 = 24;
inline constexpr auto s9 = 25;
inline constexpr auto s10 = 26;
inline constexpr auto s11 = 27;
inline constexpr auto t3 = 28;
inline constexpr auto t4 = 29;
inline constexpr auto t5 = 30;
inline constexpr auto t6 = 31;
///@}

/// ABI names of the integer registers, by number
inline constexpr auto abi_name_table = std::to_array({
    "zero", "ra", "sp", "gp", "tp",  "t0",  "t1", "t2", "s0/fp", "s1", "a0",
    "a1",   "a2", "a3", "a4", "a5",  "a6",  "a7", "s2", "s3",    "s4", "s5",
    "s6",   "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5",    "t6",
});

// --- Traps ---
// https://docs.riscv.org/reference/isa/v20260120/priv/machine.html#norm:mcause_exccode_enc_img

/// @name Interrupt bit positions in mie and mip
///@{
inline constexpr reg_t lcofi = 13; ///< Local counter overflow
inline constexpr reg_t mei = 11;   ///< Machine external
inline constexpr reg_t sei = 9;    ///< Supervisor external
inline constexpr reg_t mti = 7;    ///< Machine timer
inline constexpr reg_t sti = 5;    ///< Supervisor timer
inline constexpr reg_t msi = 3;    ///< Machine software
inline constexpr reg_t ssi = 1;    ///< Supervisor software
///@}

/// mcause of an interrupt: the interrupt bit (MSB) and the code
consteval auto interrupt_exception(reg_t const code) -> reg_t {
  return static_cast<reg_t>(1) << ((sizeof(reg_t) << 3) - 1) | code;
}

/// @name mcause of interrupts
/// Codes 0, 2, 4, 6, 8, 10, 12, 14 and 15 are reserved, 16 and above are for
/// platform use.
///@{
inline constexpr reg_t m_supervisor_software_interrupt = interrupt_exception(1);
inline constexpr reg_t m_machine_software_interrupt = interrupt_exception(3);
inline constexpr reg_t m_supervisor_timer_interrupt = interrupt_exception(5);
inline constexpr reg_t m_machine_timer_interrupt = interrupt_exception(7);
inline constexpr reg_t m_supervisor_external_interrupt = interrupt_exception(9);
inline constexpr reg_t m_machine_external_interrupt = interrupt_exception(11);
inline constexpr reg_t m_counter_overflow_interrupt = interrupt_exception(13);
///@}

/// @name mcause of exceptions
/// Codes 24-31 and 48-63 are for custom use; 10, 14, 17, 20-23, 32-47 and 64
/// and above are reserved.
///@{
inline constexpr reg_t m_instruction_address_misaligned = 0;
inline constexpr reg_t m_instruction_access_fault = 1;
inline constexpr reg_t m_illegal_instruction = 2;
inline constexpr reg_t m_breakpoint = 3;
inline constexpr reg_t m_load_address_misaligned = 4;
inline constexpr reg_t m_load_access_fault = 5;
inline constexpr reg_t m_store_amo_address_misaligned = 6;
inline constexpr reg_t m_store_amo_access_fault = 7;
inline constexpr reg_t m_environment_call_u = 8;
inline constexpr reg_t m_environment_call_s = 9;
inline constexpr reg_t m_environment_call_m = 11;
inline constexpr reg_t m_instruction_page_fault = 12;
inline constexpr reg_t m_load_page_fault = 13;
inline constexpr reg_t m_store_amo_page_fault = 15;
inline constexpr reg_t m_double_trap = 16;
inline constexpr reg_t m_software_check = 18;
inline constexpr reg_t m_hardware_error = 19;
///@}
