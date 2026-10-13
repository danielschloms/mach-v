/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements the RISC-V instruction decoding logic.
 */

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <decoder/decoder.hpp>
#include <decoder/decoder_compressed.hpp>
#include <decoder/decoder_util.hpp>
#include <format>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>
#include <libgccjit.h>
#include <mmu/mmu.hpp>
#include <semihosting/semihosting.hpp>
#include <string>
#include <utility/utility.hpp>

// --- Private globals ---

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html
// https://riscv.github.io/riscv-isa-manual/snapshot/spec

// funct3 - OP
static constexpr auto funct3_add_sub = 0x0;
static constexpr auto funct3_xor = 0x4;
static constexpr auto funct3_or = 0x6;
static constexpr auto funct3_and = 0x7;
static constexpr auto funct3_sll = 0x1;
static constexpr auto funct3_srl_sra = 0x5;
static constexpr auto funct3_slt = 0x2;
static constexpr auto funct3_sltu = 0x3;

static constexpr auto regular_pc_increment = 4;

// --- Private function declarations ---

// These are JIT-compiled

auto decode_OP(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void;

auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void;

auto decode_LUI(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void;

auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] JIT &jit) -> void;

auto decode_LOAD(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] JIT &jit) -> void;

auto decode_STORE(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] JIT &jit) -> void;

auto decode_JAL(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void;

auto decode_JALR(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] JIT &jit) -> void;

