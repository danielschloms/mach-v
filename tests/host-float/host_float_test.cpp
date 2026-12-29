/**
 * @file
 * @author Daniel Schloms
 * @brief Compares fpu::compute() and fpu::compare(), which use the FPU of the
 * host, with softfloat: the results and exception flags have to be the same.
 *
 * Usage: host-float-test [random operands per instruction] [seed]
 */

extern "C" {
#include "softfloat.h"
}
#include "../../mach-v/isa/riscv/src/decoder/host_float.hpp"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <print>
#include <span>
#include <vector>

namespace {

/// Random numbers (SplitMix64). Not <random>, which includes the SSE headers of
/// GCC: Clang does not find its own ones, because of the path of libgccjit.h.
class Random {
public:
  explicit Random(uint64_t const seed) : state_(seed) {}

  auto operator()() -> uint64_t {
    state_ += 0x9e3779b97f4a7c15U;
    auto value = state_;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9U;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebU;
    return value ^ (value >> 31U);
  }

private:
  uint64_t state_;
};

/// Bit fields of float32_t and float64_t
template <typename Soft> struct Format {
  using Bits = decltype(Soft::v);
  static constexpr unsigned mantissa_bits = sizeof(Bits) == 4 ? 23 : 52;
  static constexpr unsigned sign_shift = (sizeof(Bits) * 8) - 1;
  static constexpr Bits mantissa_max = (Bits{1} << mantissa_bits) - 1;
  /// Of infinity and NaN
  static constexpr Bits exponent_max =
      (Bits{1} << (sign_shift - mantissa_bits)) - 1;
  static constexpr Bits bias = exponent_max / 2; ///< The exponent of 1.0

  static auto exponent(Bits const value) -> Bits {
    return (value >> mantissa_bits) & exponent_max;
  }

  static auto with_exponent(Bits const value, Bits const exponent) -> Bits {
    return (value & ~(exponent_max << mantissa_bits)) |
           ((exponent & exponent_max) << mantissa_bits);
  }
};

/// Zeros, subnormals, infinities, NaNs, and the numbers around the limits
template <typename Soft>
auto special_operands() -> std::vector<typename Format<Soft>::Bits> {
  using Fmt = Format<Soft>;
  using Bits = Fmt::Bits;
  constexpr Bits width = Fmt::mantissa_bits;
  constexpr auto exponents = std::to_array<Bits>(
      {0, 1, 2, width, width + 1, Fmt::bias / 2, (Fmt::bias / 2) + 1,
       Fmt::bias - width - 1, Fmt::bias - width, Fmt::bias - 1, Fmt::bias,
       Fmt::bias + 1, Fmt::bias + width, Fmt::exponent_max - 2,
       Fmt::exponent_max - 1, Fmt::exponent_max});
  constexpr auto mantissas = std::to_array<Bits>(
      {0, 1, 2, Fmt::mantissa_max / 2, (Fmt::mantissa_max / 2) + 1,
       (Fmt::mantissa_max / 2) + 2, Fmt::mantissa_max - 1, Fmt::mantissa_max});

  std::vector<Bits> operands;
  for (auto const exponent : exponents) {
    for (auto const mantissa : mantissas) {
      auto const value = Fmt::with_exponent(mantissa, exponent);
      operands.push_back(value);
      operands.push_back(value | (Bits{1} << Fmt::sign_shift));
    }
  }
  return operands;
}

/// Test of one instruction with 1 to 3 operands
template <typename Soft, auto SoftOp, typename HostOp> class Test {
  using Fmt = Format<Soft>;
  using Bits = Fmt::Bits;

  struct Operands {
    Bits lhs;
    Bits rhs;    ///< Not of fsqrt
    Bits addend; ///< Only of the fused multiply-add
  };

public:
  explicit Test(char const *name) : name_(name) {}

  /// All pairs of special operands (the addends take turns), in all rounding
  /// modes (static and dynamic), with inexact clear and set
  auto run_special() -> void {
    auto const operands = special_operands<Soft>();
    size_t index = 0;
    for (auto const lhs : operands) {
      for (auto const rhs : operands) {
        for (reg_t mode = rm_rne; mode <= rm_rmm; ++mode) {
          for (reg_t flags = 0; flags <= softfloat_flag_inexact; ++flags) {
            index = (index + 97) % operands.size();
            Operands const values{lhs, rhs, operands[index]};
            compare(values, mode, mode, flags);
            compare(values, rm_dyn, mode, flags);
          }
        }
      }
    }
  }

  /// Random operands, most of them with a result near a limit, where the host
  /// can be used in principle
  auto run_random(uint64_t const count, Random &random) -> void {
    for (uint64_t i = 0; i < count; ++i) {
      auto lhs = static_cast<Bits>(random());
      auto rhs = static_cast<Bits>(random());
      Bits const distance = static_cast<Bits>(random() % 9) - 4;
      switch (i % 7) {
      case 0: // Similar magnitudes: subtraction cancels most bits
        rhs = Fmt::with_exponent(rhs, Fmt::exponent(lhs) + distance);
        break;
      case 1: // Product near the smallest normal number
        rhs = Fmt::with_exponent(rhs,
                                 Fmt::bias + 1 - Fmt::exponent(lhs) + distance);
        break;
      case 2: // Product near the largest number
        rhs = Fmt::with_exponent(rhs, (3 * Fmt::bias) - Fmt::exponent(lhs) +
                                          distance);
        break;
      case 3: // Sum near the smallest normal number
        lhs = Fmt::with_exponent(lhs, random() % 4);
        rhs = Fmt::with_exponent(rhs, random() % 4);
        break;
      case 4: // Quotient near the smallest normal number
        rhs = Fmt::with_exponent(rhs,
                                 Fmt::exponent(lhs) + Fmt::bias - 1 + distance);
        break;
      case 5: // Quotient near the largest number
        rhs =
            Fmt::with_exponent(rhs, Fmt::exponent(lhs) - Fmt::bias + distance);
        break;
      default: // Any operands
        break;
      }
      if (random() % 2 == 0) { // Few significant bits: ties and exact results
        Bits const low_bits =
            Fmt::mantissa_max >> (random() % Fmt::mantissa_bits);
        lhs &= ~low_bits;
        rhs &= ~low_bits;
      }
      auto addend = static_cast<Bits>(random());
      if (random() % 2 == 0) { // As large as the product, which may cancel it
        addend =
            Fmt::with_exponent(addend, Fmt::exponent(lhs) + Fmt::exponent(rhs) -
                                           Fmt::bias + (random() % 3));
      }
      compare({lhs, rhs, addend}, rm_rne, rm_rne, softfloat_flag_inexact);
    }
  }

  /// Print the counts. Fails if the host was never used, as the test then
  /// compares softfloat with itself.
  [[nodiscard]] auto passed() const -> bool {
    std::println("{}: {} operations, {} on the host, {} wrong", name_,
                 n_operations_, n_host_, n_wrong_);
    auto const uses_host =
        fpu::host_is_ieee && (n_operands < 3 || fpu::host_has_fma);
    return n_wrong_ == 0 && (n_host_ > 0) == uses_host;
  }

private:
  template <typename... Args>
  static constexpr auto count(Soft (* /*function*/)(Args...)) -> size_t {
    return sizeof...(Args);
  }
  static constexpr auto n_operands = count(SoftOp);

  /// Call @a function with the operands of the instruction
  static auto call(auto const function, Operands const &operands) -> Soft {
    if constexpr (n_operands == 1) {
      return function(Soft{operands.lhs});
    } else if constexpr (n_operands == 2) {
      return function(Soft{operands.lhs}, Soft{operands.rhs});
    } else {
      return function(Soft{operands.lhs}, Soft{operands.rhs},
                      Soft{operands.addend});
    }
  }

  /// @a rm: the field of the instruction, @a mode: the rounding mode it means
  auto compare(Operands const &operands, reg_t const rm, reg_t const mode,
               reg_t const old_flags) -> void {
    softfloat_roundingMode = static_cast<uint_fast8_t>(mode);
    softfloat_exceptionFlags = 0;
    auto const expected = call(SoftOp, operands).v;
    auto const expected_flags = old_flags | softfloat_exceptionFlags;

    // compute() sets the rounding mode if it calls softfloat
    softfloat_roundingMode = softfloat_round_odd;
    softfloat_exceptionFlags = 0;
    // With a static mode, frm is another one, which must not be used
    auto const frm_value = rm == rm_dyn ? mode : (mode + 1) % 5;
    cpu_.state.csrs[fcsr] = (frm_value << frm_shift) | old_flags;
    auto const result =
        call(
            [&](auto const... values) -> Soft {
              return fpu::compute<SoftOp, HostOp>(&cpu_, rm, values...);
            },
            operands)
            .v;
    auto const flags = cpu_.state.csrs[fcsr] & fflags_mask;

    ++n_operations_;
    // compute() may have changed it
    // cppcheck-suppress knownConditionTrueFalse
    n_host_ += softfloat_roundingMode == softfloat_round_odd ? 1 : 0;
    if (result == expected && flags == expected_flags) {
      return;
    }
    if (++n_wrong_ <= 5) {
      std::println(
          "{} {:#x}, {:#x}, {:#x}, rounding mode {}: {:#x}, flags {:#x}, "
          "expected {:#x}, flags {:#x}",
          name_, operands.lhs, operands.rhs, operands.addend, mode, result,
          flags, expected, expected_flags);
    }
  }

  CPU cpu_;
  char const *name_;
  uint64_t n_operations_ = 0;
  uint64_t n_host_ = 0;
  uint64_t n_wrong_ = 0;
};

template <typename Soft, auto SoftOp, typename HostOp>
auto test(char const *name, uint64_t const count, uint64_t const seed) -> bool {
  Random random(seed);
  Test<Soft, SoftOp, HostOp> test(name);
  test.run_special();
  test.run_random(count, random);
  return test.passed();
}

/// Test of a comparison: all pairs of special operands, and random operands,
/// half of them equal or next to each other
template <typename Soft, auto SoftOp, typename HostOp>
auto test_comparison(char const *name, uint64_t const count,
                     uint64_t const seed) -> bool {
  using Bits = decltype(Soft::v);
  CPU cpu;
  uint64_t n_operations = 0;
  uint64_t n_wrong = 0;
  auto const check = [&](Bits const lhs, Bits const rhs) -> void {
    softfloat_exceptionFlags = 0;
    reg_t const expected = SoftOp(Soft{lhs}, Soft{rhs}) ? 1 : 0;
    reg_t const expected_flags = softfloat_exceptionFlags;
    softfloat_exceptionFlags = 0;
    cpu.state.csrs[fcsr] = 0;
    auto const result =
        fpu::compare<SoftOp, HostOp>(&cpu, Soft{lhs}, Soft{rhs});
    ++n_operations;
    if (result != expected || cpu.state.csrs[fcsr] != expected_flags) {
      ++n_wrong;
    }
  };
  auto const operands = special_operands<Soft>();
  for (auto const lhs : operands) {
    for (auto const rhs : operands) {
      check(lhs, rhs);
    }
  }
  Random random(seed);
  for (uint64_t i = 0; i < count / 2; ++i) {
    auto const lhs = static_cast<Bits>(random());
    check(lhs, static_cast<Bits>(lhs + (random() % 3) - 1));
    check(lhs, static_cast<Bits>(random()));
  }
  std::println("{}: {} operations, {} wrong", name, n_operations, n_wrong);
  return n_wrong == 0;
}

} // namespace

