/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements RISC-V semihosting functionality.
 */

#include <architecture/architecture.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <decoder/riscv.hpp>
#include <semihosting/semihosting.hpp>

// --- Private structs & constants ---

// Semihosting operations
inline constexpr auto SYS_CLOCK = 0x10;
inline constexpr auto SYS_CLOSE = 0x02;
inline constexpr auto SYS_ELAPSED = 0x30;
inline constexpr auto SYS_ERRNO = 0x13;
inline constexpr auto SYS_EXIT = 0x18;
inline constexpr auto SYS_EXIT_EXTENDED = 0x20;
inline constexpr auto SYS_FLEN = 0x0c;
inline constexpr auto SYS_GET_CMDLINE = 0x15;
inline constexpr auto SYS_HEAPINFO = 0x16;
inline constexpr auto SYS_ISERROR = 0x08;
inline constexpr auto SYS_ISTTY = 0x09;
inline constexpr auto SYS_OPEN = 0x01;
inline constexpr auto SYS_READ = 0x06;
inline constexpr auto SYS_READC = 0x07;
inline constexpr auto SYS_REMOVE = 0x0e;
inline constexpr auto SYS_RENAME = 0x0f;
inline constexpr auto SYS_SEEK = 0x0a;
inline constexpr auto SYS_SYSTEM = 0x12;
inline constexpr auto SYS_TICKFREQ = 0x31;
inline constexpr auto SYS_TIME = 0x11;
inline constexpr auto SYS_TMPNAM = 0x0d;
inline constexpr auto SYS_WRITE = 0x05;
inline constexpr auto SYS_WRITEC = 0x03;
inline constexpr auto SYS_WRITE0 = 0x04;

inline constexpr auto sh_string(reg_t op_number) -> char const * {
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
    return "INVALID SH NUM";
  }
}

inline constexpr char const *sh_tty_path = ":tt";
inline constexpr char const *sh_feature_bits_path = ":semihosting-features";

inline constexpr auto sh_return_register = a0;

struct HostFile {
  bool is_open = false;
  bool is_tty = false;
  FILE *fd = nullptr;
};

inline constexpr auto opening_mode_map = std::to_array(
    {"r", "rb", "r+", "r+b", "w", "wb", "w+", "w+b", "a", "ab", "a+", "a+b"});

// --- Private globals ---

// TODO: allow more (with map or growing vector?)
inline constexpr auto max_files = 4096;
auto file_map = std::array<HostFile, max_files>{HostFile{}};

// --- Private function declarations ---

/**
 * @brief Find the lowest available file descriptor in global file map
 */
constexpr auto find_lowest_available_fd() -> int;

template <size_t n_fields>
constexpr auto deserialize_fields(void *base_addr)
    -> std::array<reg_t, n_fields>;

constexpr auto handle_SYS_OPEN(CPU const &cpu, reg_t const param) -> reg_t;
constexpr auto handle_SYS_WRITE(CPU const &cpu, reg_t const param) -> reg_t;
constexpr auto handle_SYS_WRITEC(CPU const &cpu, reg_t const param) -> reg_t;
constexpr auto handle_SYS_WRITE0(CPU const &cpu, reg_t const param) -> reg_t;

// --- Public function definitions ---

auto semihosting_call(CPU &cpu) -> void {
  // Operation number is stored in a0
  auto const op_number = cpu.registers[a0];
  // Parameter is stored in a1
  auto const param = cpu.registers[a1];
  reg_t retval = -1;
  std::printf("SH call %s\n", sh_string(op_number));
  switch (op_number) {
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
  case SYS_CLOSE:
  case SYS_ELAPSED:
  case SYS_ERRNO:
  case SYS_EXIT:
  case SYS_EXIT_EXTENDED:
  case SYS_FLEN:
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
    std::printf("[Semihosting] Error, operation 0x%lx (%s) not implemented\n",
                static_cast<uint64_t>(op_number), sh_string(op_number));
    break;
  default:
    std::printf(
        "[Semihosting] Error, illegal semihosting operation number 0x%lx\n",
        static_cast<uint64_t>(op_number));
    break;
  }

  // Return value shall be stored in a0
  cpu.registers[a0] = retval;
}

