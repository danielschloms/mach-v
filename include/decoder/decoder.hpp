/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the decoder API.
 */

#pragma once

#include <cpu/cpu.hpp>
#include <architecture/riscv.hpp>
#include <jit/jit.hpp>

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;