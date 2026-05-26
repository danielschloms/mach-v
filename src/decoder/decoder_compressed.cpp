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

// C2
static constexpr auto C2_LWSP = 0b010;
static constexpr auto C2_SWSP = 0b110;
static constexpr auto C2_CR = 0b100;

// rd != {0, 2}
// static constexpr auto C1_LUI = 0b011;
// rd == 2: addi16sp
static constexpr auto C1_ADDI16SP_LUI = 0b011;
// and, or, xor, sub
static constexpr auto C1_CB_CS = 0b100;
static constexpr auto C1_J = 0b101;
static constexpr auto C1_BEQZ = 0b110;
static constexpr auto C1_BNEZ = 0b111;

// --- Private function declarations --

inline auto decode_compressed_lw(CPU &cpu, Instruction const instruction,
                                 C_GCCJIT &jit, unsigned const rs1,
                                 unsigned const rd,
                                 [[maybe_unused]] char const *func_str) -> void;

inline auto decode_compressed_sw(CPU &cpu, Instruction const instruction,
                                 C_GCCJIT &jit, unsigned const read_reg,
                                 unsigned const mem_reg,
                                 [[maybe_unused]] char const *func_str) -> void;

inline constexpr auto
decode_compressed_addi(CPU &cpu, [[maybe_unused]] Instruction const instruction,
                       C_GCCJIT &jit, unsigned const rd, unsigned const rs1,
                       uint32_t const simm,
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
      decode_compressed_lw(cpu, instruction, jit, extract_rd_rs1_p(instruction),
                           extract_rd_rs2_p(instruction), "c.lw");
      return;
    case C0_SW:
      decode_compressed_sw(cpu, instruction, jit, extract_rd_rs1_p(instruction),
                           extract_rd_rs2_p(instruction), "c.sw");
      return;
    case C0_ADDI4SPN:
      decode_compressed_addi(
          cpu, instruction, jit, sp, sp,
          sign_extend(extract_imm_CIW(instruction), imm_width_CIW),
          "c.addi4spn");
      return;
    default:
      break;
    }
    break;

  case C1:
    switch (compressed_funct3) {
    case C1_ADDI_NOP:
      decode_compressed_addi(cpu, instruction, jit, extract_rd(instruction),
                             extract_rd(instruction),
                             sign_extend(extract_imm_CI_CB_arith(instruction),
                                         imm_width_CI_CB_arith),
                             "c.addi");
      return;
    case C1_JAL:
      break;
    case C1_LI:
      decode_compressed_addi(cpu, instruction, jit, extract_rd(instruction),
                             zero,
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
        decode_compressed_addi(cpu, instruction, jit, sp, sp,
                               sign_extend(extract_imm_CI_ADDI16SP(instruction),
                                           imm_width_CI_CB_arith),
                               "c.addi16sp");
      } else {
        decode_compressed_lui(cpu, instruction, jit);
      }
      return;
    case C1_CB_CS:
      if (extract_funct2_CB_arith(instruction) == 0b11) {
        decode_CS_arith(cpu, instruction, jit);
      } else {
        decode_CB_arith(cpu, instruction, jit);
      }
      break;
    // case C1_J:
    //   break;
    // case C1_BEQZ:
    //   break;
    // case C1_BNEZ:
    //   break;
    default:
      std::printf("Illegal compressed funct3 C1\n");
      std::exit(EXIT_FAILURE);
      break;
    }
    CPRINT("C1 Instruction\n");
    break;

  case C2:
    switch (compressed_funct3) {
    case C2_LWSP:
      decode_compressed_lw(cpu, instruction, jit, sp,
                           extract_rd_rs2_p(instruction), "c.lwsp");
      return;
    case C2_SWSP:
      decode_compressed_sw(cpu, instruction, jit, extract_rd_rs2_p(instruction),
                           sp, "c.swsp");
      return;
    case C2_CR:
      decode_CR(cpu, instruction, jit);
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

inline auto
decode_compressed_lw(CPU &cpu, Instruction const instruction, C_GCCJIT &jit,
                     unsigned rs1, unsigned rd,
                     [[maybe_unused]] char const *func_str) -> void {

  auto const simm = sign_extend(extract_imm_CL(instruction), imm_width_CL);
  auto const memory_address = cpu.registers[rs1] + simm;

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    {} x{}, {}(x{})\n", cpu.pc,
                  instruction, func_str, rd, simm, rs1);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd != zero) {
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                width_word);
    jit_load(jit, cpu, rd, memory_address, 4, asm_string.c_str());
  } else {
    jit_nop(jit, cpu, "");
  }
  cpu.pc += 2;
}

inline auto
decode_compressed_sw(CPU &cpu, Instruction const instruction, C_GCCJIT &jit,
                     unsigned read_reg, unsigned mem_reg,
                     [[maybe_unused]] char const *func_str) -> void {
  // Compressed version switches rs1/rs2 for c.sw and c.swsp, so call rename
  // registers to read_reg, mem_reg
  auto const simm = sign_extend(extract_imm_CL(instruction), imm_width_CL);
  auto const memory_address = cpu.registers[mem_reg] + simm;

  std::memcpy(cpu.memory + memory_address, cpu.registers.data() + read_reg,
              width_word);

#ifdef PRINT_ASM
  auto const asm_string = std::format("0x{:08x}    0x{:04x}    {}\n", cpu.pc,
                                      instruction & 0xFFFF, func_str);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  jit_store(jit, cpu, read_reg, memory_address, 4, asm_string.c_str());
  cpu.pc += 2;
}

