/**
 * @file
 * @author Daniel Schloms
 * @brief RISC-V CSR constants.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <string>

// --- CSR numbers ---

/// @name CSRs: Unprivileged Floating-Point CSRs
///@{
inline constexpr unsigned fflags = 0x001; ///< Floating-Point Accrued Exceptions
inline constexpr unsigned frm = 0x002; ///< Floating-Point Dynamic Rounding Mode
/// Floating-Point Control and Status Register (frm + fflags)
inline constexpr unsigned fcsr = 0x003;
inline constexpr reg_t fcsr_mask = 0xFF;   ///< Implemented bits of fcsr
inline constexpr reg_t fflags_mask = 0x1F; ///< fflags, in bits 0-4 of fcsr
inline constexpr reg_t frm_mask = 0x7;     ///< Bits of frm
inline constexpr unsigned frm_shift = 5;   ///< Lowest bit of frm in fcsr
///@}

/// @name CSRs: Unprivileged Vector CSRs
///@{
inline constexpr unsigned vstart = 0x008; ///< Vector start position
/// Fixed-point accrued saturation flag
inline constexpr unsigned vxsat = 0x009;
inline constexpr unsigned vxrm = 0x00A;  ///< Fixed-point rounding mode
inline constexpr unsigned vcsr = 0x00F;  ///< Vector control and status register
inline constexpr reg_t vxsat_mask = 0x1; ///< vxsat, in bit 0 of vcsr
inline constexpr reg_t vxrm_mask = 0x3;  ///< Bits of vxrm
inline constexpr unsigned vcsr_vxrm_shift = 1; ///< Lowest bit of vxrm in vcsr
inline constexpr unsigned vl = 0xC20;          ///< Vector length
inline constexpr unsigned vtype = 0xC21;       ///< Vector data type register
inline constexpr unsigned vlenb = 0xC22; ///< Vector register length in bytes
///@}

/// @name CSRs: Unprivileged Counters/Timers
///@{
inline constexpr unsigned cycle = 0xC00; ///< Cycle counter
/// Timer (time, a name that the C library uses)
inline constexpr unsigned time_csr = 0xC01;
inline constexpr unsigned instret = 0xC02; ///< Instructions-retired counter
/// Upper 32 bits of cycle, RV32 only
inline constexpr unsigned cycleh = 0xC80;
/// Upper 32 bits of time, RV32 only
inline constexpr unsigned timeh = 0xC81;
/// Upper 32 bits of instret, RV32 only
inline constexpr unsigned instreth = 0xC82;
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
inline constexpr unsigned mstatus_mpp = 11; ///< Lowest bit of MPP of mstatus
/// MPP of mstatus: machine mode
inline constexpr reg_t mstatus_mpp_m = reg_t{3} << mstatus_mpp;
/// Bit MIE of mstatus as a mask
inline constexpr reg_t mstatus_mie_mask = reg_t{1} << mstatus_mie;
/// Bit MPIE of mstatus as a mask
inline constexpr reg_t mstatus_mpie_mask = reg_t{1} << mstatus_mpie;
/// Bits of mstatus that mret sets: MPIE, and MPP to machine mode
inline constexpr reg_t mstatus_mret_set = mstatus_mpie_mask | mstatus_mpp_m;
/// State of the F and D registers in mstatus (FS): off, initial, clean, dirty
inline constexpr reg_t mstatus_fs_mask = reg_t{3} << 13;
/// The same for the V registers (VS)
inline constexpr reg_t mstatus_vs_mask = reg_t{3} << 9;
/// Bit SD of mstatus, the highest one: FS or VS is dirty
inline constexpr reg_t mstatus_sd_mask = ~(~reg_t{0} >> 1);
/// Mode (direct, vectored) in the low bits of mtvec, not part of the address
inline constexpr reg_t mtvec_mode_mask = 3;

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

/// Physical memory protection address register, after the 16 pmpcfg.
template <unsigned index> consteval auto pmpaddr() -> unsigned {
  static_assert(index <= 63, "Index outside pmpaddr0 - pmpaddr63");
  return 0x3B0 + index;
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
                "Index outside mhpmcounter3 - mhpmcounter31");
  return 0xB03 + index - min_index;
}

/// Upper 32 bits of mcycle, RV32 only
inline constexpr unsigned mcycleh = 0xB80;
/// Upper 32 bits of minstret, RV32 only
inline constexpr unsigned minstreth = 0xB82;

/// Upper 32 bits of respective mhpmcounter, RV32 only.
template <unsigned index> consteval auto mhpmcounterh() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mhpmcounter3h - mhpmcounter31h");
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

/// Whether the number marks the CSR as read-only (bits 10 and 11 are set)
constexpr auto is_read_only_csr(reg_t const number) -> bool {
  constexpr reg_t read_only_bits = 0xC00;
  return (number & read_only_bits) == read_only_bits;
}

/// Whether the CSR is one of the counters mcycle and minstret, their upper
/// halves, or the unprivileged views of them
constexpr auto is_counter_csr(reg_t const number) -> bool {
  switch (number) {
  case cycle:
  case instret:
  case cycleh:
  case instreth:
  case mcycle:
  case minstret:
  case mcycleh:
  case minstreth:
    return true;
  default:
    return false;
  }
}

/// Whether the CSR exists only to read as 0, as nothing behind it is
/// implemented: the performance counters 3 to 31 with their event selectors,
/// which have to exist, and mstatush
constexpr auto is_zero_csr(reg_t const number) -> bool {
  constexpr auto is_rv32 = sizeof(reg_t) == sizeof(uint32_t);
  return (number >= mhpmevent<3>() && number <= mhpmevent<31>()) ||
         (number >= mhpmcounter<3>() && number <= mhpmcounter<31>()) ||
         (is_rv32 && (number == mstatush || (number >= mhpmcounterh<3>() &&
                                             number <= mhpmcounterh<31>())));
}

/// The state in mstatus a CSR belongs to: mstatus_fs_mask, mstatus_vs_mask or 0
/// (none). Accesses are illegal while it is off.
constexpr auto csr_state(reg_t const number) -> reg_t {
  switch (number) {
  case fflags:
  case frm:
  case fcsr:
    return mstatus_fs_mask;
  case vstart:
  case vxsat:
  case vxrm:
  case vcsr:
  case vl:
  case vtype:
  case vlenb:
    return mstatus_vs_mask;
  default:
    return 0;
  }
}

/// Whether the CSR exists. Not here, as the features are missing: the CSRs of S
/// and U mode, physical memory protection, triggers, mcountinhibit, and the
/// counters hpmcounter3 to hpmcounter31.
constexpr auto csr_exists(reg_t const number) -> bool {
  constexpr auto is_rv32 = sizeof(reg_t) == sizeof(uint32_t);
  if (is_zero_csr(number)) {
    return true;
  }
  switch (number) {
  case fflags:
  case frm:
  case fcsr:
  case vstart:
  case vxsat:
  case vxrm:
  case vcsr:
  case vl:
  case vtype:
  case vlenb:
  case cycle:
  case time_csr:
  case instret:
  case mvendorid:
  case marchid:
  case mimpid:
  case mhartid:
  case mconfigptr:
  case mstatus:
  case misa:
  case mie:
  case mtvec:
  case mscratch:
  case mepc:
  case mcause:
  case mtval:
  case mip:
  case mcycle:
  case minstret:
    return true;
  case cycleh:
  case timeh:
  case instreth:
  case mcycleh:
  case minstreth:
    return is_rv32;
  default:
    return false;
  }
}

/// Name of a CSR, for the disassembly
constexpr auto csr_name(reg_t const number) -> std::string {

  static constexpr auto pmpcfg_base = 0x3A0;
  static constexpr auto pmpcfg_csrs = 16;
  if (number >= pmpcfg_base && number < pmpcfg_base + pmpcfg_csrs) {
    return (std::string("pmpcfg") + std::to_string(number - pmpcfg_base));
  }

  static constexpr auto pmpaddr_base = pmpaddr<0>();
  static constexpr auto pmpaddr_csrs = 64;
  if (number >= pmpaddr_base && number < pmpaddr_base + pmpaddr_csrs) {
    return (std::string("pmpaddr") + std::to_string(number - pmpaddr_base));
  }

  // Numbered from 3, e.g. mhpmcounter3 and mhpmcounter3h
  static constexpr auto mhpm_first = 3;
  static constexpr auto mhpm_csrs = 32 - mhpm_first;
  auto const is_mhpm = [number](unsigned const base) -> bool {
    return number >= base && number < base + mhpm_csrs;
  };
  auto const mhpm_index = [number](unsigned const base) -> std::string {
    return std::to_string(number - base + mhpm_first);
  };
  if (constexpr auto base = mhpmcounter<mhpm_first>(); is_mhpm(base)) {
    return "mhpmcounter" + mhpm_index(base);
  }
  if (constexpr auto base = mhpmcounterh<mhpm_first>(); is_mhpm(base)) {
    return "mhpmcounter" + mhpm_index(base) + "h";
  }
  if (constexpr auto base = mhpmevent<mhpm_first>(); is_mhpm(base)) {
    return "mhpmevent" + mhpm_index(base);
  }
  if (constexpr auto base = mhpmeventh<mhpm_first>(); is_mhpm(base)) {
    return "mhpmevent" + mhpm_index(base) + "h";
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
    RET_STR(cycle)
  case time_csr:
    return "time";
    RET_STR(instret)
    RET_STR(cycleh)
    RET_STR(timeh)
    RET_STR(instreth)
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