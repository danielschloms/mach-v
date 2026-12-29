/**
 * @file
 * @author Daniel Schloms
 * @brief Decoding an instruction. Every ISA has this header with the same
 * names.
 */

#pragma once

#include <decoder/decode_cache.hpp>
#include <isa/traits.hpp>

namespace isa {

/// The handler of @a insn, without executing it. Depends only on @a insn, so
/// it can be cached per PC while the code does not change. Never nullptr: an
/// illegal instruction has a handler that takes the trap.
auto decode(Insn insn) -> DecodeHandler;

} // namespace isa
