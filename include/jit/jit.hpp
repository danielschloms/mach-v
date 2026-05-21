#pragma once

#include <cstddef>
#include <cstdint>

using BlockFunction = void (*)(uint64_t);

struct LightBlock {
  uint64_t n_instructions = 0;
  uint64_t next_pc = 0;
  BlockFunction f = nullptr;
};

struct InstructionBlock {
  size_t id = 0;
  uint64_t first_pc = 0;
  uint64_t last_pc = 0;
  uint64_t next_pc = 0;
  uint64_t n_instructions = 0;
  BlockFunction f = nullptr;
  inline constexpr auto contains(uint64_t const pc) -> bool {
    return (first_pc <= pc) && (pc <= last_pc);
  }
};