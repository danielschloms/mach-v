#include "jit/c_gccjit.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <decoder/decoder.hpp>
#include <decoder/decoder_compressed.hpp>
#include <decoder/decoder_util.hpp>
#include <decoder/riscv.hpp>
#include <format>
#include <libgccjit.h>
#include <string>
#include <string_view>
#include <utility/utility.hpp>

// --- Private globals ---

// Opcodes
// https://docs.riscv.org/reference/isa/unpriv/rv-32-64g.html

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

// --- Private function declarations ---

// These are JIT-compiled

auto decode_OP(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] C_GCCJIT &jit) -> void;

auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] C_GCCJIT &jit) -> void;

auto decode_LUI(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] C_GCCJIT &jit) -> void;

auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] C_GCCJIT &jit) -> void;

auto decode_LOAD(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] C_GCCJIT &jit) -> void;

auto decode_STORE(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] C_GCCJIT &jit) -> void;

// These are not JIT-compiled, finish the current JIT-Block, and start a new one

auto decode_JAL(CPU &cpu, Instruction const instruction) -> void;

auto decode_JALR(CPU &cpu, Instruction const instruction) -> void;

auto decode_BRANCH(CPU &cpu, Instruction const instruction) -> void;

// --- Public function definitions ---

auto decode(CPU &cpu, Instruction const instruction,
            [[maybe_unused]] C_GCCJIT &jit) -> void {

  auto const opcode = extract_opcode(instruction);
  auto const is_compressed = (opcode & 0b11) != 0b11;

  if (is_compressed) {
    decode_compressed(cpu, instruction, jit);
    return;
  }

#define DECODE_CASE(opcode, func)                                              \
  case opcode:                                                                 \
    func(cpu, instruction, jit);                                               \
    return;

#define DECODE_CASE_NEW_IBLOCK(opcode, func)                                   \
  case opcode:                                                                 \
    if (jit.initialized) {                                                     \
      jit.done = true;                                                         \
      jit.next_pc = cpu.pc;                                                    \
    }                                                                          \
    func(cpu, instruction);                                                    \
    return;

  switch (opcode) {
    DECODE_CASE(OP, decode_OP)
    DECODE_CASE(OP_IMM, decode_OP_IMM)
    DECODE_CASE(LOAD, decode_LOAD)
    DECODE_CASE(STORE, decode_STORE)
    DECODE_CASE(LUI, decode_LUI)
    DECODE_CASE(AUIPC, decode_AUIPC)

    DECODE_CASE_NEW_IBLOCK(JAL, decode_JAL)
    DECODE_CASE_NEW_IBLOCK(JALR, decode_JALR)
    DECODE_CASE_NEW_IBLOCK(BRANCH, decode_BRANCH)

  // Not implemented
  case SYSTEM:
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
    CPRINT("Not implemented\n");
    cpu.pc += 4;
    return;

  default:
    CPRINT("Illegal Instruction: Invalid Opcode\n");
    std::exit(EXIT_FAILURE);
    break;
  }
}

// --- Private function definitions ---

