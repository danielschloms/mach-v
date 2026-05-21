#pragma once

#include <architecture/architecture.hpp>
#include <cstdint>
#include <jit/c_gccjit.hpp>

using Instruction = uint32_t;

auto decode(CPU &cpu, Instruction const instruction, C_GCCJIT &jit) -> void;