auto decode_BRANCH(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void;

auto decode_SYSTEM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void;

// --- Public function definitions ---

auto decode(CPU &cpu, [[maybe_unused]] JIT &jit, Instruction const instruction)
    -> void {

  auto const opcode = extract_opcode(instruction);
  auto const is_compressed = (opcode & 0b11) != 0b11;

  if (is_compressed) {
    decode_compressed(cpu, jit, instruction);
    return;
  }

#define DECODE_CASE(opcode, func)                                              \
  case opcode:                                                                 \
    func(cpu, instruction, jit);                                               \
    return;

  switch (opcode) {
    DECODE_CASE(OP, decode_OP)
    DECODE_CASE(OP_IMM, decode_OP_IMM)
    DECODE_CASE(LOAD, decode_LOAD)
    DECODE_CASE(STORE, decode_STORE)
    DECODE_CASE(LUI, decode_LUI)
    DECODE_CASE(AUIPC, decode_AUIPC)
    DECODE_CASE(BRANCH, decode_BRANCH)
    DECODE_CASE(JAL, decode_JAL)
    DECODE_CASE(JALR, decode_JALR)
    DECODE_CASE(SYSTEM, decode_SYSTEM)

  // Not implemented
  case MADD:
  case LOAD_FP:
  case STORE_FP:
  case MSUB:
  case CUSTOM_0:
  case CUSTOM_1:
  case NMSUB:
  case MISC_MEM:
  case AMO:
  case NMADD:
  case OP_FP:
  case OP_IMM_32:
  case OP_32:
  case CUSTOM_2_OR_RV128:
  case CUSTOM_3_OR_RV128:
    std::printf("[Decoder] Warning, handling of opcode %x not implemented\n",
                opcode);
    cpu.write_pc_rel(4);
    return;

  default:
    std::printf("[Decoder] Error, illegal opcode %x\n", opcode);
    std::exit(EXIT_FAILURE);
  }
}

// --- Private function definitions ---

auto decode_OP(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);

  // Maybe provide a fast path for nop when not printing ASM

  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const funct3 = extract_funct3(instruction);
  auto const funct7 = extract_funct7(instruction);

  // [[maybe_unused]] for interpreted version
  [[maybe_unused]] auto func_str = "";
  [[maybe_unused]] bool is_cmp_op = false;
  [[maybe_unused]] bool is_signed = false;
  [[maybe_unused]] bool arith_shift = false;
  [[maybe_unused]] bool is_mulh_op = false;
  [[maybe_unused]] bool signed_rs1 = false; // For mulh versions
  [[maybe_unused]] bool signed_rs2 = false; // For mulh versions
  [[maybe_unused]] bool is_div_op = false;
  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_PLUS;

  // I
  static constexpr auto funct3_OP_add = 0x0;
  static constexpr auto funct3_OP_sub = 0x0;
  static constexpr auto funct3_OP_xor = 0x4;
  static constexpr auto funct3_OP_or = 0x6;
  static constexpr auto funct3_OP_and = 0x7;
  static constexpr auto funct3_OP_sll = 0x1;
  static constexpr auto funct3_OP_srl = 0x5;
  static constexpr auto funct3_OP_sra = 0x5;
  static constexpr auto funct3_OP_slt = 0x2;
  static constexpr auto funct3_OP_sltu = 0x3;

  // M
  static constexpr auto funct3_OP_mul = 0x0;
  static constexpr auto funct3_OP_mulh = 0x1;
  static constexpr auto funct3_OP_mulhsu = 0x2;
  static constexpr auto funct3_OP_mulhu = 0x3;
  static constexpr auto funct3_OP_div = 0x4;
  static constexpr auto funct3_OP_divu = 0x5;
  static constexpr auto funct3_OP_rem = 0x6;
  static constexpr auto funct3_OP_remu = 0x7;

  // funct7 for almost all i instructions
  static constexpr auto funct7_i = 0x00;
  // funct7 for i instructions sub and sra
  static constexpr auto funct7_i_sub_sra = 0x20;
  // funct7 m extension instructions
  static constexpr auto funct7_m = 0x01;

#define BIN_OP_CASE(name, int_op, jit_op)                                      \
  case funct3_OP_##name:                                                       \
    func_str = #name;                                                          \
    bin_op = jit_op;                                                           \
    cpu.write_reg(rd, cpu.read_reg(rs1) int_op cpu.read_reg(rs2));             \
    break;

#define BIN_OP_CASE_SIGNED(name, int_op, jit_op)                               \
  case funct3_OP_##name:                                                       \
    func_str = #name;                                                          \
    bin_op = jit_op;                                                           \
    cpu.write_reg(rd,                                                          \
                  static_cast<signed_reg_t>(cpu.read_reg(rs1))                 \
                      int_op static_cast<signed_reg_t>(cpu.read_reg(rs2)));    \
    break;

  switch (funct7) {

    // Regular I instructions
  case funct7_i:
    switch (funct3) {
      BIN_OP_CASE(add, +, GCC_JIT_BINARY_OP_PLUS)
      BIN_OP_CASE(xor, ^, GCC_JIT_BINARY_OP_BITWISE_XOR)
      BIN_OP_CASE(or, |, GCC_JIT_BINARY_OP_BITWISE_OR)
      BIN_OP_CASE(and, &, GCC_JIT_BINARY_OP_BITWISE_AND)
      BIN_OP_CASE(sll, <<, GCC_JIT_BINARY_OP_LSHIFT)
      BIN_OP_CASE(srl, >>, GCC_JIT_BINARY_OP_RSHIFT)
    case funct3_OP_slt:
      func_str = "slt";
      is_cmp_op = true;
      is_signed = true;
      cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                            static_cast<signed_reg_t>(cpu.read_reg(rs2)));
      break;
    case funct3_OP_sltu:
      func_str = "sltu";
      is_cmp_op = true;
      cpu.write_reg(rd, cpu.read_reg(rs1) < cpu.read_reg(rs2));
      break;
    default:
      std::printf("[Decoder - OP - func7_i] Error, illegal funct3 %lx\n",
                  static_cast<uint64_t>(funct3));
      std::exit(EXIT_FAILURE);
    }
    break;

  // I instructions sub & sra
  case funct7_i_sub_sra:
    switch (funct3) {
      BIN_OP_CASE(sub, -, GCC_JIT_BINARY_OP_MINUS)
    case funct3_OP_sra:
      func_str = "sra";
      bin_op = GCC_JIT_BINARY_OP_RSHIFT;
      arith_shift = true;
      cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >>
                            cpu.read_reg(rs2));
      break;
    default:
      std::printf(
          "[Decoder - OP - func7_i_sub_sra] Error, illegal funct3 %lx\n",
          static_cast<uint64_t>(funct3));
      std::exit(EXIT_FAILURE);
    }
    break;

  // M extension instructions
  case funct7_m:
    switch (funct3) {
      BIN_OP_CASE_SIGNED(mul, *, GCC_JIT_BINARY_OP_MULT)
    case funct3_OP_div:
      func_str = "div";
      bin_op = GCC_JIT_BINARY_OP_DIVIDE;
      is_div_op = true;
      is_signed = true;
      {
        auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
        auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
        [[unlikely]] if (divisor == 0) {
          cpu.write_reg(rd, static_cast<reg_t>(-1));
        } else {
          cpu.write_reg(rd, dividend / divisor);
        }
      }
      break;
    case funct3_OP_divu:
      func_str = "divu";
      bin_op = GCC_JIT_BINARY_OP_DIVIDE;
      is_div_op = true;
      {
        auto const dividend = cpu.read_reg(rs1);
        auto const divisor = cpu.read_reg(rs2);
        [[unlikely]] if (divisor == 0) {
          cpu.write_reg(rd, static_cast<reg_t>(-1));
        } else {
          cpu.write_reg(rd, dividend / divisor);
        }
      }
      break;
    case funct3_OP_rem:
      func_str = "rem";
      bin_op = GCC_JIT_BINARY_OP_MODULO;
      is_div_op = true;
      is_signed = true;
      {
        auto const dividend = static_cast<signed_reg_t>(cpu.read_reg(rs1));
        auto const divisor = static_cast<signed_reg_t>(cpu.read_reg(rs2));
        [[unlikely]] if (divisor == 0) {
          cpu.write_reg(rd, static_cast<reg_t>(dividend));
        } else {
          cpu.write_reg(rd, dividend % divisor);
        }
      }
      break;
    case funct3_OP_remu:
      func_str = "remu";
      bin_op = GCC_JIT_BINARY_OP_MODULO;
      is_div_op = true;
      {
        auto const dividend = cpu.read_reg(rs1);
        auto const divisor = cpu.read_reg(rs2);
        [[unlikely]] if (divisor == 0) {
          cpu.write_reg(rd, static_cast<reg_t>(dividend));
        } else {
          cpu.write_reg(rd, dividend % divisor);
        }
      }
      break;
    case funct3_OP_mulh:
      func_str = "mulh";
      is_mulh_op = true;
      signed_rs1 = true;
      signed_rs2 = true;
      cpu.write_reg(
          rd, static_cast<reg_t>(
                  (static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs1)) *
                   static_cast<wide_signed_reg_t>(cpu.read_reg_signed(rs2))) >>
                  32));
      break;
    case funct3_OP_mulhsu:
      func_str = "mulhsu";
      is_mulh_op = true;
      signed_rs1 = true;
      cpu.write_reg(rd, (static_cast<wide_signed_reg_t>(cpu.read_reg(rs1)) *
                         static_cast<wide_reg_t>(cpu.read_reg(rs2))) >>
                            32);
      break;
    case funct3_OP_mulhu:
      func_str = "mulhu";
      is_mulh_op = true;
      cpu.write_reg(rd, (static_cast<wide_reg_t>(cpu.read_reg(rs1)) *
                         static_cast<wide_reg_t>(cpu.read_reg(rs2))) >>
                            32);
      break;

    default:
      std::printf("[Decoder - OP - func7_m] Error, illegal funct3 %lx\n",
                  static_cast<uint64_t>(funct3));
      std::exit(EXIT_FAILURE);
    }
    break;

  default:
    std::printf("[Decoder - OP] Error, illegal funct7 %lx\n",
                static_cast<uint64_t>(funct7));
    std::exit(EXIT_FAILURE);
  }

