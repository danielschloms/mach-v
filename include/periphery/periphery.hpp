/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides the API for the registration and usage memory
 * mapped devices.
 */

#pragma once

#include <periphery/memory_mapped_device.hpp>

auto register_device(MemoryMappedDevice *device) -> bool;

auto read_memory_mapped_address(reg_t const address, void *dest,
                                size_t const n_bytes) -> bool;

auto write_memory_mapped_address(reg_t const address, void const *src,
                                 size_t const n_bytes) -> bool;