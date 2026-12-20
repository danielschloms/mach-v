/**
 * @file
 * @author Daniel Schloms
 * @brief Loads the segments of an ELF program into the simulated memory.
 */

#include <architecture/riscv.hpp>
#include <elfio/elf_types.hpp>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <mmu/mmu.hpp>
#include <optional>
#include <print>
#include <unistd.h>

auto load_elf(std::filesystem::path const &elf_path) -> std::optional<reg_t> {
  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::println("[ELF Loader], Error, can't find or process ELF file {}",
                 elf_path.c_str());
    return {};
  }
  // RV32 programs are ELF32, RV64 programs ELF64
  auto const elf_class =
      machine::xlen == 64 ? ELFIO::ELFCLASS64 : ELFIO::ELFCLASS32;
  if (reader.get_class() != elf_class) {
    std::println("[ELF Loader] Error, {} is not a program for RV{} ({})",
                 elf_path.c_str(), machine::xlen,
                 reader.get_class() == ELFIO::ELFCLASS64 ? "ELF64" : "ELF32");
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
      if ((physical_address + memory_size) > MMU::get_memory_size()) {
        std::println(
            "[ELF Loader] Error, memory too small (0x{:08x} - 0x{:08x})",
            physical_address, physical_address + memory_size);
        return {};
      }

      auto const page_size = static_cast<uint64_t>(getpagesize());

      if (align != page_size) {
        std::println(
            "[ELF Loader] Error, segment alignment 0x{:x} != page size 0x{:x}",
            align, page_size);
        return {};
      }

      std::println("[ELF Loader] Loading {} segment (0x{:08x} B) at 0x{:08x} "
                   "(0x{:x} alignment)",
                   ELFIO::dump::str_segment_flag(flags), memory_size,
                   physical_address, align);
      const char *segment_data = pseg->get_data();
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
      std::memcpy(MMU::get_memory_pointer() + physical_address, segment_data,
                  file_size);
      MMU::load(physical_address, segment_data, file_size, flags);
    }
  }

  auto const entry = reader.get_entry();
  std::println("[ELF Loader] Entry at 0x{:08x}", static_cast<uint64_t>(entry));
  return entry;
}
