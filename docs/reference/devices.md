# Devices and host interface

Devices derive from {cpp:class}`MemoryMappedDevice` and are registered with
the MMU at the addresses in `machine/config.hpp`. Programs exit through
{cpp:class}`ToHostExit`, or through semihosting.

## Headers

- {doc}`periphery/memory_mapped_device.hpp <../api/file_mach-v_include_periphery_memory_mapped_device.hpp>`: the device base class
- {doc}`periphery/serial/tohost.hpp <../api/file_mach-v_include_periphery_serial_tohost.hpp>`: exit with a code (riscv-tests tohost)
- {doc}`periphery/serial/uart_16550.hpp <../api/file_mach-v_include_periphery_serial_uart_16550.hpp>`: 16550 UART on a host terminal
- {doc}`periphery/serial/host_tty.hpp <../api/file_mach-v_include_periphery_serial_host_tty.hpp>`: host serial devices
- {doc}`periphery/video/simplevideo.hpp <../api/file_mach-v_include_periphery_video_simplevideo.hpp>`: framebuffer in a raylib window (VIDEO builds)
- {doc}`periphery/serial/keyboard.hpp <../api/file_mach-v_include_periphery_serial_keyboard.hpp>`: keys of the video window (VIDEO builds)
- {doc}`periphery/clint/clint.hpp <../api/file_mach-v_include_periphery_clint_clint.hpp>`: mtime and mtimecmp (not enabled yet)
- {doc}`interrupt/interrupt.hpp <../api/file_mach-v_include_interrupt_interrupt.hpp>`: machine timer interrupts
- {doc}`semihosting/semihosting.hpp <../api/file_mach-v_include_semihosting_semihosting.hpp>`: RISC-V semihosting
