/**
 * @file
 * @brief RISC-V types and constants: registers, ABI names, trap causes and CSR
 * numbers.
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

// --- CSR numbers ---

/// @name CSRs: Unprivileged Floating-Point CSRs
///@{
inline constexpr unsigned fflags = 0x001; ///< Floating-Point Accrued Exceptions
inline constexpr unsigned frm = 0x002; ///< Floating-Point Dynamic Rounding Mode
/// Floating-Point Control and Status Register (frm + fflags)
inline constexpr unsigned fcsr = 0x003;
///@}

/// @name CSRs: Unprivileged Vector CSRs
///@{
inline constexpr unsigned vstart = 0x008; ///< Vector start position
/// Fixed-point accrued saturation flag
inline constexpr unsigned vxsat = 0x009;
inline constexpr unsigned vxrm = 0x00A;  ///< Fixed-point rounding mode
inline constexpr unsigned vcsr = 0x00F;  ///< Vector control and status register
inline constexpr unsigned vl = 0xC20;    ///< Vector length
inline constexpr unsigned vtype = 0xC21; ///< Vector data type register
inline constexpr unsigned vlenb = 0xC22; ///< Vector register length in bytes
///@}

/// @name CSRs: Machine Information Registers
///@{
inline constexpr unsigned mvendorid = 0xF11; ///< Vendor ID
inline constexpr unsigned marchid = 0xF12;   ///< Architecture ID
inline constexpr unsigned mimpid = 0xF13;    ///< Implementation ID
inline constexpr unsigned mhartid = 0xF14;   ///< Hardware thread ID
/// Pointer to configuration data structure
inline constexpr unsigned mconfigptr = 0xF15;
///@}

/// @name CSRs: Machine Trap Setup
///@{
inline constexpr unsigned mstatus = 0x300;  ///< Machine status register
inline constexpr unsigned mstatus_mie = 3;  ///< Bit MIE of mstatus
inline constexpr unsigned mstatus_mpie = 7; ///< Bit MPIE of mstatus

inline constexpr unsigned misa = 0x301; ///< ISA and extensions
/// Machine exception delegation register
inline constexpr unsigned medeleg = 0x302;
/// Machine interrupt delegation register
inline constexpr unsigned mideleg = 0x303;
inline constexpr unsigned mie = 0x304;   ///< Machine interrupt-enable register
inline constexpr unsigned mtvec = 0x305; ///< Machine trap-handler base address
inline constexpr unsigned mcounteren = 0x306; ///< Machine counter enable
/// Additional machine status register, RV32 only
inline constexpr unsigned mstatush = 0x310;
/// Upper 32 bits of medeleg, RV32 only
inline constexpr unsigned medelegh = 0x312;
///@}

/// @name CSRs: Machine Trap Handling
///@{
inline constexpr unsigned mscratch = 0x340; ///< Machine scratch register
inline constexpr unsigned mepc = 0x341;   ///< Machine exception program counter
inline constexpr unsigned mcause = 0x342; ///< Machine trap cause
inline constexpr unsigned mtval = 0x343;  ///< Machine trap value
inline constexpr unsigned mip = 0x344;    ///< Machine interrupt pending
/// Machine trap instruction (transformed)
inline constexpr unsigned mtinst = 0x34A;
inline constexpr unsigned mtval2 = 0x34B; ///< Machine second trap value
///@}

/// @name CSRs: Machine Indirect
///@{
/// Machine indirect register select
inline constexpr unsigned miselect = 0x350;
inline constexpr unsigned mireg = 0x351;  ///< Machine indirect register alias
inline constexpr unsigned mireg2 = 0x352; ///< Machine indirect register alias 2
inline constexpr unsigned mireg3 = 0x353; ///< Machine indirect register alias 3
inline constexpr unsigned mireg4 = 0x355; ///< Machine indirect register alias 4
inline constexpr unsigned mireg5 = 0x356; ///< Machine indirect register alias 5
inline constexpr unsigned mireg6 = 0x357; ///< Machine indirect register alias 6
///@}

/// @name CSRs: Machine Configuration
///@{
/// Machine environment configuration register
inline constexpr unsigned menvcfg = 0x30A;
/// Upper 32 bits of menvcfg, RV32 only
inline constexpr unsigned menvcfgh = 0x31A;
/// Machine security configuration register
inline constexpr unsigned mseccfg = 0x747;
/// Upper 32 bits of mseccfg, RV32 only
inline constexpr unsigned mseccfgh = 0x757;
///@}

/// @name CSRs: Machine Memory Protection
///@{
/// Physical memory protection configuration. Odd index is RV32 only.
template <unsigned index> consteval auto pmpcfg() -> unsigned {
  static_assert(index <= 15, "Index outside pmpcfg0 - pmpcfg15");
  return 0x3A0 + index;
}

/// Physical memory protection address register.
template <unsigned index> consteval auto pmpaddr() -> unsigned {
  static_assert(index <= 63, "Index outside pmpaddr0 - pmpaddr63");
  return 0x3AE + index;
}
///@}

/// @name CSRs: Machine State Enable Registers
///@{
/// Machine State Enable 0 Register
inline constexpr unsigned mstateen0 = 0x30C;
/// Machine State Enable 1 Register
inline constexpr unsigned mstateen1 = 0x30D;
/// Machine State Enable 2 Register
inline constexpr unsigned mstateen2 = 0x30E;
/// Machine State Enable 3 Register
inline constexpr unsigned mstateen3 = 0x30F;
/// Upper 32 bits of Machine State Enable 0 Register, RV32 only
inline constexpr unsigned mstateen0h = 0x31C;
/// Upper 32 bits of Machine State Enable 1 Register, RV32 only
inline constexpr unsigned mstateen1h = 0x31D;
/// Upper 32 bits of Machine State Enable 2 Register, RV32 only
inline constexpr unsigned mstateen2h = 0x31E;
/// Upper 32 bits of Machine State Enable 3 Register, RV32 only
inline constexpr unsigned mstateen3h = 0x31F;
///@}

/// @name CSRs: Machine Non-Maskable Interrupt Handling
///@{
inline constexpr unsigned mnscratch = 0x740; ///< Resumable NMI scratch register
inline constexpr unsigned mnepc = 0x741;     ///< Resumable NMI program counter
inline constexpr unsigned mncause = 0x742;   ///< Resumable NMI cause
inline constexpr unsigned mnstatus = 0x744;  ///< Resumable NMI status
///@}

/// @name CSRs: Machine Counter/Timers
///@{
inline constexpr unsigned mcycle = 0xB00; ///< Machine cycle counter
/// Machine instructions-retired counter
inline constexpr unsigned minstret = 0xB02;

/// Machine performance-monitoring counter.
template <unsigned index> consteval auto mhpmcounter() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mphcounter3 - mphcounter31");
  return 0xB03 + index - min_index;
}

/// Upper 32 bits of mcycle, RV32 only
inline constexpr unsigned mcycleh = 0xB80;
/// Upper 32 bits of minstret, RV32 only
inline constexpr unsigned minstreth = 0xB82;

/// Upper 32 bits of respective mhpmcounter, RV32 only.
template <unsigned index> consteval auto mphmcounterh() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mphcounter3h - mphcounter31h");
  return 0xB83 + index - min_index;
}
///@}

/// @name CSRs: Machine Counter Setup
///@{
/// Machine counter-inhibit register
inline constexpr unsigned mcountinhibit = 0x320;
/// Machine cycle counter configuration register
inline constexpr unsigned mcyclecfg = 0x321;
/// Machine instret counter configuration register
inline constexpr unsigned minstretcfg = 0x322;

/// Machine performance-monitoring event selector.
template <unsigned index> consteval auto mhpmevent() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mhpmevent3 - mhpmevent31");
  return 0x323 + index - min_index;
}

/// Upper 32 bits of mcyclecfg, RV32 only
inline constexpr unsigned mcyclecfgh = 0x721;
/// Upper 32 bits of minstretcfg, RV32 only
inline constexpr unsigned minstretcfgh = 0x722;

/// Upper 32 bits of respective mhpmevent, RV32 only.
template <unsigned index> consteval auto mhpmeventh() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mhpmevent3h - mhpmevent31h");
  return 0x723 + index - min_index;
}
///@}

/// @name CSRs: Machine Control Transfer Records Configuration
///@{
/// Machine Control Transfer Records Control Register
inline constexpr unsigned mctrctl = 0x34E;
///@}

/// @name CSRs: Debug/Trace Registers (shared with Debug Mode)
///@{
/// Debug/Trace trigger register select
inline constexpr unsigned tselect = 0x7A0;
/// First Debug/Trace trigger data register
inline constexpr unsigned tdata1 = 0x7A1;
/// Second Debug/Trace trigger data register
inline constexpr unsigned tdata2 = 0x7A2;
/// Third Debug/Trace trigger data register
inline constexpr unsigned tdata3 = 0x7A3;
inline constexpr unsigned mcontext = 0x7A8; ///< Machine-mode context register
///@}

/// @name CSRs: Debug Mode Registers
///@{
inline constexpr unsigned dcsr = 0x7B0; ///< Debug control and status register
inline constexpr unsigned dpc = 0x7B1;  ///< Debug program counter
inline constexpr unsigned dscratch0 = 0x7B2; ///< Debug scratch register 0
inline constexpr unsigned dscratch1 = 0x7B3; ///< Debug scratch register 1
///@}

/// Name of a CSR, for the disassembly
constexpr auto csr_name(reg_t const number) -> std::string {

  static constexpr auto pmpcfg_base = 0x3A0;
  static constexpr auto pmpcfg_csrs = 16;
  if (number >= pmpcfg_base && number < pmpcfg_base + pmpcfg_csrs) {
    return (std::string("pmpcfg") + std::to_string(number - pmpcfg_base));
  }

  static constexpr auto pmpaddr_base = 0x3AE;
  static constexpr auto pmpaddr_csrs = 64;
  if (number >= pmpaddr_base && number < pmpaddr_base + pmpaddr_csrs) {
    return (std::string("pmpaddr") + std::to_string(number - pmpaddr_base));
  }

  static constexpr auto mhpmcounter_base = 0xB03;
  static constexpr auto mhpmcounter_csrs = 32 - 3;
  if (number >= mhpmcounter_base &&
      number < mhpmcounter_base + mhpmcounter_csrs) {
    return (std::string("mhpmcounter") +
            std::to_string(number - mhpmcounter_base));
  }

  static constexpr auto mhpmcounterh_base = 0xB83;
  static constexpr auto mhpmcounterh_csrs = 32 - 3;
  if (number >= mhpmcounterh_base &&
      number < mhpmcounterh_base + mhpmcounterh_csrs) {
    return (std::string("mhpmcounterh") +
            std::to_string(number - mhpmcounterh_base));
  }

  static constexpr auto mhpmevent_base = 0x323;
  static constexpr auto mhpmevent_csrs = 32 - 3;
  if (number >= mhpmevent_base && number < mhpmevent_base + mhpmevent_csrs) {
    return (std::string("mhpmevent") + std::to_string(number - mhpmevent_base));
  }

  static constexpr auto mhpmeventh_base = 0x723;
  static constexpr auto mhpmeventh_csrs = 32 - 3;
  if (number >= mhpmeventh_base && number < mhpmeventh_base + mhpmeventh_csrs) {
    return (std::string("mhpmeventh") +
            std::to_string(number - mhpmeventh_base));
  }

#define RET_STR(name)                                                          \
  case name:                                                                   \
    return #name;

  switch (number) {
    RET_STR(fflags)
    RET_STR(frm)
    RET_STR(fcsr)
    RET_STR(vstart)
    RET_STR(vxsat)
    RET_STR(vxrm)
    RET_STR(vcsr)
    RET_STR(vl)
    RET_STR(vtype)
    RET_STR(vlenb)
    RET_STR(mvendorid)
    RET_STR(marchid)
    RET_STR(mimpid)
    RET_STR(mhartid)
    RET_STR(mconfigptr)
    RET_STR(mstatus)
    RET_STR(misa)
    RET_STR(medeleg)
    RET_STR(mideleg)
    RET_STR(mie)
    RET_STR(mtvec)
    RET_STR(mcounteren)
    RET_STR(mstatush)
    RET_STR(medelegh)
    RET_STR(mscratch)
    RET_STR(mepc)
    RET_STR(mcause)
    RET_STR(mtval)
    RET_STR(mip)
    RET_STR(mtinst)
    RET_STR(mtval2)
    RET_STR(miselect)
    RET_STR(mireg)
    RET_STR(mireg2)
    RET_STR(mireg3)
    RET_STR(mireg4)
    RET_STR(mireg5)
    RET_STR(mireg6)
    RET_STR(menvcfg)
    RET_STR(menvcfgh)
    RET_STR(mseccfg)
    RET_STR(mseccfgh)
    RET_STR(mstateen0)
    RET_STR(mstateen1)
    RET_STR(mstateen2)
    RET_STR(mstateen3)
    RET_STR(mstateen0h)
    RET_STR(mstateen1h)
    RET_STR(mstateen2h)
    RET_STR(mstateen3h)
    RET_STR(mnscratch)
    RET_STR(mnepc)
    RET_STR(mncause)
    RET_STR(mnstatus)
    RET_STR(mcycle)
    RET_STR(minstret)
    RET_STR(mcycleh)
    RET_STR(minstreth)
    RET_STR(mcountinhibit)
    RET_STR(mcyclecfg)
    RET_STR(minstretcfg)
    RET_STR(mcyclecfgh)
    RET_STR(minstretcfgh)
    RET_STR(mctrctl)
    RET_STR(tselect)
    RET_STR(tdata1)
    RET_STR(tdata2)
    RET_STR(tdata3)
    RET_STR(mcontext)
    RET_STR(dcsr)
    RET_STR(dpc)
    RET_STR(dscratch0)
    RET_STR(dscratch1)
  default:
    return "Invalid CSR number";
  }
#undef RET_STR
}