auto decode_OP(CPU &cpu, Instruction const instruction,
               [[maybe_unused]] C_GCCJIT &jit) -> void {
  uint32_t const rd = extract_rd(instruction);

  // Maybe provide a fast path for nop when not printing ASM

  uint32_t const rs1 = extract_rs1(instruction);
  uint32_t const rs2 = extract_rs2(instruction);

  uint32_t const funct3 = extract_funct3(instruction);
  uint32_t const funct7 = extract_funct7(instruction);

  [[maybe_unused]] auto func_str = "";
  [[maybe_unused]] bool is_cmp_op = false;
  [[maybe_unused]] bool is_signed = false;
  [[maybe_unused]] bool arith_shift = false;
  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_PLUS;

  switch (funct3) {
  case funct3_add_sub:
    switch (funct7) {
    case funct7_add:
      func_str = "add";
      cpu.registers[rd] = cpu.registers[rs1] + cpu.registers[rs2];
      break;
    case funct7_sub:
      func_str = "sub";
      bin_op = GCC_JIT_BINARY_OP_MINUS;
      cpu.registers[rd] = cpu.registers[rs1] - cpu.registers[rs2];
      break;
    default:
      CPRINT("Illegal funct7 (add_sub)\n");
      std::exit(EXIT_FAILURE);
    }
    break;
  case funct3_xor:
    func_str = "xor";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_XOR;
    cpu.registers[rd] = cpu.registers[rs1] ^ cpu.registers[rs2];
    break;
  case funct3_or:
    func_str = "or";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_OR;
    cpu.registers[rd] = cpu.registers[rs1] | cpu.registers[rs2];
    break;
  case funct3_and:
    func_str = "and";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    cpu.registers[rd] = cpu.registers[rs1] & cpu.registers[rs2];
    break;
  case funct3_sll:
    func_str = "sll";
    bin_op = GCC_JIT_BINARY_OP_LSHIFT;
    cpu.registers[rd] = cpu.registers[rs1] << cpu.registers[rs2];
    break;
  case funct3_srl_sra:
    switch (funct7) {
    case funct7_srl:
      func_str = "srl";
      bin_op = GCC_JIT_BINARY_OP_RSHIFT;
      cpu.registers[rd] = cpu.registers[rs1] >> cpu.registers[rs2];
      break;
    case funct7_sra:
      func_str = "sra";
      bin_op = GCC_JIT_BINARY_OP_RSHIFT;
      arith_shift = true;
      cpu.registers[rd] =
          static_cast<int32_t>(cpu.registers[rs1]) >> cpu.registers[rs2];
      break;
    default:
      CPRINT("Illegal OP funct7\n");
      break;
    }
    break;
  case funct3_slt:
    func_str = "slt";
    is_cmp_op = true;
    is_signed = true;
    cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) <
                        static_cast<int32_t>(cpu.registers[rs2]);
    break;
  case funct3_sltu:
    func_str = "sltu";
    is_cmp_op = true;
    cpu.registers[rd] = cpu.registers[rs1] < cpu.registers[rs2];
    break;
  default:
    CPRINT("Invalid OP funct3\n");
    std::exit(EXIT_FAILURE);
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    {} x{}, x{}, x{}\n", cpu.pc,
                  instruction, func_str, rd, rs1, rs2);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(cpu.pc, jit, asm_string.c_str());
    cpu.pc += 4;
    return;
  }
  if (is_cmp_op) {
    jit_binary_cmp_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit,
                      GCC_JIT_COMPARISON_LT, is_signed, asm_string.c_str());
  } else {
    jit_binary_op(cpu.registers, rs1, rs2, rd, cpu.pc, jit, bin_op, arith_shift,
                  asm_string.c_str());
  }
#endif

  cpu.pc += 4;
}

auto decode_OP_IMM(CPU &cpu, Instruction const instruction,
                   [[maybe_unused]] C_GCCJIT &jit) -> void {

  uint32_t const rd = extract_rd(instruction);
  uint32_t const rs1 = extract_rs1(instruction);
  uint32_t const imm = extract_imm_I(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_I);

  uint32_t const funct3 = extract_funct3(instruction);

  uint32_t const shamt = extract_bits(imm, 0, 5);
  uint32_t const shdiff = extract_bits(imm, 5, 7);
  static constexpr uint32_t shdiff_srl = 0x00;
  static constexpr uint32_t shdiff_sra = 0x20;

  [[maybe_unused]] auto func_str = "";
  [[maybe_unused]] bool is_cmp_op = false;
  [[maybe_unused]] bool is_signed = false;
  [[maybe_unused]] bool arith_shift = false;
  [[maybe_unused]] gcc_jit_binary_op bin_op = GCC_JIT_BINARY_OP_PLUS;

  switch (funct3) {
  case funct3_add_sub:
    func_str = "addi";
    cpu.registers[rd] = cpu.registers[rs1] + simm;
    break;
  case funct3_xor:
    func_str = "xori";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_XOR;
    cpu.registers[rd] = cpu.registers[rs1] ^ simm;
    break;
  case funct3_or:
    func_str = "ori";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_OR;
    cpu.registers[rd] = cpu.registers[rs1] | simm;
    break;
  case funct3_and:
    func_str = "andi";
    bin_op = GCC_JIT_BINARY_OP_BITWISE_AND;
    cpu.registers[rd] = cpu.registers[rs1] & simm;
    break;
  case funct3_sll:
    func_str = "slli";
    bin_op = GCC_JIT_BINARY_OP_LSHIFT;
    cpu.registers[rd] = cpu.registers[rs1] << shamt;
    break;
  case funct3_srl_sra:
    bin_op = GCC_JIT_BINARY_OP_RSHIFT;
    switch (shdiff) {
    case shdiff_srl:
      func_str = "srli";
      cpu.registers[rd] = cpu.registers[rs1] >> shamt;
      break;
    case shdiff_sra:
      func_str = "srai";
      arith_shift = true;
      cpu.registers[rd] = static_cast<int32_t>(cpu.registers[rs1]) >> shamt;
      break;
    default:
      CPRINT("Illegal OP_IMM funct7\n");
      break;
    }
    break;
  case funct3_slt:
    func_str = "slti";
    is_cmp_op = true;
    is_signed = true;
    break;
  case funct3_sltu:
    func_str = "sltiu";
    is_cmp_op = true;
    break;
  default:
    CPRINT("Invalid OP_IMM funct3\n");
    std::exit(EXIT_FAILURE);
    break;
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    {} x{}, x{}, {}\n", cpu.pc,
                  instruction, func_str, rd, rs1, static_cast<int64_t>(simm));
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

#ifndef INTERPRETED
  if (rd == zero) {
    jit_nop(cpu.pc, jit, asm_string.c_str());
    cpu.pc += 4;
    return;
  }
  if (is_cmp_op) {
    jit_imm_binary_cmp_op(cpu.registers, rs1, imm, rd, cpu.pc, jit,
                          GCC_JIT_COMPARISON_LT, is_signed, asm_string.c_str());
  } else {
    jit_imm_binary_op(cpu.registers, rs1, simm, rd, cpu.pc, jit, bin_op,
                      arith_shift, asm_string.c_str());
  }
#endif

  cpu.pc += 4;
}

