/**
 * @file
 * @author Daniel Schloms
 * @brief The end of a run: one way to end the simulation from anywhere on the
 * execution thread.
 */

#pragma once

#include <cstdint>
#include <functional>

namespace machine {

// Exit codes of the simulator for faults of the guest. A guest may also use
// them as its own exit code, the message on stderr tells them apart.

/// An instruction cannot be fetched
inline constexpr int64_t exit_code_fetch_fault = 3;
/// Illegal instruction, or a reserved encoding
inline constexpr int64_t exit_code_illegal_instruction = 4;
/// Any trap, with --stop-on-trap
inline constexpr int64_t exit_code_trap = 5;

/// Set what request_exit() does before it ends the process: main() prints the
/// statistics of the run. The hook must not return to the guest.
auto set_exit_hook(std::function<void()> hook) -> void;

/**
 * @brief End the simulation with the exit code @a code of the guest: run the
 * exit hook, flush all output streams and end the process.
 *
 * Call it on the execution thread. The process ends without running
 * destructors or joining the background compiler: a batch that is still
 * compiling is of no use anymore, and waiting for it can take longer than the
 * whole simulation.
 *
 * The host only reports the low 8 bits of an exit code. A nonzero code whose
 * low 8 bits are 0 becomes 1, so it is not taken for success.
 */
[[noreturn]] auto request_exit(int64_t code) -> void;

} // namespace machine
