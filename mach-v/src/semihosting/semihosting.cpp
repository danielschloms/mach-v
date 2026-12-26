/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements RISC-V semihosting functionality.
 */

#include <algorithm>
#include <architecture/riscv.hpp>
#include <array>
#include <cerrno>
#include <cpu/cpu.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mmu/mmu.hpp>
#include <optional>
#include <print>
#include <runner/exit.hpp>
#include <semihosting/semihosting.hpp>
#include <span>
#include <string>
#include <utility>

// --- Private structs & constants ---

// Semihosting operations
constexpr auto sys_clock = 0x10;
constexpr auto sys_close = 0x02;
constexpr auto sys_elapsed = 0x30;
constexpr auto sys_errno = 0x13;
constexpr auto sys_exit = 0x18;
constexpr auto sys_exit_extended = 0x20;
constexpr auto sys_flen = 0x0c;
constexpr auto sys_get_cmdline = 0x15;
constexpr auto sys_heapinfo = 0x16;
constexpr auto sys_iserror = 0x08;
constexpr auto sys_istty = 0x09;
constexpr auto sys_open = 0x01;
constexpr auto sys_read = 0x06;
constexpr auto sys_readc = 0x07;
constexpr auto sys_remove = 0x0e;
constexpr auto sys_rename = 0x0f;
constexpr auto sys_seek = 0x0a;
constexpr auto sys_system = 0x12;
constexpr auto sys_tickfreq = 0x31;
constexpr auto sys_time = 0x11;
constexpr auto sys_tmpnam = 0x0d;
constexpr auto sys_write = 0x05;
constexpr auto sys_writec = 0x03;
constexpr auto sys_write0 = 0x04;

constexpr auto sh_string(reg_t const op_number) -> char const * {
  switch (op_number) {
  case sys_clock:
    return "SYS_CLOCK";
  case sys_close:
    return "SYS_CLOSE";
  case sys_elapsed:
    return "SYS_ELAPSED";
  case sys_errno:
    return "SYS_ERRNO";
  case sys_exit:
    return "SYS_EXIT";
  case sys_exit_extended:
    return "SYS_EXIT_EXTENDED";
  case sys_flen:
    return "SYS_FLEN";
  case sys_get_cmdline:
    return "SYS_GET_CMDLINE";
  case sys_heapinfo:
    return "SYS_HEAPINFO";
  case sys_iserror:
    return "SYS_ISERROR";
  case sys_istty:
    return "SYS_ISTTY";
  case sys_open:
    return "SYS_OPEN";
  case sys_read:
    return "SYS_READ";
  case sys_readc:
    return "SYS_READC";
  case sys_remove:
    return "SYS_REMOVE";
  case sys_rename:
    return "SYS_RENAME";
  case sys_seek:
    return "SYS_SEEK";
  case sys_system:
    return "SYS_SYSTEM";
  case sys_tickfreq:
    return "SYS_TICKFREQ";
  case sys_time:
    return "SYS_TIME";
  case sys_tmpnam:
    return "SYS_TMPNAM";
  case sys_write:
    return "SYS_WRITE";
  case sys_writec:
    return "SYS_WRITEC";
  case sys_write0:
    return "SYS_WRITE0";
  default:
    return "Invalid semihosting number";
  }
}

// NOLINTBEGIN(readability-identifier-naming)
// SYS_EXIT reason codes
// Hardware vector reason codes
constexpr auto ADP_Stopped_BranchThroughZero = 0x20000;
constexpr auto ADP_Stopped_UndefinedInstr = 0x20001;
constexpr auto ADP_Stopped_SoftwareInterrupt = 0x20002;
constexpr auto ADP_Stopped_PrefetchAbort = 0x20003;
constexpr auto ADP_Stopped_DataAbort = 0x20004;
constexpr auto ADP_Stopped_AddressException = 0x20005;
constexpr auto ADP_Stopped_IRQ = 0x20006;
constexpr auto ADP_Stopped_FIQ = 0x20007;

