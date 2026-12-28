# DBT Using `libgccjit`

## Why `libgccjit`

[`libgccjit`](https://gcc.gnu.org/onlinedocs/jit/) is GCC used as a library.
A program builds functions through a C API, from types, local variables, blocks of statements, and jumps between them, in a form close to C.
`libgccjit` then runs the full GCC optimizer and code generator on it and returns callable machine code.
Mach-V therefore does not need its own code generator or register allocator, and the translated code profits from all optimizations of GCC, e.g. keeping guest registers in host registers, or removing computations whose results are never used.

However, this comes at a cost.
Compilation is slow, about 1 ms per guest instruction at `-O2`, and each compilation has a fixed cost of about 12 ms, mostly for setting up GCC inside `libgccjit`.
Additionally, `libgccjit` holds a global lock during compilation, so only one compilation can run at a time.
The rest of the design follows from this: compile only code that runs often, compile in large units to share the fixed cost, and compile on a separate thread so the simulation does not wait.

## Tiered Execution

`mach-v` executes code in 3 tiers.
New code is interpreted and, at the same time, recorded into a *translation block*, i.e. every handler executes its instruction and adds its translation to the block.
Once a block is known, it is interpreted without recording (with the same threaded dispatch as `mach-v-interpreted`) and the instructions executed inside it are counted.
When that count reaches the *compile threshold* (`-t`, 300 000 instructions by default), the block is *hot* and gets compiled, after which it runs as native code.

The threshold is high on purpose.
A block has to run several million instructions before its compiled code saves more time than its compilation costs, and most blocks of a program never run that often.
Short programs, such as the embench-iot benchmarks with 2 to 41 million instructions at their default size, therefore run almost entirely interpreted, while long programs spend almost all of their time in compiled code.

## Graph-Based Translation Blocks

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
  else { leave_pc = 0x100; goto leave; } // Interpret this instruction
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
leave: // Shared by all loads and stores (see Memory Accesses)
  cpu.pc = leave_pc;
  cpu.x[10] = a0; cpu.x[11] = a1; cpu.x[12] = a2;
  cpu.instruction_count += icount;
  return;
}
```

## Batches and Background Compilation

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

## Guest State in Compiled Code

The guest registers are fields of the `CPU` structure in memory, and translated code accesses them through their constant addresses.
Since a block function can be entered at several instructions and calls other functions, GCC would have to assume that any of them may read or write these fields, so it would load and store every register at every instruction.

Instead, a block function keeps the guest registers it uses in local variables (`gccjit::StateCache`).
They are loaded from memory once, when the function is entered, and written back at the exits, as well as around calls that access them, e.g. a call to a vector instruction.
For such a call, the instruction specifies which registers the function reads and writes (`GuestRegisters`), so only these are written back before the call, and only the written ones are loaded again after it.
The functions of the floating-point instructions do not access the registers at all, but take and return values.
GCC is then free to keep the guest registers in host registers across a whole loop.
The local variables of the floating-point registers have the type `double`, independent of their contents, because GCC would otherwise move the values back and forth between the integer and the floating-point registers of the host.
This made compiled code up to 1.35 times faster on embench-iot.

Writing back every register at every exit would still be wasteful, as most exits only follow a few changes.
Therefore, after the last instruction of a block is translated, a data flow analysis over the recorded instructions determines for each exit which registers may have changed on any path from an entry to it, and the exit writes back only those.
Registers that are only read are then never written back, and GCC can also remove loads of registers that are not used at all.

## Memory Accesses

Loads and stores in compiled code have the same 2 paths as in the interpreter.
The *fast path* is a single comparison of the address against the end of the readable (or writable) memory, followed by a direct access to the memory array, whose address is a constant in the compiled code.
Since nearly all accesses go to regular memory, the common case is only a few host instructions.

The *slow path* handles devices and access faults, and depends on what the instruction accessed when it was recorded.
If a load or store accessed regular memory, it probably always does, so its slow path does not contain a call to the MMU.
Instead, it leaves the block before the instruction, and the interpreter executes the instruction.
A call would cost compilation time at every load and store, and GCC could keep fewer guest registers in host registers across a loop that contains one.

The figure below shows the way from the load or store to the interpreter and back.
Firstly, the block function stores the PC of the instruction to `cpu.pc`, writes back the guest registers, adds the instruction count, and returns to the run loop, without having changed anything on behalf of the instruction.
All loads and stores of a block share this code, and only differ in the PC.
Secondly, the run loop continues at this PC as at any other.
If the block function has an entry there, it is called again, but leaves at once.
In this case, as well as without an entry, it returns without having executed an instruction, which tells the run loop to interpret.
Lastly, the interpreter executes the instruction like every other one, i.e. it accesses the device, or takes the trap if the access fails.
Compiled code therefore needs no code for traps, and the registers, `mepc`, and the instruction count are the same as in the interpreter.

```{graphviz}
:caption: A load or store in compiled code whose address is outside regular memory.

