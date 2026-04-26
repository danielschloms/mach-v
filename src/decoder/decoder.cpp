#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <decoder/decoder.hpp>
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
// --- Private function declarations ---

inline constexpr auto ones_mask(unsigned const low_bit,
                                unsigned const width) -> uint32_t;

inline constexpr auto extract_bits(uint32_t value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t;

inline constexpr auto get_CIW_imm_value(uint32_t const instruction) -> uint32_t;

inline constexpr auto decode_OP(CPU &cpu, Instruction const instruction,
                                JIT &jit) -> void;

inline constexpr auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                                    JIT &jit) -> void;

inline constexpr auto decode_BRANCH(CPU &cpu,
                                    Instruction const instruction) -> void;

// --- Public function definitions ---

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void {

  /*
  R : [] [14..12: funct3] [11..7: rd] [6..0: Opcode]
  I : [31..20: imm[11..0]] []
  S
  B
  U
  J
  */

  // TODO: recognize compressed instructions
  // std::print("0x{:0>8x} ", instruction);

  auto const opcode = instruction & ones_mask(0, 7);
  auto const compressed_opcode = instruction & 0b11;
  auto const is_compressed = (opcode & 0b11) != 0b11;
  auto const compressed_instruction = extract_bits(instruction, 0, 16);

  std::printf("0x%08lx    ", cpu.pc);

  // if (is_compressed) {
  //   std::printf("0x%04x:         ", compressed_instruction);
  // } else {
  //   std::printf("0x%08x:     ", instruction);
  // }

  static constexpr auto n_compressed_instruction_bytes = 2;
  static constexpr auto n_regular_instruction_bytes = 4;

  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  // uint32_t const rs1 =
  //     extract_bits(instruction, rs1_low_bit, register_index_width);
  // uint32_t const rs2 =
  //     extract_bits(instruction, rs2_low_bit, register_index_width);
  //
  uint32_t const U_format_immediate = extract_bits(instruction, 12, 20) << 12;
  uint8_t const compressed_funct3 = extract_bits(instruction, 13, 3);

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
  switch (compressed_opcode) {
  case C0:
    switch (compressed_funct3) {
    case C0_LW:
      std::printf("c.lw: rd' = x%u, rs1' = x%u, imm = %04x\n", rd_rs2_p,
                  rd_rs1_p, CL_CS_imm5);
      break;
    case C0_SW:
      std::printf("c.sw: rs2' = x%2u, rs1' = x%2u, imm = %04x\n", rd_rs2_p,
                  rd_rs1_p, CL_CS_imm5);
      break;
    case C0_ADDI4SPN:
      std::printf("c.addi4spn: rd' = x%2u, imm8 = %04u\n", rd_rs2_p,
                  CIW_imm_value);
      break;
    default:
      std::printf("C0 Instruction\n");
      break;
    }
    break;
  case C1:
    std::printf("C1 Instruction\n");
    break;
  case C2:
    std::printf("C2 Instruction\n");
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

  if (is_compressed) {
    cpu.pc += n_compressed_instruction_bytes;
    return;
  }

  switch (opcode) {
  // I-Format
  case OP_IMM:
    decode_OP_IMM(cpu, instruction, jit);
    break;
  case LOAD:
    std::printf("I: rd: x%u\n", rd);
    break;

  // U-Format
  case LUI:
    std::printf("lui: rd = x%u, imm = %u\n", rd, U_format_immediate << 12);
    break;
  case AUIPC:
    std::printf("auipc: rd = x%u, imm = %u\n", rd, U_format_immediate << 12);
    cpu.registers[rd] = cpu.pc + (U_format_immediate << 12);
    break;

  // R-Format:
  case OP:
    decode_OP(cpu, instruction, jit);
    break;

  // S-Format:
  case STORE:
    std::printf("store\n");
    break;

  case JAL:
    std::printf("jal\n");
    break;

  // Not implemented
  case BRANCH:
    if (jit.initialized) {
      jit.done = true;
      jit.next_pc = cpu.pc;
    }
    decode_BRANCH(cpu, instruction);
    return;
  case MADD:
  case LOAD_FP:
  case STORE_FP:
  case MSUB:
  case JALR:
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
    std::printf("Not implemented\n");
    break;

  default:
    std::printf("Illegal Instruction: Invalid Opcode\n");
    exit(EXIT_FAILURE);
    break;
  }
  cpu.pc += n_regular_instruction_bytes;
  return;
}

// --- Private function definitions ---

inline constexpr auto ones_mask(unsigned const low_bit,
                                unsigned const width) -> uint32_t {
  return ((1 << width) - 1) << low_bit;
}

inline constexpr auto extract_bits(uint32_t const value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t {
  return (value >> low_bit) & ((1 << width) - 1);
}

inline constexpr auto
get_CIW_imm_value(uint32_t const instruction) -> uint32_t {
  uint32_t const CIW_imm8 = extract_bits(instruction, 5, 8);
  // Wiring: [5:4|9:6|2|3]
  return (extract_bits(CIW_imm8, 0, 1) << 3) |
         (extract_bits(CIW_imm8, 1, 1) << 2) |
         (extract_bits(CIW_imm8, 2, 4) << 6) |
         (extract_bits(CIW_imm8, 6, 2) << 4);
}

inline constexpr auto decode_OP(CPU &cpu, uint32_t const instruction,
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
      std::printf("add ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_PLUS);
      cpu.registers[rd] = cpu.registers[rs1] + cpu.registers[rs2];
      break;
    case funct7_sub:
      std::printf("sub ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_MINUS);
      cpu.registers[rd] = cpu.registers[rs1] - cpu.registers[rs2];
      break;
    default:
      std::printf("Illegal funct7 (add_sub)\n");
      exit(EXIT_FAILURE);
    }
    break;
  case funct3_xor:
    std::printf("xor ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_XOR);
    cpu.registers[rd] = cpu.registers[rs1] ^ cpu.registers[rs2];
    break;
  case funct3_or:
    std::printf("or ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_OR);
    cpu.registers[rd] = cpu.registers[rs1] | cpu.registers[rs2];
    break;
  case funct3_and:
    std::printf("and ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_BITWISE_AND);
    cpu.registers[rd] = cpu.registers[rs1] & cpu.registers[rs2];
    break;
  case funct3_sll:
    std::printf("sll ");
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                  GCC_JIT_BINARY_OP_LSHIFT);
    cpu.registers[rd] = cpu.registers[rs1] << cpu.registers[rs2];
    break;
  case funct3_srl_sra:
    switch (funct7) {
    case funct7_srl:
      std::printf("srl ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_RSHIFT);
      cpu.registers[rd] = cpu.registers[rs1] >> cpu.registers[rs2];
      break;
    case funct7_sra:
      std::printf("sra ");
      jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                    GCC_JIT_BINARY_OP_RSHIFT, true);
      cpu.registers[rd] =
          static_cast<int32_t>(cpu.registers[rs1]) >> cpu.registers[rs2];
      break;
    default:
      std::printf("Illegal OP funct7\n");
      break;
    }
    break;
  case funct3_slt:
    std::printf("slt ");
    // jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
    //               GCC_JIT_BINARY_OP_LSHIFT);
    cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) <
                        static_cast<int32_t>(cpu.registers[rs2]);
    break;
  case funct3_sltu:
    std::printf("sltu ");
    cpu.registers[rd] = cpu.registers[rs1] < cpu.registers[rs2];
    break;
  default:
    std::printf("Invalid OP funct3\n");
    exit(EXIT_FAILURE);
    break;
  }
  std::printf("x%u, x%u, x%u\n", rd, rs1, rs2);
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
  uint32_t const imm12 = extract_bits(instruction, 20, 12);
  uint32_t const simm12 = sign_extend(imm12, 12);

  uint32_t const funct3 =
      extract_bits(instruction, funct3_low_bit, funct3_width);

  uint32_t shamt = extract_bits(imm12, 0, 5);
  uint32_t shdiff = extract_bits(imm12, 5, 7);
  static constexpr uint32_t shdiff_srl = 0x00;
  static constexpr uint32_t shdiff_sra = 0x20;

  switch (funct3) {
  case funct3_add_sub:
    std::printf("addi ");
    jit_imm_binary_op(cpu.registers, rs1, simm12, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_PLUS);
    cpu.registers[rd] = cpu.registers[rs1] + simm12;
    break;
  case funct3_xor:
    std::printf("xori ");
    jit_imm_binary_op(cpu.registers, rs1, simm12, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_XOR);
    cpu.registers[rd] = cpu.registers[rs1] ^ simm12;
    break;
  case funct3_or:
    std::printf("ori ");
    jit_imm_binary_op(cpu.registers, rs1, simm12, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_OR);
    cpu.registers[rd] = cpu.registers[rs1] | simm12;
    break;
  case funct3_and:
    std::printf("andi ");
    jit_imm_binary_op(cpu.registers, rs1, simm12, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_BITWISE_AND);
    cpu.registers[rd] = cpu.registers[rs1] & simm12;
    break;
  case funct3_sll:
    std::printf("slli ");
    jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_LSHIFT);
    cpu.registers[rd] = cpu.registers[rs1] << shamt;
    break;
  case funct3_srl_sra:
    switch (shdiff) {
    case shdiff_srl:
      std::printf("srli ");
      jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                        GCC_JIT_BINARY_OP_RSHIFT);
      cpu.registers[rd] = cpu.registers[rs1] >> shamt;
      break;
    case shdiff_sra:
      std::printf("srai ");
      jit_imm_binary_op(cpu.registers, rs1, shamt, rd, cpu.pc, jit,
                        GCC_JIT_BINARY_OP_RSHIFT, true);
      cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) >> shamt;
      break;
    default:
      std::printf("Illegal OP_IMM funct7\n");
      break;
    }
    break;
  case funct3_slt:
    std::printf("slti ");
    break;
  case funct3_sltu:
    std::printf("sltiu ");
    break;
  default:
    std::printf("Invalid OP_IMM funct3\n");
    exit(EXIT_FAILURE);
    break;
  }

  std::printf("x%u, x%u, %i\n", rd, rs1, simm12);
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
    take_branch = (cpu.registers[rs1] == cpu.registers[rs2]);
    break;
  case funct3_bne:
    std::printf("bne ");
    take_branch = (cpu.registers[rs1] != cpu.registers[rs2]);
    break;
  case funct3_blt:
    break;
  case funct3_bge:
    break;
  case funct3_bltu:
    take_branch = (cpu.registers[rs1] < cpu.registers[rs2]);
    break;
  case funct3_bgeu:
    take_branch = (cpu.registers[rs1] >= cpu.registers[rs2]);
    break;

  default:
    std::printf("Invalid BRANCH funct3\n");
    exit(EXIT_FAILURE);
    break;
  }

  cpu.pc = take_branch ? cpu.pc + simm : cpu.pc + 4;
  std::printf("x%u, x%u %s -> %lx\n", rs1, rs2,
              take_branch ? "taken" : "not taken", cpu.pc);
}
