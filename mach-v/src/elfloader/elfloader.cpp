/**
 * @file
 * @author Daniel Schloms
 * @brief Loads the segments of an ELF program into the simulated memory.
 */

#include <cstdio>
#include <elfio/elf_types.hpp>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <isa/traits.hpp>
#include <mmu/mmu.hpp>
#include <optional>
#include <print>

auto load_elf(std::filesystem::path const &elf_path)
    -> std::optional<isa::addr_t> {
  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::println(stderr,
                 "[ELF Loader] Error, can't find or process ELF file {}",
                 elf_path.c_str());
    return {};
  }
  if (reader.get_machine() != ELFIO::EM_RISCV) {
    std::println(
        stderr,
        "[ELF Loader] Error, {} is not a RISC-V program (ELF machine {})",
        elf_path.c_str(), reader.get_machine());
    return {};
  }
  // RV32 programs are ELF32, RV64 programs ELF64
  auto const elf_class =
      machine::xlen == 64 ? ELFIO::ELFCLASS64 : ELFIO::ELFCLASS32;
  if (reader.get_class() != elf_class) {
    std::println(stderr,
                 "[ELF Loader] Error, {} is not a program for RV{} ({})",
                 elf_path.c_str(), machine::xlen,
                 reader.get_class() == ELFIO::ELFCLASS64 ? "ELF64" : "ELF32");
    return {};
  }
  auto const entry = reader.get_entry();
  if (entry % isa::insn_alignment != 0) {
    std::println(stderr,
                 "[ELF Loader] Error, the entry address 0x{:08x} is not "
                 "aligned to {} bytes",
                 entry, isa::insn_alignment);
    return {};
  }
  std::println("[ELF Loader] Loading program {}", elf_path.c_str());

  // Load segments
  for (auto const &pseg : reader.segments) {
    // auto const virtual_address = pseg->get_virtual_address();
    auto const physical_address = pseg->get_physical_address();
    auto const memory_size = pseg->get_memory_size();
    auto const segment_type = pseg->get_type();
    auto const file_size = pseg->get_file_size();
    auto const flags = pseg->get_flags();
    auto const align = pseg->get_align();

    if (segment_type == ELFIO::PT_LOAD) {
      // Without physical_address + memory_size, which may overflow
      if (physical_address > MMU::get_memory_size() ||
          memory_size > MMU::get_memory_size() - physical_address) {
        std::println(stderr,
                     "[ELF Loader] Error, memory too small for the segment at "
                     "0x{:08x} (0x{:08x} B)",
                     physical_address, memory_size);
        return {};
      }

      std::println("[ELF Loader] Loading {} segment (0x{:08x} B) at 0x{:08x} "
                   "(0x{:x} alignment)",
                   ELFIO::dump::str_segment_flag(flags), memory_size,
                   physical_address, align);
      // The segment is copied, not mapped, so its alignment does not matter.
      // The rest up to memory_size (.bss) is 0, as all memory is at the start.
      const char *segment_data = pseg->get_data();
      if (segment_data == nullptr && file_size != 0) {
        std::println(stderr,
                     "[ELF Loader] Error, the segment is not in the file");
        return {};
      }
      if (!MMU::load(physical_address, segment_data, file_size, flags)) {
        std::println(stderr,
                     "[ELF Loader] Error, the segment is not inside one memory "
                     "region with its access rights");
        return {};
      }
    }
  }

  std::println("[ELF Loader] Entry at 0x{:08x}", static_cast<uint64_t>(entry));
  return entry;
}
