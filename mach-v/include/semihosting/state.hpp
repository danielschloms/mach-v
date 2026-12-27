/**
 * @file
 * @author Daniel Schloms
 * @brief The state of semihosting: the files the guest has opened on the host.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdio>

namespace semihosting {

/// A file the guest has opened, or a free file descriptor
struct HostFile {
  FILE *host_stream = nullptr;
  bool is_open = false;
  bool is_tty = false;
  bool is_features = false;
  bool dont_close_host_stream = false;
  /// Position in :semihosting-features, at most its size
  size_t features_pos = 0;
};

/// Files the guest can have open at the same time
// TODO: allow more (with map or growing vector?)
inline constexpr size_t max_files = 4096;

/// The state of semihosting, kept between calls
struct State {
  int error_number = 0;                    ///< Result of SYS_ERRNO
  std::array<HostFile, max_files> files{}; ///< By file descriptor
};

} // namespace semihosting