// Software reason codes
constexpr auto ADP_Stopped_BreakPoint = 0x20020;
constexpr auto ADP_Stopped_WatchPoint = 0x20021;
constexpr auto ADP_Stopped_StepComplete = 0x20022;
constexpr auto ADP_Stopped_RunTimeErrorUnknown = 0x20023;
constexpr auto ADP_Stopped_InternalError = 0x20024;
constexpr auto ADP_Stopped_UserInterruption = 0x20025;
constexpr auto ADP_Stopped_ApplicationExit = 0x20026;
constexpr auto ADP_Stopped_StackOverflow = 0x20027;
constexpr auto ADP_Stopped_DivisionByZero = 0x20028;
constexpr auto ADP_Stopped_OSSpecific = 0x20029;

// Semihosting feature bits
constexpr uint8_t SHFB_MAGIC_0 = 0x53;
constexpr uint8_t SHFB_MAGIC_1 = 0x48;
constexpr uint8_t SHFB_MAGIC_2 = 0x46;
constexpr uint8_t SHFB_MAGIC_3 = 0x42;
constexpr uint8_t SHFB_EXT_EXIT_EXTENDED = 0b1;
constexpr uint8_t SHFB_EXT_STDOUT_STDERR = 0b10;
// NOLINTEND(readability-identifier-naming)

constexpr auto exit_reason_string(reg_t const reason) {
  switch (reason) {
  case ADP_Stopped_BranchThroughZero:
    return "ADP_Stopped_BranchThroughZero";
  case ADP_Stopped_UndefinedInstr:
    return "ADP_Stopped_UndefinedInstr";
  case ADP_Stopped_SoftwareInterrupt:
    return "ADP_Stopped_SoftwareInterrupt";
  case ADP_Stopped_PrefetchAbort:
    return "ADP_Stopped_PrefetchAbort";
  case ADP_Stopped_DataAbort:
    return "ADP_Stopped_DataAbort";
  case ADP_Stopped_AddressException:
    return "ADP_Stopped_AddressException";
  case ADP_Stopped_IRQ:
    return "ADP_Stopped_IRQ";
  case ADP_Stopped_FIQ:
    return "ADP_Stopped_FIQ";
  case ADP_Stopped_BreakPoint:
    return "ADP_Stopped_BreakPoint";
  case ADP_Stopped_WatchPoint:
    return "ADP_Stopped_WatchPoint";
  case ADP_Stopped_StepComplete:
    return "ADP_Stopped_StepComplete";
  case ADP_Stopped_RunTimeErrorUnknown:
    return "ADP_Stopped_RunTimeErrorUnknown";
  case ADP_Stopped_InternalError:
    return "ADP_Stopped_InternalError";
  case ADP_Stopped_UserInterruption:
    return "ADP_Stopped_UserInterruption";
  case ADP_Stopped_ApplicationExit:
    return "ADP_Stopped_ApplicationExit";
  case ADP_Stopped_StackOverflow:
    return "ADP_Stopped_StackOverflow";
  case ADP_Stopped_DivisionByZero:
    return "ADP_Stopped_DivisionByZero";
  case ADP_Stopped_OSSpecific:
    return "ADP_Stopped_OSSpecific";
  default:
    return "Invalid SYS_EXIT reason";
  }
}

constexpr uint8_t feature_byte_0 =
    SHFB_EXT_EXIT_EXTENDED | SHFB_EXT_STDOUT_STDERR;
constexpr auto feature_bytes = std::to_array(
    {SHFB_MAGIC_0, SHFB_MAGIC_1, SHFB_MAGIC_2, SHFB_MAGIC_3, feature_byte_0});

/// Return value of an operation that failed (-1)
constexpr auto sh_failed = ~reg_t{0};
constexpr char const *sh_tty_path = ":tt";
constexpr char const *sh_feature_bits_path = ":semihosting-features";

struct HostFile {
  FILE *host_stream = nullptr;
  bool is_open = false;
  bool is_tty = false;
  bool is_features = false;
  bool dont_close_host_stream = false;
  /// Position in :semihosting-features, at most feature_bytes.size()
  size_t features_pos = 0;
};

constexpr auto opening_mode_map = std::to_array(
    {"r", "rb", "r+", "r+b", "w", "wb", "w+", "w+b", "a", "ab", "a+", "a+b"});

// --- Private globals ---

namespace {
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
int sh_errno = 0;
// TODO: allow more (with map or growing vector?)
constexpr auto max_files = 4096;
auto file_map = std::array<HostFile, max_files>{HostFile{}};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
} // namespace

