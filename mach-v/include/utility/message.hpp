/**
 * @file
 * @author Daniel Schloms
 * @brief Messages of the simulator itself, on stderr.
 */

#pragma once

#include <cstdio>
#include <cstdlib>
#include <format>
#include <print>
#include <utility>

namespace message {

/// Print an error that makes it impossible to continue, and end the process
/// with EXIT_FAILURE. Not for errors of the guest: those are traps, or end the
/// simulation with machine::request_exit().
template <typename... Args>
[[noreturn, gnu::cold]] auto fatal(std::format_string<Args...> const format,
                                   Args &&...args) -> void {
  std::println(stderr, format, std::forward<Args>(args)...);
  std::exit(EXIT_FAILURE);
}

} // namespace message
