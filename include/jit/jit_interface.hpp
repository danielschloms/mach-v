/**
 @file
 @author Daniel Schloms
 @brief This header contains a common interface for JIT backends.
 */

#pragma once

template <typename T>
concept JITBackend = requires(T &jit) {
  // I, M
  jit.translate_nop();
  jit.translate_binary();
  jit.translate_binary_imm();
  jit.translate_binary_cmp();
  jit.translate_binary_imm_cmp();
  jit.translate_assign();
  jit.translate_load();
  jit.translate_store();
  jit.translate_branch();
  jit.translate_jal();
  jit.translate_jalr();
  jit.translate_div();
  jit.translate_mulh();
  jit.translate_ecall();
  jit.translate_csr_jump();
  // Zicsr
  jit.translate_csrrw();
  jit.translate_csrrs();
  jit.translate_csrrc();
  jit.translate_csrrwi();
  jit.translate_csrrsi();
  jit.translate_csrrci();
};