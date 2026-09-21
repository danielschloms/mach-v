/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements RISC-V semihosting functionality.
 */

#include "mmu/mmu.hpp"
#include <architecture/architecture.hpp>
#include <architecture/riscv.hpp>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <semihosting/semihosting.hpp>

// --- Private structs & constants ---

// Semihosting operations
constexpr auto SYS_CLOCK = 0x10;
constexpr auto SYS_CLOSE = 0x02;
constexpr auto SYS_ELAPSED = 0x30;
constexpr auto SYS_ERRNO = 0x13;
constexpr auto SYS_EXIT = 0x18;
constexpr auto SYS_EXIT_EXTENDED = 0x20;
constexpr auto SYS_FLEN = 0x0c;
constexpr auto SYS_GET_CMDLINE = 0x15;
constexpr auto SYS_HEAPINFO = 0x16;
constexpr auto SYS_ISERROR = 0x08;
constexpr auto SYS_ISTTY = 0x09;
constexpr auto SYS_OPEN = 0x01;
constexpr auto SYS_READ = 0x06;
constexpr auto SYS_READC = 0x07;
constexpr auto SYS_REMOVE = 0x0e;
constexpr auto SYS_RENAME = 0x0f;
constexpr auto SYS_SEEK = 0x0a;
constexpr auto SYS_SYSTEM = 0x12;
constexpr auto SYS_TICKFREQ = 0x31;
constexpr auto SYS_TIME = 0x11;
constexpr auto SYS_TMPNAM = 0x0d;
constexpr auto SYS_WRITE = 0x05;
constexpr auto SYS_WRITEC = 0x03;
constexpr auto SYS_WRITE0 = 0x04;

inline constexpr auto sh_string(reg_t const op_number) -> char const * {
  switch (op_number) {
  case SYS_CLOCK:
    return "SYS_CLOCK";
  case SYS_CLOSE:
    return "SYS_CLOSE";
  case SYS_ELAPSED:
    return "SYS_ELAPSED";
  case SYS_ERRNO:
    return "SYS_ERRNO";
  case SYS_EXIT:
    return "SYS_EXIT";
  case SYS_EXIT_EXTENDED:
    return "SYS_EXIT_EXTENDED";
  case SYS_FLEN:
    return "SYS_FLEN";
  case SYS_GET_CMDLINE:
    return "SYS_GET_CMDLINE";
  case SYS_HEAPINFO:
    return "SYS_HEAPINFO";
  case SYS_ISERROR:
    return "SYS_ISERROR";
  case SYS_ISTTY:
    return "SYS_ISTTY";
  case SYS_OPEN:
    return "SYS_OPEN";
  case SYS_READ:
    return "SYS_READ";
  case SYS_READC:
    return "SYS_READC";
  case SYS_REMOVE:
    return "SYS_REMOVE";
  case SYS_RENAME:
    return "SYS_RENAME";
  case SYS_SEEK:
    return "SYS_SEEK";
  case SYS_SYSTEM:
    return "SYS_SYSTEM";
  case SYS_TICKFREQ:
    return "SYS_TICKFREQ";
  case SYS_TIME:
    return "SYS_TIME";
  case SYS_TMPNAM:
    return "SYS_TMPNAM";
  case SYS_WRITE:
    return "SYS_WRITE";
  case SYS_WRITEC:
    return "SYS_WRITEC";
  case SYS_WRITE0:
    return "SYS_WRITE0";
  default:
    return "Invalid semihosting number";
  }
}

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