#ifdef PRINT_ASM
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:08x}    {} {}, {}, {}\n", cpu.pc, instruction, func_str,
      abi_name_table[rd], abi_name_table[rs1], abi_name_table[rs2]);
#endif

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(jit, cpu, regular_pc_increment);
    cpu.write_pc_rel(regular_pc_increment);
    return;
  }
  if (is_cmp_op) {
    jit_binary_cmp_op(jit, cpu, rs1, rs2, rd, GCC_JIT_COMPARISON_LT, is_signed,
                      regular_pc_increment);
  } else if (is_mulh_op) {
    jit_mulh_op(jit, cpu, rs1, rs2, rd, signed_rs1, signed_rs2);
  } else if (is_div_op) {
    jit_div_op(jit, cpu, rs1, rs2, rd, bin_op, is_signed);
  } else {
    jit_binary_op(jit, cpu, rs1, rs2, rd, bin_op, arith_shift,
                  regular_pc_increment);
  }
#endif

  cpu.write_pc_rel(regular_pc_increment);
}

auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void {

  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);

  auto const funct3 = extract_funct3(instruction);
  auto const funct7 = extract_funct7(instruction);

  reg_t const shamt = extract_bits(imm, 0, 5);
  static constexpr auto funct7_srl = 0x00;
  static constexpr auto funct7_sra = 0x20;

  [[maybe_unused]] auto func_str = "";
  [[maybe_unused]] bool is_cmp_op = false;
  [[maybe_unused]] bool is_signed = false;
  [[maybe_unused]] bool is_shift = false;
  [[maybe_unused]] bool arith_shift = false;
  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_PLUS;

  switch (funct3) {
  case funct3_add_sub:
    func_str = "addi";
    cpu.write_reg(rd, cpu.read_reg(rs1) + simm);
    break;
  case funct3_xor:
    func_str = "xori";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_XOR;
    cpu.write_reg(rd, cpu.read_reg(rs1) ^ simm);
    break;
  case funct3_or:
    func_str = "ori";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_OR;
    cpu.write_reg(rd, cpu.read_reg(rs1) | simm);
    break;
  case funct3_and:
    func_str = "andi";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    cpu.write_reg(rd, cpu.read_reg(rs1) & simm);
    break;
  case funct3_sll:
    func_str = "slli";
    is_shift = true;
    bin_op = GCC_JIT_BINARY_OP_LSHIFT;
    cpu.write_reg(rd, cpu.read_reg(rs1) << shamt);
    break;
  case funct3_srl_sra:
    bin_op = GCC_JIT_BINARY_OP_RSHIFT;
    is_shift = true;
    switch (funct7) {
    case funct7_srl:
      func_str = "srli";
      cpu.write_reg(rd, cpu.read_reg(rs1) >> shamt);
      break;
    case funct7_sra:
      func_str = "srai";
      arith_shift = true;
      cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) >> shamt);
      break;
    default:
      std::printf("Illegal OP_IMM funct7\n");
      break;
    }
    break;
  case funct3_slt:
    func_str = "slti";
    is_cmp_op = true;
    is_signed = true;
    cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
                          static_cast<signed_reg_t>(simm));
    break;
  case funct3_sltu:
    func_str = "sltiu";
    is_cmp_op = true;
    cpu.write_reg(rd, cpu.read_reg(rs1) < simm);
    break;
  default:
    std::printf("Invalid OP_IMM funct3\n");
    std::exit(EXIT_FAILURE);
    break;
  }