auto decode_BRANCH(CPU &cpu, uint32_t const instruction) -> void {

  uint32_t const rs1 = extract_rs1(instruction);
  uint32_t const rs2 = extract_rs2(instruction);
  uint64_t const simm = sign_extend(extract_imm_B(instruction), imm_width_B);
  uint32_t const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_beq = 0x0;
  static constexpr auto funct3_bne = 0x1;
  static constexpr auto funct3_blt = 0x4;
  static constexpr auto funct3_bge = 0x5;
  static constexpr auto funct3_bltu = 0x6;
  static constexpr auto funct3_bgeu = 0x7;
  auto take_branch = false;

  [[maybe_unused]] auto func_str = "";

  switch (funct3) {
  case funct3_beq:
    func_str = "beq";
    take_branch = (cpu.registers[rs1] == cpu.registers[rs2]);
    break;
  case funct3_bne:
    func_str = "bne";
    take_branch = (cpu.registers[rs1] != cpu.registers[rs2]);
    break;
  case funct3_blt:
    func_str = "blt";
    take_branch = (static_cast<int32_t>(cpu.registers[rs1]) <
                   static_cast<int32_t>(cpu.registers[rs2]));
    break;
  case funct3_bge:
    func_str = "bge";
    take_branch = (static_cast<int32_t>(cpu.registers[rs1]) >=
                   static_cast<int32_t>(cpu.registers[rs2]));
    break;
  case funct3_bltu:
    func_str = "bltu";
    take_branch = (cpu.registers[rs1] < cpu.registers[rs2]);
    break;
  case funct3_bgeu:
    func_str = "bgeu";
    take_branch = (cpu.registers[rs1] >= cpu.registers[rs2]);
    break;

  default:
    CPRINT("Invalid BRANCH funct3\n");
    std::exit(EXIT_FAILURE);
    break;
  }

#ifdef PRINT_ASM
  std::printf("0x%08lx    0x%08x    %s x%u, x%u <0x%lx> \n", cpu.pc,
              instruction, func_str, rs1, rs2, cpu.pc + simm);
#endif
  cpu.pc = take_branch ? cpu.pc + simm : cpu.pc + 4;
}

auto decode_JAL(CPU &cpu, Instruction const instruction) -> void {

  uint32_t const rd = extract_rd(instruction);
  uint32_t const imm = extract_imm_J(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_J);

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    jal {}, 0x{:08x} (PC + {})\n",
                  cpu.pc, instruction, rd, cpu.pc + simm, simm);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  cpu.registers[rd] = cpu.pc + 4;
  cpu.pc += simm;
}

auto decode_JALR(CPU &cpu, Instruction const instruction) -> void {

  uint32_t const rd = extract_rd(instruction);
  uint32_t const rs1 = extract_rs1(instruction);
  uint32_t const imm = extract_imm_I(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_I);

  auto const funct3 = extract_funct3(instruction);

  static constexpr auto funct3_jalr = 0x0;
  switch (funct3) {
  case funct3_jalr:
    CPRINT("0x%08lx    0x%08x    jalr x%u, x%u, <%lx>\n", cpu.pc, instruction,
           rd, rs1, cpu.registers[rs1] + simm);
    cpu.registers[rd] = cpu.pc + 4;
    cpu.pc = cpu.registers[rs1] + simm;
    break;
  default:
    std::printf("Illegal funct3 (JALR)\n");
    std::exit(EXIT_FAILURE);
    break;
  }
}

