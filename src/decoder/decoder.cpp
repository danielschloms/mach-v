#include <cstdlib>
#include <decoder/decoder.hpp>
#include <print>

// --- Private function declarations ---

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> uint32_t;

auto get_uncompressed_instruction_format(uint32_t opcode) -> char;

// --- Public function definitions ---

auto decode(uint32_t instruction) -> void {
  static constexpr auto opcode_width_uncompressed = 7;
  static constexpr auto opcode_width_compressed = 2;

  auto opcode = instruction & ones_mask(0, opcode_width_uncompressed);
}

// --- Private function definitions ---

inline constexpr auto ones_mask(unsigned const low_bit, unsigned const width)
    -> uint32_t {
  return ((1 << width) - 1) << low_bit;
}

auto get_uncompressed_instruction_format(uint32_t opcode) -> char {
    /*
        
    R : [] [14..12: funct3] [11..7: rd] [6..0: Opcode]
    I : [31..20: imm[11..0]] []
    S
    B
    U
    J
    */

    /*
    */
    static constexpr auto OP_OP = 0b0110011;
    static constexpr auto OP_IMM = 0b0010011;
    switch (opcode) {
        // R-Format
        case OP_OP:
        break;
        // I-Format
        case OP_IMM:
    }
    return 0;
}