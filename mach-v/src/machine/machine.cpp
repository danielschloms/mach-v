/**
 * @file
 * @author Daniel Schloms
 * @brief This file defines the simulated machine.
 */

#include <machine/machine.hpp>

namespace machine {

// constinit: large zero-initialized parts must not be cleared at startup, which
// would touch all of their pages
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
constinit Machine instance;

} // namespace machine
