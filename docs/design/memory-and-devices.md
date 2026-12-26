# Memory and Devices

The guest memory consists of *memory regions*, each with its own access permissions.
The default layout has a ROM of 1 MiB at address 0, which is readable and executable, and a RAM of 1 MiB directly after it, which is readable and writable (`include/machine/config.hpp`, the base addresses are CMake options).
Both are backed by one host array that starts at guest address 0, so the guest address is the index into the array and no translation is needed.
The permissions are what makes the fast paths possible.
As the ROM is not writable, decoded instructions from it can be cached, and as the memory is contiguous, a single comparison decides whether an access can go directly to the array.

Devices are *memory mapped*, i.e. a program accesses them with ordinary loads and stores to their addresses.
A device derives from `MemoryMappedDevice` and implements `read()` and `write()`, and the MMU forwards every access in the device range (from 0x80000000) to the device registered at that page.
If 2 devices overlap, or if the address of a device is outside of this range or not aligned to a page, the simulator stops at the start with a message, and the same applies to memory regions.

+ `tohost` (0x80000000) ends the simulation when the program writes `(exit_code << 1) | 1` to it, as the [riscv-tests](https://github.com/riscv-software-src/riscv-tests) do.
+ The CLINT (0x90000000) provides `mtime` and `mtimecmp`, but is currently disabled, as no run loop delivers timer interrupts yet.
+ A frame buffer (0x80001000), shown in a window with [raylib](https://www.raylib.com/), and a keyboard (0x80002000), only in builds with `--video`.

On RV64, the device addresses are the 32 bit addresses sign extended to 64 bit, e.g. `tohost` is at 0xffffffff80000000, so code in the lowest 2 GiB reaches them with `lui` or `auipc`, as on RV32.

Programs can also use the console and the files of the host without a device, through [semihosting](semihosting.md).
