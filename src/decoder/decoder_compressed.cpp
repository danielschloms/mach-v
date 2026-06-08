#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <decoder/decoder.hpp>
#include <decoder/decoder_util.hpp>
#include <decoder/riscv.hpp>
#include <format>
#include <jit/c_gccjit.hpp>
#include <libgccjit.h>

// --- Private globals ---

// Compressed opcode map
static constexpr auto C0 = 0b00;
static constexpr auto C1 = 0b01;
static constexpr auto C2 = 0b10;

// Compressed funct3 map
// C0
static constexpr auto C0_LW = 0b010;
static constexpr auto C0_SW = 0b110;
static constexpr auto C0_ADDI4SPN = 0b000;

// C1
// J, JAL: offset[11|4|9:8|10|6|7|3:1|5]
static constexpr auto C1_ADDI_NOP = 0b000;
static constexpr auto C1_JAL = 0b001;
static constexpr auto C1_LI = 0b010;
// rd != {0, 2}
// static constexpr auto C1_LUI = 0b011;
// rd == 2: addi16sp
static constexpr auto C1_ADDI16SP_LUI = 0b011;
// and, or, xor, sub
static constexpr auto C1_CB_CS = 0b100;
static constexpr auto C1_J = 0b101;
static constexpr auto C1_BEQZ = 0b110;
static constexpr auto C1_BNEZ = 0b111;

// C2
static constexpr auto C2_SLLI = 0b000;
static constexpr auto C2_LWSP = 0b010;
static constexpr auto C2_SWSP = 0b110;
static constexpr auto C2_CR = 0b100;

// --- Private function declarations --

inline auto decode_compressed_lw(CPU &cpu, Instruction const instruction,
                                 C_GCCJIT &jit, unsigned const rs1,
                                 unsigned const rd) -> void;

inline auto decode_compressed_sw(CPU &cpu, Instruction const instruction,
                                 C_GCCJIT &jit, unsigned const read_reg,
                                 unsigned const mem_reg) -> void;

inline auto decode_compressed_lwsp(CPU &cpu, Instruction const instruction,
                                   C_GCCJIT &jit, unsigned const rd) -> void;

inline auto decode_compressed_swsp(CPU &cpu, Instruction const instruction,
                                   C_GCCJIT &jit,
                                   unsigned const read_reg) -> void;

inline constexpr auto
decode_compressed_addi(CPU &cpu, [[maybe_unused]] Instruction const instruction,
                       C_GCCJIT &jit, unsigned const rd, unsigned const rs1,
                       reg_t const simm,
                       [[maybe_unused]] char const *func_str) -> void;

inline constexpr auto decode_compressed_lui(CPU &cpu,
                                            Instruction const instruction,
                                            C_GCCJIT &jit) -> void;

inline constexpr auto decode_CB_arith(CPU &cpu, Instruction const instruction,
                                      C_GCCJIT &jit) -> void;

inline constexpr auto decode_CS_arith(CPU &cpu, Instruction const instruction,
                                      C_GCCJIT &jit) -> void;

inline constexpr auto decode_CR(CPU &cpu, Instruction const instruction,
                                C_GCCJIT &jit) -> void;

inline constexpr auto
decode_compressed_j(CPU &cpu, Instruction const instruction) -> void;

inline constexpr auto
decode_compressed_jal(CPU &cpu, Instruction const instruction) -> void;

inline constexpr auto
decode_compressed_beqz(CPU &cpu, Instruction const instruction) -> void;

inline constexpr auto
decode_compressed_bnez(CPU &cpu, Instruction const instruction) -> void;

inline constexpr auto decode_compressed_slli(CPU &cpu,
                                             Instruction const instruction,
                                             C_GCCJIT &jit) -> void;

// --- Public function definitions

