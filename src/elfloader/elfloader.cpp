#include <cstring>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <filesystem>
#include <iostream>

auto load_elf(std::filesystem::path const elf_path, uint8_t *const memory,
              unsigned system_memory_size) -> uint64_t {

  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::cout << "Can't find or process ELF file " << elf_path << std::endl;
    return -1;
  }

  ELFIO::dump::header(std::cout, reader);

  std::cout << "Machine           : ";
  std::cout << ELFIO::dump::str_machine(reader.get_machine()) << "\n";

  // auto const entry = reader.get_entry();

  // Print ELF file properties
  std::cout << "ELF file class    : ";
  std::cout << ELFIO::dump::str_class(reader.get_class()) << "\n";

  std::cout << "ELF file encoding : ";
  std::cout << ELFIO::dump::str_endian(reader.get_encoding()) << "\n";

  // Print ELF file sections info
  // ELFIO::Elf_Half n_sections = reader.sections.size();

  // Print ELF file segments info
  ELFIO::Elf_Half n_segments = reader.segments.size();
  std::cout << "Number of segments: " << n_segments << std::endl;
  for (int i = 0; i < n_segments; ++i) {
    const ELFIO::segment *pseg = reader.segments[i];

    auto virtual_address = pseg->get_virtual_address();
    auto memory_size = pseg->get_memory_size();
    auto segment_type = pseg->get_type();
    auto file_size = pseg->get_file_size();
    // auto pad_bytes = memory_size - file_size;
    auto flags = pseg->get_flags();

    // std::cout << std::format("[{}]", i) << " | "
    // << ELFIO::dump::str_segment_flag(pseg->get_flags()) << " | "
    // << std::format("VA: 0x{:0>8x} | ", virtual_address)
    // << std::format("Memsize: 0x{:0>8x}", memory_size) << " | Type: ";

    // static constexpr auto PT_RISCV_ATTRIBUTES = 0x70000003;
    if (segment_type == ELFIO::PT_LOAD) {
      if (virtual_address + memory_size > system_memory_size) {
        std::cout << "Memory too small";
        return -1;
      }
      std::cout << "Loading " << ELFIO::dump::str_segment_flag(flags)
                << " segment (" << std::dec << memory_size << " B) to 0x"
                << std::setw(8) << std::hex << virtual_address << "\n";
      const char *segment_data = pseg->get_data();
      std::memcpy(memory + virtual_address, segment_data, file_size);
    }
  }

  return reader.get_entry();
}
