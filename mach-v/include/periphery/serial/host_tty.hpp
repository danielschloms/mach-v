/**
 * @file
 * @author Daniel Schloms
 * @brief HostTTY, a serial device of the host (e.g. /dev/ttyUSB0) in raw
 * 8N1 mode.
 */

#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <print>
#include <termios.h>
#include <unistd.h>
#include <utility>

/// termios baud rates
enum class Baudrate : speed_t {
  baud_0 = B0,
  baud_50 = B50,
  baud_75 = B75,
  baud_110 = B110,
  baud_134 = B134,
  baud_150 = B150,
  baud_200 = B200,
  baud_300 = B300,
  baud_600 = B600,
  baud_1200 = B1200,
  baud_1800 = B1800,
  baud_2400 = B2400,
  baud_4800 = B4800,
  baud_9600 = B9600,
  baud_19200 = B19200,
  baud_38400 = B38400,
  baud_57600 = B57600,
  baud_115200 = B115200,
  baud_230400 = B230400,
  baud_460800 = B460800,
  baud_500000 = B500000,
  baud_576000 = B576000,
  baud_921600 = B921600,
  baud_1000000 = B1000000,
  baud_1152000 = B1152000,
  baud_1500000 = B1500000,
  baud_2000000 = B2000000,
  baud_2500000 = B2500000,
  baud_3000000 = B3000000,
  baud_3500000 = B3500000,
  baud_4000000 = B4000000,
};

/// A host serial device, opened non-blocking in raw 8N1 mode
class HostTTY {
private:
  char const *const name_ = nullptr;
  int fd_ = -1;
  speed_t baudrate_ = B0;
  bool is_open_ = false;

public:
  /// @name Not copyable or movable
  ///@{
  HostTTY() = delete;
  HostTTY(HostTTY const &) = delete;
  auto operator=(HostTTY const &) -> HostTTY & = delete;
  HostTTY(HostTTY &&) = delete;
  auto operator=(HostTTY &&) -> HostTTY & = delete;
  ///@}

  /// Open @a name (a warning if that fails)
  HostTTY(char const *name, Baudrate const baudrate)
      : name_(name), baudrate_(std::to_underlying(baudrate)) {
    if (!open()) {
      std::println("[HostTTY] Warning, failed to open device {}",
                   name_ != nullptr ? name_ : "(null)");
    }
  }

  ~HostTTY() { close(); }

  /// Open and configure the device. False: failed.
  auto open() -> bool {
    if (is_open_ || name_ == nullptr) {
      return is_open_;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): POSIX open
    fd_ = ::open(name_, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd_ < 0) {
      std::println("[HostTTY] Warning, open({}) failed: {}", name_,
                   std::strerror(errno));
      return false;
    }

    struct termios tty{};
    if (tcgetattr(fd_, &tty) != 0) {
      std::println("[HostTTY] Warning, tcgetattr({}) failed: {}", name_,
                   std::strerror(errno));
      ::close(fd_);
      fd_ = -1;
      return false;
    }

    cfmakeraw(&tty);
    // 8N1 mode
    tty.c_cflag |= CLOCAL | CREAD;
    tty.c_cflag &= ~(tcflag_t{PARENB} | tcflag_t{CSTOPB} | tcflag_t{CSIZE});
    tty.c_cflag |= CS8;

    if (tcsetattr(fd_, TCSANOW, &tty) != 0) {
      std::println("[HostTTY] Warning, tcsetattr({}) failed: {}", name_,
                   std::strerror(errno));
      ::close(fd_);
      fd_ = -1;
      return false;
    }

    is_open_ = true;
    if (!set_baudrate(static_cast<Baudrate>(baudrate_))) {
      close();
      return false;
    }

    return true;
  }

  /// Set the baud rate (applied now if open). False: failed.
  auto set_baudrate(Baudrate const baudrate) -> bool {
    baudrate_ = std::to_underlying(baudrate);
    if (!is_open_) {
      return true;
    }

    struct termios tty{};
    if (tcgetattr(fd_, &tty) != 0) {
      std::println("[HostTTY] Warning, tcgetattr({}) failed: {}", name_,
                   std::strerror(errno));
      return false;
    }
    if (cfsetispeed(&tty, baudrate_) != 0 ||
        cfsetospeed(&tty, baudrate_) != 0) {
      std::println("[HostTTY] Warning, cfset*speed({}) failed: {}", name_,
                   std::strerror(errno));
      return false;
    }
    if (tcsetattr(fd_, TCSANOW, &tty) != 0) {
      std::println("[HostTTY] Warning, tcsetattr({}) failed: {}", name_,
                   std::strerror(errno));
      return false;
    }
    return true;
  }

  /// Close the device, if open
  auto close() -> void {
    if (is_open_) {
      ::close(fd_);
      fd_ = -1;
      is_open_ = false;
    }
  }

  /// The device is open
  [[nodiscard]] auto is_open() const -> bool { return is_open_; }

  /// Device path
  [[nodiscard]] auto get_name() const -> char const * { return name_; }

  /// read(2), -1 if not open
  auto read(void *dest, size_t const n_bytes) const -> ssize_t {
    if (!is_open_) {
      return -1;
    }
    return ::read(fd_, dest, n_bytes);
  }

  /// write(2), -1 if not open
  auto write(void const *src, size_t const n_bytes) const -> ssize_t {
    if (!is_open_) {
      return -1;
    }
    return ::write(fd_, src, n_bytes);
  }
};