digraph leave_block {
  rankdir=LR;
  graph [fontname="sans-serif", fontsize=11, nodesep=0.35, ranksep=0.6, bgcolor="#ffffff", pad=0.2];
  node [shape=box, style="rounded,filled", fillcolor="#f4f4f4", color="#888888", fontname="sans-serif", fontsize=11];
  edge [color="#666666", fontname="sans-serif", fontsize=9, fontcolor="#444444"];

  access [label="load or store\n(compiled)"];
  leave [label="leave\n(shared)"];
  loop [label="run loop"];
  interpreter [label="interpreter"];
  next [label="next instruction", fillcolor="#ffffff"];
  handler [label="trap handler", fillcolor="#ffffff"];

  access -> leave [label=" address outside\n regular memory"];
  leave -> loop [label=" cpu.pc, registers,\n instruction count"];
  loop -> interpreter [label=" 0 instructions\n executed"];
  interpreter -> next [label=" device"];
  interpreter -> handler [label=" access fault"];
}
```

If an instruction leaves the block often, the block is recorded again, as for any other PC without an entry.

If the instruction accessed a device, its slow path calls the MMU, so that loops which access devices stay in compiled code.
Only if the MMU reports an access fault does it leave the block in the same way.
The interpreter then repeats the access, so a device must not have side effects when it rejects an access.
All loads and stores also call the MMU if the simulator is built with a performance model, whose code runs before the instruction and would run again in the interpreter.
Therefore, the estimated cycles of an instruction with an access fault are counted twice in compiled code.

Atomic memory operations (AMOs), e.g. `amoadd`, are translated like a load and a store to the same address, as nothing can come between the 2 accesses with a single hart.
Their fast path also checks the alignment, since a misaligned address is an access fault.
`lr` and `sc` are translated in the same way, and access the reservation in the `CPU` object, which they share with the interpreter.
An `sc` that leaves the block keeps the reservation, as the one repeated by the interpreter would otherwise fail without a trap.
Atomic instructions that accessed a device when they were recorded are a call to the C++ function of the interpreter, and leave the block if it reports an access fault.

Vector loads and stores are always such a call.
If one of their elements causes an access fault, the function sets `vstart` to this element.
The interpreter then continues there, takes the trap, and does not access the elements before it again.

Floating-point instructions with a dynamic rounding mode are illegal if the mode in `frm` is reserved.
Their translation does not check this for every instruction, as the called functions only return the result.
Instead, a block function that contains such an instruction checks `frm` once, when it is entered, and returns to the run loop without executing anything if the mode is reserved.
An instruction that would write a reserved mode to `frm` leaves the block, so the mode can not become reserved while compiled code runs.
In both cases, the interpreter continues, and takes the trap.

The same applies to the fields `FS` and `VS` of `mstatus`, which turn the floating-point and vector instructions and their CSRs off.
The interpreter checks them for every such instruction or CSR access, and a block function once, when it is entered.
An instruction that writes `mstatus` always ends its block, so the next block function checks the new value.

These checks do not use a branch, as one before the `switch` made floating-point loops 3 % slower.
Instead, they set the lowest bit of the PC if the block must not be entered.
Instructions start at even addresses on RISC-V, so no case of the `switch` has an odd PC, and the function returns.
This is a [limitation](limitations.md) for other ISAs.

Guest memory is accessed with different widths, e.g. a 32 bit store followed by an 8 bit load of the same address.
By C rules, this would be undefined behavior (strict aliasing), and GCC would be allowed to reorder these accesses.
All contexts are therefore compiled with `-fno-strict-aliasing`, as without it, wikisort produced wrong results at `-O2`.

## Chaining and the Entry Table

Returning to the run loop at every exit of a block function costs a lookup of the next block and an indirect call.
Therefore, block functions call the next block directly whenever possible, which is called *chaining*.

+ A target that is an entry of a block in the same batch is called directly, as both are compiled together.
+ A target that is an entry of an already compiled block is called through its constant address.
+ For all other targets, e.g. blocks that were compiled later, or computed targets of `jalr`, the block function looks up the *entry table* (`gccjit::EntryTable`), an array of the DBT that maps every entry PC to its compiled block function, and calls the function if there is one.

Only if there is no compiled function for the target does the block function return to the run loop.
All calls are tail calls, so a chain of blocks does not grow the stack.
Chaining through the entry table made compiled code 18 % faster on 20× scaled embench-iot (`-s -t 10000`).

## Improvements Over the Classic Approach

The table below summarizes where Mach-V differs from the classic approach described in the [background chapter](background.md#dynamic-binary-translation), and the effect each step had when it was introduced.
All numbers were measured with `perf` on (scaled) embench-iot, on the execution time of compiled code unless noted otherwise.

| Classic approach | Mach-V | Measured effect |
|---|---|---|
| Compile every block on first use | Tiered: interpret and count, compile once hot (threshold 300 000) | 1000× embench-iot 7.6 % faster than with the previous threshold of 1 million (together with fewer GCC passes) |
| Basic blocks, one per branch | Blocks span branches; branches inside a block are jumps inside one function, with the recorded direction as a hint | 4 % fewer cycles in total, nsichneu 18 % (mostly from faster compilation) |
| Any instruction is an entry | Only PCs the block was entered at are entries | 13 % faster on 20× embench-iot; compilation 26 % faster |
| Guest registers in memory | Guest registers in locals, written back only where changed | Up to 1.35 times faster |
| Compile on the execution thread, one block at a time | Batches of hot blocks on a background thread | Fixed cost shared; execution continues while compiling |
| Call the MMU for all accesses outside regular memory | Leave the block if the instruction accessed regular memory when it was recorded | 27 % fewer cycles on 20× embench-iot, compilation 38 % faster |
| Return to the dispatcher after each block | Direct calls to compiled blocks, and through the entry table | 18 % faster compiled code |
