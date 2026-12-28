# Devices and host interface

Devices derive from {cpp:class}`MemoryMappedDevice` and are added to the
{cpp:class}`machine::DeviceMap` at the addresses in `machine/config.hpp`. Programs exit through
{cpp:class}`ToHostExit`, or through semihosting.

## Headers

- {doc}`periphery/memory_mapped_device.hpp <../api/file_mach-v_include_periphery_memory_mapped_device.hpp>`: the device base class
- {doc}`periphery/serial/tohost.hpp <../api/file_mach-v_include_periphery_serial_tohost.hpp>`: exit with a code (riscv-tests tohost)
- {doc}`periphery/video/simplevideo.hpp <../api/file_mach-v_include_periphery_video_simplevideo.hpp>`: framebuffer in a raylib window (VIDEO builds)
- {doc}`periphery/serial/keyboard.hpp <../api/file_mach-v_include_periphery_serial_keyboard.hpp>`: keys of the video window (VIDEO builds)
- {doc}`periphery/clint/clint.hpp <../api/file_mach-v_include_periphery_clint_clint.hpp>`: mtime and mtimecmp (not enabled yet)
- {doc}`semihosting/semihosting.hpp <../api/file_mach-v_include_semihosting_semihosting.hpp>`: `semihosting::call()`, the semihosting operations
- {doc}`semihosting/state.hpp <../api/file_mach-v_include_semihosting_state.hpp>`: {cpp:struct}`semihosting::State`, the files the guest has opened
