#include <array>
#include <cstdint>
#include <cstdio>
#include <decoder/decoder.hpp>

// --- Private globals, enums, structs ---

auto registers = std::array<uint32_t, 32>{0};

// Opcodes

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

// Compressed opcode map
static constexpr auto C0 = 0b00;
static constexpr auto C1 = 0b01;
static constexpr auto C2 = 0b10;

// --- Private function declarations ---

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> uint32_t;

inline constexpr auto extract_bits(uint32_t value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t;

auto decode_I_instruction(uint32_t instruction) -> void;
auto decode_R_instruction(uint32_t instruction) -> void;
auto decode_U_instruction(uint32_t instruction) -> void;

// --- Public function definitions ---

auto decode(uint32_t const instruction) -> int64_t {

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
  std::printf("0x%08x: ", instruction);

  auto const opcode = instruction & ones_mask(0, 7);
  auto const compressed_opcode = instruction & 0b11;
  [[maybe_unused]] auto const is_compressed = (opcode & 0b11) == 0b11;

  static constexpr auto rd_low_bit = 7;
  static constexpr auto rs1_low_bit = 15;
  static constexpr auto rs2_low_bit = 20;
  static constexpr auto register_index_width = 5;

  uint32_t const rd =
      extract_bits(instruction, rd_low_bit, register_index_width);
  uint32_t const rs1 =
      extract_bits(instruction, rs1_low_bit, register_index_width);
  uint32_t const rs2 =
      extract_bits(instruction, rs2_low_bit, register_index_width);

  // Check compressed opcode first
  switch (compressed_opcode) {
  case C0:
  case C1:
  case C2:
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

  switch (opcode) {
  // I-Format
  case OP_IMM:
  case LOAD:
    std::printf("I: rd: %u\n", rd);
    break;

  // U-Format
  case LUI:
  case AUIPC:
    std::printf("lui/auipc\n");
    break;

  // R-Format:
  case OP:
    // auto r_op = 0;
    std::printf("R: rd: %u, rs1: %u, rs2: %u\n", rd, rs1, rs2);
    break;

  // S-Format:
  case STORE:
    std::printf("store\n");
    break;

  // Not implemented
  case MADD:
  case BRANCH:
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
  case JAL:
  case OP_FP:
  case SYSTEM:
  case OP_IMM_32:
  case OP_32:
  case CUSTOM_2_OR_RV128:
  case CUSTOM_3_OR_RV128:
    std::printf("Not implemented\n");
    return 4;
    break;

  default:
    std::printf("Illegal Instruction: Invalid Opcode\n");
    return break;
  }
}

// --- Private function definitions ---

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> uint32_t {
  return ((1 << width) - 1) << low_bit;
}

inline constexpr auto extract_bits(uint32_t const value, unsigned const low_bit,
                                   unsigned const width) -> uint32_t {
  return (value >> low_bit) & ((1 << width) - 1);
}
