/**
 * @file
 * @author Daniel Schloms
 * @brief Which ELF files are programs for the ISA. Every ISA has this header
 * with the same names.
 */

#pragma once

#include <elfio/elf_types.hpp>
#include <machine/config.hpp>

namespace isa {

/// The machine (`e_machine`) of the programs that can run
inline constexpr ELFIO::Elf_Half elf_machine = ELFIO::EM_RISCV;

/// The class (`EI_CLASS`) of the programs that can run: ELF32 for RV32, ELF64
/// for RV64
inline constexpr unsigned char elf_class =
    machine::xlen == 64 ? ELFIO::ELFCLASS64 : ELFIO::ELFCLASS32;

} // namespace isa
