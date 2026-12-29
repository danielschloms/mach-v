/**
 * @file
 * @author Daniel Schloms
 * @brief Loads ELF programs into the simulated memory.
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <isa/traits.hpp>
#include <optional>

/// Access rights of a memory region or segment, a combination of *_access_flag
using AccessFlags = uint8_t;

inline constexpr uint8_t x_access_flag = 0b001U; ///< Executable
inline constexpr uint8_t w_access_flag = 0b010U; ///< Writable
inline constexpr uint8_t r_access_flag = 0b100U; ///< Readable

/// Load the segments of @a elf_path into memory. Returns the entry point, or
/// nothing on failure.
auto load_elf(std::filesystem::path const &elf_path)
    -> std::optional<isa::addr_t>;
