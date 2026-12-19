/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V A extension (RV32A: Zalrsc and
 * Zaamo, word size).
 *
 * As in the F extension, each instruction is implemented once (amo(), lr_w(),
 * sc_w()): insn_* execute it directly and, in DBT mode, translate it into a
 * call of the same function (GCCJIT::translate_call()).
 *
 * With a single hart, a read and a write through the MMU are atomic, and aq/rl
 * need no ordering. The reservation of lr.w (CPU::reservation_*) holds until
 * the next sc.w. With several harts, stores of the others to the reserved
 * address would have to end it too.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <decoder/instructions.hpp>
#include <jit/translator.hpp>
#include <mmu/mmu.hpp>
#include <utility>
#ifdef PRINT_ASM
#include <format>
#endif

// --- Private globals ---

namespace {

constexpr auto pc_increment = 4;
constexpr uint32_t word_bytes = 4;

enum class Amo : uint8_t { swap, add, xor_, and_, or_, min, max, minu, maxu };

constexpr auto apply(Amo const op, reg_t const old, reg_t const src) -> reg_t {
  auto const sold = static_cast<signed_reg_t>(old);
  auto const ssrc = static_cast<signed_reg_t>(src);
  switch (op) {
  case Amo::swap:
    return src;
  case Amo::add:
    return old + src;
  case Amo::xor_:
    return old ^ src;
  case Amo::and_:
    return old & src;
  case Amo::or_:
    return old | src;
  case Amo::min:
    return sold < ssrc ? old : src;
  case Amo::max:
    return sold > ssrc ? old : src;
  case Amo::minu:
    return old < src ? old : src;
  case Amo::maxu:
    return old > src ? old : src;
  default:
    std::unreachable();
  }
}

// --- Implementations (also called by translated code) ---

/// rd = M[rs1], M[rs1] = M[rs1] op rs2
template <Amo Op>
auto amo(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  auto const address = cpu->read_reg(rs1);
  reg_t old = 0;
  if (!MMU::mmu_read_to_reg(address, &old, word_bytes, true)) {
    return;
  }
  auto const result = apply(Op, old, cpu->read_reg(rs2));
  MMU::mmu_write(address, &result, word_bytes);
  cpu->write_reg(rd, old);
}

/// rd = M[rs1], reserve M[rs1]
auto lr_w(CPU *cpu, reg_t const rd, reg_t const rs1) -> void {
  auto const address = cpu->read_reg(rs1);
  reg_t value = 0;
  cpu->reservation_valid =
      MMU::mmu_read_to_reg(address, &value, word_bytes, true);
  cpu->reservation_address = address;
  if (cpu->reservation_valid) {
    cpu->write_reg(rd, value);
  }
}

/// M[rs1] = rs2 if M[rs1] is reserved; rd = 0 on success, else 1
auto sc_w(CPU *cpu, reg_t const rd, reg_t const rs1, reg_t const rs2) -> void {
  auto const address = cpu->read_reg(rs1);
  auto const success = cpu->reservation_valid &&
                       cpu->reservation_address == address &&
                       MMU::mmu_write(address, cpu->reg_ptr(rs2), word_bytes);
  cpu->reservation_valid = false;
  cpu->write_reg(rd, success ? 0 : 1);
}

/**
 * @brief Execute F, then translate a call to it and advance the PC. name:
 * name of the translated block.
 */
template <auto F, typename... Args>
[[gnu::always_inline]] inline auto exec_a(CPU &cpu, Translator &jit,
                                          char const *name, Args const... args)
    -> void {
  F(&cpu, args...);
  if (jit.enabled) {
    jit.translate_call<F>(cpu, name, pc_increment, args...);
  }
  cpu.write_pc_rel(pc_increment);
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
template <Amo Op>
[[gnu::always_inline]] inline auto
insn_amo(CPU &cpu, Translator &jit, [[maybe_unused]] char const *name,
         reg_t const rd, reg_t const rs1, reg_t const rs2,
         [[maybe_unused]] reg_t const aq, [[maybe_unused]] reg_t const rl)
    -> void {
#ifdef PRINT_ASM
  trace_amo(cpu, name, rd, rs1, rs2, aq, rl);
#endif
  exec_a<amo<Op>>(cpu, jit, "amo", rd, rs1, rs2);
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
  exec_a<lr_w>(cpu, jit, "lr_w", rd, rs1);
}

auto insn_sc_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
               reg_t const rs2, [[maybe_unused]] reg_t const aq,
               [[maybe_unused]] reg_t const rl) -> void {
#ifdef PRINT_ASM
  trace_amo(cpu, "sc.w", rd, rs1, rs2, aq, rl);
#endif
  exec_a<sc_w>(cpu, jit, "sc_w", rd, rs1, rs2);
}

auto insn_amoswap_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::swap>(cpu, jit, "amoswap.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoadd_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::add>(cpu, jit, "amoadd.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoxor_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::xor_>(cpu, jit, "amoxor.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoand_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::and_>(cpu, jit, "amoand.w", rd, rs1, rs2, aq, rl);
}

auto insn_amoor_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                  reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::or_>(cpu, jit, "amoor.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomin_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::min>(cpu, jit, "amomin.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomax_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                   reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::max>(cpu, jit, "amomax.w", rd, rs1, rs2, aq, rl);
}

auto insn_amominu_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::minu>(cpu, jit, "amominu.w", rd, rs1, rs2, aq, rl);
}

auto insn_amomaxu_w(CPU &cpu, Translator &jit, reg_t const rd, reg_t const rs1,
                    reg_t const rs2, reg_t const aq, reg_t const rl) -> void {
  insn_amo<Amo::maxu>(cpu, jit, "amomaxu.w", rd, rs1, rs2, aq, rl);
}
