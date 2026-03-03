/*
Copyright (C) 2001-present by Serge Lamikhov-Center

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
*/

#include <cmath>
#include <cstdint>
#include <elfio/elfio.hpp>
#include <elfio/elfio_dump.hpp>
#include <format>
#include <iomanip>
#include <iostream>
#include <math.h>

using namespace ELFIO;

constexpr auto ram_size = 128000;
constexpr auto rom_size = 128000;
auto memory = std::array<uint8_t, ram_size + rom_size>{0};

int main(int argc, char **argv) {
  if (argc != 2) {
    std::cout << "Usage: tutorial <elf_file>" << std::endl;
    return 1;
  }

  // Create an elfio reader
  elfio reader;

  // Load ELF data
  if (!reader.load(argv[1])) {
    std::cout << "Can't find or process ELF file " << argv[1] << std::endl;
    return 2;
  }

  dump::header(std::cout, reader);

  std::cout << "Machine           : ";
  std::cout << dump::str_machine(reader.get_machine()) << "\n";

  reader.get_entry();

  // Print ELF file properties
  std::cout << "ELF file class    : ";
  std::cout << dump::str_class(reader.get_class()) << "\n";

  std::cout << "ELF file encoding : ";
  std::cout << dump::str_endian(reader.get_encoding()) << "\n";

  // Print ELF file sections info
  Elf_Half n_sections = reader.sections.size();

  // Print ELF file segments info
  Elf_Half n_segments = reader.segments.size();
  std::cout << "Number of segments: " << n_segments << std::endl;
  for (int i = 0; i < n_segments; ++i) {
    const segment *pseg = reader.segments[i];
    std::cout << std::format("[{}]", i) << " | "
              << dump::str_segment_flag(pseg->get_flags()) << " | "
              << std::format("VA: 0x{:0>8x} | ", pseg->get_virtual_address())
              << std::format("Memsize: 0x{:x}\n", pseg->get_memory_size());
    // Access to segments's data
    const char *p = reader.segments[i]->get_data();
    // std::cout << "Segdata " << i << ": " << p << "\n";
  }

  return 0;
}
