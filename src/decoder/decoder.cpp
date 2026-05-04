#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <decoder/decoder.hpp>
#include <decoder/decoder_util.hpp>
#include <decoder/riscv.hpp>
#include <libgccjit.h>

// --- Private globals, enums, structs ---

static constexpr auto rd_low_bit = 7;
static constexpr auto rs1_low_bit = 15;
static constexpr auto rs2_low_bit = 20;
static constexpr auto register_index_width = 5;
static constexpr auto funct3_low_bit = 12;
static constexpr auto funct3_width = 3;
static constexpr auto funct7_low_bit = 25;
static constexpr auto funct7_width = 7;
static constexpr auto compressed_funct3_low_bit = 13;
static constexpr auto compressed_funct3_width = 3;

// Immediate widths
static constexpr auto imm_width_I = 12;
static constexpr auto imm_width_S = 12;
static constexpr auto imm_width_B = 13;
static constexpr auto imm_width_U = 20;
static constexpr auto imm_width_J = 21;

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html

static constexpr auto LOAD = 0b0000011;
static constexpr auto STORE = 0b0100011;
static constexpr auto MADD = 0b1000011;
static constexpr auto BRANCH = 0b1100011;

static constexpr auto LOAD_FP = 0b0000111;
static constexpr auto STORE_FP = 0b0100111;
static constexpr auto MSUB = 0b1000111;
static constexpr auto JALR = 0b1100111;

static constexpr auto CUSTOM_0 = 0b0001011;
static constexpr auto CUSTOM_1 = 0b0101011;
static constexpr auto NMSUB = 0b1001011;

static constexpr auto MISC_MEM = 0b0001111;
static constexpr auto AMO = 0b0101111;
static constexpr auto NMADD = 0b1001111;
static constexpr auto JAL = 0b1101111;

static constexpr auto OP_IMM = 0b0010011;
static constexpr auto OP = 0b0110011;
static constexpr auto OP_FP = 0b1010011;
static constexpr auto SYSTEM = 0b1110011;

static constexpr auto AUIPC = 0b0010111;
static constexpr auto LUI = 0b0110111;

static constexpr auto OP_IMM_32 = 0b0011011;
static constexpr auto OP_32 = 0b0111011;
static constexpr auto CUSTOM_2_OR_RV128 = 0b1011011;
static constexpr auto CUSTOM_3_OR_RV128 = 0b1111011;

// funct3 - OP
static constexpr auto funct3_add_sub = 0x0;
static constexpr auto funct3_xor = 0x4;
static constexpr auto funct3_or = 0x6;
static constexpr auto funct3_and = 0x7;
static constexpr auto funct3_sll = 0x1;
static constexpr auto funct3_srl_sra = 0x5;
static constexpr auto funct3_slt = 0x2;
static constexpr auto funct3_sltu = 0x3;

// funct7 - OP
static constexpr auto funct7_add = 0x00;
static constexpr auto funct7_sub = 0x20;
static constexpr auto funct7_srl = 0x00;
static constexpr auto funct7_sra = 0x20;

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
// rd == 2
static constexpr auto C1_ADDI16SP_LUI = 0b011;
static constexpr auto C1_SRLI = 0b100;
static constexpr auto C1_SRAI = 0b100;
static constexpr auto C1_ANDI = 0b100;
static constexpr auto C1_AND = 0b100;
static constexpr auto C1_OR = 0b100;
static constexpr auto C1_XOR = 0b100;
static constexpr auto C1_SUB = 0b100;
static constexpr auto C1_J = 0b101;
static constexpr auto C1_BEQZ = 0b110;
static constexpr auto C1_BNEZ = 0b111;

// Convenience suffixes
inline constexpr uint32_t operator""_u32(unsigned long long val) {
  return static_cast<uint32_t>(val);
}

inline constexpr uint64_t operator""_u64(unsigned long long val) {
  return static_cast<uint64_t>(val);
}

inline constexpr int32_t operator""_i32(unsigned long long val) {
  return static_cast<int32_t>(val);
}

inline constexpr int64_t operator""_i64(unsigned long long val) {
  return static_cast<int64_t>(val);
}

