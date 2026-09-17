#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>

auto load_elf(std::filesystem::path const elf_path, uint8_t *memory,
              size_t system_memory_size) -> reg_t;
