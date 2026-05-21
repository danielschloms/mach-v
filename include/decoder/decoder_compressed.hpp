#pragma once

#include <decoder/decoder.hpp>
#include <jit/c_gccjit.hpp>

auto decode_compressed(CPU &cpu, Instruction const instruction,
                       C_GCCJIT &jit) -> void;