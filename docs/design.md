# Design

## Background

### Instruction Set Simulators

An Instruction Set Simulator is a program that takes in a program written/compiled for a *guest Instruction Set Architecture (ISA)* and executes it on the given host machine.
In general, guest and host ISA can be the same, e.g. for *virtualization*, but for the purpose of testing or *Design Space Exploration (DSE)*, the guest usually differs from the host.
Instruction set simulation is done with different degrees of separation from actual hardware implementations.

+ Purely behavioral simulators, such as [Spike](https://github.com/riscv-software-src/riscv-isa-sim), are generally not concerned with hardware at all and often do not model memory or other system-level components
+ For RTL simulators, simulating instruction behavior is just the byproduct of simulating the full behavior of a hardware implementation, and they require a full hardware description, e.g. in VHDL
+ In between, we can find simulators that model memory or other peripherals, processor components at a higher abstraction level (e.g. emulators), timing behavior, etc.

Implementation can be done in 2 major ways, either through an interpreter, or with *Dynamic Binary Translation (DBT)*, with advantages and disadvantages for both options.

### Interpreted Simulation

The simple approach is to fetch, decode, dispatch, and execute instructions in a loop.
An example for a possible implementation can be found below.

```c++
pc = entry;
while (true) {
  // Fetch
  insn = fetch(pc);
  // Decode
  [op, rd, rs1, rs2, ...] = decode(insn);
  // Dispatch & Execute
  switch (op) {
    case ADD:
      X[rd] = X[rs1] + X[rs2];
      pc = pc + 4;
      break;
    case SUB:
      X[rd] = X[rs1] - X[rs2];
      pc = pc + 4;
      break;
    ...
    default:
      // Illegal instruction
      ...
  }
}
```

Obvious advantages here are the simplicity of implementation, and that functionality can easily be inserted at any point during execution, e.g. interrupts. The disadvantage is execution speed, as each step is executed for each instruction, which can be avoided with DBT. However, using smart optimizations, such as computed goto or various caching strategies, interpreted execution can still be very fast. The highly performance-optimized [VP++](https://github.com/ics-jku/riscv-vp-plusplus) claims over 400 MIPS for one of their benchmarks, despite its many system-emulation features.

### Dynamic Binary Translation

DBT on the other hand tries to eliminate the overhead induced by fetching, decoding, and dispatching with 2 main techniques.
Firstly, guest instructions are translated into a sequence of host machine instructions when they are fetched for the first time, which are then compiled *Just-In-Time (JIT)* and stored with the respective program counter (PC) to be used if that PC is encountered again.
This eliminates the need for decoding and dispatching already seen instructions, as all the necessary information is baked into the JIT-compiled code.

Secondly, multiple guest instructions are combined into *basic blocks*.
The idea is that, in the absence of absolute or conditional jumps, a sequence of instructions is guaranteed to execute.
For now we can ignore exceptions and interrupts, but traps and interrupt handling can be worked into DBT.
The most simple form of a basic block records instructions until one of the aforementioned instructions is hit, then compile *all* translated host instructions together, and store the result as a callable function.
Additionally, since each individual instruction needs to be reachable via jumps, some capability to jump to certain locations based on a PC must be included.

If, during execution, an already known PC is then hit, we can call the JIT-compiled function associated with the target PC, using that PC as a parameter.
All instructions in the basic block, starting from the initial PC, can now be quickly executed without the fetching, decoding, or dispatching. Typical improvements include chaining blocks together, e.g. for branches, where jump targets are fixed, optimization of the *intermediate representation (IR)*, other JIT-compiler optimizations applied during compilation, using higher optimization levels for hot sections, etc.

## Overview of Mach-V

Mach-V simulates a single RISC-V *hart* (hardware thread) that runs bare-metal programs, i.e. programs that are linked to fixed addresses and run without an operating system.
It supports the RV32 and RV64 base ISAs with the extensions M, A, C, F, D, Zicsr, Zifencei, and V.
Privilege levels and interrupts are not implemented yet.

Both execution modes are built from the same source tree as 2 separate binaries.
`mach-v` uses DBT with `libgccjit`, while `mach-v-interpreted` is built with `-DINTERPRETED` and only interprets.
Apart from the run loop, both binaries share all of their code, including the decoder, the instruction semantics, the memory, and the devices, so a fix or a new instruction applies to both at once.

Some parameters of the simulated machine are fixed at build time, namely the register widths XLEN, FLEN, and VLEN, as well as the memory layout and the devices (`include/machine/config.hpp`).
As constants, they allow the host compiler to specialize the simulator for them, e.g. integer registers are plain 32 or 64 bit integers instead of a type chosen at runtime.
As a consequence, a simulator only runs programs of its own XLEN, and RV64 programs need a separate build (`scripts/build/tvbuild.sh --xlen 64`).

### Components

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

### A Simulation Run

Firstly, `main()` parses the command line options, sets up the memory, and loads the ELF file, whose entry point becomes the initial PC.
It then creates the CPU, registers the devices with the MMU, and creates the run loop.
The run loop executes the program until it ends, either through a write to `tohost`, the semihosting call `SYS_EXIT`, or, for now, when an instruction cannot be fetched.
In the first two cases, the device or the semihosting code calls `machine::request_exit()`, which runs an exit hook installed by `main()` and ends the process, from interpreted as well as from compiled code.
The hook prints the number of executed instructions and the execution speed in *Million Instructions Per Second (MIPS)*.
For `mach-v`, it additionally prints *SIM MIPS*, which leaves out the time spent compiling on the execution thread, as well as statistics on the blocks and their compilation.
Finally, the simulator exits with the exit code of the program.
Compiled code keeps its instruction count in a local variable and only adds it to the total when it leaves the block.
If a program ends inside a compiled block, the instructions since that block was entered are therefore missing, and the simulator prints a warning.
This is rare: the store that ends a program is usually executed only once, so it is interpreted and the count is exact.

## Instruction Semantics: One Definition, Two Uses

Every instruction is implemented exactly once, in a function `insn_<name>` in `src/decoder/instructions_<ext>.cpp`.
This function executes the instruction on the CPU state and, in `mach-v`, additionally translates it for the JIT if a block is currently being recorded.
Keeping both in one place means that the interpreted and the compiled behavior are written next to each other, which makes it easier to keep them consistent.

Most instructions of the I, M, C, and Zicsr extensions follow one of a few patterns, e.g. a register-register operation, a load, a store, or a branch.
These patterns are implemented once as *shape helpers* in `src/decoder/instructions_common.hpp`, so most instructions are a single line.

```c++
auto insn_add(CPU &cpu, Translator &jit, reg_t rd, reg_t rs1, reg_t rs2) -> void {
  shape::op_rr<Op::add>(cpu, jit, "add", rd, rs1, rs2);
}
```

The shape helper does the following for every instruction of its shape.

```c++
// Execute
cpu.write_reg(rd, eval(O, cpu.read_reg(rs1), cpu.read_reg(rs2)));
// Translate, if a block is recorded
if (jit.enabled) {
  jit.translate_op(cpu, O, rs1, rs2, rd, Len);
}
// Next instruction
cpu.write_pc_rel(Len);
```

The operation itself (`Op::add`) is a constant, so `eval()` turns into a single host instruction after inlining, and the translator maps the same constant to the corresponding `libgccjit` operation.
The handlers only see the `TranslatorBackend` interface (`include/jit/translator.hpp`).
In `mach-v`, the translator is the `libgccjit` backend, while `mach-v-interpreted` uses a `NullTranslator`, whose `enabled` is a compile time constant `false`.
The host compiler then removes the translation completely, so the interpreter pays nothing for sharing the handlers with the DBT.

Instructions with more complex semantics, i.e. the F, D, A, and V extensions, are not translated into `libgccjit` operations.
Instead, compiled code calls the same C++ function that the interpreter executes (`translate_call`).
This keeps a single implementation of e.g. the IEEE 754 rounding and exception flags ([Berkeley SoftFloat](https://github.com/ucb-bar/berkeley-softfloat-3)) or of the vector instructions ([softvector](https://github.com/danielschloms/softvector)).

Some parts are generated instead of written by hand.
The decoder (`src/decoder/decoder_rv{32,64}.cpp`) is generated from the instruction encodings of [riscv-opcodes](https://github.com/riscv/riscv-opcodes) by `scripts/codegen/gen-decoder.py`, and consists of a decision tree over the opcode bits as well as one small handler per instruction, which extracts the operands and calls `insn_<name>`.
The V extension has several hundred instructions, whose handlers are generated on top of softvector by `scripts/codegen/gen-instructions-v.py`.

## The Interpreter

`mach-v-interpreted` follows the interpreted approach from the background section, with 2 major improvements.

Firstly, decoding is done only once per instruction.
The *decode cache* is a single array with one entry per 2 bytes of guest memory, i.e. indexed by `PC >> 1`, which holds the handler of the decoded instruction and the instruction word.
The first time an instruction is executed, it is fetched and decoded, and its entry is filled in.
Every following execution only needs one bounds check and one array access.
This is only correct as long as the code does not change, so only instructions in *immutable* memory, i.e. memory that is executable but not writable (the ROM), are cached.

Secondly, the handlers dispatch to the next instruction themselves, which is called *threaded dispatch*.
Instead of returning to the run loop after each instruction, a handler looks up the next instruction in the decode cache and directly tail calls its handler.
The tail call is guaranteed by the `musttail` attribute, so the stack does not grow.

```c++
auto handler_add(CPU &cpu, Instruction insn) -> void {
  insn_add(cpu, jit_of(cpu), extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  // Dispatch the next instruction
  auto const &entry = decode_cache.entries[cpu.pc >> 1];
  if (entry.handler == nullptr) {
    return; // Not decoded yet, back to the run loop
  }
  cpu.instruction_count++;
  [[clang::musttail]] return entry.handler(cpu, entry.insn);
}
```

Compared to a central loop with a single indirect jump, every handler now has its own indirect jump at its end, which the branch predictor of the host can predict separately, e.g. an `add` that is usually followed by a branch.
Instructions that can end the simulation or jump to an address from a CSR (`ecall`, `ebreak`, `mret`) do not chain, but return to the run loop, which then checks for the end of the simulation.
Therefore, the common path does not have to check for it after every instruction.

Memory accesses are the other hot path of the interpreter.
All guest memory, i.e. ROM and RAM, is backed by one host array starting at guest address 0, so a load or store to regular memory is a range check followed by a direct access to the array.
Only accesses to the device range, or outside of the memory, go through the slower path of the MMU.

During development, the effect of each change was measured with `perf` on embench-iot.
Removing the check for the end of the simulation from the dispatch, and making the decode cache a single array over all memory, reduced the host cycles of the interpreter by 6 % and the executed host instructions by 14 %.
Passing only the CPU and the instruction word to the handlers, instead of an additional pointer to the translator, removed another 5 % of the host instructions and 45 % of the mispredicted indirect branches.

## DBT Using `libgccjit`

### Why `libgccjit`

[`libgccjit`](https://gcc.gnu.org/onlinedocs/jit/) is GCC used as a library.
A program builds functions through a C API, from types, local variables, blocks of statements, and jumps between them, in a form close to C.
`libgccjit` then runs the full GCC optimizer and code generator on it and returns callable machine code.
Mach-V therefore does not need its own code generator or register allocator, and the translated code profits from all optimizations of GCC, e.g. keeping guest registers in host registers, or removing computations whose results are never used.

However, this comes at a cost.
Compilation is slow, about 1 ms per guest instruction at `-O2`, and each compilation has a fixed cost of about 12 ms, mostly for setting up GCC inside `libgccjit`.
Additionally, `libgccjit` holds a global lock during compilation, so only one compilation can run at a time.
The rest of the design follows from this: compile only code that runs often, compile in large units to share the fixed cost, and compile on a separate thread so the simulation does not wait.

### Tiered Execution

`mach-v` executes code in 3 tiers.
New code is interpreted and, at the same time, recorded into a *translation block*, i.e. every handler executes its instruction and adds its translation to the block.
Once a block is known, it is interpreted without recording (with the same threaded dispatch as `mach-v-interpreted`) and the instructions executed inside it are counted.
When that count reaches the *compile threshold* (`-t`, 300 000 instructions by default), the block is *hot* and gets compiled, after which it runs as native code.

The threshold is high on purpose.
A block has to run several million instructions before its compiled code saves more time than its compilation costs, and most blocks of a program never run that often.
Short programs, such as the embench-iot benchmarks with 2 to 41 million instructions at their default size, therefore run almost entirely interpreted, while long programs spend almost all of their time in compiled code.

### Graph-Based Translation Blocks

The classic approach records *basic blocks*, i.e. it ends a block at every branch.
Mach-V instead continues recording across branches, until it reaches code that is already part of a known block, or an instruction that has to return to the run loop (`ecall`, `ebreak`, `mret`).
A translation block is therefore not a straight sequence of instructions, but a graph, e.g. a whole loop including the conditions in its body.

Each translation block becomes one C-like function, the *block function*, which takes the PC to start at as its parameter.
Each instruction becomes a block of statements in that function, and a branch becomes a conditional jump between them, so a branch whose target lies inside the same block function never leaves compiled code.
Branches to targets outside of it, as well as the end of the block, are *exits*, which write back the state and continue elsewhere (see [Chaining and the Entry Table](#chaining-and-the-entry-table)).
Since the recorded direction of a branch is known, it is passed to GCC as a hint (`__builtin_expect`), which helps it to lay out the likely path as straight-line code.

```{graphviz}
:caption: A block function for a loop with a condition in its body. Only the PCs the run loop entered the block at are entries of the switch.

digraph block_function {
  rankdir=TB;
  graph [fontname="sans-serif", fontsize=11, nodesep=0.4, ranksep=0.4, bgcolor="#ffffff", pad=0.2];
  node [shape=box, style="rounded,filled", fillcolor="#f4f4f4", color="#888888", fontname="sans-serif", fontsize=11];
  edge [color="#666666", fontname="sans-serif", fontsize=9, fontcolor="#444444"];

  entry [label="switch (PC)", shape=diamond, fillcolor="#ffffff"];
  noentry [label="return\n(no entry)", fillcolor="#ffffff"];
  i0 [label="0x100  lw a0, 0(a1)"];
  i1 [label="0x104  beqz a0, 0x110"];
  i2 [label="0x108  add a2, a2, a0"];
  i3 [label="0x10c  addi a2, a2, 1"];
  i4 [label="0x110  addi a1, a1, 4"];
  i5 [label="0x114  bne a1, a3, 0x100"];
  exit [label="exit at 0x118\nwrite back state", fillcolor="#ffffff"];

  entry -> i0 [label=" 0x100"];
  entry -> noentry [label=" other PC"];
  i0 -> i1;
  i1 -> i2 [label=" not taken"];
  i1 -> i4 [label=" taken"];
  i2 -> i3;
  i3 -> i4;
  i4 -> i5;
  i5 -> i0 [label=" taken"];
  i5 -> exit [label=" not taken"];
}
```

A block function can be entered at different PCs, which is implemented as a `switch` over the PC at its start.
At first, every instruction was a case of this switch.
For GCC, however, every case is a possible jump target, so it could not assume anything about the state at any instruction, which limited its optimizations and made compilation slow.
Now, only the PCs at which the run loop actually entered the block before it was compiled are cases, so GCC sees long sequences of straight-line code between them.
If a compiled block is later entered at a PC that is not one of its cases, the block function returns at once and the run loop interprets the block instead.
If that happens often, the block is recorded again, now with the new PC as an additional entry.
Reducing the entries this way made compilation 26 % faster, and the 20× scaled embench-iot benchmarks 13 % faster in total.

The following shows a simplified version of the block function from the figure above, as `libgccjit` sees it (`MACHV_JIT_DUMP=<dir>` writes the real ones).

```c++
void bfi_37(uint32_t PC) {
  // Load the cached guest registers (see Guest State in Compiled Code)
  uint32_t a0 = cpu.x[10], a1 = cpu.x[11], a2 = cpu.x[12], a3 = cpu.x[13];
  uint64_t icount = 0;
  switch (PC) {
    case 0x100: goto i_100;
    default: return; // Not an entry
  }
i_100: // lw a0, 0(a1)
  addr = a1 + 0;
  if (addr <= ram_end - 4) a0 = *(int32_t *)&memory[addr];
  else mmu_read_to_reg(addr, &a0, 4, true);
  icount++;
i_104: // beqz a0, 0x110
  icount++;
  if (__builtin_expect(a0 == 0, 0)) goto i_110;
  ...
i_114: // bne a1, a3, 0x100
  icount++;
  if (__builtin_expect(a1 != a3, 1)) goto i_100;
  // Exit: write back what may have changed, then continue at 0x118
  cpu.pc = 0x118;
  cpu.x[10] = a0; cpu.x[11] = a1; cpu.x[12] = a2;
  cpu.instruction_count += icount;
  return;
}
```

### Batches and Background Compilation

Since every compilation has a fixed cost, blocks are not compiled one by one.
Instead, all blocks are recorded into a *batch*, which is one `libgccjit` context.
When a block of the batch becomes hot and the compiler is idle, the whole batch is compiled at once.
Only the hot blocks of the batch are compiled, and they can call each other directly, since they end up in the same compiled code.
The other blocks of the batch are *dropped*, i.e. they stay interpreted, and are recorded again into a later batch once they become hot.
The figure below shows the states of a block.

```{graphviz}
:caption: States of a translation block in `mach-v` (`Dbt::BlockState`).

digraph block_states {
  rankdir=LR;
  graph [fontname="sans-serif", fontsize=11, nodesep=0.4, ranksep=0.5, bgcolor="#ffffff", pad=0.2];
  node [shape=box, style="rounded,filled", fillcolor="#f4f4f4", color="#888888", fontname="sans-serif", fontsize=11];
  edge [color="#666666", fontname="sans-serif", fontsize=9, fontcolor="#444444"];

  recorded [label="recorded"];
  hot [label="hot"];
  submitted [label="submitted\n(compiling, compiled)"];
  dropped [label="dropped"];
  dropped_hot [label="dropped_hot"];
  replaced [label="replaced"];

  recorded -> hot [label=" threshold"];
  hot -> submitted [label=" batch compiled"];
  recorded -> dropped [label=" batch compiled,\n not hot"];
  dropped -> dropped_hot [label=" threshold"];
  submitted -> dropped_hot [label=" often entered\n without entry"];
  dropped_hot -> replaced [label=" recorded again\n as a new block"];
}
```

The compilation itself runs on a background thread (`gccjit::BackgroundCompiler`), while the execution thread continues to interpret.
When a compilation is finished, the run loop installs the compiled blocks between 2 blocks, so from then on, the next execution of a block runs its compiled code.
With `-s`, batches are compiled synchronously on the execution thread instead, which makes the compilation deterministic and is used by the tests (`-s -t 1` compiles every block the first time it is entered again).

Types, constants, and functions that all blocks use, e.g. the guest register file as a constant address, or the functions of the MMU, are created once in a *parent context* (`gccjit::JITParent`).
Every batch is a child context of it, which saves recreating them for every batch.
Since the batch is compiled on another thread, its translations must not add anything to the parent context afterwards, which is why e.g. all pointer types are created in the parent up front.

When the program ends while a batch is still compiling, the result is of no use anymore.
Waiting for it can take longer than the whole simulation, so the simulator (`machine::request_exit()`) exits right away instead of waiting for the compiler thread.

### Guest State in Compiled Code

The guest registers are fields of the `CPU` structure in memory, and translated code accesses them through their constant addresses.
Since a block function can be entered at several instructions and calls other functions, GCC would have to assume that any of them may read or write these fields, so it would load and store every register at every instruction.

Instead, a block function keeps the guest registers it uses in local variables (`gccjit::StateCache`).
They are loaded from memory once, when the function is entered, and written back at the exits, as well as around calls that may access them, e.g. a call to a floating-point function.
GCC is then free to keep them in host registers across a whole loop.
This made compiled code up to 1.35 times faster on embench-iot.

Writing back every register at every exit would still be wasteful, as most exits only follow a few changes.
Therefore, after the last instruction of a block is translated, a data flow analysis over the recorded instructions determines for each exit which registers may have changed on any path from an entry to it, and the exit writes back only those.
Registers that are only read are then never written back, and GCC can also remove loads of registers that are not used at all.

### Memory Accesses

Loads and stores in compiled code have the same 2 paths as in the interpreter.
The *fast path* is a single comparison of the address against the end of the readable (or writable) memory, followed by a direct access to the memory array, whose address is a constant in the compiled code.
The *slow path* calls the MMU, which handles devices and access faults.
Since nearly all accesses go to regular memory, the common case is only a few host instructions.

Guest memory is accessed with different widths, e.g. a 32 bit store followed by an 8 bit load of the same address.
By C rules, this would be undefined behavior (strict aliasing), and GCC would be allowed to reorder these accesses.
All contexts are therefore compiled with `-fno-strict-aliasing`, as without it, wikisort produced wrong results at `-O2`.

### Chaining and the Entry Table

Returning to the run loop at every exit of a block function costs a lookup of the next block and an indirect call.
Therefore, block functions call the next block directly whenever possible, which is called *chaining*.

+ A target that is an entry of a block in the same batch is called directly, as both are compiled together.
+ A target that is an entry of an already compiled block is called through its constant address.
+ For all other targets, e.g. blocks that were compiled later, or computed targets of `jalr`, the block function looks up the *entry table* (`gccjit::EntryTable`), a global array that maps every entry PC to its compiled block function, and calls the function if there is one.

Only if there is no compiled function for the target does the block function return to the run loop.
All calls are tail calls, so a chain of blocks does not grow the stack.
Chaining through the entry table made compiled code 18 % faster on 20× scaled embench-iot (`-s -t 10000`).

### Improvements Over the Classic Approach

The table below summarizes where Mach-V differs from the classic approach described in the background section, and the effect each step had when it was introduced.
All numbers were measured with `perf` on (scaled) embench-iot, on the execution time of compiled code unless noted otherwise.

| Classic approach | Mach-V | Measured effect |
|---|---|---|
| Compile every block on first use | Tiered: interpret and count, compile once hot (threshold 300 000) | 1000× embench-iot 7.6 % faster than with the previous threshold of 1 million (together with fewer GCC passes) |
| Basic blocks, one per branch | Blocks span branches; branches inside a block are jumps inside one function, with the recorded direction as a hint | 4 % fewer cycles in total, nsichneu 18 % (mostly from faster compilation) |
| Any instruction is an entry | Only PCs the block was entered at are entries | 13 % faster on 20× embench-iot; compilation 26 % faster |
| Guest registers in memory | Guest registers in locals, written back only where changed | Up to 1.35 times faster |
| Compile on the execution thread, one block at a time | Batches of hot blocks on a background thread | Fixed cost shared; execution continues while compiling |
| Return to the dispatcher after each block | Direct calls to compiled blocks, and through the entry table | 18 % faster compiled code |


## Memory and Devices

The guest memory consists of *memory regions*, each with its own access permissions.
The default layout has a ROM of 1 MiB at address 0, which is readable and executable, and a RAM of 1 MiB directly after it, which is readable and writable (`include/machine/config.hpp`, the base addresses are CMake options).
Both are backed by one host array that starts at guest address 0, so the guest address is the index into the array and no translation is needed.
The permissions are what makes the fast paths possible.
As the ROM is not writable, decoded instructions from it can be cached, and as the memory is contiguous, a single comparison decides whether an access can go directly to the array.

Devices are *memory mapped*, i.e. a program accesses them with ordinary loads and stores to their addresses.
A device derives from `MemoryMappedDevice` and implements `read()` and `write()`, and the MMU forwards every access in the device range (from 0x80000000) to the device registered at that page.

+ `tohost` (0x80000000) ends the simulation when the program writes `(exit_code << 1) | 1` to it, as the [riscv-tests](https://github.com/riscv-software-src/riscv-tests) do.
+ The CLINT (0x90000000) provides `mtime` and `mtimecmp`, but is currently disabled, as no run loop delivers timer interrupts yet.
+ A frame buffer (0x80001000), shown in a window with [raylib](https://www.raylib.com/), and a keyboard (0x80002000), only in builds with `--video`.

On RV64, the device addresses are the 32 bit addresses sign extended to 64 bit, e.g. `tohost` is at 0xffffffff80000000, so code in the lowest 2 GiB reaches them with `lui` or `auipc`, as on RV32.

*Semihosting* is not a device, but a calling convention.
The program places the number of a call in `a0` and a pointer to its parameters in `a1`, and executes `ebreak` between 2 special `slli`/`srai` instructions, which the `ebreak` handler recognizes.
The simulator then performs the call on the host, e.g. writing to the console, opening and reading a file, or ending the simulation with `SYS_EXIT`.
The runtime of the guest programs (`programs/runtime/`) uses it to end the simulation with an exit code, and programs can use it for output and file access without a device driver.

## Performance Estimation

Optionally, Mach-V can estimate the number of cycles a program would take on a specific processor.
The processor is described in CorePerfDSL, and [M2-ISA-R-Perf](https://github.com/danielschloms/M2-ISA-R-Perf) generates a C++ model from the description at build time (`scripts/build/tvbuild.sh --perf <model>`).
The model is called for every instruction with the instruction and the operands it uses, and updates the timing state of the pipeline stages.

As with the instruction semantics, the model is used by both binaries.
In the interpreter, the handlers call it before each instruction (`MACHV_PERF_HOOK`).
In `mach-v`, the generated model additionally emits its code into the translated block while the block is recorded (`perf::Emitter`), so compiled code updates the timing state itself and its timing state can be cached in locals, just like the guest registers.
Both binaries estimate the same number of cycles, and the CV32E40X model with the Vicuna 2 vector unit matches the cycle counts of the ETISS reference implementation exactly.
The generator, its language extensions, and the integration are described in `tools/M2-ISA-R-Perf/CHANGES.md`, and the C++ side in the [performance model reference](reference/perf.md).

## Results

All measurements below were taken on an AMD Ryzen 5 5600X (6 cores, Linux 7.3) with Mach-V at commit `c2d089e`, built for RV32 in the Release configuration with Clang 23, and `libgccjit` 16.2.
The programs are the embench-iot benchmarks, compiled for `rv32gc`, and the JIT runs at its default settings (`-O2`, threshold 300 000) unless noted otherwise.
MIPS are the executed guest instructions divided by the wall time of the execution, i.e. without loading the ELF file.

### Short Programs

At their default size, the benchmarks execute between 2 and 41 million instructions.
The following table shows the geometric mean over 19 benchmarks, with the median of 3 runs each (`scripts/bench/bench.sh`).

| Simulator | MIPS (geometric mean) | Range |
|---|--:|--:|
| `mach-v-interpreted` | 353 | 268 to 469 |
| `mach-v`, default settings | 207 | 153 to 316 |
| `mach-v -s -t 1`, without compilation time (SIM MIPS) | 969 | 291 to 4067 |
| [QEMU](https://www.qemu.org/) 11.1 (`qemu-system-riscv32`, TCG) | 238 | 78 to 752 |

These programs are too short for the JIT.
With the default threshold, almost no block becomes hot before the program ends, so `mach-v` only interprets, and is 41 % slower than `mach-v-interpreted`, as it additionally records every new block and returns to the run loop at every block boundary.
The SIM MIPS of `-s -t 1`, where every block is compiled the first time it is entered again, show how fast the compiled code itself is, but the compilation takes about 60 to 370 times as long as the execution.
QEMU's numbers include its start-up time, which dominates for the shortest benchmarks.

### Long Programs

To see the behavior on long programs, the same benchmarks were scaled to run 20 and 1000 times as long (CMake option `EMBENCH_SCALE`), with one run each.
At 1000×, a benchmark executes 2 to 41 billion instructions.

| Scale | `mach-v-interpreted` | `mach-v` | Speedup (total) | Speedup (geometric mean) |
|---|--:|--:|--:|--:|
| 20× | 9.8 s | 6.8 s | 1.45 | 1.31 |
| 1000× | 481 s | 50 s | 9.6 | 9.1 |

At 20×, the result depends on the program.
Programs whose time is spent in a few small loops, e.g. matmult-int (5.7 times faster) or depthconv (4.6), already profit, while programs with more code, e.g. nettle-sha256, sglib-combined, or nsichneu, are still up to a third slower, as few or none of their blocks are compiled before the end, and interpreting is slower in `mach-v` than in `mach-v-interpreted`.
At 1000×, every benchmark is faster with the JIT, from 3.7 times (nsichneu) up to 28 times (matmult-int, which reaches 14 400 MIPS), and the other programs run at 1300 to 5900 MIPS.
The interpreter stays at 300 to 500 MIPS, independent of the program length.
In all runs, both binaries executed exactly the same number of instructions.

### Optimization Level and Threshold

During development, the code of `-O1` was 15 % slower than that of `-O2`, but as it compiles much faster, `-O1` was 20 to 23 % faster in total on 20× scaled embench-iot.
Still, `-O2` remains the default, as long programs, where the code quality matters more than the compilation time, are the main use of the JIT.
`-O3` produced code as fast as `-O2`, but compiled about 25 % slower.
Lowering the default threshold from 1 million to 300 000 instructions, together with disabling a few GCC passes that cost compile time without speeding up the code (`-fno-gcse`, `-fno-tree-vrp`, `-fno-schedule-insns2`), made 1000× scaled embench-iot 7.6 % faster.

## Limitations and Future Work

Mach-V is currently a simulator for bare-metal programs on a single hart in machine mode.
It does not implement traps for illegal instructions and access faults, interrupts, or privilege levels, so it can not run an operating system yet.
Code in writable memory is executed correctly by the interpreter, but compiled blocks are never invalidated, so programs that modify their own code are not supported by `mach-v`.

The [roadmap](https://github.com/danielschloms/mach-v/blob/main/ROADMAP.md) lists the planned work, the most important parts being the following.

+ A trap and CSR layer, followed by interrupts, which are also the basis for running an operating system.
+ Separating the ISA from the execution engine, so that another ISA only replaces one directory, while the run loops and the JIT stay the same.
+ A backend for [M2-ISA-R](https://github.com/tum-ei-eda/M2-ISA-R) that generates the ISA part of Mach-V from a CoreDSL description, as ETISS does.
