/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides RISC-V relevant types and constants.
 */

#pragma once

#include <array>
#include <cstdint>
#include <libgccjit.h>
#include <machine/config.hpp>
#include <string>
#include <type_traits>

using Instruction = uint32_t;

// Register types follow XLEN (machine/config.hpp)
using reg_t = machine::xlen_uint;

#if MACHV_XLEN == 64
inline constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UINT64_T;
inline constexpr auto JIT_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT64_T;
inline constexpr auto JIT_WIDE_REG_TYPE = GCC_JIT_TYPE_UINT128_T;
inline constexpr auto JIT_WIDE_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT128_T;
inline constexpr uint64_t u64_lower_mask = 0x0;
using signed_reg_t = std::make_signed_t<reg_t>;
using wide_reg_t = __uint128_t;
using wide_signed_reg_t = std::make_signed_t<wide_reg_t>;
#else // RV32
inline constexpr auto JIT_REG_TYPE = GCC_JIT_TYPE_UINT32_T;
inline constexpr auto JIT_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT32_T;
inline constexpr auto JIT_WIDE_REG_TYPE = GCC_JIT_TYPE_UINT64_T;
inline constexpr auto JIT_WIDE_SIGNED_REG_TYPE = GCC_JIT_TYPE_INT64_T;
inline constexpr uint64_t u64_lower_mask = 0xFFFFFFFF00000000;
using signed_reg_t = std::make_signed_t<reg_t>;
using wide_reg_t = uint64_t;
using wide_signed_reg_t = std::make_signed_t<wide_reg_t>;
#endif

enum class PrivLevel : uint8_t { u = 0, s = 1, h = 2, m = 3 };

inline constexpr auto XLEN = machine::xlen;

inline constexpr reg_t operator""_reg(unsigned long long val) {
  return static_cast<reg_t>(val);
}

inline constexpr reg_t operator""_sreg(unsigned long long val) {
  return static_cast<signed_reg_t>(val);
}

// Immediate widths
inline constexpr auto imm_width_I = 12;
inline constexpr auto imm_width_S = 12;
inline constexpr auto imm_width_B = 13;
inline constexpr auto imm_width_U = 32;
inline constexpr auto imm_width_J = 21;
inline constexpr auto imm_width_CIW = 10;

// Load/Store
inline constexpr auto imm_width_CL = 7;
inline constexpr auto imm_width_CI_LWSP = 8;
inline constexpr auto imm_width_CS = 7;
inline constexpr auto imm_width_CSS_SWSP = 8;

inline constexpr auto imm_width_CJ = 12;
inline constexpr auto imm_width_CI_CB_arith = 6;
inline constexpr auto imm_width_CI_ADDI16SP = 10;
inline constexpr auto imm_width_CI_LUI = 18;
inline constexpr auto imm_width_CB_branch = 9;

// Data width
inline constexpr auto width_byte = 8;
inline constexpr auto width_hword = 16;
inline constexpr auto width_word = 32;
inline constexpr auto width_dword = 64;
inline constexpr auto width_qword = 128;

inline constexpr auto bytes_hword = 2;
inline constexpr auto bytes_word = 4;
inline constexpr auto bytes_dword = 8;
inline constexpr auto bytes_qword = 16;

// Opcodes
inline constexpr auto LOAD = 0b0000011;
inline constexpr auto STORE = 0b0100011;
inline constexpr auto MADD = 0b1000011;
inline constexpr auto BRANCH = 0b1100011;

inline constexpr auto LOAD_FP = 0b0000111;
inline constexpr auto STORE_FP = 0b0100111;
inline constexpr auto MSUB = 0b1000111;
inline constexpr auto JALR = 0b1100111;

inline constexpr auto CUSTOM_0 = 0b0001011;
inline constexpr auto CUSTOM_1 = 0b0101011;
inline constexpr auto NMSUB = 0b1001011;