// --- Private function declarations ---

/**
 * @brief Find the lowest available file descriptor in global file map
 * @returns The lowest fd whose HostFile is closed
 */
auto find_lowest_available_fd() -> int;

/**
 * @brief The @a n_bytes of guest memory at @a address, for the operation @a
 * name. nullopt (and errno EFAULT, with a warning): not accessible.
 */
auto guest_buffer(char const *name, reg_t address, reg_t n_bytes,
                  AccessFlags access_flags)
    -> std::optional<std::span<uint8_t>>;

/// The parameter block at @a param of the operation @a name. nullopt: see
/// guest_buffer().
template <size_t n_fields>
auto read_fields(char const *name, reg_t param)
    -> std::optional<std::array<reg_t, n_fields>>;

// NOLINTBEGIN(readability-identifier-naming)
auto handle_SYS_CLOSE(reg_t param) -> reg_t;
[[noreturn]] auto handle_SYS_EXIT(reg_t param) -> void;
[[noreturn]] auto handle_SYS_EXIT_EXTENDED(reg_t param) -> void;
auto handle_SYS_FLEN(reg_t param) -> reg_t;
auto handle_SYS_ISTTY(reg_t param) -> reg_t;
auto handle_SYS_OPEN(reg_t param) -> reg_t;
auto handle_SYS_READ(reg_t param) -> reg_t;
auto handle_SYS_SEEK(reg_t param) -> reg_t;
auto handle_SYS_WRITE(reg_t param) -> reg_t;
auto handle_SYS_WRITEC(reg_t param) -> reg_t;
auto handle_SYS_WRITE0(reg_t param) -> reg_t;
// NOLINTEND(readability-identifier-naming)

// --- Public function definitions ---

auto semihosting_call(CPU &cpu) -> void {
  // Operation number is stored in a0
  auto const op_number = cpu.registers[a0];
  // Parameter is stored in a1
  auto const param = cpu.registers[a1];
  reg_t retval = -1;
  switch (op_number) {
  case sys_close:
    retval = handle_SYS_CLOSE(param);
    break;
  case sys_errno:
    retval = static_cast<reg_t>(sh_errno);
    break;
  case sys_exit:
    handle_SYS_EXIT(param);
  case sys_exit_extended:
    handle_SYS_EXIT_EXTENDED(param);
  case sys_flen:
    retval = handle_SYS_FLEN(param);
    break;
  case sys_istty:
    retval = handle_SYS_ISTTY(param);
    break;
  case sys_open:
    retval = handle_SYS_OPEN(param);
    break;
  case sys_read:
    retval = handle_SYS_READ(param);
    break;
  case sys_readc:
    retval = static_cast<reg_t>(std::getchar());
    break;
  case sys_seek:
    retval = handle_SYS_SEEK(param);
    break;
  case sys_write:
    retval = handle_SYS_WRITE(param);
    break;
  case sys_writec:
    retval = handle_SYS_WRITEC(param);
    break;
  case sys_write0:
    retval = handle_SYS_WRITE0(param);
    break;
  // Not implemented
  case sys_clock:
  case sys_elapsed:
  case sys_get_cmdline:
  case sys_heapinfo:
  case sys_iserror:
  case sys_remove:
  case sys_rename:
  case sys_system:
  case sys_tickfreq:
  case sys_time:
  case sys_tmpnam:
    std::println(stderr,
                 "[Semihosting] Warning, operation 0x{:x} ({}) not implemented",
                 static_cast<uint64_t>(op_number), sh_string(op_number));
    break;
  default:
    std::println(
        stderr,
        "[Semihosting] Warning, illegal semihosting operation number 0x{:x}",
        static_cast<uint64_t>(op_number));
    break;
  }

  // Return value shall be stored in a0
  cpu.write_reg(a0, retval);
}

// --- Private function definitions ---

// TODO: can be improved:
// Track some int lowest_fd. When a file is opened it's assigned lowest_fd, if
// lowest_fd != -1. After opening, the new lowest fd is searched linearly
// starting from the old lowest_fd. When closing a file, if that file's fd is
// lower than lowest_fd, set lowest_fd to that file's fd.
auto find_lowest_available_fd() -> int {
  auto const *const file = std::ranges::find_if(
      file_map, [](auto const &entry) -> bool { return !entry.is_open; });
  return file == file_map.end()
             ? -1
             : static_cast<int>(std::distance(file_map.cbegin(), file));
}

