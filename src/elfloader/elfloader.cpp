#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <filesystem>
#include <iostream>

auto load_elf(std::filesystem::path elf_path) -> bool {

  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::cout << "Can't find or process ELF file " << elf_path << std::endl;
    return false;
  }

  ELFIO::dump::header(std::cout, reader);

  std::cout << "Machine           : ";
  std::cout << ELFIO::dump::str_machine(reader.get_machine()) << "\n";

  auto const entry = reader.get_entry();

  // Print ELF file properties
  std::cout << "ELF file class    : ";
  std::cout << ELFIO::dump::str_class(reader.get_class()) << "\n";

  std::cout << "ELF file encoding : ";
  std::cout << ELFIO::dump::str_endian(reader.get_encoding()) << "\n";

  // Print ELF file sections info
  ELFIO::Elf_Half n_sections = reader.sections.size();

  // Print ELF file segments info
  ELFIO::Elf_Half n_segments = reader.segments.size();
  std::cout << "Number of segments: " << n_segments << std::endl;
  for (int i = 0; i < n_segments; ++i) {
    const ELFIO::segment *pseg = reader.segments[i];
    std::cout << std::format("[{}]", i) << " | "
              << ELFIO::dump::str_segment_flag(pseg->get_flags()) << " | "
              << std::format("VA: 0x{:0>8x} | ", pseg->get_virtual_address())
              << std::format("Memsize: 0x{:0>8x}", pseg->get_memory_size())
              << " | Type: ";

    // pseg->is_offset_initialized

    auto segment_type = pseg->get_type();
    static constexpr auto PT_RISCV_ATTRIBUTES = 0x70000003;
    if (segment_type == PT_RISCV_ATTRIBUTES) {
      std::cout << "PT_RISCV_ATTRIBUTES\n";
    } else {
      std::cout << ELFIO::dump::str_segment_type(pseg->get_type()) << "\n";
    }

    // Access to segments's data
    const char *p = reader.segments[i]->get_data();
    // std::cout << "Segdata " << i << ": " << p << "\n";
  }

  return true;
}