inline constexpr auto exit_reason_string(reg_t const reason) {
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

// Semihosting feature bits
constexpr auto SHFB_MAGIC_0 = 0x53;
constexpr auto SHFB_MAGIC_1 = 0x48;
constexpr auto SHFB_MAGIC_2 = 0x46;
constexpr auto SHFB_MAGIC_3 = 0x42;

constexpr char const *sh_tty_path = ":tt";
constexpr char const *sh_feature_bits_path = ":semihosting-features";

struct HostFile {
  bool is_open = false;
  bool is_tty = false;
  bool dont_close_host_stream = false;
  FILE *host_stream = nullptr;
};

constexpr auto opening_mode_map = std::to_array(
    {"r", "rb", "r+", "r+b", "w", "wb", "w+", "w+b", "a", "ab", "a+", "a+b"});

// --- Private globals ---

int sh_errno = 0;

// TODO: allow more (with map or growing vector?)
constexpr auto max_files = 4096;
auto lowest_fd = 0;
auto file_map = std::array<HostFile, max_files>{HostFile{}};

// --- Private function declarations ---

/**
 * @brief Find the lowest available file descriptor in global file map
 * @returns The lowest fd whose HostFile is closed
 */
auto find_lowest_available_fd() -> int;

template <size_t n_fields>
auto deserialize_fields(void *base_addr) -> std::array<reg_t, n_fields>;

auto handle_SYS_CLOSE(CPU const &cpu, reg_t const param) -> reg_t;
auto handle_SYS_EXIT(CPU &cpu, reg_t const param) -> reg_t;
auto handle_SYS_EXIT_EXTENDED(CPU &cpu, reg_t const param) -> reg_t;
auto handle_SYS_FLEN(CPU const &cpu, reg_t const param) -> reg_t;
auto handle_SYS_OPEN(CPU const &cpu, reg_t const param) -> reg_t;
auto handle_SYS_WRITE(CPU const &cpu, reg_t const param) -> reg_t;
auto handle_SYS_WRITEC(CPU const &cpu, reg_t const param) -> reg_t;
auto handle_SYS_WRITE0(CPU const &cpu, reg_t const param) -> reg_t;

// --- Public function definitions ---

auto semihosting_call(CPU &cpu) -> void {
  // Operation number is stored in a0
  auto const op_number = cpu.registers[a0];
  // Parameter is stored in a1
  auto const param = cpu.registers[a1];
  reg_t retval = -1;
  switch (op_number) {
  case SYS_CLOSE:
    retval = handle_SYS_CLOSE(cpu, param);
    break;
  case SYS_ERRNO:
    retval = static_cast<reg_t>(sh_errno);
    break;
  case SYS_EXIT:
    retval = handle_SYS_EXIT(cpu, param);
    break;
  case SYS_EXIT_EXTENDED:
    retval = handle_SYS_EXIT_EXTENDED(cpu, param);
    break;
  case SYS_FLEN:
    retval = handle_SYS_FLEN(cpu, param);
    break;
  case SYS_OPEN:
    retval = handle_SYS_OPEN(cpu, param);
    break;
  case SYS_WRITE:
    retval = handle_SYS_WRITE(cpu, param);
    break;
  case SYS_WRITEC:
    retval = handle_SYS_WRITEC(cpu, param);
    break;
  case SYS_WRITE0:
    retval = handle_SYS_WRITE0(cpu, param);
    break;
  // Not implemented
  case SYS_CLOCK:
  case SYS_ELAPSED:
  case SYS_GET_CMDLINE:
  case SYS_HEAPINFO:
  case SYS_ISERROR:
  case SYS_ISTTY:
  case SYS_READ:
  case SYS_READC:
  case SYS_REMOVE:
  case SYS_RENAME:
  case SYS_SEEK:
  case SYS_SYSTEM:
  case SYS_TICKFREQ:
  case SYS_TIME:
  case SYS_TMPNAM:
    std::printf("[Semihosting] Warning, operation 0x%lx (%s) not implemented\n",
                static_cast<uint64_t>(op_number), sh_string(op_number));
    break;
  default:
    std::printf(
        "[Semihosting] Warning, illegal semihosting operation number 0x%lx\n",
        static_cast<uint64_t>(op_number));
    break;
  }

  // Return value shall be stored in a0
  cpu.registers[a0] = retval;
}

// --- Private function definitions ---

// TODO: can be improved:
// Track some int lowest_fd. When a file is opened it's assigned lowest_fd, if
// lowest_fd != -1. After opening, the new lowest fd is searched linearly
// starting from the old lowest_fd. When closing a file, if that file's fd is
// lower than lowest_fd, set lowest_fd to that file's fd.
auto find_lowest_available_fd() -> int {
  for (size_t i = 0; i < file_map.size(); ++i) {
    if (!file_map[i].is_open) {
      return i;
    }
  }
  return -1;
}

template <size_t n_fields>
auto deserialize_fields(void *base_addr) -> std::array<reg_t, n_fields> {
  auto fields = std::array<reg_t, n_fields>{0};
  std::memcpy(fields.data(), base_addr, n_fields * sizeof(reg_t));
  return fields;
}

// SH call handlers

auto handle_SYS_CLOSE(CPU const &cpu, reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const fields = deserialize_fields<1>(get_memory_pointer() + param);
  auto const fd = fields[0];

  if (!file_map[fd].is_open) {
    std::printf("[Semihosting - SYS_CLOSE] Warning, host stream not open\n");
    sh_errno = EBADF;
    return static_cast<reg_t>(-1);
  }

  file_map[fd].is_open = false;
  if (file_map[fd].dont_close_host_stream) {
    return 0;
  }

  auto *host_stream = file_map[fd].host_stream;
  if (std::fclose(host_stream) != 0) {
    std::printf("[Semihosting - SYS_CLOSE] Warning, fclose() failed\n");
    sh_errno = errno;
    return static_cast<reg_t>(-1);
  }

  return 0;
}

auto handle_SYS_EXIT(CPU &cpu, reg_t const param) -> reg_t {
  cpu.exit = true;
#ifdef RV64
  // param: pointer to 2 fields
  // Field 1: exit reason
  // Field 2: exit code
  auto const fields = deserialize_fields<2>(get_memory_pointer() + param);
  auto const reason = fields[0];
  auto const subcode = static_cast<signed_reg_t>(fields[1]);
  cpu.exit_code = subcode;
  std::printf("[Semihosting- SYS_EXIT] %s, exit code %i\n",
              exit_reason_string(reason), subcode);
#else // RV32
  // param: exit reason
  std::printf("[Semihosting- SYS_EXIT] %s\n", exit_reason_string(param));
#endif
  return cpu.registers[a0];
}

auto handle_SYS_EXIT_EXTENDED(CPU &cpu, reg_t const param) -> reg_t {
  // param: pointer to 2 fields
  // Field 1: exit reason
  // Field 2: exit code
  cpu.exit = true;
  auto const fields = deserialize_fields<2>(get_memory_pointer() + param);
  auto const reason = fields[0];
  auto const subcode = static_cast<signed_reg_t>(fields[1]);
  cpu.exit_code = subcode;
  std::printf("[Semihosting - SYS_EXIT_EXTENDED] %s, exit code %i\n",
              exit_reason_string(reason), subcode);

  return cpu.registers[a0];
}

auto handle_SYS_FLEN(CPU const &cpu, reg_t const param) -> reg_t {
  // param: pointer to 1 field
  // Field 1: file handle
  auto const fields = deserialize_fields<1>(get_memory_pointer() + param);
  auto const fd = fields[0];

  if (!file_map[fd].is_open) {
    std::printf("[Semihosting - SYS_FLEN] Warning, host stream not open\n");
    sh_errno = EBADF;
    return static_cast<reg_t>(-1);
  }

  auto *host_stream = file_map[fd].host_stream;
  size_t saved_position = std::ftell(host_stream);
  std::fseek(host_stream, 0, SEEK_END);
  size_t flen = std::ftell(host_stream);
  std::fseek(host_stream, saved_position, SEEK_SET);
  return static_cast<reg_t>(flen);
}

auto handle_SYS_OPEN(CPU const &cpu, reg_t const param) -> reg_t {
  // param: pointer to 3 fields
  // Field 1: File/device name string pointer
  // Field 2: Opening mode
  // Field 3: File/device name string length
  auto const fields = deserialize_fields<3>(get_memory_pointer() + param);
  auto const file_name_addr = fields[0];
  auto const opening_mode = fields[1];
  [[maybe_unused]] auto const file_name_len = fields[2];

  if (opening_mode >= opening_mode_map.size()) {
    std::printf(
        "[Semihosting - SYS_OPEN] Warning, invalid opening mode number %lu\n",
        static_cast<uint64_t>(opening_mode));
    sh_errno = EINVAL;
    return static_cast<reg_t>(-1);
  }

  auto const fd = find_lowest_available_fd();
  if (fd == -1) {
    std::printf("[Semihosting - SYS_OPEN] Warning, no available fd found\n");
    sh_errno = EMFILE;
    return static_cast<reg_t>(-1);
  }

  // TODO: Field 1 should point to null-terminated string, but this is not
  // checked against length here
  auto const *file_name =
      reinterpret_cast<char const *>(get_memory_pointer() + file_name_addr);

  if (!std::strcmp(file_name, sh_feature_bits_path)) {
    // Open feature bits file handle
    if (opening_mode > 1) {
      // Per spec: feature bits path can only be opened with modes 0 (r) and 1
      // (rb)
      std::printf("[Semihosting - SYS_OPEN] Warning, invalid opening mode "
                  "number %lu for :semihosting-features\n",
                  static_cast<uint64_t>(opening_mode));
      sh_errno = EINVAL;
      return static_cast<reg_t>(-1);
    }
    std::printf("READ FBITS\n");
    // file_map
  }

  if (!std::strcmp(file_name, sh_tty_path)) {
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
  file_map[fd].host_stream =
      std::fopen(file_name, opening_mode_map[opening_mode]);
  if (!file_map[fd].host_stream) {
    std::printf("[Semihosting - SYS_OPEN] Warning, fopen() failed\n");
    sh_errno = errno;
    return static_cast<reg_t>(-1);
  }

  file_map[fd].is_open = true;
  return fd;
}

auto handle_SYS_WRITE(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<3>(get_memory_pointer() + param);
  auto const fd = fields[0];
  auto const data_addr = fields[1];
  auto const n_bytes = fields[2];

  if (!file_map[fd].is_open) {
    std::printf("[Semihosting - SYS_WRITE] Warning, host stream not open\n");
    sh_errno = EBADF;
    return n_bytes;
  }

  auto const n_written = std::fwrite(get_memory_pointer() + data_addr, 1,
                                     n_bytes, file_map[fd].host_stream);
  return n_bytes - n_written;
}

auto handle_SYS_WRITEC(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<1>(get_memory_pointer() + param);
  auto const char_addr = fields[0];
  std::putchar(*(get_memory_pointer() + char_addr));
  return 0;
}

auto handle_SYS_WRITE0(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<1>(get_memory_pointer() + param);
  auto const str_addr = fields[0];
  std::fputs(reinterpret_cast<char const *>(get_memory_pointer() + str_addr),
             stdout);
  return 0;
}
