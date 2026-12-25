# Limitations and Future Work

Mach-V is currently a simulator for bare-metal programs on a single hart in machine mode.
It does not implement interrupts or privilege levels, and does not take all load and store access faults, so it can not run an operating system yet.
The interpreter takes the access faults of all instructions except vector instructions, but compiled code only those of integer loads and stores that accessed regular memory before (see [Memory Accesses](dbt.md#memory-accesses)), and ignores the others.
Code in writable memory is executed correctly by the interpreter, but compiled blocks are never invalidated, so programs that modify their own code are not supported by `mach-v`.

The [roadmap](https://github.com/danielschloms/mach-v/blob/main/ROADMAP.md) lists the planned work, the most important parts being the following.

+ A trap and CSR layer, followed by interrupts, which are also the basis for running an operating system.
+ Separating the ISA from the execution engine, so that another ISA only replaces one directory, while the run loops and the JIT stay the same.
+ A backend for [M2-ISA-R](https://github.com/tum-ei-eda/M2-ISA-R) that generates the ISA part of Mach-V from a CoreDSL description, as ETISS does.
