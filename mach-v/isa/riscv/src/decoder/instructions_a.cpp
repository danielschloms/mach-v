/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V A extension (Zalrsc and Zaamo: word
 * size, and with XLEN 64 also doubleword size).
 *
 * As in the F extension, each instruction is implemented once (amo(), lr(),
 * sc()): insn_* execute it directly and, in DBT mode, translate it into a
 * call of the same function (GCCJIT::translate_call()). Those that access
 * plain memory are translated themselves instead
 * (isa::BlockTranslator::translate_amo(), translate_lr(), translate_sc()).
 *
 * With a single hart, a read and a write through the MMU are atomic, and aq/rl
 * need no ordering. The reservation of lr.w (CPU::reservation_*) holds until
 * the next sc. With several harts, stores of the others to the reserved
 * address would have to end it too.
 */

#include <architecture/operations.hpp>
#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <concepts>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/instructions.hpp>
#include <isa/translator.hpp>
#include <mmu/mmu.hpp>
#ifdef PRINT_ASM
#include <format>
#endif

// --- Private globals ---

namespace {

constexpr auto pc_increment = 4;
constexpr unsigned word_bytes = 4;
#if MACHV_XLEN == 64
constexpr unsigned doubleword_bytes = 8;
#endif

/// A register value as the operand of a Bytes wide access: word operands are
/// the sign extended low 32 bits (which keeps the order of signed and unsigned
/// comparisons of words)
template <unsigned Bytes> constexpr auto operand(reg_t const value) -> reg_t {
  if constexpr (Bytes == word_bytes) {
    return static_cast<reg_t>(
        static_cast<signed_reg_t>(static_cast<int32_t>(value)));
  } else {
    return value;
  }
}

// --- Implementations (also called by translated code) ---
// False: access fault, rd is not written. The interpreter then repeats an
// instruction of compiled code, so it has to fail again. A misaligned address
// is an access fault, not a misaligned exception: a trap handler could emulate
// the latter, but not atomically.

template <unsigned Bytes>
constexpr auto is_aligned(reg_t const address) -> bool {
  return (address & (Bytes - 1)) == 0;
}

/// rd = M[rs1], M[rs1] = M[rs1] op rs2, Bytes wide (words sign extended)
template <AmoOp Op, unsigned Bytes>
auto amo(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> bool {
  auto const address = cpu->state.read_reg(rs1);
  if (!is_aligned<Bytes>(address)) [[unlikely]] {
    return MMU::memory_access_fault(address, Bytes, w_access_flag);
  }
  reg_t old = 0;
  if (!MMU::load<Bytes, true>(address, &old)) {
    return false;
  }
  auto const result = eval(Op, old, operand<Bytes>(cpu->state.read_reg(rs2)));
  if (!MMU::store<Bytes>(address, &result)) {
    return false;
  }
  cpu->state.write_reg(rd, old);
  return true;
}

/// rd = M[rs1], reserve M[rs1]
template <unsigned Bytes>
auto lr(CPU *cpu, reg_t const rd, reg_t const rs1) -> bool {
  auto const address = cpu->state.read_reg(rs1);
  if (!is_aligned<Bytes>(address)) [[unlikely]] {
    return MMU::memory_access_fault(address, Bytes, r_access_flag);
  }
  reg_t value = 0;
  cpu->state.reservation_valid = MMU::load<Bytes, true>(address, &value);
  cpu->state.reservation_address = address;
  if (cpu->state.reservation_valid) {
    cpu->state.write_reg(rd, value);
  }
  return cpu->state.reservation_valid;
}

/// M[rs1] = rs2 if M[rs1] is reserved; rd = 0 on success, else 1. Without a
/// reservation, only the alignment is checked (the specification allows both)
template <unsigned Bytes>
auto sc(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> bool {
  auto const address = cpu->state.read_reg(rs1);
  if (!is_aligned<Bytes>(address)) [[unlikely]] {
    return MMU::memory_access_fault(address, Bytes, w_access_flag);
  }
#ifdef PRINT_RW
  cpu->state.trace_read(rs2);
#endif
  auto const reserved =
      cpu->state.reservation_valid && cpu->state.reservation_address == address;
  if (reserved && !MMU::store<Bytes>(address, cpu->state.reg_ptr(rs2))) {
    return false; // Keeps the reservation, else it would not fail again
  }
  cpu->state.reservation_valid = false;
  cpu->state.write_reg(rd, reserved ? 0 : 1);
  return true;
}

/**
 * @brief Execute F. If it fails, take the trap with TakeFault (AMOs have store
 * access faults, also if they can not read) and return false.
 */
template <auto F, auto TakeFault = take_store_access_fault>
[[gnu::always_inline]] inline auto
execute(CPU &cpu, Translator &jit, reg_t const rd,
        std::same_as<reg_t> auto const... sources) -> bool {
  if (!F(&cpu, rd, sources...)) [[unlikely]] {
    // Not translated: the block ends here, the trap handler is not part of it
    jit.end_block();
    TakeFault(cpu);
    return false;
  }
  return true;
}

/// Translate a call of F. name: name of the translated block.
template <auto F>
[[gnu::always_inline]] inline auto
translate_call(CPU &cpu, Translator &jit, char const *name, reg_t const rd,
               std::same_as<reg_t> auto const... sources) -> void {
  jit.translate_call<F>(cpu, name, pc_increment,
                        (writes(XReg{rd}) | ... | reads(XReg{sources})), rd,
                        sources...);
}

#ifdef PRINT_ASM
// .aq, .rl or .aqrl
auto order_suffix(reg_t const aq, reg_t const rl) -> char const * {
  if (aq != 0) {
    return rl != 0 ? ".aqrl" : ".aq";
  }
  return rl != 0 ? ".rl" : "";
}

auto trace_amo(CPU &cpu, char const *name, reg_t const rd, reg_t const rs1,
               reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  cpu.asm_string +=
      std::format("    {}{} {}, {}, ({})", name, order_suffix(aq, rl),
                  abi_name_table[rd], abi_name_table[rs2], abi_name_table[rs1]);
}
#endif

/// The AMO instructions
template <AmoOp Op, unsigned Bytes = word_bytes>
[[gnu::always_inline]] inline auto
insn_amo(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
         reg_t const rd, reg_t const rs1, reg_t const rs2,
         [[maybe_unused]] reg_t const aq, [[maybe_unused]] reg_t const rl)
    -> void {
#ifdef PRINT_ASM
  trace_amo(cpu, name, rd, rs1, rs2, aq, rl);
#endif
  // Before the execution, as rd may be the same register as rs1
  auto const direct =
      jit.enabled && MMU::is_direct_write(*cpu.state.reg_ptr(rs1), Bytes);
  if (!execute<amo<Op, Bytes>>(cpu, jit, rd, rs1, rs2)) [[unlikely]] {
    return;
  }
  if (jit.enabled) {
    if (!direct ||
        !jit.translate_amo(cpu, Op, rd, rs1, rs2, Bytes, pc_increment)) {
      translate_call<amo<Op, Bytes>>(cpu, jit, "amo", rd, rs1, rs2);
    }
  }
  cpu.write_pc_rel(pc_increment);
}

/// The LR instructions
template <unsigned Bytes>
[[gnu::always_inline]] inline auto insn_lr(CPU &cpu, Translator &jit,
                                           reg_t const rd, reg_t const rs1)
    -> void {
  // Before the execution, as rd may be the same register as rs1
  auto const direct =
      jit.enabled && MMU::is_direct_read(*cpu.state.reg_ptr(rs1), Bytes);
  if (!execute<lr<Bytes>, take_load_access_fault>(cpu, jit, rd, rs1))
      [[unlikely]] {
    return;
  }
  if (jit.enabled) {
    if (!direct || !jit.translate_lr(cpu, rd, rs1, Bytes, pc_increment)) {
      translate_call<lr<Bytes>>(cpu, jit, "lr", rd, rs1);
    }
  }
  cpu.write_pc_rel(pc_increment);
}

/// The SC instructions
template <unsigned Bytes>
[[gnu::always_inline]] inline auto insn_sc(CPU &cpu, Translator &jit,
                                           reg_t const rd, reg_t const rs1,
                                           reg_t const rs2) -> void {
  // Before the execution, as rd may be the same register as rs1
  auto const direct =
      jit.enabled && MMU::is_direct_write(*cpu.state.reg_ptr(rs1), Bytes);
  if (!execute<sc<Bytes>>(cpu, jit, rd, rs1, rs2)) [[unlikely]] {
    return;
  }
  if (jit.enabled) {
    if (!direct || !jit.translate_sc(cpu, rd, rs1, rs2, Bytes, pc_increment)) {
      translate_call<sc<Bytes>>(cpu, jit, "sc", rd, rs1, rs2);
    }
  }
  cpu.write_pc_rel(pc_increment);
}

} // namespace

// Opcode AMO

auto insn_lr_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               [[maybe_unused]] reg_t const aq, [[maybe_unused]] reg_t const rl)
    -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    lr.w{} {}, ({})", order_suffix(aq, rl),
                                abi_name_table[rd], abi_name_table[rs1]);