// --- Private function declarations ---

inline constexpr auto
get_CIW_imm_value(Instruction const instruction) -> uint32_t;

inline constexpr auto decode_compressed(CPU &cpu, Instruction const instruction,
                                        JIT &jit) -> void;

inline constexpr auto decode_OP(CPU &cpu, Instruction const instruction,
                                JIT &jit) -> void;

inline constexpr auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                                    JIT &jit) -> void;

inline constexpr auto decode_BRANCH(CPU &cpu,
                                    Instruction const instruction) -> void;

inline constexpr auto decode_JAL(CPU &cpu,
                                 Instruction const instruction) -> void;

inline constexpr auto decode_JALR(CPU &cpu,
                                  Instruction const instruction) -> void;

inline constexpr auto decode_LUI(CPU &cpu, Instruction const instruction,
                                 JIT &jit) -> void;

inline constexpr auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                                   JIT &jit) -> void;

inline constexpr auto decode_LOAD(CPU &cpu, Instruction const instruction,
                                  JIT &jit) -> void;

inline constexpr auto decode_STORE(CPU &cpu, Instruction const instruction,
                                   JIT &jit) -> void;

inline constexpr auto disas(Instruction const instruction) -> void;

// --- Public function definitions ---

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void {

  auto const opcode = extract_opcode(instruction);
  auto const is_compressed = (opcode & 0b11) != 0b11;
  // auto const compressed_instruction = extract_bits(instruction, 0, 16);

  // std::printf("0x%08lx    ", cpu.pc);

  static constexpr auto n_compressed_instruction_bytes = 2;

  if (is_compressed) {
    exit(EXIT_FAILURE);
    cpu.pc += n_compressed_instruction_bytes;
    return;
  }

  switch (opcode) {
  case OP:
    decode_OP(cpu, instruction, jit);
    return;

  case OP_IMM:
    decode_OP_IMM(cpu, instruction, jit);
    return;

  case LOAD:
    decode_LOAD(cpu, instruction, jit);
    return;

  case STORE:
    decode_STORE(cpu, instruction, jit);
    return;

  case LUI:
    decode_LUI(cpu, instruction, jit);
    break;

  case AUIPC:
    decode_AUIPC(cpu, instruction, jit);
    return;

  case JAL:
    decode_JAL(cpu, instruction);
    // JAL sets PC already, so return early
    return;

  case JALR:
    if (jit.initialized) {
      jit.done = true;
      jit.next_pc = cpu.pc;
    }
    decode_JALR(cpu, instruction);
    // JALR sets PC already, so return early
    return;

  case BRANCH:
    if (jit.initialized) {
      jit.done = true;
      jit.next_pc = cpu.pc;
    }
    decode_BRANCH(cpu, instruction);
    // Branch sets PC already, so return early
    return;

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
  case SYSTEM:
  case OP_IMM_32:
  case OP_32:
  case CUSTOM_2_OR_RV128:
  case CUSTOM_3_OR_RV128:
    // std::printf("Not implemented\n");
    cpu.pc += 4;
    return;

  default:
    // std::printf("Illegal Instruction: Invalid Opcode\n");
    exit(EXIT_FAILURE);
    break;
  }

  return;
}

// --- Private function definitions ---

inline constexpr auto
get_CIW_imm_value(uint32_t const instruction) -> uint32_t {
  uint32_t const CIW_imm8 = extract_bits(instruction, 5, 8);
  // Wiring: [5:4|9:6|2|3]
  return (extract_bits(CIW_imm8, 0, 1) << 3) |
         (extract_bits(CIW_imm8, 1, 1) << 2) |
         (extract_bits(CIW_imm8, 2, 4) << 6) |
         (extract_bits(CIW_imm8, 6, 2) << 4);
}

