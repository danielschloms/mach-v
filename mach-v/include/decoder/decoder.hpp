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
/**
 * @brief Executes one decoded instruction. The handler extracts the operand
 * fields from @a insn and executes (and, in DBT mode, translates) it.
 */
using DecodeHandler = auto (*)(CPU &cpu, gccjit::GCCJIT &jit, Instruction insn)
    -> void;

/**
 * @brief Decode an instruction into its handler, without executing it.
 *
 * The result only depends on @a insn, so it can be cached per PC as long as
 * the instruction memory does not change.
 */
auto decode_lookup(Instruction insn) -> DecodeHandler;

/**
 * @brief Caches decoded instructions of immutable code (see
 * MMU::DirectAccessRanges), indexed by (PC - base) / 2. Used by the
 * interpreter, and by the DBT simulator while it interprets.
 */
struct DecodeCache {
  struct Entry {
    DecodeHandler handler = nullptr;
    Instruction insn = 0;
  };

  reg_t base = 0;
  reg_t size = 0;
  Entry *entries = nullptr;
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
extern DecodeCache decode_cache;

/**
 * @brief Set up the decode cache for the immutable code range. Call after the
 * memory regions have been registered.
 */
auto decode_cache_init() -> void;
