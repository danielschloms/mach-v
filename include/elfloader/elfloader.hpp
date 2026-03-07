#pragma once

#include <cstdint>
#include <filesystem>

auto load_elf(std::filesystem::path elf_path, uint8_t *memory,
              unsigned system_memory_size) -> uint64_t;