inline constexpr auto decode_compressed(CPU &cpu, Instruction const instruction,
                                        JIT &jit) -> void {

  auto const compressed_opcode = instruction & 0b11;
  auto const compressed_funct3 = extract_bits(instruction, 13, 3);

  // Upper: 12 .. 10, lower: 6 .. 5
  uint32_t const CL_CS_imm5 =
      extract_bits(instruction, 10, 3) << 2 | extract_bits(instruction, 5, 2);

  auto const CIW_imm_value = get_CIW_imm_value(instruction);

  // Check compressed opcode first
  // rd', rs1', rs2' only cover x8 - x15
  static constexpr auto compressed_register_offset = 8;
  // Short rd/rs2 and rd/rs1 in CIW, CL, and CS compressed instruction formats
  uint8_t const rd_rs2_p =
      extract_bits(instruction, 2, 3) + compressed_register_offset;
  uint8_t const rd_rs1_p =
      extract_bits(instruction, 7, 3) + compressed_register_offset;

  auto const rd_rs1 = extract_rd(instruction);

  switch (compressed_opcode) {
  case C0:
    switch (compressed_funct3) {
    case C0_LW:
      // std::printf("c.lw: rd' = x%u, rs1' = x%u, imm = %04x\n", rd_rs2_p,
      // rd_rs1_p, CL_CS_imm5);
      break;
    case C0_SW:
      // std::printf("c.sw: rs2' = x%2u, rs1' = x%2u, imm = %04x\n", rd_rs2_p,
      // rd_rs1_p, CL_CS_imm5);
      break;
    case C0_ADDI4SPN:
      // std::printf("c.addi4spn: rd' = x%2u, imm8 = %04u\n", rd_rs2_p,
      // CIW_imm_value);
      break;
    default:
      // std::printf("C0 Instruction\n");
      break;
    }
    break;
  case C1:
    switch (compressed_funct3) {
    case C1_ADDI_NOP:
      break;
    case C1_JAL:
      break;
    case C1_LI:
      break;
    case C1_ADDI16SP_LUI:
      if (rd_rs1 == zero) {
        // Illegal instruction
      } else if (rd_rs1 == sp) {
        // ADDI16SP
      } else {
        // LUI
      }
      break;
      // case C1_SRLI:
      //   break;
      // case C1_SRAI:
      //   break;
      // case C1_ANDI:
      //   break;
      // case C1_AND:
      //   break;
      // case C1_OR:
      //   break;
      // case C1_XOR:
      //   break;
      // case C1_SUB:
      //   break;
      // case C1_J:
      //   break;
      // case C1_BEQZ:
      //   break;
      // case C1_BNEZ:
      //   break;
    }
    // std::printf("C1 Instruction\n");
    break;
  case C2:
    // std::printf("C2 Instruction\n");
    break;
  // case CR:
  // case CI:
  // case CSS:
  // case CIW:
  // case CL:
  // case CS:
  // case CA:
  // case CB:
  // case CJ:
  default:
    // Uncompressed, do nothing
    break;
  }
}

