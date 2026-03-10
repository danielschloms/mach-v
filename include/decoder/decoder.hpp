#pragma once

#include <array>
#include <cstdint>

using RVRegister = uint32_t;
using RegisterFile = std::array<RVRegister, 32>;

auto decode(uint32_t instruction) -> int64_t;
