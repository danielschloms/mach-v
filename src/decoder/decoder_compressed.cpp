#include <cstdio>
#include <decoder/decoder.hpp>
#include <decoder/decoder_util.hpp>
#include <decoder/riscv.hpp>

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

// --- Private function declarations --

inline auto decode_compressed_lw(CPU &cpu, Instruction const instruction,
                                 JIT &jit, unsigned rs1, unsigned rd) -> void;

inline auto decode_compressed_sw(CPU &cpu, Instruction const instruction,
                                 JIT &jit, unsigned rs1, unsigned rs2) -> void;

inline constexpr auto decode_compressed_addi(CPU &cpu, JIT &jit, unsigned rd,
                                             unsigned rs1,
                                             uint32_t imm) -> void;

// --- Public function definitions

auto decode_compressed(CPU &cpu, Instruction const instruction,
                       JIT &jit) -> void {

  auto const compressed_opcode = instruction & 0b11;
  auto const compressed_funct3 = extract_funct3_compressed(instruction);
  auto const rd_rs1 = extract_rd(instruction);

  switch (compressed_opcode) {
  case C0:
    switch (compressed_funct3) {
    case C0_LW:
      decode_compressed_lw(cpu, instruction, jit, extract_rs1_p(instruction),
                           extract_rd_rs2_p(instruction));
      return;
    case C0_SW:
      decode_compressed_sw(cpu, instruction, jit, extract_rs1_p(instruction),
                           extract_rd_rs2_p(instruction));
      return;
    case C0_ADDI4SPN:
      decode_compressed_addi(
          cpu, jit, sp, sp,
          sign_extend(extract_imm_CIW(instruction), imm_width_CIW));
      return;
    default:
      break;
    }
    break;

  case C1:
    switch (compressed_funct3) {
    case C1_ADDI_NOP:
      decode_compressed_addi(
          cpu, jit, extract_rd(instruction), extract_rd(instruction),
          sign_extend(extract_imm_CI(instruction), imm_width_CI));
      return;
    case C1_JAL:
      break;
    case C1_LI:
      decode_compressed_addi(
          cpu, jit, extract_rd(instruction), zero,
          sign_extend(extract_imm_CI(instruction), imm_width_CI));
      return;
    case C1_ADDI16SP_LUI:
      if (rd_rs1 == zero) {
        // Illegal instruction
        std::printf("Illegal rd for C.LUI/C.ADDI16SP\n");
      } else if (rd_rs1 == sp) {
        // CONTINUE HERE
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
    CPRINT("C1 Instruction\n");
    break;

  case C2:
    switch (compressed_funct3) {
    case C2_LWSP:
      return;
    case C2_SWSP:
      return;
    default:
      break;
    }

  default:
    break;
  }
}

// --- Private function definitions ---

inline auto decode_compressed_lw(CPU &cpu, Instruction const instruction,
                                 JIT &jit, unsigned rs1, unsigned rd) -> void {
  if (rd != zero) {
    auto const simm = sign_extend(extract_imm_CL(instruction), imm_width_CL);
    auto const memory_address = cpu.registers[rs1] + simm;
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                width_word);
    jit_load(cpu.registers, cpu.memory, rd, memory_address, 4, cpu.pc, jit);
  } else {
    jit_nop(cpu.pc, jit);
  }
  cpu.pc += 2;
}

inline auto decode_compressed_sw(CPU &cpu, Instruction const instruction,
                                 JIT &jit, unsigned rs1, unsigned rs2) -> void {
  auto const simm = sign_extend(extract_imm_CL(instruction), imm_width_CL);
  auto const memory_address = cpu.registers[rs2] + simm;

  std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs1,
              width_word);

  // Compressed version switches rs1/rs2
  jit_store(cpu.registers, cpu.memory, rs1, memory_address, 4, cpu.pc, jit);
  cpu.pc += 2;
}

inline constexpr auto decode_compressed_addi(CPU &cpu, JIT &jit, unsigned rd,
                                             unsigned rs1,
                                             uint32_t simm) -> void {
  if (rd != zero) {
    cpu.registers[rd] = rs1 + simm;
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit,
                      GCC_JIT_BINARY_OP_PLUS);
  } else {
    jit_nop(cpu.pc, jit);
  }
  cpu.pc += 2;
}