inline constexpr auto decode_OP(CPU &cpu, Instruction const instruction,
                                JIT &jit) -> void {
  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  if (rd == 0) {
    return;
  }

  uint32_t const rs1 =
      extract_bits(instruction, rs1_low_bit, register_index_width);
  uint32_t const rs2 =
      extract_bits(instruction, rs2_low_bit, register_index_width);

  uint32_t const funct3 =
      extract_bits(instruction, funct3_low_bit, funct3_width);
  uint32_t const funct7 =
      extract_bits(instruction, funct7_low_bit, funct7_width);

  switch (funct3) {
  case funct3_add_sub:
    switch (funct7) {
    case funct7_add:
      // std::printf("add ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_PLUS);
      cpu.registers[rd] = cpu.registers[rs1] + cpu.registers[rs2];
      break;
    case funct7_sub:
      // std::printf("sub ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_MINUS);
      cpu.registers[rd] = cpu.registers[rs1] - cpu.registers[rs2];
      break;
    default:
      // std::printf("Illegal funct7 (add_sub)\n");
      exit(EXIT_FAILURE);
    }
    break;
  case funct3_xor:
    // std::printf("xor ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_XOR);
    cpu.registers[rd] = cpu.registers[rs1] ^ cpu.registers[rs2];
    break;
  case funct3_or:
    // std::printf("or ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_OR);
    cpu.registers[rd] = cpu.registers[rs1] | cpu.registers[rs2];
    break;
  case funct3_and:
    // std::printf("and ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_AND);
    cpu.registers[rd] = cpu.registers[rs1] & cpu.registers[rs2];
    break;
  case funct3_sll:
    // std::printf("sll ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_LSHIFT);
    cpu.registers[rd] = cpu.registers[rs1] << cpu.registers[rs2];
    break;
  case funct3_srl_sra:
    switch (funct7) {
    case funct7_srl:
      // std::printf("srl ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_RSHIFT);
      cpu.registers[rd] = cpu.registers[rs1] >> cpu.registers[rs2];
      break;
    case funct7_sra:
      // std::printf("sra ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_RSHIFT, true);
      cpu.registers[rd] =
          static_cast<int32_t>(cpu.registers[rs1]) >> cpu.registers[rs2];
      break;
    default:
      // std::printf("Illegal OP funct7\n");
      break;
    }
    break;
  case funct3_slt:
    // std::printf("slt ");
    jit_binary_cmp_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                      GCC_JIT_COMPARISON_LT, true);
    cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) <
                        static_cast<int32_t>(cpu.registers[rs2]);
    break;
  case funct3_sltu:
    // std::printf("sltu ");
    jit_binary_cmp_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                      GCC_JIT_COMPARISON_LT, false);
    cpu.registers[rd] = cpu.registers[rs1] < cpu.registers[rs2];
    break;
  default:
    // std::printf("Invalid OP funct3\n");
    exit(EXIT_FAILURE);
    break;
  }
  cpu.pc += 4;
  // std::printf("x%u, x%u, x%u\n", rd, rs1, rs2);
}

inline constexpr uint64_t sign_extend(uint64_t value, size_t width) {
  auto const shift = (sizeof(value) << 3) - width;
  return static_cast<int64_t>(value << shift) >> shift;
}

inline constexpr auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                                    JIT &jit) -> void {
  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint32_t const rs1 =
      extract_bits(instruction, rs1_low_bit, register_index_width);
  uint32_t const imm = extract_bits(instruction, 20, 12);
  uint32_t const simm = sign_extend(imm, 12);

  uint32_t const funct3 =
      extract_bits(instruction, funct3_low_bit, funct3_width);

  uint32_t const shamt = extract_bits(imm, 0, 5);
  uint32_t const shdiff = extract_bits(imm, 5, 7);
  static constexpr uint32_t shdiff_srl = 0x00;
  static constexpr uint32_t shdiff_sra = 0x20;

  switch (funct3) {
  case funct3_add_sub:
    // std::printf("addi ");
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_PLUS);
    cpu.registers[rd] = cpu.registers[rs1] + simm;
    break;
  case funct3_xor:
    // std::printf("xori ");
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_XOR);
    cpu.registers[rd] = cpu.registers[rs1] ^ simm;
    break;
  case funct3_or:
    // std::printf("ori ");
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_OR);
    cpu.registers[rd] = cpu.registers[rs1] | simm;
    break;
  case funct3_and:
    // std::printf("andi ");
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_AND);
    cpu.registers[rd] = cpu.registers[rs1] & simm;
    break;
  case funct3_sll:
    // std::printf("slli ");
    jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_LSHIFT);
    cpu.registers[rd] = cpu.registers[rs1] << shamt;
    break;
  case funct3_srl_sra:
    switch (shdiff) {
    case shdiff_srl:
      // std::printf("srli ");
      jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                        GCC_JIT_BINARY_OP_RSHIFT);
      cpu.registers[rd] = cpu.registers[rs1] >> shamt;
      break;
    case shdiff_sra:
      // std::printf("srai ");
      jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                        GCC_JIT_BINARY_OP_RSHIFT, true);
      cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) >> shamt;
      break;
    default:
      // std::printf("Illegal OP_IMM funct7\n");
      break;
    }
    break;
  case funct3_slt:
    // std::printf("slti ");
    jit_imm_binary_cmp_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                          GCC_JIT_COMPARISON_LT, true);
    break;
  case funct3_sltu:
    // std::printf("sltiu ");
    jit_imm_binary_cmp_op(cpu.registers, rs1, imm, rd, cpu.pc, jit,
                          GCC_JIT_COMPARISON_LT, false);
    break;
  default:
    // std::printf("Invalid OP_IMM funct3\n");
    exit(EXIT_FAILURE);
    break;
  }

  // std::printf("x%u, x%u, %li\n", rd, rs1, static_cast<int64_t>(simm));
  cpu.pc += 4;
}

