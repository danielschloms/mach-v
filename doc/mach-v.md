# Mach-V

## Background

### Instruction Set Simulators

An Instruction Set Simulator is a program that takes in a program written/compiled for a *guest Instruction Set Architectur (ISA)* and executes it on the given host machine.
In general, guest and host ISA can be the same, e.g. for *virtualization*, but for the purpose of testing or *Design Space Exploration (DSE)*, the guest usually differs from the host.
Instruction set simulation is done with different degrees separation from actual hardware implementations.

+ Purely behavioral simulators, such as SPIKE, are generally not concerned with hardware at all and often do not model memory or other system-level components
+ For RTL simulators, simulating instruction behavior is just the byproduct of simulating the full behavior of a hardware implementation, and they require a full hardware description, e.g. in VHDL
+ Inbetween we can find simulators that model memory or other peripherals, processor components at a higher abstraction level (e.g. emulators), timing behavior, etc.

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
Firsly, guest instructions are translated into a sequence of host machine instructions when they are fetched for the first time, which are then compiled *Just-In-Time (JIT)* and stored with the respective program counter (PC) to be used if that PC is encountered again.
This eliminates the need for decoding and dispatching already seen instructions, as all the necessary information is baked into the JIT-compiled code.

Secondly, multiple guest instructions are combined into *basic blocks*.
The idea is that, in the absence of absolute or conditional jumps, a sequence of instructions is guaranteed to execute.
For now we can ignore exceptions and interrupts, but traps and interrupt handling can be worked into DBT.
The most simple form of a basic block records instructions until one of the aforementioned instructions is hit, then compile *all* translated host instructions together, and store the result as a callable function.
Additionally, since each individual instruction needs to be reachable via jumps, some capability to jump to certain locations based on a PC must be included.

If, during execution, an already known PC is then hit, we can call the JIT-compiled function associated with the target PC, using that PC as a parameter.
All instructions in the basic block, starting from the initial PC, can now be quickly executed without the fetching, decoding, or dispatching. Typical improvements include chaining blocks together, e.g. for branches, where jump targets are fixed, optimization of the *intermediate representation (IR)*, other JIT-compiler optimizations applied during compilation, using higher optimization levels for hot sections, etc.

## DBT Using `libgccjit`

### `libgccjit`

### Graph-Based Translation Blocks

### Improvements Over the Classic Approach

## Results

