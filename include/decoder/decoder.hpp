/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the decoder API.
 */

#pragma once

#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <jit/jit.hpp>

auto decode(CPU &cpu, Instruction const instruction, JIT &jit) -> void;