inline constexpr auto
decode_compressed_addi(CPU &cpu, [[maybe_unused]] Instruction const instruction,
                       C_GCCJIT &jit, unsigned const rd, unsigned const rs1,
                       uint32_t const simm,
                       [[maybe_unused]] char const *func_str) -> void {

#ifdef PRINT_ASM
  auto const asm_string = std::format(
      "0x{:08x}    0x{:04x}        {} x{}, x{}, {}\n", cpu.pc, instruction & 0xFFFF,
      func_str, rd, rs1, static_cast<int32_t>(simm));
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd != zero) {
    cpu.registers[rd] = rs1 + simm;
    jit_imm_binary_op(jit, cpu, rs1, simm, rd, GCC_JIT_BINARY_OP_PLUS, false,
                      "");
  } else {
    jit_nop(jit, cpu, "");
  }
  cpu.pc += 2;
}

inline constexpr auto decode_compressed_lui(CPU &cpu,
                                            Instruction const instruction,
                                            C_GCCJIT &jit) -> void {
  uint32_t const rd = extract_rd(instruction);
  uint32_t const imm = extract_imm_CI_CB_arith(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_CI_CB_arith);

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}    c.lui x{}, {}\n", cpu.pc,
                  instruction, rd, static_cast<int64_t>(simm) >> 12);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd != zero) {
    jit_static_assignment(jit, cpu, rd, simm, asm_string.c_str());
    cpu.registers[rd] = simm;
  } else {
    jit_nop(jit, cpu, asm_string.c_str());
  }
  cpu.pc += 2;
}

inline constexpr auto decode_CB_arith(CPU &cpu, Instruction const instruction,
                                      C_GCCJIT &jit) -> void {

  uint32_t const rd = extract_rd_rs2_p(instruction);
  // TODO: RV32: shamt MSB must be 0 (width of 5)
  uint32_t const imm = extract_imm_CI_CB_arith(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_CI_CB_arith);
  auto const funct2 = extract_funct2_CB_arith(instruction);

  static constexpr auto funct2_srli = 0b00;
  static constexpr auto funct2_srai = 0b01;
  static constexpr auto funct2_andi = 0b10;

  gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_RSHIFT;
  auto arith_shift = false;

  [[maybe_unused]] auto func_str = "";
  switch (funct2) {
  case funct2_srli:
    func_str = "srli";
    break;
  case funct2_srai:
    func_str = "srai";
    arith_shift = true;
    break;
  case funct2_andi:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    func_str = "andi";
    break;
  default:
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}    c.{} x{}, x{}, {}\n", cpu.pc,
                  instruction, func_str, rd, rd, static_cast<int64_t>(simm));
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd == zero) {
    jit_nop(jit, cpu, asm_string.c_str());
    cpu.pc += 2;
    return;
  }

  jit_imm_binary_op(jit, cpu, rd, simm, rd, bin_op, arith_shift,
                    asm_string.c_str());

  cpu.pc += 2;
}

inline constexpr auto decode_CS_arith(CPU &cpu, Instruction const instruction,
                                      C_GCCJIT &jit) -> void {

  uint32_t const rd = extract_rd_rs1_p(instruction);
  uint32_t const rs2 = extract_rd_rs2_p(instruction);
  auto const funct2 = extract_funct2_CS_arith(instruction);

  static constexpr auto funct2_sub = 0b00;
  static constexpr auto funct2_xor = 0b01;
  static constexpr auto funct2_or = 0b10;
  static constexpr auto funct2_and = 0b11;

  gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_MINUS;

  [[maybe_unused]] auto func_str = "";
  switch (funct2) {
  case funct2_sub:
    func_str = "sub";
    break;
  case funct2_xor:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_XOR;
    func_str = "xor";
    break;
  case funct2_or:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_OR;
    func_str = "or";
    break;
  case funct2_and:
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    func_str = "and";
    break;
  default:
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:04x}    c.{} x{}, x{}, x{}\n", cpu.pc,
                  instruction, func_str, rd, rd, rs2);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd == zero) {
    jit_nop(jit, cpu, asm_string.c_str());
    cpu.pc += 2;
    return;
  }

  jit_binary_op(jit, cpu, rd, rs2, rd, bin_op, false, asm_string.c_str());

  cpu.pc += 2;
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
    auto const asm_string =
        funct4_bit ? std::format("0x{:08x}    0x{:04x}    c.add {}, {}, {}\n",
                                 cpu.pc, instruction, rd_rs1, rd_rs1, rs2)
                   : std::format("0x{:08x}    0x{:04x}    c.mv {}, {}\n",
                                 cpu.pc, instruction, rd_rs1, rs2);
    cpu.registers[rd_rs1] =
        (cpu.registers[rd_rs1 * funct4_bit]) + cpu.registers[rs2];
    jit_binary_op(jit, cpu, rd_rs1 * funct4_bit, rs2, rd_rs1,
                  GCC_JIT_BINARY_OP_PLUS, false, asm_string.c_str());
  } else if (rd_rs1 != zero) {
// JR/JALR
#ifdef PRINT_ASM
    auto const asm_string =
        funct4_bit ? std::format("0x{:08x}    0x{:04x}    c.jalr {}, {}, 0",
                                 cpu.pc, instruction, ra, rd_rs1)
                   : std::format("0x{:08x}    0x{:04x}    c.jr {}, {}", cpu.pc,
                                 instruction, rd_rs1, rs2);
    std::printf("%s\n", asm_string.c_str());
#endif
    jit.done = jit.initialized;
    auto const link_pc = cpu.pc + 4;
    cpu.pc = cpu.registers[rd_rs1];
    cpu.registers[ra * funct4_bit] = link_pc;

  } else {
    // EBREAK
  }
}