/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides an API for common JIT compilation functionality
 * required for all instructions.
 */

#pragma once
#include <architecture/architecture.hpp>
#include <decoder/riscv.hpp>
#include <jit/jit.hpp>
#include <libgccjit.h>

constexpr auto prelude(JIT &jit, reg_t const pc, char const *name)
    -> gcc_jit_block *;

constexpr auto postlude(JIT &jit, CPU &cpu, gcc_jit_block *block) -> void;

auto jit_increment_pc(JIT &jit, gcc_jit_block *block, reg_t const increment)
    -> void;