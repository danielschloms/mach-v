/**
 * @file
 * @brief CV32E40P divider latency of divu, remu (see Divider.hpp).
 */

#pragma once

#include <models/cv32e40p/Divider.hpp>

namespace perf::cv32e40p {

class DividerUnsignedModel : public Divider<false> {};

} // namespace perf::cv32e40p