auto decode_compressed(CPU &cpu, Instruction const instruction,
                       C_GCCJIT &jit) -> void {

  auto const compressed_opcode = instruction & 0b11;
  auto const compressed_funct3 = extract_funct3_compressed(instruction);
  auto const rd_rs1 = extract_rd(instruction);

  switch (compressed_opcode) {
  case C0:
    switch (compressed_funct3) {
    case C0_LW:
      decode_compressed_lw(cpu, instruction & 0xFFFF, jit,
                           extract_rd_rs1_p(instruction),
                           extract_rd_rs2_p(instruction));
      return;
    case C0_SW:
      decode_compressed_sw(cpu, instruction & 0xFFFF, jit,
                           extract_rd_rs2_p(instruction),
                           extract_rd_rs1_p(instruction));
      return;
    case C0_ADDI4SPN:
      decode_compressed_addi(cpu, instruction & 0xFFFF, jit,
                             extract_rd_rs2_p(instruction), sp,
                             extract_imm_CIW(instruction), "c.addi4spn");
      return;
    default:
      break;
    }
    break;

  case C1:
    switch (compressed_funct3) {
    case C1_ADDI_NOP:
      decode_compressed_addi(cpu, instruction & 0xFFFF, jit,
                             extract_rd(instruction), extract_rd(instruction),
                             sign_extend(extract_imm_CI_CB_arith(instruction),
                                         imm_width_CI_CB_arith),
                             "c.addi");
      return;
    case C1_LI:
      decode_compressed_addi(cpu, instruction & 0xFFFF, jit,
                             extract_rd(instruction), zero,
                             sign_extend(extract_imm_CI_CB_arith(instruction),
                                         imm_width_CI_CB_arith),
                             "c.li");
      return;
    case C1_ADDI16SP_LUI:
      if (rd_rs1 == zero) {
        // Illegal instruction
        std::printf("Illegal rd for C.LUI/C.ADDI16SP\n");
      } else if (rd_rs1 == sp) {
        // ADDI16SP
        decode_compressed_addi(cpu, instruction & 0xFFFF, jit, sp, sp,
                               sign_extend(extract_imm_CI_ADDI16SP(instruction),
                                           imm_width_CI_ADDI16SP),
                               "c.addi16sp");
      } else {
        decode_compressed_lui(cpu, instruction & 0xFFFF, jit);
      }
      return;
    case C1_CB_CS:
      if (extract_funct2_CB_arith(instruction) == 0b11) {
        decode_CS_arith(cpu, instruction & 0xFFFF, jit);
      } else {
        decode_CB_arith(cpu, instruction & 0xFFFF, jit);
      }
      return;
    case C1_J:
      jit.done = jit.initialized;
      jit.next_pc = cpu.pc + 2;
      decode_compressed_j(cpu, instruction & 0xFFFF);
      return;
    case C1_JAL:
      jit.done = jit.initialized;
      jit.next_pc = cpu.pc + 2;
      decode_compressed_jal(cpu, instruction & 0xFFFF);
      return;
    case C1_BEQZ:
      jit.done = jit.initialized;
      jit.next_pc = cpu.pc + 2;
      decode_compressed_beqz(cpu, instruction & 0xFFFF);
      return;
    case C1_BNEZ:
      jit.done = jit.initialized;
      jit.next_pc = cpu.pc + 2;
      decode_compressed_bnez(cpu, instruction & 0xFFFF);
      return;
    default:
      std::printf("Illegal compressed funct3 C1 (0x%x)\n", compressed_funct3);
      std::exit(EXIT_FAILURE);
      break;
    }
    CPRINT("C1 Instruction\n");
    break;

  case C2:
    switch (compressed_funct3) {
    case C2_SLLI:
      decode_compressed_slli(cpu, instruction & 0xFFFF, jit);
      return;
    case C2_LWSP:
      decode_compressed_lwsp(cpu, instruction, jit, extract_rd(instruction));
      return;
    case C2_SWSP:
      decode_compressed_swsp(cpu, instruction, jit,
                             extract_rs2_compressed(instruction));
      return;
    case C2_CR:
      decode_CR(cpu, instruction & 0xFFFF, jit);
      return;
    default:
      std::printf("Illegal compressed funct3 C2 (0x%x)\n", compressed_funct3);
      std::exit(EXIT_FAILURE);
      break;
    }

  default:
    break;
  }
}

// --- Private function definitions ---

