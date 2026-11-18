# Mach-V

## Background

### Instruction Set Simulators

An Instruction Set Simulator is a program that takes in a program written/compiled for a *guest Instruction Set Architectur (ISA)* and executes it on the given host machine.
In general, guest and host ISA can be the same, e.g. for *virtualization*, but for the purpose of testing or *Design Space Exploration (DSE)*, the guest usually differs from the host.
Instruction set simulation is done with different degrees separation from actual hardware implementations.

+ Purely behavioral simulators, such as SPIKE, are generally not concerned with hardware at all and often do not model memory or other system-level components
+ For RTL simulators, simulating behavior is just the byproduct of simulating the full behavior of a hardware implementation, and they require a full hardware description, e.g. in VHDL
+ Inbetween we can find simulators that model memory or other peripherals, processor components at a higher abstraction level (e.g. emulators), timing behavior, etc.

Implementation can be done in 2 major ways, with pros and cons for both approaches.
The simple approach is to fetch, decode, dispatch, and execute instructions in a loop.
Obvious advantages here are the simplicity of implementation, and that functionality can easily be inserted at any point during execution, e.g. trapping for exceptions. However, while interpreted execution can be made very fast, with VP++ claiming 400+ MIPS for one benchmark, executing this way is generally slower than using *Dynamic Binary Translation (DBT)*.

## Classic DBT

## DBT Using `libgccjit`

### Graph-Based Translation Blocks

### Improvements Over the Classic Approach

## Results

