// #include "elfio/elfio_symbols.hpp"
#include <cstdio>
#include <elfio/elf_types.hpp>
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
  // auto const n_sections = reader.sections.size();
  // std::cout << "Number of sections: " << n_sections << std::endl;
  // for (int i = 0; i < n_sections; ++i) {
  //   auto *psec = reader.sections[i];
  //   std::cout << "  [" << i << "] " << psec->get_name() << "\t"
  //             << psec->get_size() << std::endl;
  //   // Access to section's data
  //   if (psec->get_type() == ELFIO::SHT_SYMTAB) {
  //     auto const symbol_accessor = ELFIO::symbol_section_accessor(reader,
  //     psec); for (unsigned int j = 0; j < symbol_accessor.get_symbols_num();
  //     ++j) {
  //       std::string name;
  //       ELFIO::Elf64_Addr value = 0;
  //       ELFIO::Elf_Xword size;
  //       unsigned char bind;
  //       unsigned char type;
  //       ELFIO::Elf_Half section_index;
  //       unsigned char other;
  //       symbol_accessor.get_symbol(j, name, value, size, bind, type,
  //                                  section_index, other);
  //       std::printf("%u: [] %s: 0x%lx\n", j, name.c_str(), value);
  //     }
  //   }
  //   // const char* p = reader.sections[i]->get_data()
  // }

  // Print ELF file segments info
  ELFIO::Elf_Half n_segments = reader.segments.size();
  std::printf("Number of segments: %u\n", n_segments);
  for (int i = 0; i < n_segments; ++i) {
    const ELFIO::segment *pseg = reader.segments[i];

    auto const virtual_address = pseg->get_virtual_address();
    auto const memory_size = pseg->get_memory_size();
    auto const segment_type = pseg->get_type();
    auto const file_size = pseg->get_file_size();
    auto const flags = pseg->get_flags();
    // auto pad_bytes = memory_size - file_size;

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
