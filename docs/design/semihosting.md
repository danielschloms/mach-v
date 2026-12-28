# Semihosting

Bare-metal programs have no operating system that they could ask to print text, open a file, or end the program.
On real hardware, this requires a driver for e.g. a serial interface.
*Semihosting* is a simpler solution for programs that run in a simulator or under a debugger: the program stops at a special instruction sequence, and the host performs the requested operation on its behalf.
RISC-V [re-uses](https://github.com/riscv-non-isa/riscv-semihosting) the [ARM specification](https://github.com/ARM-software/abi-aa/blob/main/semihosting/semihosting.rst), and only defines its own call sequence.

## The Call Sequence

A semihosting call is an `ebreak` between 2 instructions that have no effect, as they write to `x0`.
Since no compiler would generate this sequence on its own, it can be told apart from an ordinary breakpoint.

```c++
// a0: operation number, a1: parameter
slli x0, x0, 0x1f // Entry NOP
ebreak
srai x0, x0, 7    // Exit NOP
// a0: return value
```

When the `ebreak` handler finds the 2 NOPs around its own PC, it calls `semihosting::call()` (`src/semihosting/semihosting.cpp`), which performs the operation.
The handler then writes the return value to `a0`, and continues after the `ebreak`.
Only the handler knows the call sequence and the registers, the operations themselves do not depend on RISC-V.
For most operations, `a1` holds the address of a *parameter block* in guest memory, whose fields are XLEN bits wide each.
`SYS_WRITEC` and `SYS_WRITE0` have no parameter block, there `a1` is the address of the character or string itself.

Without the 2 NOPs, an `ebreak` is an ordinary breakpoint and traps, with its own address in `mepc` and `mtval`.
The same applies to `c.ebreak`, also between the NOPs, as all 3 instructions of a semihosting call have to be 32 bits wide.

An `ebreak` always ends a translation block and is interpreted, also in `mach-v`.
The state of the CPU, including the number of executed instructions, is therefore exact during a call, and both binaries behave the same.

## Ending the Simulation

A program ends the simulation with `SYS_EXIT` or `SYS_EXIT_EXTENDED`.
Both take a *reason*, which tells why the program stopped, and, depending on the operation and XLEN, a *subcode* with additional information.

| Operation | XLEN | Parameter in `a1` |
|---|---|---|
| `SYS_EXIT` (0x18) | 32 | The reason itself |
| `SYS_EXIT` (0x18) | 64 | Address of 2 fields, the reason and the subcode |
| `SYS_EXIT_EXTENDED` (0x20) | 32 and 64 | Address of 2 fields, the reason and the subcode |

Only the reason `ADP_Stopped_ApplicationExit` (0x20026) means that the program finished on its own, and only then is the subcode the exit code of the program.
All other reasons, e.g. `ADP_Stopped_RunTimeErrorUnknown` or `ADP_Stopped_DivisionByZero`, mean that something went wrong, or that the program stopped early.
Mach-V therefore derives its exit code from both.

| Reason | Subcode | Exit code |
|---|---|---|
| `ADP_Stopped_ApplicationExit` | None (`SYS_EXIT` on RV32) | 0 |
| `ADP_Stopped_ApplicationExit` | Given | The subcode |
| Any other, also unknown ones | Ignored | 1 |

Ignoring the subcode for the other reasons is on purpose.
A program that crashed may well pass a subcode of 0, and if the simulator returned it, a failing test would count as passed.
The reason and the subcode are always printed, so no information is lost.

As `SYS_EXIT` has no subcode on RV32, a program can only report success or failure with it.
`SYS_EXIT_EXTENDED` was added to the specification for this reason, and the runtime of the guest programs (`programs/runtime/semihost_exit.c`) uses an operation with a subcode on both XLENs, so the return value of `main()` becomes the exit code of the simulator.

Finally, the host only keeps the lowest 8 bits of an exit code, so e.g. 256 would be reported as 0.
`machine::request_exit()`, which also handles the exit through `tohost` (see [A Simulation Run](overview.md#a-simulation-run)), returns 1 in this case, so a nonzero exit code never looks like a success.

## Console and Files

Files are accessed with *handles*, which `SYS_OPEN` returns and all other file operations take as their first field.
Mach-V keeps a table of 4096 handles, each of which refers to a C stream (`FILE *`) of the host, and gives out the lowest free one.
File names are used as they are, i.e. a program can access all files that the simulator itself can access, relative to the directory it was started in.
Semihosting is therefore not a sandbox, and untrusted programs should not be run without one.

There are 2 special file names.

+ `:tt` is the console. The opening mode selects the stream: modes 0 to 3 (reading) open the standard input, 4 to 7 (writing) the standard output, and 8 to 11 (appending) the standard error. Closing the handle does not close the stream of the simulator.
+ `:semihosting-features` is a read-only file of 5 bytes, 4 magic bytes and one byte of flags, with which a program can find out what the simulator supports. Mach-V reports `SYS_EXIT_EXTENDED` and the separate standard output and error.

The following operations are implemented.

| Operation | Number | Effect | Return value |
|---|---|---|---|
| `SYS_OPEN` | 0x01 | Open a file | Handle, or -1 |
| `SYS_CLOSE` | 0x02 | Close a file | 0, or -1 |
| `SYS_WRITEC` | 0x03 | Write one character to the console | 0, or -1 |
| `SYS_WRITE0` | 0x04 | Write a null-terminated string to the console | 0, or -1 |
| `SYS_WRITE` | 0x05 | Write to a file | Number of bytes *not* written |
| `SYS_READ` | 0x06 | Read from a file | Number of bytes *not* read |
| `SYS_READC` | 0x07 | Read one character from the console | The character |
| `SYS_ISTTY` | 0x09 | Check if a handle is the console | 1 or 0, or -1 |
| `SYS_SEEK` | 0x0a | Set the position in a file | 0, or -1 |
| `SYS_FLEN` | 0x0c | Get the length of a file | Length, or -1 |
| `SYS_ERRNO` | 0x13 | Get the last error | `errno` value of the host |
| `SYS_EXIT` | 0x18 | End the simulation | Does not return |
| `SYS_EXIT_EXTENDED` | 0x20 | End the simulation | Does not return |

`SYS_READ` and `SYS_WRITE` return 0 on success, as the specification counts the bytes that are left over.
If an operation fails, the simulator prints a warning in most cases, and the program can get the cause with `SYS_ERRNO`.
All other operations, e.g. `SYS_CLOCK`, `SYS_GET_CMDLINE`, or `SYS_HEAPINFO`, print a warning and return -1, and the program continues.

## Addresses from the Guest

The parameter blocks, names and buffers of a call are addresses that the program chose, and a wrong one must not let the host access memory outside of the guest memory.
Every handler therefore requests its memory from `MMU::guest_span()`, which only returns it if the whole range lies in one memory region with the required permission.
As a result, `SYS_READ` can not write to the ROM either, whose instructions may already be decoded or compiled.

If the check fails, the simulator prints a warning, sets the error to `EFAULT`, and the program continues with the return value for a failed operation.
For the buffers of `SYS_READ` and `SYS_WRITE`, this is the full number of bytes, as none were transferred, and -1 otherwise.
The exception is a call that ends the simulation: without a readable parameter block the reason is unknown, so the exit code is 1.