// --- Private function definitions ---

constexpr auto find_lowest_available_fd() -> int {
  for (size_t i = 0; i < file_map.size(); ++i) {
    if (!file_map[i].is_open) {
      return i;
    }
  }
  // TODO: no fd available?
  return -1;
}

template <size_t n_fields>
constexpr auto deserialize_fields(void *base_addr)
    -> std::array<reg_t, n_fields> {
  auto fields = std::array<reg_t, n_fields>{0};
  std::memcpy(fields.data(), base_addr, n_fields * sizeof(reg_t));
  // for (size_t i = 0; i < n_fields; ++i) {
  //   base_addr = std::memcpy(&(fields[i]), base_addr + (i*, sizeof(reg_t));
  // }
  return fields;
}

constexpr auto handle_SYS_OPEN(CPU const &cpu, reg_t const param) -> reg_t {
  // Pointer to semihosting fields is stored in param
  // Field 1: File/device name string pointer
  // Field 2: Opening mode
  // Field 3: File/device name string length
  auto const fields = deserialize_fields<3>(cpu.memory + param);
  auto const file_name_addr = fields[0];
  auto const opening_mode = fields[1];
  // auto const file_name_len = fields[2];

  if (opening_mode >= opening_mode_map.size()) {
    std::printf(
        "[Semihosting - SYS_OPEN] Error, invalid opening mode number %lu\n",
        static_cast<uint64_t>(opening_mode));
    return -1;
  }

  auto const target_fd = find_lowest_available_fd();
  if (target_fd == -1) {
    std::printf("[Semihosting - SYS_OPEN] Error, no available fd found\n");
    return -1;
  }

  // TODO: Field 1 should point to null-terminated string, but this is not
  // checked against length here
  auto const *file_name =
      reinterpret_cast<char const *>(cpu.memory + file_name_addr);

  if (!std::strcmp(file_name, sh_tty_path)) {
    // Open stdin/stdout/stderr
    if (opening_mode < 4) {
      // Opening modes 0-3 are read -> stdin
      file_map[target_fd].fd = stdin;
    } else if (opening_mode < 8) {
      // Per spec: opening modes 4-7 are stdout
      file_map[target_fd].fd = stdout;
    } else {
      // Invalid opening modes already checked earlier
      // Per spec: opening modes 8-11 are stderr
      file_map[target_fd].fd = stderr;
    }
    file_map[target_fd].is_tty = true;
    file_map[target_fd].is_open = true;
    return target_fd;
  }

  if (!std::strcmp(file_name, sh_feature_bits_path)) {
    // Access feature bits
    std::printf("[Semihosting - SYS_OPEN] Error, accessing feature bits not "
                "implemented\n");
    return -1;
  }

  // Open regular file
  file_map[target_fd].fd =
      std::fopen(file_name, opening_mode_map[opening_mode]);
  if (!file_map[target_fd].fd) {
    std::printf("[Semihosting - SYS_OPEN] Error, fopen() failed\n");
    return -1;
  }

  file_map[target_fd].is_open = true;
  return target_fd;
}

constexpr auto handle_SYS_WRITE(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<3>(cpu.memory + param);
  auto const target_fd = fields[0];
  auto const data_addr = fields[1];
  auto const n_bytes = fields[2];

  if (!file_map[target_fd].is_open) {
    std::printf("[Semihosting - SYS_WRITE] Error, host file not open");
    return n_bytes;
  }

  auto const n_written =
      std::fwrite(cpu.memory + data_addr, 1, n_bytes, file_map[target_fd].fd);
  return n_bytes - n_written;
}

constexpr auto handle_SYS_WRITE0(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<1>(cpu.memory + param);
  auto const str_addr = fields[0];
  std::fputs(reinterpret_cast<char const *>(cpu.memory + str_addr), stdout);
  return 0;
}

constexpr auto handle_SYS_WRITEC(CPU const &cpu, reg_t const param) -> reg_t {
  auto const fields = deserialize_fields<1>(cpu.memory + param);
  auto const char_addr = fields[0];
  std::putchar(*(cpu.memory + char_addr));
  return 0;
}