#include <architecture/riscv.hpp>
#include <cstdio>
#include <elfio/elf_types.hpp>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <elfloader/elfloader.hpp>
#include <filesystem>
#include <mmu/mmu.hpp>
#include <optional>
#include <unistd.h>

auto load_elf(std::filesystem::path const elf_path) -> std::optional<reg_t> {

  // Create an elfio reader
  ELFIO::elfio reader;

  // Load ELF data
  if (!reader.load(elf_path)) {
    std::printf("[ELF Loader], Error, can't find or process ELF file %s\n",
                elf_path.c_str());
    return {};
  }

  std::printf("[ELF Loader] Loading program %s\n", elf_path.c_str());

  // ELFIO::dump::header(std::cout, reader);

  // std::printf("Machine           : %s\n",
  //             ELFIO::dump::str_machine(reader.get_machine()).c_str());
  // std::printf("ELF file class    : %s\n",
  //             ELFIO::dump::str_class(reader.get_class()).c_str());
  // std::printf("ELF file encoding : %s\n",
  //             ELFIO::dump::str_endian(reader.get_encoding()).c_str());

  // Print ELF file segments info
  ELFIO::Elf_Half n_segments = reader.segments.size();
  for (int i = 0; i < n_segments; ++i) {
    const ELFIO::segment *pseg = reader.segments[i];

    // auto const virtual_address = pseg->get_virtual_address();
    auto const physical_address = pseg->get_physical_address();
    auto const memory_size = pseg->get_memory_size();
    auto const segment_type = pseg->get_type();
    auto const file_size = pseg->get_file_size();
    auto const flags = pseg->get_flags();
    auto const align = pseg->get_align();

    if (segment_type == ELFIO::PT_LOAD) {
      if ((physical_address + memory_size) > MMU::get_memory_size()) {
        std::printf(
            "[ELF Loader] Error, memory too small (0x%08lx - 0x%08lx)\n",
            physical_address, physical_address + memory_size);
        return {};
      }

      auto const page_size = static_cast<uint64_t>(getpagesize());

      if (align != page_size) {
        std::printf(
            "[ELF Loader] Error, segment alignment 0x%lx != page size 0x%lx\n",
            align, page_size);
        return {};
      }

      std::printf("[ELF Loader] Loading %s segment (0x%08lx B) at "
                  "0x%08lx (0x%lx alignment)\n",
                  ELFIO::dump::str_segment_flag(flags).c_str(), memory_size,
                  physical_address, align);
      const char *segment_data = pseg->get_data();
      std::memcpy(MMU::get_memory_pointer() + physical_address, segment_data,
                  file_size);
      MMU::load(physical_address, segment_data, file_size, flags);
    }
  }

  // Print ELF file sections info
  // ELFIO::Elf_Half sec_num = reader.sections.size();
  // std::cout << "Number of sections: " << sec_num << std::endl;
  // for (int i = 0; i < sec_num; ++i) {
  //   ELFIO::section *psec = reader.sections[i];
  //   std::cout << "  [" << i << "] " << psec->get_name() << "\t"
  //             << psec->get_size() << std::endl;
  // Access to section's data
  // const char* p = reader.sections[i]->get_data()
  // }

  auto const entry = reader.get_entry();
  std::printf("[ELF Loader] Entry at 0x%08lx\n", static_cast<uint64_t>(entry));
  return entry;
}
