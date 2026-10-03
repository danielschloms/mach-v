/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the decoder API.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/jit.hpp>

auto decode(CPU &cpu, JIT &jit, Instruction const insn) -> void;