inline constexpr auto MISC_MEM = 0b0001111;
inline constexpr auto AMO = 0b0101111;
inline constexpr auto NMADD = 0b1001111;
inline constexpr auto JAL = 0b1101111;

inline constexpr auto OP_IMM = 0b0010011;
inline constexpr auto OP = 0b0110011;
inline constexpr auto OP_FP = 0b1010011;
inline constexpr auto SYSTEM = 0b1110011;

inline constexpr auto AUIPC = 0b0010111;
inline constexpr auto LUI = 0b0110111;

inline constexpr auto OP_IMM_32 = 0b0011011;
inline constexpr auto OP_32 = 0b0111011;
inline constexpr auto CUSTOM_2_OR_RV128 = 0b1011011;
inline constexpr auto CUSTOM_3_OR_RV128 = 0b1111011;

// ABI names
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

// ABI names table
inline constexpr auto abi_name_table = std::to_array(
    {"zero", "ra", "sp", "gp", "tp",  "t0",  "t1", "t2", "s0/fp", "s1", "a0",
     "a1",   "a2", "a3", "a4", "a5",  "a6",  "a7", "s2", "s3",    "s4", "s5",
     "s6",   "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5",    "t6"});

// --- Exceptions ---

// Machine
// https://docs.riscv.org/reference/isa/v20260120/priv/machine.html#norm:mcause_exccode_enc_img

// Interrupts

// Interrupt enable and pending bit positions
inline constexpr reg_t lcofi = 13;
inline constexpr reg_t mei = 11;
inline constexpr reg_t sei = 9;
inline constexpr reg_t mti = 7; // Machine timer interrupt
inline constexpr reg_t sti = 5;
inline constexpr reg_t msi = 3; // Machine software interrupt
inline constexpr reg_t ssi = 1;

inline consteval auto interrupt_exception(reg_t const code) -> reg_t {
  return static_cast<reg_t>(1) << ((sizeof(reg_t) << 3) - 1) | code;
}
inline constexpr reg_t m_supervisor_software_interrupt = interrupt_exception(1);
inline constexpr reg_t m_machine_software_interrupt = interrupt_exception(3);
inline constexpr reg_t m_supervisor_timer_interrupt = interrupt_exception(5);
inline constexpr reg_t m_machine_timer_interrupt = interrupt_exception(7);
inline constexpr reg_t m_supervisor_external_interrupt = interrupt_exception(9);
inline constexpr reg_t m_machine_external_interrupt = interrupt_exception(11);
inline constexpr reg_t m_counter_overflow_interrupt = interrupt_exception(13);
// 0, 2, 4, 6, 8, 10, 12, 14, 15 interrupt codes reserved
// 16+ interrupt codes designated for platform use

// Regular exceptions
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
// 24-31, 48-63 designated for custom use
// 10, 14, 17, 20-23, 32-47, 64+ reserved

// --- CSR names ---

// Unprivileged Floating-Point CSRs

inline constexpr unsigned fflags = 0x001; // Floating-Point Accrued Exceptions.
inline constexpr unsigned frm = 0x002; // Floating-Point Dynamic Rounding Mode.
inline constexpr unsigned fcsr =
    0x003; // Floating-Point Control and Status Register (frm +fflags).

// Unprivileged Vector CSRs

inline constexpr unsigned vstart = 0x008; // Vector start position.
inline constexpr unsigned vxsat = 0x009; // Fixed-point accrued saturation flag.
inline constexpr unsigned vxrm = 0x00A;  // Fixed-point rounding mode.
inline constexpr unsigned vcsr = 0x00F;  // Vector control and status register.
inline constexpr unsigned vl = 0xC20;    // Vector length.
inline constexpr unsigned vtype = 0xC21; // Vector data type register.
inline constexpr unsigned vlenb = 0xC22; // Vector register length in bytes.

// Machine Information Registers

