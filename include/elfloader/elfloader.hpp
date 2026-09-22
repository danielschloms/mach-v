#pragma once

#include <architecture/riscv.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>

using AccessFlags = uint8_t;

inline constexpr auto x_access_flag = 0b001;
inline constexpr auto w_access_flag = 0b010;
inline constexpr auto r_access_flag = 0b100;

auto load_elf(std::filesystem::path const elf_path) -> std::optional<reg_t>;
