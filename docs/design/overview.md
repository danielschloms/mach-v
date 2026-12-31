# Overview of Mach-V

Mach-V simulates a single RISC-V *hart* (hardware thread) that runs bare-metal programs, i.e. programs that are linked to fixed addresses and run without an operating system.
It supports the RV32 and RV64 base ISAs with the extensions M, A, C, F, D, Zicsr, Zifencei, and V.
Privilege levels and interrupts are not implemented yet.

Both execution modes are built from the same source tree as 2 separate binaries.
`mach-v` uses DBT with `libgccjit`, while `mach-v-interpreted` is built with `-DINTERPRETED` and only interprets.
Apart from the run loop, both binaries share all of their code, including the decoder, the instruction semantics, the memory, and the devices, so a fix or a new instruction applies to both at once.

Some parameters of the simulated machine are fixed at build time, namely the register widths XLEN, FLEN, and VLEN (`isa/riscv/include/architecture/config.hpp`), as well as the memory layout and the devices (`include/machine/config.hpp`).
As constants, they allow the host compiler to specialize the simulator for them, e.g. integer registers are plain 32 or 64 bit integers instead of a type chosen at runtime.
As a consequence, a simulator only runs programs of its own XLEN, and RV64 programs need a separate build (`scripts/build/tvbuild.sh --xlen 64`).

## Components

```{graphviz}
:caption: Components of Mach-V. The JIT and the compiled block functions only exist in `mach-v`.

digraph overview {
  rankdir=TB;
  compound=true;
  graph [fontname="sans-serif", fontsize=11, nodesep=0.5, ranksep=0.55, bgcolor="#ffffff", pad=0.2];
  node [shape=box, style="rounded,filled", fillcolor="#f4f4f4", color="#888888", fontname="sans-serif", fontsize=11];
  edge [color="#666666", fontname="sans-serif", fontsize=9, fontcolor="#444444"];

  runloop [label="Run loop\nInterpreter or Dbt"];

  decoder [label="Decoder\nand decode cache"];
  handlers [label="Instruction handlers\ninsn_<name>"];

  subgraph cluster_dbt {
    label="mach-v only"; style="dashed"; color="#999999"; fontcolor="#555555";
    jit [label="JIT (libgccjit)\nbatches, background compiler"];
    compiled [label="Compiled\nblock functions"];
  }

  subgraph cluster_state {
    label="Machine"; style="rounded"; color="#bbbbbb"; fontcolor="#555555";
    cpu [label="CPU\nregisters, CSRs, PC"];
    mmu [label="MMU\nROM, RAM"];
    devices [label="Devices\ntohost, CLINT,\nvideo, keyboard"];
    { rank=same; cpu; mmu; devices; }
  }

  elf [label="RISC-V ELF", shape=note, fillcolor="#ffffff"];
  loader [label="ELF loader"];
  semihosting [label="Semihosting"];
  host [label="Host\nconsole, files", shape=note, fillcolor="#ffffff"];

  runloop -> decoder [label=" PC"];
  runloop -> jit [label=" hot blocks"];
  runloop -> compiled [label=" call"];
  decoder -> handlers [label=" handler"];
  jit -> compiled;
  handlers -> jit [label="translation\n(recording)", constraint=false];
  handlers -> mmu [lhead=cluster_state, label=" read, write"];
  compiled -> mmu [lhead=cluster_state, label=" read, write"];
  mmu -> devices [label="MMIO"];
  handlers -> semihosting [label=" ebreak"];
  semihosting -> host;
  elf -> loader;
  loader -> mmu [lhead=cluster_state, label=" segments"];
}
```

The figure above shows the main components and how they interact.

+ The *ELF loader* reads the program with [ELFIO](https://github.com/serge1/ELFIO) and copies its segments into the guest memory.
+ The *MMU* manages the guest memory, which consists of a ROM for code and read-only data and a RAM, both backed by a single array in host memory. Accesses to other addresses go to the memory mapped devices.
+ The *devices* are `tohost`, through which a program ends the simulation with an exit code, and, depending on the build, a video and a keyboard device. A CLINT timer exists, but is disabled until interrupts are implemented.
+ The *CPU* holds the architectural state, i.e. the PC, the integer, floating-point, and vector registers, and the CSRs, as well as the number of executed instructions.
+ The *decoder* maps an instruction word to the handler that implements it, and is generated from [riscv-opcodes](https://github.com/riscv/riscv-opcodes). Since decoding is comparatively expensive, the handler of each instruction in the ROM is stored in a *decode cache* after its first decode.
+ The *instruction handlers* (`insn_<name>`) each execute one instruction. In `mach-v`, a handler additionally translates its instruction for the JIT while a block is being recorded.
+ *Semihosting* lets a program use the console and the files of the host through a special `ebreak` sequence (RISC-V re-uses the [ARM specification](https://github.com/ARM-software/abi-aa/blob/main/semihosting/semihosting.rst)).
+ The *run loop* drives the execution, `Interpreter` in `mach-v-interpreted` and `Dbt` in `mach-v`.
+ The *JIT* only exists in `mach-v`. It collects translated blocks, compiles the hot ones with `libgccjit` on a background thread, and hands the compiled block functions to the run loop, which then calls them instead of interpreting the instructions.

## A Simulation Run

Firstly, `main()` parses the command line options, sets up the memory, and loads the ELF file, whose entry point becomes the initial PC.
It then creates the CPU, registers the devices with the MMU, and creates the run loop.
The run loop executes the program until it ends, through a write to `tohost`, the semihosting calls `SYS_EXIT` and `SYS_EXIT_EXTENDED`, or a trap if the option `--stop-on-trap` is set.
To end the program, the device or the semihosting code calls `machine::request_exit()`, which runs an exit hook installed by `main()` and ends the process, from interpreted as well as from compiled code.
The hook prints the number of executed instructions and the execution speed in *Million Instructions Per Second (MIPS)*.
For `mach-v`, it additionally prints *SIM MIPS*, which leaves out the time spent compiling on the execution thread, as well as statistics on the blocks and their compilation.
Exceptions that are already implemented as traps (`ecall`, `ebreak`, illegal instructions, instruction access faults, e.g. after a jump to an address without memory, and access faults of loads and stores) jump to the trap handler of the program.
If the program has none, `mtvec` is still 0, and the program usually starts again from there, possibly without ever ending.
Misaligned loads and stores are supported, but misaligned atomic instructions cause an access fault, as a trap handler could not emulate them atomically.
The option `--stop-on-trap` helps to find such errors: it ends the simulation at the first trap, prints its cause and PC, and returns exit code 5.
Otherwise, the simulator exits with the exit code of the program (see [Ending the Simulation](semihosting.md#ending-the-simulation) for semihosting).
Compiled code keeps its instruction count in a local variable and only adds it to the total when it leaves the block.
If a program ends inside a compiled block, the instructions since that block was entered are therefore missing, and the simulator prints a warning.
This is rare: the store that ends a program is usually executed only once, so it is interpreted and the count is exact.

Programs can read the number of executed instructions with the CSRs `instret` and `minstret`.
As Mach-V has no notion of time, every instruction takes one cycle, so `cycle` and `mcycle` count instructions as well.
The CSR `time` follows the clock of the host instead, with 10 million ticks per second, so programs can measure how long they really run, but its value differs from run to run.
A performance model estimates cycles, but does not change these CSRs.
The instruction counters are exact in compiled code too, because a block adds its instructions to the total before it reads one of them.
