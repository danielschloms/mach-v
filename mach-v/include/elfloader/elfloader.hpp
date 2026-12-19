/**
 * @file
 * @author Daniel Schloms
 * @brief Loads ELF programs into the simulated memory.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstdint>
#include <filesystem>
#include <optional>

using AccessFlags = uint8_t;

inline constexpr uint8_t x_access_flag = 0b001U;
inline constexpr uint8_t w_access_flag = 0b010U;
inline constexpr uint8_t r_access_flag = 0b100U;

auto load_elf(std::filesystem::path const &elf_path) -> std::optional<reg_t>;