inline auto decode_compressed_lw(CPU &cpu, Instruction const instruction,
                                 [[maybe_unused]] C_GCCJIT &jit, unsigned rs1,
                                 unsigned rd) -> void {

  auto const simm = sign_extend(extract_imm_CL(instruction), imm_width_CL);
  auto const reg_val = cpu.read_reg(rs1);
  auto const memory_address = reg_val + simm;

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}        c.lw x{}, {}(x{})\n", cpu.pc,
                  instruction, rd, static_cast<int64_t>(simm), rs1);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  if ((memory_address + bytes_word - 1) > cpu.memory_size) {
    std::printf("Out of bounds memory access at 0x%lx = 0x%lx + 0x%lx "
                "(compressed load)\n",
                static_cast<uint64_t>(memory_address),
                static_cast<uint64_t>(reg_val), static_cast<uint64_t>(simm));
    std::exit(EXIT_FAILURE);
  }

  cpu.write_reg(rd, cpu.read_mem(memory_address, bytes_word, true));

#ifndef INTERPRETED
  if (rd != zero) {
    jit_load(jit, cpu, rd, memory_address, bytes_word, asm_string.c_str());
  } else {
    jit_nop(jit, cpu, asm_string.c_str());
  }
#endif
  cpu.write_pc_rel(2);
}

inline auto decode_compressed_lwsp(CPU &cpu, Instruction const instruction,
                                   [[maybe_unused]] C_GCCJIT &jit,
                                   unsigned rd) -> void {

  auto const simm =
      sign_extend(extract_imm_CI_LWSP(instruction), imm_width_CI_LWSP);
  auto const reg_val = cpu.read_reg(sp);
  auto const memory_address = reg_val + simm;

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}        c.lwsp x{}, {}(x{})\n", cpu.pc,
                  instruction, rd, static_cast<int64_t>(simm), sp);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  if ((memory_address + bytes_word - 1) > cpu.memory_size) {
    std::printf("Out of bounds memory access at 0x%lx = 0x%lx + 0x%lx "
                "(compressed lwsp)\n",
                static_cast<uint64_t>(memory_address),
                static_cast<uint64_t>(reg_val), static_cast<uint64_t>(simm));
    std::exit(EXIT_FAILURE);
  }

  cpu.write_reg(rd, cpu.read_mem(memory_address, bytes_word, true));

#ifndef INTERPRETED
  if (rd != zero) {
    jit_load(jit, cpu, rd, memory_address, bytes_word, asm_string.c_str());
  } else {
    jit_nop(jit, cpu, asm_string.c_str());
  }
#endif
  cpu.write_pc_rel(2);
}

inline auto decode_compressed_sw(CPU &cpu, Instruction const instruction,
                                 [[maybe_unused]] C_GCCJIT &jit,
                                 unsigned read_reg, unsigned mem_reg) -> void {
  auto const simm = sign_extend(extract_imm_CS(instruction), imm_width_CS);
  auto const reg_val = cpu.read_reg(mem_reg);
  auto const memory_address = reg_val + simm;

  cpu.write_mem(memory_address, cpu.read_reg(read_reg), bytes_word);

#ifdef PRINT_ASM
  auto const asm_string = std::format(
      "0x{:08x}    0x{:04x}        c.sw x{}, {}(x{})\n", cpu.pc,
      instruction & 0xFFFF, read_reg, static_cast<int64_t>(simm), mem_reg);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  if ((memory_address + bytes_word - 1) > cpu.memory_size) {
    std::printf("Out of bounds memory access at 0x%lx = 0x%lx + 0x%lx "
                "(compressed store)\n",
                static_cast<uint64_t>(memory_address),
                static_cast<uint64_t>(reg_val), static_cast<uint64_t>(simm));
    std::exit(EXIT_FAILURE);
  }

#ifndef INTERPRETED
  jit_store(jit, cpu, read_reg, memory_address, bytes_word, asm_string.c_str());
#endif
  cpu.write_pc_rel(2);
}