#endif
  insn_lr<word_bytes>(cpu, jit, rd, rs1);
}

auto insn_sc_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2, [[maybe_unused]] reg_t const aq,
               [[maybe_unused]] reg_t const rl) -> void {
#ifdef PRINT_ASM
  trace_amo(cpu, "sc.w", rd, rs1, rs2, aq, rl);
#endif
  insn_sc<word_bytes>(cpu, jit, rd, rs1, rs2);
}

auto insn_amoswap_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::swap>(cpu, jit, "amoswap.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoadd_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::add>(cpu, jit, "amoadd.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoxor_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::xor_>(cpu, jit, "amoxor.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoand_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::and_>(cpu, jit, "amoand.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoor_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::or_>(cpu, jit, "amoor.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomin_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::min>(cpu, jit, "amomin.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomax_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::max>(cpu, jit, "amomax.w", rd, rs1, rs2, aq, rl);
}

auto insn_amominu_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::minu>(cpu, jit, "amominu.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomaxu_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::maxu>(cpu, jit, "amomaxu.w", rd, rs1, rs2, aq, rl);
}

#if MACHV_XLEN == 64

// RV64A: doubleword size

auto insn_lr_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               [[maybe_unused]] reg_t const aq, [[maybe_unused]] reg_t const rl)
    -> void {
#ifdef PRINT_ASM
  cpu.asm_string += std::format("    lr.d{} {}, ({})", order_suffix(aq, rl),
                                abi_name_table[rd], abi_name_table[rs1]);
#endif
  insn_lr<doubleword_bytes>(cpu, jit, rd, rs1);
}

auto insn_sc_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2, [[maybe_unused]] reg_t const aq,
               [[maybe_unused]] reg_t const rl) -> void {
#ifdef PRINT_ASM
  trace_amo(cpu, "sc.d", rd, rs1, rs2, aq, rl);
#endif
  insn_sc<doubleword_bytes>(cpu, jit, rd, rs1, rs2);
}

