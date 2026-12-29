/**
 * @file
 * @author Daniel Schloms
 * @brief isa::BlockTranslator, the translator of RISC-V instructions. Every ISA
 * has this header with the same names.
 */

#pragma once

#ifndef INTERPRETED

#include <architecture/riscv.hpp>
#include <cstdint>
#include <jit/gccjit/gccjit.hpp>
#include <libgccjit.h>
#include <vector>

namespace isa {

/// Records one translation block of RISC-V instructions
class BlockTranslator : public gccjit::GCCJIT {
public:
  using GCCJIT::GCCJIT;

  /// The block contains an instruction that is illegal while one of @a states
  /// (mstatus_fs_mask, mstatus_vs_mask) is off. It is then interpreted: the
  /// block function checks mstatus once, when it is entered. Instructions that
  /// write mstatus leave the block.
  auto require_states(reg_t const states) -> void {
    required_states_ |= static_cast<uint32_t>(states);
  }
  /// The block contains an instruction that is illegal if frm is reserved. It
  /// is then interpreted: the block function checks frm once, when it is
  /// entered, and compiled code never writes a reserved frm (access_csr()).
  auto require_legal_frm() -> void { requires_legal_frm_ = true; }

  /// The conditions under which the block has to be interpreted, for
  /// finalize(): a required state is off, or frm is reserved but has to be
  /// legal
  [[nodiscard]] auto refusals() const -> std::vector<gcc_jit_rvalue *>;

private:
  // See require_states(). The masks fit into 32 bits.
  uint32_t required_states_ = 0;
  bool requires_legal_frm_ = false; // See require_legal_frm()
};

} // namespace isa

#endif
