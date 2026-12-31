/**
 * @file
 * @author Daniel Schloms
 * @brief Common functionality of the RISC-V V extension, used by the
 * (generated) instructions_v.cpp.
 *
 * softvector executes the instructions. Each has an inner function of the CPU
 * and the operands, called directly by the interpreter and through a function
 * pointer by translated code (GCCJIT::translate_call()). Instructions with an
 * illegal configuration (vill set, reserved frm or registers, see
 * vector_constraints.hpp) are illegal instructions.
 */

#pragma once

extern "C" {
#include "softfloat.h"
}
#include "lsu/lsu.hpp"
#include "softvector.h"
#include "vector_constraints.hpp"
#include <architecture/config.hpp>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <isa/translator.hpp>
#include <mmu/mmu.hpp>
#include <type_traits>
#ifdef PRINT_ASM
#include <format>
#include <string>
#endif

namespace vext {

inline constexpr auto pc_increment = 4; ///< All V instructions are 32 bits
/// vtype.vill
inline constexpr reg_t vill_bit = reg_t{1} << (isa::xlen - 1);
inline constexpr unsigned elen = 64;             ///< ELEN in bits
inline constexpr unsigned flen = isa::flen;      ///< FLEN in bits
inline constexpr unsigned vlen_bytes = vlen / 8; ///< VLEN in bytes

/// How an instruction ended: 0 if it was executed, otherwise its exception
enum class Outcome : uint8_t {
  Completed = 0,                               ///< No exception
  IllegalInstruction = m_illegal_instruction,  ///< Not executed
  LoadAccessFault = m_load_access_fault,       ///< Stopped at vstart
  StoreAccessFault = m_store_amo_access_fault, ///< Stopped at vstart
};

/// The vector CSRs softvector reads
struct State {
  uint16_t vtype;  ///< vtype
  uint16_t vstart; ///< vstart
  uint32_t vl;     ///< vl
};

/// The current State
[[gnu::always_inline]] inline auto state(CPU const *cpu) -> State {
  return State{
      .vtype = static_cast<uint16_t>(cpu->state.csrs[vtype]),
      .vstart = static_cast<uint16_t>(cpu->state.csrs[vstart]),
      .vl = static_cast<uint32_t>(cpu->state.csrs[vl]),
  };
}

/// False if vtype is illegal (vill), which makes most V instructions illegal
[[gnu::always_inline]] inline auto legal(CPU const *cpu) -> bool {
  return (cpu->state.csrs[vtype] & vill_bit) == 0;
}

/// The vector registers, for softvector
[[gnu::always_inline]] inline auto field(CPU *cpu) -> void * {
  return cpu->state.v_registers.data();
}

/// The integer registers, for softvector
[[gnu::always_inline]] inline auto xregs(CPU *cpu) -> void * {
  return cpu->state.registers.data();
}

/// The integer registers, for a softvector function that reads @a reg
[[gnu::always_inline]] inline auto x_source(CPU *cpu,
                                            [[maybe_unused]] reg_t const reg)
    -> void * {
#ifdef PRINT_RW
  cpu->state.trace_read(reg);
#endif
  return xregs(cpu);
}

/// The floating-point registers, for softvector
[[gnu::always_inline]] inline auto fregs(CPU *cpu) -> void * {
  return cpu->state.f_registers.data();
}

/// Instructions end with vstart = 0
[[gnu::always_inline]] inline auto finish(CPU *cpu) -> void {
  cpu->state.csrs[vstart] = 0;
}

/// softvector has written a scalar result to register @a rd, also if it is x0
[[gnu::always_inline]] inline auto end_x_result(CPU *cpu,
                                                [[maybe_unused]] reg_t const rd)
    -> void {
  cpu->state.registers[zero] = 0;
#ifdef PRINT_RW
  cpu->state.trace_write(rd);
#endif
}

/// Dynamic FP rounding mode (frm)
[[gnu::always_inline]] inline auto frm_of(CPU const *cpu) -> uint8_t {
  return static_cast<uint8_t>((cpu->state.csrs[fcsr] >> frm_shift) & frm_mask);
}

/// False if frm is reserved, which makes all FP instructions of V illegal, also
/// those that do not round
[[gnu::always_inline]] inline auto legal_frm(CPU const *cpu) -> bool {
  return frm_of(cpu) <= softfloat_round_near_maxMag;
}

/// Fixed-point rounding mode (vxrm)
[[gnu::always_inline]] inline auto vxrm_of(CPU const *cpu) -> uint8_t {
  return static_cast<uint8_t>(cpu->state.csrs[vxrm] & 0x3U);
}

/// Clear the softfloat exception flags before a FP instruction
[[gnu::always_inline]] inline auto begin_fp() -> void {
  softfloat_exceptionFlags = 0;
}

/// Accrue the exception flags of a FP instruction into fflags (in fcsr)
[[gnu::always_inline]] inline auto end_fp(CPU *cpu) -> void {
  cpu->state.csrs[fcsr] |= softfloat_exceptionFlags & fflags_mask;
  softfloat_exceptionFlags = 0;
}

/// Accrue saturation of a fixed-point instruction into vxsat
[[gnu::always_inline]] inline auto saturate(CPU *cpu, uint8_t const saturated)
    -> void {
  if (saturated != 0) {
    cpu->state.csrs[vxsat] = 1;
  }
}

/// LMUL as a fraction
struct Lmul {
  uint32_t num;   ///< Numerator
  uint32_t denom; ///< Denominator
};

/// LMUL of vtype.vlmul, {0, 0} if reserved
constexpr auto decode_lmul(reg_t const vlmul) -> Lmul {
  switch (vlmul & 0x7U) {
  case 0:
    return {.num = 1, .denom = 1};
  case 1:
    return {.num = 2, .denom = 1};
  case 2:
    return {.num = 4, .denom = 1};
  case 3:
    return {.num = 8, .denom = 1};
  case 5:
    return {.num = 1, .denom = 8};
  case 6:
    return {.num = 1, .denom = 4};
  case 7:
    return {.num = 1, .denom = 2};
  default:
    return {.num = 0, .denom = 0};
  }
}

/// SEW of vtype in bits
[[gnu::always_inline]] inline auto sew_of(reg_t const vtype_value) -> uint32_t {
  return 8U << ((vtype_value >> 3) & 0x7U);
}

/// VLMAX of vtype, 0 if vtype is illegal
constexpr auto vlmax_of(reg_t const vtype_value) -> uint32_t {
  // Reserved bits (between vma and vill) must be zero
  constexpr reg_t defined_bits = 0xffU;
  if ((vtype_value & ~defined_bits) != 0) {
    return 0;
  }
  auto const vsew = (vtype_value >> 3) & 0x7U;
  auto const lmul = decode_lmul(vtype_value);
  if (vsew > 3 || lmul.num == 0) {
    return 0;
  }
  auto const sew = 8U << vsew;
  // Fractional LMUL requires SEW <= LMUL * ELEN
  if (sew * lmul.denom > elen * lmul.num) {
    return 0;
  }
  return (vlen * lmul.num) / (sew * lmul.denom);
}

/// vsetvl, vsetvli, vsetivli. keep_vl: rd = rs1 = x0, i.e. keep vl, only
/// change vtype.
inline auto set_vl(CPU *cpu, reg_t const rd, reg_t const new_vtype,
                   reg_t const avl, bool const keep_vl) -> void {
  auto const vlmax = vlmax_of(new_vtype);
  reg_t new_vl = 0;
  if (vlmax == 0) {
    cpu->state.csrs[vtype] = vill_bit;
  } else {
    cpu->state.csrs[vtype] = new_vtype;
    auto const requested = keep_vl ? cpu->state.csrs[vl] : avl;
    new_vl = requested < vlmax ? requested : vlmax;
  }
  cpu->state.csrs[vl] = new_vl;
  cpu->state.write_reg(rd, new_vl);
  finish(cpu);
}

/// Memory as seen by the hart, through the MMU
struct Memory {
  // NOLINTBEGIN(readability-convert-member-functions-to-static)
  // cppcheck-suppress-begin functionStatic
  /// Read @a n_bytes at @a address. False: access fault.
  auto read(uint64_t const address, uint8_t *const dest,
            size_t const n_bytes) const -> bool {
    return MMU::mmu_read(static_cast<reg_t>(address), dest,
                         static_cast<uint32_t>(n_bytes));
  }