auto guest_buffer(char const *const name, reg_t const address,
                  reg_t const n_bytes, AccessFlags const access_flags)
    -> std::optional<std::span<uint8_t>> {
  auto const buffer = MMU::guest_span(address, n_bytes, access_flags);
  if (!buffer) {
    std::println(stderr,
                 "[Semihosting - {}] Warning, cannot access {} bytes of guest "
                 "memory at 0x{:x}",
                 name, n_bytes, address);
    sh_errno = EFAULT;
  }
  return buffer;
}

template <size_t n_fields>
auto read_fields(char const *const name, reg_t const param)
    -> std::optional<std::array<reg_t, n_fields>> {
  auto fields = std::array<reg_t, n_fields>{0};
  auto const block = guest_buffer(name, param, sizeof(fields), r_access_flag);
  if (!block) {
    return std::nullopt;
  }
  std::memcpy(fields.data(), block->data(), sizeof(fields));
  return fields;
}

// SH call handlers

auto handle_SYS_CLOSE(reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const block = read_fields<1>("SYS_CLOSE", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];

  if (fd >= file_map.size()) {
    std::println(
        stderr, "[Semihosting - SYS_CLOSE] Warning, invalid file descriptor {}",
        fd);
    sh_errno = EBADF;
    return sh_failed;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_CLOSE] Warning, host stream not open");
    sh_errno = EBADF;
    return sh_failed;
  }

  // The descriptor is free again, without the properties of this file
  auto const file = std::exchange(file_map[fd], HostFile{});
  if (file.is_features || file.dont_close_host_stream) {
    return 0;
  }

  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): file_map owns the stream
  if (std::fclose(file.host_stream) != 0) {
    std::println(stderr, "[Semihosting - SYS_CLOSE] Warning, fclose() failed");
    sh_errno = errno;
    return sh_failed;
  }

  return 0;
}

auto handle_SYS_EXIT(reg_t const param) -> void {
#if MACHV_XLEN == 64
  // param: pointer to 2 fields
  // Field 1: exit reason
  // Field 2: exit code
  auto const block = read_fields<2>("SYS_EXIT", param);
  if (!block) {
    machine::request_exit(1);
  }
  auto const &fields = *block;
  auto const reason = fields[0];
  auto const subcode = static_cast<signed_reg_t>(fields[1]);
  std::println("[Semihosting- SYS_EXIT] {}, subcode {}\n",
               exit_reason_string(reason), subcode);
  // Exit with subcode for ADP_Stopped_ApplicationExit, otherwise 1
  auto const exit_code = reason == ADP_Stopped_ApplicationExit ? subcode : 1;
  machine::request_exit(exit_code);
#else // RV32
  // param: exit reason
  std::println("[Semihosting- SYS_EXIT] {}", exit_reason_string(param));
  // Exit with 0 for ADP_Stopped_ApplicationExit, otherwise 1
  auto const exit_code =
      static_cast<int64_t>(param != ADP_Stopped_ApplicationExit);
  machine::request_exit(exit_code);
#endif
}

auto handle_SYS_EXIT_EXTENDED(reg_t const param) -> void {
  // param: pointer to 2 fields
  // Field 1: exit reason
  // Field 2: exit code
  auto const block = read_fields<2>("SYS_EXIT_EXTENDED", param);
  if (!block) {
    machine::request_exit(1);
  }
  auto const &fields = *block;
  auto const reason = fields[0];
  auto const subcode = static_cast<signed_reg_t>(fields[1]);
  std::println("[Semihosting - SYS_EXIT_EXTENDED] {}, subcode {}",
               exit_reason_string(reason), subcode);
  // Exit with subcode for ADP_Stopped_ApplicationExit, otherwise 1
  auto const exit_code = reason == ADP_Stopped_ApplicationExit ? subcode : 1;
  machine::request_exit(exit_code);
}

