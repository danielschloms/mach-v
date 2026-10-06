#pragma once

#include <decoder/decoder.hpp>
#include <jit/jit.hpp>

auto decode_compressed(CPU &cpu, JIT &jit, Instruction const instruction)
    -> void;