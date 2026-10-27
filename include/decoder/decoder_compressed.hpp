#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/jit.hpp>

auto decode_compressed(CPU &cpu, JIT &jit, Instruction const instruction)
    -> void;