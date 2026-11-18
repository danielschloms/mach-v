# Mach-V

## Background

### Instruction Set Simulators

An Instruction Set Simulator is a program that takes in a program written/compiled for a *guest Instruction Set Architectur (ISA)* and executes it on the given host machine.
In general, guest and host ISA can be the same, e.g. for *virtualization*, but for the purpose of testing or *Design Space Exploration (DSE)*, the guest usually differs from the host.
Instruction set simulation is done with different degrees separation from actual hardware implementations.

+ Purely behavioral simulators, such as SPIKE, are generally not concerned with hardware at all and often do not model memory or other system-level components
+ For RTL simulators, simulating behavior is just the byproduct of simulating the full behavior of a hardware implementation, and they require a full hardware description, e.g. in VHDL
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

Obvious advantages here are the simplicity of implementation, and that functionality can easily be inserted at any point during execution, e.g. trapping for exceptions. The disadvantage is execution speed, as each step is executed for each instruction, which can be avoided with DBT. However, using smart optimizations, such as computed goto, interpreted execution can still be very fast, with [VP++](https://github.com/ics-jku/riscv-vp-plusplus) claiming 400+ MIPS for one of their benchmarks.

### Dynamic Binary Translation

### Classic DBT

## DBT Using `libgccjit`

### Graph-Based Translation Blocks

### Improvements Over the Classic Approach

## Results

