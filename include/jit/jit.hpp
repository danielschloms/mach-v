#pragma once

#include <cstddef>
#include <cstdint>
#include <decoder/riscv.hpp>
#include <string>
#include <vector>

using BlockFunction = void (*)(uint64_t);

struct ChainInfo {
  bool end_branch = false;
  bool end_pc_rel_jump = false;
  bool has_chain = false;
  bool has_branch_chain = false;
  reg_t jump_target_pc = 0;
  size_t chain_id = 0;
  size_t branch_chain_id = 0;
};

struct InstructionBlock {
  reg_t first_pc = 0;
  reg_t last_pc = 0;
  size_t id = 0;
  uint64_t n_instructions = 0;
  ChainInfo chain_info = ChainInfo{};
  BlockFunction f = nullptr;
  // std::vector<std::string> asm_strings;
  inline constexpr auto contains(uint64_t const pc) -> bool {
    return (first_pc <= pc) && (pc <= last_pc);
  }
};