#ifdef PRINT_ASM
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:08x}    {} {}, {}, {}\n", cpu.pc, instruction, func_str,
      abi_name_table[rd], abi_name_table[rs1],
      static_cast<signed_reg_t>(arith_shift ? shamt : simm));
#endif

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(jit, cpu, regular_pc_increment);
    cpu.write_pc_rel(4);
    return;
  }
  if (is_cmp_op) {
    jit_imm_binary_cmp_op(jit, cpu, rs1, imm, rd, GCC_JIT_COMPARISON_LT,
                          is_signed, regular_pc_increment);
  } else {
    jit_imm_binary_op(jit, cpu, rs1, is_shift ? shamt : simm, rd, bin_op,
                      arith_shift, regular_pc_increment);
  }
#endif

  cpu.write_pc_rel(4);
}

auto decode_BRANCH(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void {
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);
  auto const funct3 = extract_funct3(instruction);

  reg_t const simm = sign_extend(extract_imm_B(instruction), imm_width_B);

  static constexpr auto funct3_beq = 0x0;
  static constexpr auto funct3_bne = 0x1;
  static constexpr auto funct3_blt = 0x4;
  static constexpr auto funct3_bge = 0x5;
  static constexpr auto funct3_bltu = 0x6;
  static constexpr auto funct3_bgeu = 0x7;
  auto taken = false;

  [[maybe_unused]] auto func_str = "";
  [[maybe_unused]] auto cmp_op = GCC_JIT_COMPARISON_EQ;
  [[maybe_unused]] auto signed_op = false;

  switch (funct3) {
  case funct3_beq:
    func_str = "beq";
    taken = (cpu.read_reg(rs1) == cpu.read_reg(rs2));
    break;
  case funct3_bne:
    func_str = "bne";
    cmp_op = GCC_JIT_COMPARISON_NE;
    taken = (cpu.read_reg(rs1) != cpu.read_reg(rs2));
    break;
  case funct3_blt:
    func_str = "blt";
    cmp_op = GCC_JIT_COMPARISON_LT;
    signed_op = true;
    taken = (static_cast<signed_reg_t>(cpu.read_reg(rs1)) <
             static_cast<signed_reg_t>(cpu.read_reg(rs2)));
    break;
  case funct3_bge:
    func_str = "bge";
    cmp_op = GCC_JIT_COMPARISON_GE;
    signed_op = true;
    taken = (static_cast<signed_reg_t>(cpu.read_reg(rs1)) >=
             static_cast<signed_reg_t>(cpu.read_reg(rs2)));
    break;
  case funct3_bltu:
    func_str = "bltu";
    cmp_op = GCC_JIT_COMPARISON_LT;
    taken = (cpu.read_reg(rs1) < cpu.read_reg(rs2));
    break;
  case funct3_bgeu:
    func_str = "bgeu";
    cmp_op = GCC_JIT_COMPARISON_GE;
    taken = (cpu.read_reg(rs1) >= cpu.read_reg(rs2));
    break;

  default:
    std::printf("Invalid BRANCH funct3\n");
    std::exit(EXIT_FAILURE);
    break;
  }

  reg_t const branch_offset = (taken * simm) | (!taken * 4);

#ifdef PRINT_ASM
  // std::printf("T ? %u -> 0x%x\n", taken, cpu.pc + branch_offset);
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:08x}    {} {}, {} <0x{:x}>\n", cpu.pc, instruction,
      func_str, abi_name_table[rs1], abi_name_table[rs2], cpu.pc + simm);
