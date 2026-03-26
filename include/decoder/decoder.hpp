#pragma once

#include <array>
#include <cstdint>

using RVRegister = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;
using Instruction = uint32_t;

auto decode(uint32_t instruction, uint64_t pc) -> uint64_t;