auto decode_LUI(CPU &cpu, Instruction const instruction,
                [[maybe_unused]] C_GCCJIT &jit) -> void {
  uint32_t const rd = extract_rd(instruction);
  uint32_t const imm = extract_imm_U(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_U);

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    lui x{}, {}\n", cpu.pc, instruction,
                  rd, static_cast<int64_t>(simm) >> 12);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

#ifndef INTERPRETED
  if (rd != zero) {
    jit_static_assignment(cpu.registers, rd, simm, cpu.pc, jit,
                          asm_string.c_str());
  } else {
    jit_nop(cpu.pc, jit, asm_string.c_str());
  }
#endif

  cpu.registers[rd] = simm;
  cpu.pc += 4;
}

auto decode_AUIPC(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] C_GCCJIT &jit) -> void {
  uint32_t const rd = extract_rd(instruction);
  uint32_t const imm = extract_imm_U(instruction);
  uint64_t const simm = sign_extend(imm, imm_width_U);
#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    auipc x{}, {}\n", cpu.pc,
                  instruction, rd, static_cast<int64_t>(simm) >> 12);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd != zero) {
    jit_static_assignment(cpu.registers, rd, cpu.pc + simm, cpu.pc, jit,
                          asm_string.c_str());
    cpu.registers[rd] = cpu.pc + simm;
  } else {
    jit_nop(cpu.pc, jit, asm_string.c_str());
  }
  cpu.pc += 4;
}

auto decode_LOAD(CPU &cpu, Instruction const instruction,
                 [[maybe_unused]] C_GCCJIT &jit) -> void {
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

  auto const memory_address = cpu.registers[rs1] + simm;
  auto const load_width = 1U << (funct3 & 0b11);

  if ((memory_address + load_width - 1) >= cpu.memory_size) {
    CPRINT("Out of bounds memory access (load): 0x%lx\n", memory_address);
    std::exit(EXIT_FAILURE);
  }

  [[maybe_unused]] auto func_str = "";

  switch (funct3) {
  case funct3_lb:
    func_str = "lb";
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], width_byte);
    break;
  case funct3_lh:
    func_str = "lh";
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], width_hword);
    break;
  case funct3_lw:
    func_str = "lw";
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    cpu.registers[rd] = sign_extend(cpu.registers[rd], width_word);
    break;
  case funct3_lbu:
    func_str = "lbu";
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    break;
  case funct3_lhu:
    func_str = "lhu";
    std::memcpy(cpu.registers.data() + rd, cpu.memory + memory_address,
                load_width);
    break;
  default:
    CPRINT("Illegal funct3 (LOAD)\n");
    std::exit(EXIT_FAILURE);
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    {} x{}, {}(x{})\n", cpu.pc,
                  instruction, func_str, rd, simm, rs1);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  if (rd != zero) {
    jit_load(cpu.registers, cpu.memory, rd, memory_address, load_width, cpu.pc,
             jit, asm_string.c_str());
  } else {
    jit_nop(cpu.pc, jit, asm_string.c_str());
  }

  cpu.pc += 4;
}

auto decode_STORE(CPU &cpu, Instruction const instruction,
                  [[maybe_unused]] C_GCCJIT &jit) -> void {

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

  [[maybe_unused]] auto func_str = "";

  if ((memory_address + store_width - 1) >= cpu.memory_size) {
    CPRINT("Out of bounds memory access (store)\n");
    // exit(EXIT_FAILURE);
  }
  switch (funct3) {
  case funct3_sb:
    func_str = "sb";
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 1);
    break;
  case funct3_sh:
    func_str = "sh";
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 2);
    break;
  case funct3_sw:
    func_str = "sw";
    std::memcpy(cpu.memory + memory_address, cpu.registers.data() + rs2, 4);
    break;
  default:
    CPRINT("Illegal funct3 (LOAD)\n");
    std::exit(EXIT_FAILURE);
  }

#ifdef PRINT_ASM
  auto const asm_string =
      std::format("0x{:08x}    0x{:08x}    {} x{}, {}(x{})\n", cpu.pc,
                  instruction, func_str, rs2, simm, rs1);
  std::printf("%s", asm_string.c_str());
#else
  auto const asm_string = std::string("");
#endif

  jit_store(cpu.registers, cpu.memory, rs2, memory_address, store_width, cpu.pc,
            jit, asm_string.c_str());
  cpu.pc += 4;
}
