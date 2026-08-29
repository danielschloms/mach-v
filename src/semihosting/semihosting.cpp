/**
 * @file
 * @author Daniel Schloms
 * @brief This file implements RISC-V semihosting functionality.
 */

#include <architecture/architecture.hpp>
#include <cstdio>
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

struct HostFile {
  bool open = false;
  FILE *fd = nullptr;
};

// --- Private globals ---

inline constexpr auto max_files = 4096;
auto file_map = std::array<HostFile, max_files>{HostFile{}};

// --- Private function declarations ---

// --- Public function definitions ---

auto semihosting_call(CPU const &cpu) -> void {
  // Operation number is stored in a0
  auto const op_number = cpu.registers[a0];
  // Parameter is stored in a1
  auto const param = cpu.registers[a1];

  switch (op_number) {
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
  case SYS_OPEN:
  case SYS_READ:
  case SYS_READC:
  case SYS_REMOVE:
  case SYS_RENAME:
  case SYS_SEEK:
  case SYS_SYSTEM:
  case SYS_TICKFREQ:
  case SYS_TIME:
  case SYS_TMPNAM:
  case SYS_WRITE:
  case SYS_WRITEC:
  case SYS_WRITE0:
    std::printf("Semihosting operation %lx not implemented",
                static_cast<uint64_t>(op_number));
    break;
  default:
    std::printf("Illegal semihosting operation number");
    break;
  }

  // Return value shall be stored in a0
}

// --- Private function definitions ---