inline constexpr unsigned mvendorid = 0xF11; // Vendor ID.
inline constexpr unsigned marchid = 0xF12;   // Architecture ID.
inline constexpr unsigned mimpid = 0xF13;    // Implementation ID.
inline constexpr unsigned mhartid = 0xF14;   // Hardware thread ID.
inline constexpr unsigned mconfigptr =
    0xF15; // Pointer to configuration data structure.

// Machine Trap Setup

inline constexpr unsigned mstatus = 0x300;  // Machine status register.
inline constexpr unsigned mstatus_mie = 3;  // .MIE bit
inline constexpr unsigned mstatus_mpie = 7; // .MPIE bit

inline constexpr unsigned misa = 0x301; // ISA and extensions
inline constexpr unsigned medeleg =
    0x302; // Machine exception delegation register.
inline constexpr unsigned mideleg =
    0x303;                             // Machine interrupt delegation register.
inline constexpr unsigned mie = 0x304; // Machine interrupt-enable register.
inline constexpr unsigned mtvec = 0x305; // Machine trap-handler base address.
inline constexpr unsigned mcounteren = 0x306; // Machine counter enable.
inline constexpr unsigned mstatush =
    0x310; // Additional machine status register, RV32 only.
inline constexpr unsigned medelegh =
    0x312; // Upper 32 bits of medeleg, RV32 only.

// Machine Trap Handling

inline constexpr unsigned mscratch = 0x340; // Machine scratch register.
inline constexpr unsigned mepc = 0x341;   // Machine exception program counter.
inline constexpr unsigned mcause = 0x342; // Machine trap cause.
inline constexpr unsigned mtval = 0x343;  // Machine trap value.
inline constexpr unsigned mip = 0x344;    // Machine interrupt pending.
inline constexpr unsigned mtinst =
    0x34A; // Machine trap instruction (transformed).
inline constexpr unsigned mtval2 = 0x34B; // Machine second trap value.

// Machine Indirect

inline constexpr unsigned miselect = 0x350; // Machine indirect register select.
inline constexpr unsigned mireg = 0x351;    // Machine indirect register alias.
inline constexpr unsigned mireg2 = 0x352; // Machine indirect register alias 2.
inline constexpr unsigned mireg3 = 0x353; // Machine indirect register alias 3.
inline constexpr unsigned mireg4 = 0x355; // Machine indirect register alias 4.
inline constexpr unsigned mireg5 = 0x356; // Machine indirect register alias 5.
inline constexpr unsigned mireg6 = 0x357; // Machine indirect register alias 6.

// Machine Configuration

inline constexpr unsigned menvcfg =
    0x30A; // Machine environment configuration register.
inline constexpr unsigned menvcfgh =
    0x31A; // Upper 32 bits of menvcfg, RV32 only.
inline constexpr unsigned mseccfg =
    0x747; // Machine security configuration register.
inline constexpr unsigned mseccfgh =
    0x757; // Upper 32 bits of mseccfg, RV32 only.

// Machine Memory Protection

// Physical memory protection configuration. Odd index is RV32 only.
template <unsigned index> inline consteval auto pmpcfg() -> unsigned {
  static_assert(index <= 15, "Index outside pmpcfg0 - pmpcfg15");
  return 0x3A0 + index;
}

// Physical memory protection address register.
template <unsigned index> inline consteval auto pmpaddr() -> unsigned {
  static_assert(index <= 63, "Index outside pmpaddr0 - pmpaddr63");
  return 0x3AE + index;
}

// Machine State Enable Registers

inline constexpr unsigned mstateen0 = 0x30C; // Machine State Enable 0 Register.
inline constexpr unsigned mstateen1 = 0x30D; // Machine State Enable 1 Register.
inline constexpr unsigned mstateen2 = 0x30E; // Machine State Enable 2 Register.
inline constexpr unsigned mstateen3 = 0x30F; // Machine State Enable 3 Register.
inline constexpr unsigned mstateen0h =
    0x31C; // Upper 32 bits of Machine State Enable 0 Register, RV32 only.