#endif

#ifndef INTERPRETED
  jit.done = true;
  jit.end_branch = true;
  jit.jump_target_pc = cpu.pc + simm;
  jit_branch_op(jit, cpu, rs1, rs2, simm, regular_pc_increment, cmp_op,
                signed_op);
#endif

  cpu.write_pc_rel(branch_offset);
}

auto decode_JAL(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void {

  auto const rd = extract_rd(instruction);
  reg_t const imm = extract_imm_J(instruction);
  reg_t const simm = sign_extend(imm, imm_width_J);

#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:08x}    jal {}, <0x{:08x}> (PC + {})\n",
                  cpu.pc, instruction, abi_name_table[rd], cpu.pc + simm,
                  static_cast<signed_reg_t>(simm));
#endif
#ifndef INTERPRETED
  jit.done = true;
  jit.end_pc_rel_jump = true;
  jit.jump_target_pc = cpu.pc + simm;
  jit_jal_op(jit, cpu, rd, simm, 4);
#endif
  cpu.write_reg(rd, cpu.read_pc() + 4);
  cpu.write_pc_rel(simm);
}

auto decode_JALR(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] JIT &jit) -> void {

  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  reg_t const imm = extract_imm_I(instruction);
  reg_t const simm = sign_extend(imm, imm_width_I);
  auto const link_pc = cpu.read_pc() + 4;
  auto const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_jalr = 0x0;
  switch (funct3) {
  case funct3_jalr:
#ifdef PRINT_ASM
    cpu.asm_string =
        std::format("0x{:08x}    0x{:08x}    jalr {}, {}({})\n", link_pc - 4,
                    instruction, abi_name_table[rd],
                    static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif
#ifndef INTERPRETED
    jit.done = true;
    jit_jalr_op(jit, cpu, rd, rs1, simm, 4);
#endif
    cpu.write_pc_abs(cpu.read_reg(rs1) + simm);
    cpu.write_reg(rd, link_pc);

    break;
  default:
    std::printf("Illegal funct3 (JALR)\n");
    std::exit(EXIT_FAILURE);
    break;
  }
}

auto decode_LUI(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const imm = extract_imm_U(instruction);
  auto const simm = sign_extend(imm, imm_width_U);

#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:08x}    lui {}, 0x{:x}\n", cpu.pc,
                  instruction, abi_name_table[rd], simm >> 12);
#endif

#ifndef INTERPRETED
  if (rd != zero) {
    jit_static_assignment(jit, cpu, rd, simm, regular_pc_increment);
  } else {
    jit_nop(jit, cpu, regular_pc_increment);
  }
#endif

  cpu.write_reg(rd, simm);
  cpu.write_pc_rel(4);
}

auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const imm = extract_imm_U(instruction);
  auto const simm = sign_extend(imm, imm_width_U);
#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:08x}    auipc {}, 0x{:x}\n", cpu.pc,
                  instruction, abi_name_table[rd], simm >> 12);
#endif

#ifndef INTERPRETED
  if (rd != zero) {
    jit_static_assignment(jit, cpu, rd, cpu.pc + simm, regular_pc_increment);
  } else {
    jit_nop(jit, cpu, regular_pc_increment);
  }
#endif

  cpu.write_reg(rd, cpu.read_pc() + simm);
  cpu.write_pc_rel(4);
}

auto decode_LOAD(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const simm = sign_extend(imm, imm_width_I);
  auto const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_lb = 0x0;
  static constexpr auto funct3_lh = 0x1;
  static constexpr auto funct3_lw = 0x2;
  static constexpr auto funct3_lbu = 0x4;
  static constexpr auto funct3_lhu = 0x5;

  auto const reg_val = cpu.registers[rs1];
  auto const memory_address = reg_val + simm;
  auto const n_load_bytes = 1U << (funct3 & 0b11);

  [[maybe_unused]] auto func_str = "";
  bool const is_signed = !(funct3 & 0b100);

  switch (funct3) {
  case funct3_lb:
    func_str = "lb";
    break;
  case funct3_lh:
    func_str = "lh";
    break;
  case funct3_lw:
    func_str = "lw";
    break;
  case funct3_lbu:
    func_str = "lbu";
    break;
  case funct3_lhu:
    func_str = "lhu";
    break;
  default:
    std::printf("Illegal funct3 (LOAD)\n");
    std::exit(EXIT_FAILURE);
  }

#ifdef PRINT_ASM
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:08x}    {} {}, {}({})\n", cpu.pc, instruction, func_str,
      abi_name_table[rd], static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif

#ifndef INTERPRETED
  if (rd != zero) {
    jit_load(jit, cpu, rd, rs1, simm, n_load_bytes, regular_pc_increment,
             is_signed);
  } else {
    jit_nop(jit, cpu, regular_pc_increment);
  }
#endif

#ifdef PRINT_RW
  std::printf("Read %s -> [ 0x%x | %u | %i ]\n", abi_name_table[rs1],
              cpu.registers[rs1], cpu.registers[rs1],
              static_cast<signed_reg_t>(cpu.registers[rs1]));
#endif

  MMU::mmu_read_to_reg(memory_address, cpu.reg_ptr(rd), n_load_bytes,
                       is_signed);
#ifdef PRINT_ASM
  // TODO: Workaround to get write printing in correct order with JIT version
  cpu.write_reg(rd, cpu.registers[rd]);
#endif
  cpu.write_pc_rel(4);
}

