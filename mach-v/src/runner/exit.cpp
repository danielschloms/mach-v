/**
 * @file
 * @author Daniel Schloms
 * @brief The end of a run (see runner/exit.hpp).
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <runner/exit.hpp>
#include <utility>

namespace machine {

namespace {

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::function<void()> exit_hook;

// What the host reports for exit code code: its low 8 bits, but not 0 for a
// nonzero code
constexpr auto host_status(int64_t const code) -> int {
  auto const status = static_cast<int>(static_cast<uint64_t>(code) & 0xffU);
  return code != 0 && status == 0 ? 1 : status;
}

static_assert(host_status(0) == 0);
static_assert(host_status(-1) == 255);
static_assert(host_status(256) == 1);

} // namespace

auto set_exit_hook(std::function<void()> hook) -> void {
  exit_hook = std::move(hook);
}

auto request_exit(int64_t const code) -> void {
  // Taken out first, so that an exit requested by the hook does not run it
  // again
  if (auto const hook = std::exchange(exit_hook, nullptr)) {
    hook();
  }
  // Also the files the guest opened (semihosting)
  std::fflush(nullptr);
  std::_Exit(host_status(code));
}

} // namespace machine