inline auto decode_compressed_swsp(CPU &cpu, Instruction const instruction,
                                   [[maybe_unused]] C_GCCJIT &jit,
                                   unsigned read_reg) -> void {
  auto const simm =
      sign_extend(extract_imm_CSS_SWSP(instruction), imm_width_CSS_SWSP);
  auto const reg_val = cpu.read_reg(sp);
  auto const memory_address = reg_val + simm;

  cpu.write_mem(memory_address, cpu.read_reg(read_reg), bytes_word);

#ifdef PRINT_ASM
  auto const asm_string = std::format(
      "0x{:08x}    0x{:04x}        c.swsp x{}, {}(x{})\n", cpu.pc,
      instruction & 0xFFFF, read_reg, static_cast<int64_t>(simm), sp);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  if ((memory_address + bytes_word - 1) > cpu.memory_size) {
    std::printf("Out of bounds memory access at 0x%lx = 0x%lx + 0x%lx "
                "(compressed swsp)\n",
                static_cast<uint64_t>(memory_address),
                static_cast<uint64_t>(reg_val), static_cast<uint64_t>(simm));
    std::exit(EXIT_FAILURE);
  }

#ifndef INTERPRETED
  jit_store(jit, cpu, read_reg, memory_address, 4, asm_string.c_str());
#endif
  cpu.write_pc_rel(2);
}

inline constexpr auto
decode_compressed_addi(CPU &cpu, [[maybe_unused]] Instruction const instruction,
                       [[maybe_unused]] C_GCCJIT &jit, unsigned const rd,
                       unsigned const rs1, reg_t const simm,
                       [[maybe_unused]] char const *func_str) -> void {

#ifdef PRINT_ASM
  auto const asm_string = std::format(
      "0x{:08x}    0x{:04x}        {} x{}, x{}, {}\n", cpu.pc, instruction,
      func_str, rd, rs1, static_cast<signed_reg_t>(simm));
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  cpu.write_reg(rd, cpu.read_reg(rs1) + simm);

#ifndef INTERPRETED
  if (rd != zero) {
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_PLUS, false,
                      asm_string.c_str());
  } else {
    jit_nop(jit, cpu, asm_string.c_str());
  }
#endif

  cpu.write_pc_rel(2);
}

inline constexpr auto
decode_compressed_lui(CPU &cpu, Instruction const instruction,
                      [[maybe_unused]] C_GCCJIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  reg_t const imm = extract_imm_CI_LUI(instruction);
  reg_t const simm = sign_extend(imm, imm_width_CI_LUI);

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}    c.lui x{}, {}\n", cpu.pc,
                  instruction, rd, static_cast<signed_reg_t>(simm) >> 12);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  cpu.write_reg(rd, simm);
#ifndef INTERPRETED
  if (rd != zero) {
    jit_static_assignment(jit, cpu, rd, simm, asm_string.c_str());
  } else {
    jit_nop(jit, cpu, asm_string.c_str());
  }
#endif
  cpu.write_pc_rel(2);
}

inline constexpr auto decode_CB_arith(CPU &cpu, Instruction const instruction,
                                      [[maybe_unused]] C_GCCJIT &jit) -> void {

  auto const rd = extract_rd_rs1_p(instruction);
  // TODO: RV32: shamt MSB must be 0 (width of 5)
  reg_t const imm = extract_imm_CI_CB_arith(instruction);
  reg_t const simm = sign_extend(imm, imm_width_CI_CB_arith);
  auto const funct2 = extract_funct2_CB_arith(instruction);

  static constexpr auto funct2_srli = 0b00;
  static constexpr auto funct2_srai = 0b01;
  static constexpr auto funct2_andi = 0b10;

  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_RSHIFT;
  [[maybe_unused]] auto arith_shift = false;

  [[maybe_unused]] auto func_str = "";
  switch (funct2) {
  case funct2_srli:
    func_str = "srli";
    cpu.write_reg(rd, cpu.read_reg(rd) >> imm);
    break;
  case funct2_srai:
    func_str = "srai";
    cpu.write_reg(rd, static_cast<signed_reg_t>(cpu.read_reg(rd)) >> imm);
    arith_shift = true;
    break;
  case funct2_andi:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    func_str = "andi";
    cpu.write_reg(rd, cpu.read_reg(rd) & simm);
    break;
  default:
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string = std::format(
      "0x{:08x}    0x{:04x}        c.{} x{}, x{}, {}\n", cpu.pc, instruction,
      func_str, rd, rd, static_cast<signed_reg_t>(simm));
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(jit, cpu, asm_string.c_str());
    cpu.write_pc_rel(2);
    return;
  }
  jit_imm_binary_op(jit, cpu, rd, simm, rd, bin_op, arith_shift,
                    asm_string.c_str());
#endif

  cpu.write_pc_rel(2);
}

