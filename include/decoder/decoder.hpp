#pragma once

#include <architecture/architecture.hpp>
#include <cstdint>
#include <jit/jit.hpp>

using Instruction = uint32_t;

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;