/**
 * @file
 * @author Daniel Schloms
 * @brief The guest registers that a function called by compiled code uses.
 */

#pragma once

#include <architecture/riscv.hpp>
#include <cstdint>

/// x register n
struct XReg {
  reg_t n;
};
/// f register n
struct FReg {
  reg_t n;
};

/// The x and f registers that a called function reads and writes through the
/// CPU, as bit masks (bit i: register i). Compiled code keeps x registers in
/// locals: before the call it stores the ones in either mask, and after it, it
/// reloads the written ones. A register that is missing here has an outdated
/// value in the function, or in the code after the call.
struct GuestRegisters {
  uint32_t x_read = 0;
  uint32_t x_written = 0;
  uint32_t f_read = 0;
  uint32_t f_written = 0;
};

/// The function uses no x or f registers
inline constexpr auto no_registers = GuestRegisters{};

/// The function reads register @a reg
constexpr auto reads(XReg const reg) -> GuestRegisters {
  return {.x_read = uint32_t{1} << reg.n};
}
/// The function reads register @a reg
constexpr auto reads(FReg const reg) -> GuestRegisters {
  return {.f_read = uint32_t{1} << reg.n};
}
/// An immediate is no register
constexpr auto reads(reg_t /*value*/) -> GuestRegisters { return {}; }

/// The function writes register @a reg
constexpr auto writes(XReg const reg) -> GuestRegisters {
  return {.x_written = uint32_t{1} << reg.n};
}
/// The function writes register @a reg
constexpr auto writes(FReg const reg) -> GuestRegisters {
  return {.f_written = uint32_t{1} << reg.n};
}

/// The registers of both @a lhs and @a rhs
constexpr auto operator|(GuestRegisters const lhs, GuestRegisters const rhs)
    -> GuestRegisters {
  return {.x_read = lhs.x_read | rhs.x_read,
          .x_written = lhs.x_written | rhs.x_written,
          .f_read = lhs.f_read | rhs.f_read,
          .f_written = lhs.f_written | rhs.f_written};
}