auto handle_SYS_FLEN(reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const block = read_fields<1>("SYS_FLEN", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];

  if (fd >= file_map.size()) {
    std::println(stderr,
                 "[Semihosting - SYS_FLEN] Warning, invalid file descriptor {}",
                 fd);
    sh_errno = EBADF;
    return sh_failed;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_FLEN] Warning, host stream not open");
    sh_errno = EBADF;
    return sh_failed;
  }

  if (file_map[fd].is_features) {
    return static_cast<reg_t>(sizeof(feature_bytes));
  }

  auto *host_stream = file_map[fd].host_stream;
  auto const saved_position = std::ftell(host_stream);
  std::fseek(host_stream, 0, SEEK_END);
  auto const flen = std::ftell(host_stream);
  std::fseek(host_stream, saved_position, SEEK_SET);
  return static_cast<reg_t>(flen);
}

auto handle_SYS_ISTTY(reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const block = read_fields<1>("SYS_ISTTY", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];

  if (fd >= file_map.size()) {
    std::println(
        stderr, "[Semihosting - SYS_ISTTY] Warning, invalid file descriptor {}",
        fd);
    sh_errno = EBADF;
    return sh_failed;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_ISTTY] Warning, host stream not open");
    sh_errno = EBADF;
    return sh_failed;
  }

  return static_cast<reg_t>(file_map[fd].is_tty);
}

auto handle_SYS_OPEN(reg_t const param) -> reg_t {
  // param: pointer to 3 fields
  // Field 1: File/device name string pointer
  // Field 2: Opening mode
  // Field 3: File/device name string length
  auto const block = read_fields<3>("SYS_OPEN", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const file_name_addr = fields[0];
  auto const opening_mode = fields[1];
  auto const file_name_len = fields[2];

  if (opening_mode >= opening_mode_map.size()) {
    std::println(
        stderr,
        "[Semihosting - SYS_OPEN] Warning, invalid opening mode number {}",
        static_cast<uint64_t>(opening_mode));
    sh_errno = EINVAL;
    return sh_failed;
  }

  auto const fd = find_lowest_available_fd();
  if (fd == -1) {
    std::println(stderr,
                 "[Semihosting - SYS_OPEN] Warning, no available fd found");
    sh_errno = EMFILE;
    return sh_failed;
  }

  auto const name_buffer =
      guest_buffer("SYS_OPEN", file_name_addr, file_name_len, r_access_flag);
  if (!name_buffer) {
    return sh_failed;
  }
  // A copy, as fopen() needs a null terminator, which the guest may have left
  // out: the length does not include it
  auto const file_name = std::string(name_buffer->begin(), name_buffer->end());

  if (file_name == sh_feature_bits_path) {
    // Open feature bits file handle
    if (opening_mode > 1) {
      // Per spec: feature bits path can only be opened with modes 0 (r) and 1
      // (rb)
      std::println(stderr,
                   "[Semihosting - SYS_OPEN] Warning, invalid opening mode "
                   "number {} for :semihosting-features",
                   static_cast<uint64_t>(opening_mode));
      sh_errno = EINVAL;
      return sh_failed;
    }
    file_map[fd].is_features = true;
    file_map[fd].is_open = true;
    return fd;
  }

  if (file_name == sh_tty_path) {
    // Open stdin/stdout/stderr
    if (opening_mode < 4) {
      // Opening modes 0-3 are read -> stdin
      file_map[fd].host_stream = stdin;
    } else if (opening_mode < 8) {
      // Per spec: opening modes 4-7 are stdout
      file_map[fd].host_stream = stdout;
    } else {
      // Invalid opening modes already checked earlier
      // Per spec: opening modes 8-11 are stderr
      file_map[fd].host_stream = stderr;
    }
    file_map[fd].is_tty = true;
    file_map[fd].is_open = true;
    file_map[fd].dont_close_host_stream = true;
    return fd;
  }

  // Open regular file
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): file_map owns the stream
  file_map[fd].host_stream =
      std::fopen(file_name.c_str(), opening_mode_map[opening_mode]);
  if (file_map[fd].host_stream == nullptr) {
    std::println(stderr, "[Semihosting - SYS_OPEN] Warning, fopen() failed");
    sh_errno = errno;
    return sh_failed;
  }

  file_map[fd].is_open = true;
  return fd;
}

