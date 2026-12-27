/**
 * @file
 * @author Daniel Schloms
 * @brief This file defines the simulated machine.
 */

#include <machine/machine.hpp>

namespace machine {

// constinit: its large parts must not be cleared at startup, which would touch
// all of their pages. All members start as zero, else the whole object,
// including the memory, would be stored in the executable.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
constinit Machine instance;

} // namespace machine
