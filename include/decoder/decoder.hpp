/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the decoder API.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <jit/gccjit/gccjit.hpp>

auto decode(CPU &cpu, gccjit::GCCJIT &jit, Instruction insn) -> void;