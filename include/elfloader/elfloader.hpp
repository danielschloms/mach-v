#pragma once

#include <filesystem>

auto load_elf(std::filesystem::path elf_path) -> bool;