inline constexpr unsigned mstateen1h =
    0x31D; // Upper 32 bits of Machine State Enable 1 Register, RV32 only.
inline constexpr unsigned mstateen2h =
    0x31E; // Upper 32 bits of Machine State Enable 2 Register, RV32 only.
inline constexpr unsigned mstateen3h =
    0x31F; // Upper 32 bits of Machine State Enable 3 Register, RV32 only.

// Machine Non-Maskable Interrupt Handling

inline constexpr unsigned mnscratch = 0x740; // Resumable NMI scratch register.
inline constexpr unsigned mnepc = 0x741;     // Resumable NMI program counter.
inline constexpr unsigned mncause = 0x742;   // Resumable NMI cause.
inline constexpr unsigned mnstatus = 0x744;  // Resumable NMI status.

// Machine Counter/Timers

inline constexpr unsigned mcycle = 0xB00; // Machine cycle counter.
inline constexpr unsigned minstret =
    0xB02; // Machine instructions-retired counter.

// Machine performance-monitoring counter.
template <unsigned index> inline consteval auto mhpmcounter() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mphcounter3 - mphcounter31");
  return 0xB03 + index - min_index;
}

inline constexpr unsigned mcycleh = 0xB80; // Upper 32 bits of mcycle, RV32
                                           // only.
inline constexpr unsigned minstreth =
    0xB82; // Upper 32 bits of minstret, RV32 only.

// Upper 32 bits of respective mhpmcounter, RV32 only.
template <unsigned index> inline consteval auto mphmcounterh() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mphcounter3h - mphcounter31h");
  return 0xB83 + index - min_index;
}

// Machine Counter Setup

inline constexpr unsigned mcountinhibit =
    0x320; // Machine counter-inhibit register.
inline constexpr unsigned mcyclecfg =
    0x321; // Machine cycle counter configuration register.
inline constexpr unsigned minstretcfg =
    0x322; // Machine instret counter configuration register.

// Machine performance-monitoring event selector.
template <unsigned index> inline consteval auto mhpmevent() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mhpmevent3 - mhpmevent31");
  return 0x323 + index - min_index;
}

inline constexpr unsigned mcyclecfgh =
    0x721; // Upper 32 bits of mcyclecfg, RV32 only.
inline constexpr unsigned minstretcfgh =
    0x722; // Upper 32 bits of minstretcfg, RV32 only.

// Upper 32 bits of respective mhpmevent, RV32 only.
template <unsigned index> inline consteval auto mhpmeventh() -> unsigned {
  static constexpr auto min_index = 3;
  static_assert(index >= min_index && index <= 31,
                "Index outside mhpmevent3h - mhpmevent31h");
  return 0x723 + index - min_index;
}

// Machine Control Transfer Records Configuration

inline constexpr unsigned mctrctl =
    0x34E; // Machine Control Transfer Records Control Register.

// Debug/Trace Registers (shared with Debug Mode)

inline constexpr unsigned tselect =
    0x7A0; // Debug/Trace trigger register select.
inline constexpr unsigned tdata1 =
    0x7A1; // First Debug/Trace trigger data register.
inline constexpr unsigned tdata2 =
    0x7A2; // Second Debug/Trace trigger data register.
inline constexpr unsigned tdata3 =
    0x7A3; // Third Debug/Trace trigger data register.
inline constexpr unsigned mcontext = 0x7A8; // Machine-mode context register.

// Debug Mode Registers

inline constexpr unsigned dcsr = 0x7B0; // Debug control and status register.
inline constexpr unsigned dpc = 0x7B1;  // Debug program counter.
inline constexpr unsigned dscratch0 = 0x7B2; // Debug scratch register 0.
inline constexpr unsigned dscratch1 = 0x7B3; // Debug scratch register 1.

// CSR name table
inline constexpr auto csr_name(reg_t const number) -> std::string {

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
}