auto main(int argc, char **argv) -> int {
  auto const args = std::span(argv, static_cast<size_t>(argc));
  auto const count =
      args.size() > 1 ? std::strtoull(args[1], nullptr, 10) : 5'000'000;
  auto const seed = args.size() > 2 ? std::strtoull(args[2], nullptr, 10) : 1;

  auto passed = true;
  passed &= test<float32_t, f32_add, std::plus<>>("fadd.s", count, seed);
  passed &= test<float32_t, f32_sub, std::minus<>>("fsub.s", count, seed);
  passed &= test<float32_t, f32_mul, std::multiplies<>>("fmul.s", count, seed);
  passed &= test<float64_t, f64_add, std::plus<>>("fadd.d", count, seed);
  passed &= test<float64_t, f64_sub, std::minus<>>("fsub.d", count, seed);
  passed &= test<float64_t, f64_mul, std::multiplies<>>("fmul.d", count, seed);
  passed &= test<float32_t, f32_div, std::divides<>>("fdiv.s", count, seed);
  passed &= test<float32_t, f32_sqrt, fpu::HostSqrt>("fsqrt.s", count, seed);
  passed &= test<float64_t, f64_div, std::divides<>>("fdiv.d", count, seed);
  passed &= test<float64_t, f64_sqrt, fpu::HostSqrt>("fsqrt.d", count, seed);
  passed &= test<float32_t, f32_mulAdd, fpu::HostFma>("fmadd.s", count, seed);
  passed &= test<float64_t, f64_mulAdd, fpu::HostFma>("fmadd.d", count, seed);
  passed &=
      test_comparison<float32_t, f32_eq, std::equal_to<>>("feq.s", count, seed);
  passed &=
      test_comparison<float32_t, f32_lt, std::less<>>("flt.s", count, seed);
  passed &= test_comparison<float32_t, f32_le, std::less_equal<>>("fle.s",
                                                                  count, seed);
  passed &=
      test_comparison<float64_t, f64_eq, std::equal_to<>>("feq.d", count, seed);
  passed &=
      test_comparison<float64_t, f64_lt, std::less<>>("flt.d", count, seed);
  passed &= test_comparison<float64_t, f64_le, std::less_equal<>>("fle.d",
                                                                  count, seed);
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