inline constexpr auto decode_CS_arith(CPU &cpu, Instruction const instruction,
                                      [[maybe_unused]] C_GCCJIT &jit) -> void {

  auto const rd_rs1 = extract_rd_rs1_p(instruction);
  auto const rs2 = extract_rd_rs2_p(instruction);
  auto const funct2 = extract_funct2_CS_arith(instruction);

  static constexpr auto funct2_sub = 0b00;
  static constexpr auto funct2_xor = 0b01;
  static constexpr auto funct2_or = 0b10;
  static constexpr auto funct2_and = 0b11;

  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_MINUS;

  [[maybe_unused]] auto func_str = "";
  switch (funct2) {
  case funct2_sub:
    func_str = "sub";
    cpu.write_reg(rd_rs1, cpu.read_reg(rd_rs1) - cpu.read_reg(rs2));
    break;
  case funct2_xor:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_XOR;
    func_str = "xor";
    cpu.write_reg(rd_rs1, cpu.read_reg(rd_rs1) ^ cpu.read_reg(rs2));
    break;
  case funct2_or:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_OR;
    func_str = "or";
    cpu.write_reg(rd_rs1, cpu.read_reg(rd_rs1) | cpu.read_reg(rs2));
    break;
  case funct2_and:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    func_str = "and";
    cpu.write_reg(rd_rs1, cpu.read_reg(rd_rs1) & cpu.read_reg(rs2));
    break;
  default:
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}        c.{} x{}, x{}, x{}\n", cpu.pc,
                  instruction, func_str, rd_rs1, rd_rs1, rs2);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

#ifndef INTERPRETED
  if (rd_rs1 == zero) {
    jit_nop(jit, cpu, asm_string.c_str());
    cpu.write_pc_rel(2);
    return;
  }
  jit_binary_op(jit, cpu, rd_rs1, rs2, rd_rs1, bin_op, false,
                asm_string.c_str());
#endif

  cpu.write_pc_rel(2);
}

inline constexpr auto decode_CR(CPU &cpu, Instruction const instruction,
                                C_GCCJIT &jit) -> void {
  auto const rd_rs1 = extract_rd(instruction);
  auto const rs2 = extract_rs2_compressed(instruction);
  auto const funct4_bit = extract_bits(instruction, 12, 1);
  if (rd_rs1 != zero && rs2 != zero) {
// ADD/MV
// If funct4_bit == 0: add rd, x0, rs2
// Otherwise add rd, rd, rs2
#ifdef PRINT_ASM
    auto const asm_string =
        funct4_bit
            ? std::format("0x{:08x}    0x{:04x}        c.add x{}, x{}, x{}\n",
                          cpu.pc, instruction, rd_rs1, rd_rs1, rs2)
            : std::format("0x{:08x}    0x{:04x}        c.mv x{}, x{}\n", cpu.pc,
                          instruction, rd_rs1, rs2);
    cpu.asm_string = asm_string;
#else
    auto const asm_string = std::string("");
#endif

    cpu.write_reg(rd_rs1,
                  (cpu.read_reg(rd_rs1 * funct4_bit)) + cpu.read_reg(rs2));

#ifndef INTERPRETED
    jit_binary_op(jit, cpu, rd_rs1 * funct4_bit, rs2, rd_rs1,
                  GCC_JIT_BINARY_OP_PLUS, false, asm_string.c_str());
#endif

    cpu.write_pc_rel(2);

  } else if (rd_rs1 != zero) {
// JR/JALR
#ifdef PRINT_ASM
    auto const asm_string =
        funct4_bit
            ? std::format("0x{:08x}    0x{:04x}        c.jalr x{}, x{}, 0\n",
                          cpu.pc, instruction, ra, rd_rs1)
            : std::format("0x{:08x}    0x{:04x}        c.jr x{}\n", cpu.pc,
                          instruction, rd_rs1);
    cpu.asm_string = asm_string;
#endif
    jit.done = jit.initialized;
    jit.next_pc = cpu.pc;

    auto const link_pc = cpu.read_pc() + 2;
    cpu.write_pc_abs(cpu.read_reg(rd_rs1));
    cpu.write_reg(ra * funct4_bit, link_pc);
  } else {
// EBREAK
#ifdef PRINT_ASM
    cpu.asm_string = std::format("0x{:08x}    0x{:04x}        c.ebreak\n",
                                 cpu.pc, instruction);
#endif
  }
}