auto handle_SYS_READ(reg_t const param) -> reg_t {
  auto const block = read_fields<3>("SYS_READ", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];
  auto const dest_addr = fields[1];
  auto const n_bytes = fields[2];

  if (fd >= file_map.size()) {
    std::println(stderr,
                 "[Semihosting - SYS_READ] Warning, invalid file descriptor {}",
                 fd);
    sh_errno = EBADF;
    return n_bytes;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_READ] Warning, host stream not open");
    sh_errno = EBADF;
    return n_bytes;
  }

  // Not writable for the guest (e.g. the ROM): nothing is read
  auto const dest = guest_buffer("SYS_READ", dest_addr, n_bytes, w_access_flag);
  if (!dest) {
    return n_bytes;
  }

  if (file_map[fd].is_features) {
    auto &pos = file_map[fd].features_pos;
    // SYS_SEEK does not go beyond the end, so this cannot underflow
    auto const n_to_read =
        std::min(static_cast<size_t>(n_bytes), feature_bytes.size() - pos);
    std::ranges::copy(std::span{feature_bytes}.subspan(pos, n_to_read),
                      dest->begin());
    pos += n_to_read;
    return n_bytes - n_to_read;
  }
  auto const n_read =
      std::fread(dest->data(), 1, dest->size(), file_map[fd].host_stream);
  return n_bytes - n_read;
}

auto handle_SYS_SEEK(reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const block = read_fields<2>("SYS_SEEK", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];
  auto const seek_pos = fields[1];

  if (fd >= file_map.size()) {
    std::println(stderr,
                 "[Semihosting - SYS_SEEK] Warning, invalid file descriptor {}",
                 fd);
    sh_errno = EBADF;
    return sh_failed;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_SEEK] Warning, host stream not open");
    sh_errno = EBADF;
    return sh_failed;
  }

  if (file_map[fd].is_features) {
    file_map[fd].features_pos =
        std::min(sizeof(feature_bytes), static_cast<size_t>(seek_pos));
    return 0;
  }

  auto const res = std::fseek(file_map[fd].host_stream,
                              static_cast<long>(seek_pos), SEEK_SET);
  if (res < 0) {
    sh_errno = errno;
    return sh_failed;
  }
  return 0;
}

auto handle_SYS_WRITE(reg_t const param) -> reg_t {
  auto const block = read_fields<3>("SYS_WRITE", param);
  if (!block) {
    return sh_failed;
  }
  auto const &fields = *block;
  auto const fd = fields[0];
  auto const src_addr = fields[1];
  auto const n_bytes = fields[2];

  if (fd >= file_map.size()) {
    std::println(
        stderr, "[Semihosting - SYS_WRITE] Warning, invalid file descriptor {}",
        fd);
    sh_errno = EBADF;
    return n_bytes;
  }

  if (!file_map[fd].is_open) {
    std::println(stderr,
                 "[Semihosting - SYS_WRITE] Warning, host stream not open");
    sh_errno = EBADF;
    return n_bytes;
  }

  if (file_map[fd].is_features) {
    std::println(stderr,
                 "[Semihosting - SYS_WRITE] Warning, trying to write to "
                 "feature bytes \"file\"");
    sh_errno = EBADF;
    return n_bytes;
  }

  auto const src = guest_buffer("SYS_WRITE", src_addr, n_bytes, r_access_flag);
  if (!src) {
    return n_bytes;
  }
  auto const n_written =
      std::fwrite(src->data(), 1, src->size(), file_map[fd].host_stream);
  return n_bytes - n_written;
}

auto handle_SYS_WRITEC(reg_t const param) -> reg_t {
  // param: pointer to the character
  auto const character = guest_buffer("SYS_WRITEC", param, 1, r_access_flag);
  if (!character) {
    return sh_failed;
  }
  std::putchar(character->front());
  return 0;
}

auto handle_SYS_WRITE0(reg_t const param) -> reg_t {
  // param: pointer to the null-terminated string. Its length is not known, so
  // every character is checked.
  auto text = std::string{};
  for (auto address = param;; ++address) {
    auto const character =
        guest_buffer("SYS_WRITE0", address, 1, r_access_flag);
    if (!character) {
      return sh_failed;
    }
    if (character->front() == 0) {
      break;
    }
    text.push_back(static_cast<char>(character->front()));
  }
  std::fputs(text.c_str(), stdout);
  return 0;
}
