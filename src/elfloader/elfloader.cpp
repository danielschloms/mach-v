#include <cstdio>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <filesystem>

auto load_elf(std::filesystem::path const elf_path, uint8_t *const memory,
              unsigned system_memory_size) -> uint64_t {

  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::printf("Can't find or process ELF file %s\n", elf_path.c_str());
    return -1;
  }

  ELFIO::dump::header(std::cout, reader);

  std::printf("Machine           : %s\n",
              ELFIO::dump::str_machine(reader.get_machine()).c_str());
  std::printf("ELF file class    : %s\n",
              ELFIO::dump::str_class(reader.get_class()).c_str());
  std::printf("ELF file encoding : %s\n",
              ELFIO::dump::str_endian(reader.get_encoding()).c_str());

  // Print ELF file sections info
  // ELFIO::Elf_Half n_sections = reader.sections.size();

  // Print ELF file segments info
  ELFIO::Elf_Half n_segments = reader.segments.size();
  std::printf("Number of segments: %u\n", n_segments);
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
        std::printf("Memory too small\n");
        return -1;
      }

      std::printf("Loading %s segment (%lu B) to 0x%08lx\n",
                  ELFIO::dump::str_segment_flag(flags).c_str(), memory_size,
                  virtual_address);
      const char *segment_data = pseg->get_data();
      std::memcpy(memory + virtual_address, segment_data, file_size);
    }
  }

  return reader.get_entry();
}