inline constexpr auto decode_BRANCH(CPU &cpu,
                                    uint32_t const instruction) -> void {
  uint32_t const rs1 =
      extract_bits(instruction, rs1_low_bit, register_index_width);
  uint32_t const rs2 =
      extract_bits(instruction, rs2_low_bit, register_index_width);

  uint64_t const imm_10_5 = extract_bits(instruction, 25, 6);
  uint64_t const imm_4_1 = extract_bits(instruction, 8, 4);
  uint64_t const imm_11 = extract_bits(instruction, 7, 1);
  uint64_t const imm_12 = extract_bits(instruction, 31, 1);
  uint64_t const imm =
      (imm_4_1 << 1) | (imm_10_5 << 5) | (imm_11 << 11) | (imm_12 << 12);
  uint64_t const simm = sign_extend(imm, 13);

  uint32_t const funct3 =
      extract_bits(instruction, funct3_low_bit, funct3_width);

  static constexpr auto funct3_beq = 0x0;
  static constexpr auto funct3_bne = 0x1;
  static constexpr auto funct3_blt = 0x4;
  static constexpr auto funct3_bge = 0x5;
  static constexpr auto funct3_bltu = 0x6;
  static constexpr auto funct3_bgeu = 0x7;
  auto take_branch = false;

  switch (funct3) {
  case funct3_beq:
    // std::printf("beq ");
    take_branch = (cpu.registers[rs1] == cpu.registers[rs2]);
    break;
  case funct3_bne:
    // std::printf("bne ");
    take_branch = (cpu.registers[rs1] != cpu.registers[rs2]);
    break;
  case funct3_blt:
    // std::printf("blt ");
    take_branch = (static_cast<int32_t>(cpu.registers[rs1]) <
                   static_cast<int32_t>(cpu.registers[rs2]));
    break;
  case funct3_bge:
    // std::printf("bge ");
    take_branch = (static_cast<int32_t>(cpu.registers[rs1]) >=
                   static_cast<int32_t>(cpu.registers[rs2]));
    break;
  case funct3_bltu:
    // std::printf("bltu ");
    take_branch = (cpu.registers[rs1] < cpu.registers[rs2]);
    break;
  case funct3_bgeu:
    // std::printf("bgeu ");
    take_branch = (cpu.registers[rs1] >= cpu.registers[rs2]);
    break;

  default:
    // std::printf("Invalid BRANCH funct3\n");
    exit(EXIT_FAILURE);
    break;
  }

  cpu.pc = take_branch ? cpu.pc + simm : cpu.pc + 4;
  // std::printf("x%u, x%u %s -> %lx\n", rs1, rs2,
  // take_branch ? "taken" : "not taken", cpu.pc);
}

inline constexpr auto decode_JAL(CPU &cpu,
                                 Instruction const instruction) -> void {

  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint64_t const simm = sign_extend(extract_imm_J(instruction), imm_width_J);

  // std::printf("jal x%u, %lx\n", rd, cpu.pc + simm);
  cpu.registers[rd] = cpu.pc + 4;
  cpu.pc += simm;
}

inline constexpr auto decode_JALR(CPU &cpu,
                                  Instruction const instruction) -> void {
  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint32_t const rs1 =
      extract_bits(instruction, rs1_low_bit, register_index_width);
  uint32_t const imm = extract_bits(instruction, 20, 12);
  uint64_t const simm = sign_extend(imm, 12);

  auto const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_jalr = 0x0;
  switch (funct3) {
  case funct3_jalr:
    cpu.registers[rd] = cpu.pc + 4;
    cpu.pc = cpu.registers[rs1] + simm;
    // std::printf("jalr x%u, x%u, %lx\n", rd, rs1, cpu.pc);
    break;
  default:
    // std::printf("Illegal funct3 (JALR)\n");
    exit(EXIT_FAILURE);
    break;
  }
}