auto decode_STORE(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] JIT &jit) -> void {

  auto const funct3 = extract_funct3(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);

  static constexpr auto funct3_sb = 0x0;
  static constexpr auto funct3_sh = 0x1;
  static constexpr auto funct3_sw = 0x2;

  auto const imm = extract_imm_S(instruction);
  auto const simm = sign_extend(imm, imm_width_S);

  auto const reg_val = cpu.read_reg(rs1);
  auto const memory_address = reg_val + simm;
  auto const n_store_bytes = 1U << (funct3 & 0b11);

  [[maybe_unused]] auto func_str = "";

  switch (funct3) {
  case funct3_sb:
    func_str = "sb";
    break;
  case funct3_sh:
    func_str = "sh";
    break;
  case funct3_sw:
    func_str = "sw";
    break;
  default:
    std::printf("Illegal funct3 (LOAD)\n");
    std::exit(EXIT_FAILURE);
  }

#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:08x}    {} {}, {}({})\n", cpu.pc,
                  instruction, func_str, abi_name_table[rs2],
                  static_cast<signed_reg_t>(simm), abi_name_table[rs1]);
#endif

#ifdef PRINT_RW
  (void)cpu.read_reg(rs2);
#endif

  MMU::mmu_write(memory_address, cpu.reg_ptr(rs2), n_store_bytes);
#ifndef INTERPRETED
  jit_store(jit, cpu, rs2, rs1, simm, n_store_bytes, regular_pc_increment);
#endif
  cpu.write_pc_rel(4);
}

