#pragma once

#include <decoder/decoder.hpp>
#include <jit/jit.hpp>

auto decode_compressed(CPU &cpu, Instruction const instruction,
                       JIT &jit) -> void;