  /// Write @a n_bytes at @a address. False: access fault.
  auto write(uint64_t const address, uint8_t const *const src,
             size_t const n_bytes) const -> bool {
    return MMU::mmu_write(static_cast<reg_t>(address), src,
                          static_cast<uint32_t>(n_bytes));
  }
  // cppcheck-suppress-end functionStatic
  // NOLINTEND(readability-convert-member-functions-to-static)
};

/// The softvector access description of the operands
inline auto make_access(CPU *cpu, uint32_t const evl, reg_t const vm,
                        reg_t const vd, uint32_t const nf,
                        uint8_t const field_regs) -> VLSU::Access {
  return VLSU::Access{
      .vector_field = cpu->state.v_registers.data(),
      .vlen_bytes = vlen_bytes,
      .vl = evl,
      .vstart = static_cast<uint32_t>(cpu->state.csrs[vstart]),
      .masked = vm == 0,
      .vd = static_cast<uint8_t>(vd),
      .nf = static_cast<uint8_t>(nf),
      .field_registers = field_regs,
  };
}

/// The access fault of a load or store
constexpr auto access_fault(VLSU::Direction const direction) -> Outcome {
  return direction == VLSU::Direction::Load ? Outcome::LoadAccessFault
                                            : Outcome::StoreAccessFault;
}

/// End a load or store. After an access fault, vstart is the element that
/// caused it. If the instruction is repeated, it continues there.
[[nodiscard]] inline auto finish_access(CPU *cpu, VLSU::Result const result,
                                        VLSU::Direction const direction)
    -> Outcome {
  if (!result.ok) [[unlikely]] {
    cpu->state.csrs[vstart] = result.element;
    return access_fault(direction);
  }
  finish(cpu);
  return Outcome::Completed;
}

/// The constraints of a unit-stride or strided access
constexpr auto strided_constraints(VLSU::Direction const direction,
                                   uint32_t const eew, uint32_t const nf)
    -> vector_constraints::Constraints {
  return direction == VLSU::Direction::Load
             ? vector_constraints::load(eew, nf)
             : vector_constraints::store(eew, nf);
}

/// The constraints of an indexed access
constexpr auto indexed_constraints(VLSU::Direction const direction,
                                   uint32_t const index_eew, uint32_t const nf)
    -> vector_constraints::Constraints {
  return direction == VLSU::Direction::Load
             ? vector_constraints::indexed_load(index_eew, nf)
             : vector_constraints::indexed_store(index_eew, nf);
}

/// Unit-stride (stride = 0 means unit-stride, i.e. nf * EEW) and strided
/// accesses, including segments
template <VLSU::Direction Dir, uint32_t eew, uint32_t nf>
inline auto access_strided(CPU *cpu, reg_t const vd, reg_t const rs1,
                           int64_t const stride, bool const unit,
                           reg_t const vm) -> Outcome {
  constexpr auto constraints = strided_constraints(Dir, eew, nf);
  auto const vtype_value = cpu->state.csrs[vtype];
  if (!legal(cpu) ||
      !vector_constraints::is_legal<constraints>(vtype_value, vm, vd)) {
    return Outcome::IllegalInstruction;
  }
  auto const regs = vector_constraints::entry<constraints>(vtype_value).vd;
  auto memory = Memory{};
  auto const eew_bytes = eew / 8;
  auto const result = VLSU::strided<Dir>(
      memory,
      make_access(cpu, static_cast<uint32_t>(cpu->state.csrs[vl]), vm, vd, nf,
                  regs),
      eew_bytes, cpu->state.read_reg(rs1),
      unit ? static_cast<int64_t>(nf) * eew_bytes : stride);
  return finish_access(cpu, result, Dir);
}

/// Fault-only-first unit-stride loads, including segments
template <uint32_t eew, uint32_t nf>
inline auto load_fault_first(CPU *cpu, reg_t const vd, reg_t const rs1,
                             reg_t const vm) -> Outcome {
  constexpr auto constraints = vector_constraints::load(eew, nf);
  auto const vtype_value = cpu->state.csrs[vtype];
  if (!legal(cpu) ||
      !vector_constraints::is_legal<constraints>(vtype_value, vm, vd)) {
    return Outcome::IllegalInstruction;
  }
  auto const regs = vector_constraints::entry<constraints>(vtype_value).vd;
  auto memory = Memory{};
  auto const eew_bytes = eew / 8;
  auto const result = VLSU::strided<VLSU::Direction::Load>(
      memory,
      make_access(cpu, static_cast<uint32_t>(cpu->state.csrs[vl]), vm, vd, nf,
                  regs),
      eew_bytes, cpu->state.read_reg(rs1),
      static_cast<int64_t>(nf) * eew_bytes);
  // A fault after the first element shrinks vl instead of trapping
  if (!result.ok && result.element > 0) {
    cpu->state.csrs[vl] = result.element;
    finish(cpu);
    return Outcome::Completed;
  }
  return finish_access(cpu, result, VLSU::Direction::Load);
}

/// Indexed (ordered and unordered) accesses, including segments
template <VLSU::Direction Dir, uint32_t index_eew, uint32_t nf>
inline auto access_indexed(CPU *cpu, reg_t const vd, reg_t const rs1,
                           reg_t const vs2, reg_t const vm) -> Outcome {
  constexpr auto constraints = indexed_constraints(Dir, index_eew, nf);
  auto const vtype_value = cpu->state.csrs[vtype];
  // Indices with more bits than an address are reserved
  if (index_eew > isa::xlen || !legal(cpu) ||
      !vector_constraints::is_legal<constraints>(vtype_value, vm, vd, vs2)) {
    return Outcome::IllegalInstruction;
  }
  auto const sew = sew_of(vtype_value);
  auto const regs = vector_constraints::entry<constraints>(vtype_value).vd;
  auto memory = Memory{};
  auto const result = VLSU::indexed<Dir>(
      memory,
      make_access(cpu, static_cast<uint32_t>(cpu->state.csrs[vl]), vm, vd, nf,
                  regs),
      sew / 8, static_cast<uint8_t>(vs2), index_eew / 8,
      cpu->state.read_reg(rs1));
  return finish_access(cpu, result, Dir);
}

/// Mask loads & stores (vlm.v, vsm.v): EEW = 8, evl = ceil(vl / 8)
template <VLSU::Direction Dir>
inline auto access_mask(CPU *cpu, reg_t const vd, reg_t const rs1) -> Outcome {
  if (!legal(cpu)) {
    return Outcome::IllegalInstruction;
  }
  auto memory = Memory{};
  auto const evl = static_cast<uint32_t>((cpu->state.csrs[vl] + 7) / 8);
  auto const result =
      VLSU::strided<Dir>(memory, make_access(cpu, evl, 1, vd, 1, 1), 1,
                         cpu->state.read_reg(rs1), 1);
  return finish_access(cpu, result, Dir);
}

/// Whole register loads & stores (vl<nr>re<eew>.v, vs<nr>r.v), independent
/// of vtype and vl
template <VLSU::Direction Dir>
inline auto access_whole(CPU *cpu, reg_t const vd, reg_t const rs1,
                         uint32_t const nr, uint32_t const eew) -> Outcome {
  if (vd % nr != 0) {
    return Outcome::IllegalInstruction;
  }
  auto memory = Memory{};
  auto const eew_bytes = eew / 8;
  auto const evl = (nr * vlen_bytes) / eew_bytes;
  auto const result =
      VLSU::strided<Dir>(memory, make_access(cpu, evl, 1, vd, 1, 1), eew_bytes,
                         cpu->state.read_reg(rs1), eew_bytes);
  return finish_access(cpu, result, Dir);
}

/// Take the trap of an instruction that was not completed
[[gnu::cold]] inline auto take_exception(CPU &cpu, Outcome const outcome)
    -> void {
  switch (outcome) {
  case Outcome::LoadAccessFault:
    take_load_access_fault(cpu);
    break;
  case Outcome::StoreAccessFault:
    take_store_access_fault(cpu);
    break;
  default:
    take_illegal_instruction(cpu);
    break;
  }
}

/// Execute F, translate a call to it (if recording) and advance the PC. F uses
/// @a registers. It returns an Outcome, or void if it has no exceptions.
template <auto F, typename... Args>
[[gnu::always_inline]] inline auto
exec_v(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
       GuestRegisters const registers, Args const... args) -> void {
  if constexpr (std::is_void_v<decltype(F(&cpu, args...))>) {
    F(&cpu, args...);
  } else {
    auto const outcome = F(&cpu, args...);
    if (outcome != Outcome::Completed) [[unlikely]] {
      // Not translated: the block ends here, the trap handler is not part of it
      jit.end_block();
      take_exception(cpu, outcome);
      return;
    }
  }
  if (jit.enabled) {
    jit.translate_call<F>(cpu, name, pc_increment, registers, args...);
  }
  cpu.write_pc_rel(pc_increment);
}

#ifdef PRINT_ASM
inline auto asm_operand(char const kind, reg_t const value) -> std::string {
  switch (kind) {
  case 'v':
    return std::format("v{}", value);
  case 'x':
    return {abi_name_table[value]};
  case 'f':
    return std::format("f{}", value);
  case 'm':
    return value == 0 ? std::string("v0.t") : std::string{};
  default:
    return std::format("{}", value);
  }
}
#endif

} // namespace vext