auto decode_SYSTEM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] JIT &jit) -> void {
  auto const funct3 = extract_funct3(instruction);
  auto const imm = extract_imm_I(instruction);
  auto const rs1_uimm = extract_rs1(instruction);
  auto const rd = extract_rd(instruction);

  static constexpr auto funct3_priv = 0;
  static constexpr auto funct3_csrrw = 0b001;
  static constexpr auto funct3_csrrs = 0b010;
  static constexpr auto funct3_csrrc = 0b011;
  static constexpr auto funct3_csrrwi = 0b101;
  static constexpr auto funct3_csrrsi = 0b110;
  static constexpr auto funct3_csrrci = 0b111;
  static constexpr auto imm_ecall = 0x0;
  static constexpr auto imm_ebreak = 0x1;
  static constexpr auto imm_mret = 0x302;
  static constexpr auto imm_wfi = 0x105;
  static constexpr auto imm_sret = 0x102;

  [[maybe_unused]] auto is_csr_instruction = false;
  [[maybe_unused]] auto is_csr_imm = false;
  [[maybe_unused]] auto csr_instruction_string = "";

  // TODO: ecall, ebreak, mret require rd == 0 and rs1 == 0

  switch (funct3) {
  case funct3_priv:
    switch (imm) {
    case imm_ecall:
#ifdef PRINT_ASM
      cpu.asm_string = std::format("0x{:08x}    0x{:08x}    ecall <0x{:08x}>\n",
                                   cpu.pc, instruction, cpu.csrs[mtvec]);
#endif
#ifndef INTERPRETED
      jit.done = true;
      jit_exception_op(jit, cpu, mtvec, mcause, m_environment_call_m);
#endif
      cpu.csrs[mcause] = m_environment_call_m;
      cpu.write_pc_abs(cpu.csrs[mtvec]);
      return;

    case imm_ebreak:
      // Check semihosting sequence
      // TODO: now we just naively check PC - 4, but this does not consider a
      // jump to EBREAK that skips the entry NOP
      if (Instruction entry_nop{}, exit_nop{};
          MMU::fetch(cpu.pc - 4, entry_nop) &&
          entry_nop == semihosting_entry_nop &&
          MMU::fetch(cpu.pc + 4, exit_nop) &&
          exit_nop == semihosting_exit_nop) {
        semihosting_call(cpu);
        jit.done = true;
      }

#ifdef PRINT_ASM
      cpu.asm_string =
          std::format("0x{:08x}    0x{:08x}    ebreak\n", cpu.pc, instruction);
#endif
      break;

    case imm_mret:
#ifdef PRINT_ASM
      cpu.asm_string = std::format("0x{:08x}    0x{:08x}    mret <0x{:08x}>\n",
                                   cpu.pc, instruction, cpu.csrs[mepc]);
#endif
#ifndef INTERPRETED
      jit.done = true;
      jit_jump_csr_op(jit, cpu, mepc);
#endif
      cpu.write_pc_abs(cpu.csrs[mepc]);
      return;
    default:
      std::printf("[Decoder] Warning, SYSTEM - PRIV instruction not "
                  "implemented/illegal\n");
      break;
    }
    break;
  case funct3_csrrw:
    is_csr_instruction = true;
    csr_instruction_string = "csrrw";
    {
      auto const val = cpu.csrs[imm];
      cpu.csrs[imm] = cpu.read_reg(rs1_uimm);
      if (rd != 0) {
        cpu.write_reg(rd, val);
      }
    }
#ifndef INTERPRETED
    jit_csrrw(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
  case funct3_csrrs:
    is_csr_instruction = true;
    csr_instruction_string = "csrrs";
    {
      auto const val = cpu.csrs[imm];
      if (rs1_uimm != 0) {
        cpu.csrs[imm] |= cpu.read_reg(rs1_uimm);
      }
      cpu.write_reg(rd, val);
    }
#ifndef INTERPRETED
    jit_csrrs(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
  case funct3_csrrc:
    is_csr_instruction = true;
    csr_instruction_string = "csrrc";
    {
      auto const val = cpu.csrs[imm];
      if (rs1_uimm != 0) {
        cpu.csrs[imm] &= ~cpu.read_reg(rs1_uimm);
      }
      cpu.write_reg(rd, val);
    }
#ifndef INTERPRETED
    jit_csrrc(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
  case funct3_csrrwi:
    is_csr_instruction = true;
    is_csr_imm = true;
    csr_instruction_string = "csrrwi";
    {
      auto const val = cpu.csrs[imm];
      cpu.csrs[imm] = rs1_uimm;
      if (rd != 0) {
        cpu.write_reg(rd, val);
      }
    }
#ifndef INTERPRETED
    jit_csrrwi(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
  case funct3_csrrsi:
    is_csr_instruction = true;
    is_csr_imm = true;
    csr_instruction_string = "csrrsi";
    {
      auto const val = cpu.csrs[imm];
      if (rs1_uimm != 0) {
        cpu.csrs[imm] |= rs1_uimm;
      }
      cpu.write_reg(rd, val);
    }
#ifndef INTERPRETED
    jit_csrrsi(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
  case funct3_csrrci:
    is_csr_instruction = true;
    is_csr_imm = true;
    csr_instruction_string = "csrrci";
    {
      auto const val = cpu.csrs[imm];
      if (rs1_uimm != 0) {
        cpu.csrs[imm] &= ~rs1_uimm;
      }
      cpu.write_reg(rd, val);
    }
#ifndef INTERPRETED
    jit_csrrci(jit, cpu, rs1_uimm, imm, rd);
#endif
    break;
    std::printf(
        "[Decoder] Error, SYSTEM instruction with funct3 %u not implemented\n",
        funct3);
    break;
  default:
    std::printf("[Decoder] Error, illegal funct3 %u for SYSTEM instruction\n",
                funct3);
    break;
  }

#ifdef PRINT_ASM
  if (is_csr_instruction) {
    if (is_csr_imm) {
      cpu.asm_string =
          std::format("0x{:08x}    0x{:08x}    {} {}, {} (0x{:x}), {} \n",
                      cpu.pc, instruction, csr_instruction_string,
                      abi_name_table[rd], csr_name(imm), imm, rs1_uimm);
    } else {
      cpu.asm_string = std::format(
          "0x{:08x}    0x{:08x}    {} {}, {} (0x{:x}), {} \n", cpu.pc,
          instruction, csr_instruction_string, abi_name_table[rd],
          csr_name(imm), imm, abi_name_table[rs1_uimm]);
    }
  }
#endif
  cpu.write_pc_rel(4);
}