inline constexpr auto decode_LUI(CPU &cpu, Instruction const instruction,
                                 JIT &jit) -> void {
  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint32_t const imm = extract_bits(instruction, 12, imm_width_U) << 12;
  uint64_t const simm = sign_extend(imm, 32);
  // std::printf("lui x%u, %li\n", rd, static_cast<int64_t>(simm) >> 12);
  jit_static_assignment(cpu.registers, rd, simm, cpu.pc, jit);
  cpu.registers[rd] = simm;
  cpu.pc += 4;
}

inline constexpr auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                                   JIT &jit) -> void {
  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint32_t const imm = extract_bits(instruction, 12, imm_width_U) << 12;
  uint64_t const simm = sign_extend(imm, 32);
  // std::printf("auipc x%u, %li\n", rd, static_cast<int64_t>(simm) >> 12);
  jit_static_assignment(cpu.registers, rd, cpu.pc + simm, cpu.pc, jit);
  cpu.registers[rd] = cpu.pc + simm;
  cpu.pc += 4;
}

inline constexpr auto decode_LOAD(CPU &cpu, Instruction const instruction,
                                  JIT &jit) -> void {
  auto const rd = extract_rd(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const imm = extract_bits(instruction, 20, 12);
  auto const simm = sign_extend(imm, 12);
  auto const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_lb = 0x0;
  static constexpr auto funct3_lh = 0x1;
  static constexpr auto funct3_lw = 0x2;
  static constexpr auto funct3_lbu = 0x4;
  static constexpr auto funct3_lhu = 0x5;

  auto const memory_address = cpu.registers[rs1] + simm;
  auto const load_width = 1U << (funct3 & 0b11);

  if ((memory_address + load_width - 1) >= cpu.memory_size) {
    // std::printf("Out of bounds memory access (load): 0x%lx\n",
    // memory_address); exit(EXIT_FAILURE);
  }

  cpu.registers[rd] = 0;

  switch (funct3) {
  case funct3_lb:
    // std::printf("lb ");
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], 8);
    break;
  case funct3_lh:
    // std::printf("lh ");
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], 16);
    break;
  case funct3_lw:
    // std::printf("lw ");
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], 32);
    break;
  case funct3_lbu:
    // std::printf("lbu ");
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    break;
  case funct3_lhu:
    // std::printf("lhu ");
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    break;
  default:
    // std::printf("Illegal funct3 (LOAD)\n");
    exit(EXIT_FAILURE);
  }

  jit_load(cpu.registers, cpu.memory, rd, memory_address, load_width, cpu.pc,
           jit);

  // std::printf("x%u, %li(x%u)\n", rd, simm, rs1);
  cpu.pc += 4;
}

inline constexpr auto decode_STORE(CPU &cpu, Instruction const instruction,
                                   JIT &jit) -> void {

  auto const funct3 = extract_funct3(instruction);
  auto const rs1 = extract_rs1(instruction);
  auto const rs2 = extract_rs2(instruction);

  static constexpr auto funct3_sb = 0x0;
  static constexpr auto funct3_sh = 0x1;
  static constexpr auto funct3_sw = 0x2;

  auto const imm = extract_imm_S(instruction);
  auto const simm = sign_extend(imm, imm_width_S);

  auto const memory_address = cpu.registers[rs1] + simm;
  auto const store_width = 1U << (funct3 & 0b11);

  if ((memory_address + store_width - 1) >= cpu.memory_size) {
    // std::printf("Out of bounds memory access (store)\n");
    // exit(EXIT_FAILURE);
  }
  switch (funct3) {
  case funct3_sb:
    // std::printf("sb ");
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 1);
    break;
  case funct3_sh:
    // std::printf("sh ");
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 2);
    break;
  case funct3_sw:
    // std::printf("sw ");
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 4);
    break;
  default:
    // std::printf("Illegal funct3 (LOAD)\n");
    exit(EXIT_FAILURE);
  }
  jit_store(cpu.registers, cpu.memory, rs2, memory_address, store_width, cpu.pc,
            jit);
  // std::printf("x%u, %li(x%u)\n", rs2, simm, rs1);
  cpu.pc += 4;
}