auto insn_amoswap_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::swap, doubleword_bytes>(cpu, jit, "amoswap.d", rd, rs1, rs2,
                                          aq, rl);
}

auto insn_amoadd_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::add, doubleword_bytes>(cpu, jit, "amoadd.d", rd, rs1, rs2, aq,
                                         rl);
}

auto insn_amoxor_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::xor_, doubleword_bytes>(cpu, jit, "amoxor.d", rd, rs1, rs2,
                                          aq, rl);
}

auto insn_amoand_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::and_, doubleword_bytes>(cpu, jit, "amoand.d", rd, rs1, rs2,
                                          aq, rl);
}

auto insn_amoor_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::or_, doubleword_bytes>(cpu, jit, "amoor.d", rd, rs1, rs2, aq,
                                         rl);
}

auto insn_amomin_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::min, doubleword_bytes>(cpu, jit, "amomin.d", rd, rs1, rs2, aq,
                                         rl);
}

auto insn_amomax_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::max, doubleword_bytes>(cpu, jit, "amomax.d", rd, rs1, rs2, aq,
                                         rl);
}

auto insn_amominu_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::minu, doubleword_bytes>(cpu, jit, "amominu.d", rd, rs1, rs2,
                                          aq, rl);
}

auto insn_amomaxu_d(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<AmoOp::maxu, doubleword_bytes>(cpu, jit, "amomaxu.d", rd, rs1, rs2,
                                          aq, rl);
}

#endif
