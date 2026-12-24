/**
 * @file
 * @author Daniel Schloms
 * @brief Fixed-point CSRs of the RISC-V V extension (vxsat, vxrm, vcsr).
 */

#include "instructions_v_common.hpp"
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <decoder/f_lib.hpp>
#include <decoder/v_lib.hpp>
#include <jit/translator.hpp>
#ifdef PRINT_ASM
#include <array>
#include <format>
#include <string>
#endif

namespace {

// vxsat and vxrm hold the state, vcsr is a view of both
constexpr reg_t vxsat_mask = 0x1U;
constexpr reg_t vxrm_mask = 0x3U;
constexpr reg_t vcsr_vxrm_shift = 1;

auto read_vector_csr(CPU const *cpu, reg_t const csr) -> reg_t {
  auto const sat = cpu->csrs[vxsat] & vxsat_mask;
  auto const rm = cpu->csrs[vxrm] & vxrm_mask;
  switch (csr) {
  case vxsat:
    return sat;
  case vxrm:
    return rm;
  default:
    return (rm << vcsr_vxrm_shift) | sat;
  }
}

auto write_vector_csr(CPU *cpu, reg_t const csr, reg_t const value) -> void {
  switch (csr) {
  case vxsat:
    cpu->csrs[vxsat] = value & vxsat_mask;
    break;
  case vxrm:
    cpu->csrs[vxrm] = value & vxrm_mask;
    break;
  default:
    cpu->csrs[vxsat] = value & vxsat_mask;
    cpu->csrs[vxrm] = (value >> vcsr_vxrm_shift) & vxrm_mask;
    break;
  }
}

// Zicsr access to vxsat, vxrm, vcsr. src is a register index, or the
// immediate if op has csr_op_imm set
auto csr_vector(CPU *cpu, reg_t const rd, reg_t const src, reg_t const csr,
                reg_t const op) -> void {
  auto const old_value = read_vector_csr(cpu, csr);
  auto const src_value = (op & csr_op_imm) != 0 ? src : cpu->read_reg(src);
  switch (op & ~csr_op_imm) {
  case csr_op_rw:
    write_vector_csr(cpu, csr, src_value);
    break;
  case csr_op_rs:
    // csrrs/csrrc with x0 or zimm 0 as source don't write
    if (src != 0) {
      write_vector_csr(cpu, csr, old_value | src_value);
    }
    break;
  default:
    if (src != 0) {
      write_vector_csr(cpu, csr, old_value & ~src_value);
    }
    break;
  }
  cpu->write_reg(rd, old_value);
}

} // namespace

auto insn_csr_vector(CPU &cpu, Translator &jit, reg_t const rd, reg_t const src,
                     reg_t const csr, reg_t const op) -> void {
#ifdef PRINT_ASM
  constexpr auto mnemonics = std::to_array<char const *>(
      {"csrrw", "csrrs", "csrrc", "", "csrrwi", "csrrsi", "csrrci", ""});
  auto const src_str = (op & csr_op_imm) != 0
                           ? std::format("{}", src)
                           : std::string(abi_name_table[src]);
  cpu.asm_string += std::format("    {} {}, {}, {}", mnemonics.at(op),
                                abi_name_table[rd], csr_name(csr), src_str);
#endif
  auto const registers = (op & csr_op_imm) != 0
                             ? writes(XReg{rd})
                             : reads(XReg{src}) | writes(XReg{rd});
  vext::exec_v<&csr_vector>(cpu, jit, "csr_vector", registers, rd, src, csr,
                            op);
}
