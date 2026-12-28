# Limitations and Future Work

Mach-V is currently a simulator for bare-metal programs on a single hart in machine mode.
It does not implement interrupts or privilege levels, so it can not run an operating system yet.
Only the ROM is executable, and code in RAM causes an instruction access fault.
Programs that load or modify code at run time are therefore not supported, and `fence.i` has no effect.

The JIT requires that all instructions start at even addresses, as compiled code uses an odd PC to mark that a block must not be entered (see [Memory Accesses](dbt.md#memory-accesses)).
This holds for RISC-V, but not for ISAs whose instructions can start at any address, e.g. x86.
The simulator does not compile for such an ISA (a `static_assert` on `isa::insn_alignment`), until the marker is replaced by an address that can never be executed.

The most important parts of the planned work are the following.

+ Interrupts and privilege levels, which are also the basis for running an operating system.
+ Executable RAM, which requires that `fence.i` drops the decoded and compiled instructions of modified code.
+ Separating the ISA from the execution engine, so that another ISA only replaces one directory, while the run loops and the JIT stay the same.
+ A backend for [M2-ISA-R](https://github.com/tum-ei-eda/M2-ISA-R) that generates the ISA part of Mach-V from a CoreDSL description, as ETISS does.
