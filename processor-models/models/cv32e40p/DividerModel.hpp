/**
 * @file
 * @brief CV32E40P divider latency of div, rem (see Divider.hpp).
 */

#pragma once

#include <models/cv32e40p/Divider.hpp>

namespace perf::cv32e40p {

class DividerModel : public Divider<true> {};

} // namespace perf::cv32e40p