inline constexpr auto
decode_compressed_j(CPU &cpu, Instruction const instruction) -> void {
  reg_t const simm = sign_extend(extract_imm_CJ(instruction), imm_width_CJ);
#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:04x}        c.j <{:08x}>\n", cpu.pc,
                  instruction, cpu.pc + static_cast<int64_t>(simm));
#endif
  cpu.write_pc_rel(simm);
}

inline constexpr auto
decode_compressed_jal(CPU &cpu, Instruction const instruction) -> void {
  reg_t const simm = sign_extend(extract_imm_CJ(instruction), imm_width_CJ);
#ifdef PRINT_ASM
  cpu.asm_string =
      std::format("0x{:08x}    0x{:04x}        c.jal x{} <{:08x}>\n", cpu.pc,
                  instruction, ra, cpu.pc + static_cast<int64_t>(simm));
#endif
  cpu.write_reg(ra, cpu.read_pc() + 2);
  cpu.write_pc_rel(simm);
}

inline constexpr auto
decode_compressed_beqz(CPU &cpu, Instruction const instruction) -> void {
  reg_t const simm =
      sign_extend(extract_imm_CB_branch(instruction), imm_width_CB_branch);
  auto const rs1 = extract_rd_rs1_p(instruction);
#ifdef PRINT_ASM
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:04x}        c.beqz x{}, <0x{:08x}>\n", cpu.pc,
      instruction, rs1, cpu.pc + static_cast<int64_t>(simm));
#endif
  auto taken = cpu.read_reg(rs1) == 0;
  cpu.write_pc_rel((2 * !taken) | (simm * taken));
}

inline constexpr auto
decode_compressed_bnez(CPU &cpu, Instruction const instruction) -> void {
  reg_t const simm =
      sign_extend(extract_imm_CB_branch(instruction), imm_width_CB_branch);
  auto const rs1 = extract_rd_rs1_p(instruction);
#ifdef PRINT_ASM
  cpu.asm_string = std::format(
      "0x{:08x}    0x{:04x}        c.bnez x{}, <0x{:08x}>\n", cpu.pc,
      instruction, rs1, cpu.pc + static_cast<int64_t>(simm));
#endif
  auto taken = cpu.read_reg(rs1) != 0;
  cpu.write_pc_rel((2 * !taken) | (simm * taken));
}

inline constexpr auto
decode_compressed_slli(CPU &cpu, Instruction const instruction,
                       [[maybe_unused]] C_GCCJIT &jit) -> void {

  // Uses regular rd field
  auto const rd = extract_rd(instruction);
  // TODO: RV32: shamt MSB must be 0 (width of 5)
  reg_t const imm = extract_imm_CI_CB_arith(instruction);

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}        c.slli x{}, x{}, {}\n", cpu.pc,
                  instruction, rd, rd, imm);
  cpu.asm_string = asm_string;
#else
  auto const asm_string = std::string("");
#endif

  cpu.write_reg(rd, cpu.read_reg(rd) << imm);

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(jit, cpu, asm_string.c_str());
    cpu.write_pc_rel(2);
    return;
  }
  jit_imm_binary_op(jit, cpu, rd, imm, rd, GCC_JIT_BINARY_OP_LSHIFT, false,
                    asm_string.c_str());
#endif

  cpu.write_pc_rel(2);
}