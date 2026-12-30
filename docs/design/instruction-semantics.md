# Instruction Semantics: One Definition, Two Uses

Every instruction is implemented exactly once, in a function `insn_<name>` in `isa/riscv/src/decoder/instructions_<ext>.cpp`.
This function executes the instruction on the CPU state and, in `mach-v`, additionally translates it for the JIT if a block is currently being recorded.
Keeping both in one place means that the interpreted and the compiled behavior are written next to each other, which makes it easier to keep them consistent.

Most instructions of the I, M, C, and Zicsr extensions follow one of a few patterns, e.g. a register-register operation, a load, a store, or a branch.
These patterns are implemented once as *shape helpers* in `isa/riscv/src/decoder/instructions_common.hpp`, so most instructions are a single line.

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
The handlers only see the `TranslatorBackend` interface (`isa/riscv/include/isa/translator.hpp`).
In `mach-v`, the translator is the `libgccjit` backend, while `mach-v-interpreted` uses a `NullTranslator`, whose `enabled` is a compile time constant `false`.
The host compiler then removes the translation completely, so the interpreter pays nothing for sharing the handlers with the DBT.

Most instructions with more complex semantics, i.e. those of the F, D, and V extensions, are not translated into `libgccjit` operations.
Instead, compiled code calls the same C++ function that the interpreter executes (`translate_call`).
This keeps a single implementation of e.g. the IEEE 754 rounding and exception flags ([Berkeley SoftFloat](https://github.com/ucb-bar/berkeley-softfloat-3)) or of the vector instructions ([softvector](https://github.com/danielschloms/softvector)).

Loads and stores of floating-point registers, the moves between them and the integer registers (`fmv`), and the sign operations (`fsgnj`) are an exception, as they only copy or change bits.
The loads and stores are translated like those of the integer registers, i.e. compiled code accesses the memory directly after a check of the address, and only calls a C++ function for addresses outside of the ROM and RAM.
The functions of the other floating-point instructions take the values of their operands and return the result, instead of accessing the registers of the guest themselves.
Compiled code can then pass them in the floating-point registers of the host, and does not have to write the guest registers back to memory around the call (see [DBT Using `libgccjit`](dbt.md)).

The instructions of the A extension are also translated if they access regular memory, as they only consist of a load, a store, and at most one simple operation (see [Memory Accesses](dbt.md#memory-accesses)).

Computing every floating-point operation in software is accurate, but slow, although the *Floating-Point Unit (FPU)* of the host follows the same standard.
What prevents its use is not the result, but the exception flags of RISC-V (`fflags`), as reading those of the host after each operation would be slower than SoftFloat.
However, these instructions only set flags and never clear them, which a program has to do explicitly, and the most frequent flag, *inexact*, is usually set after the first few operations.
If it is already set, and the result is a finite number above the smallest normal one, the operation can not have changed any flag.

For additions, subtractions, multiplications, divisions, square roots, and the fused multiply-add, `compute()` (`isa/riscv/src/decoder/host_float.hpp`) therefore uses the FPU of the host if *inexact* is set and the rounding mode is the default one.
If the result turns out to be outside of this range, it is discarded, and SoftFloat computes the operation again.
Comparisons only set a flag if an operand is NaN, so `compare()` uses the host for all other operands.
The conversion of a 32-bit integer to double precision is always exact, and is done on the host as well.
[QEMU](https://www.qemu.org/) uses the same idea.

Some parts are generated instead of written by hand.
The decoder (`isa/riscv/src/decoder/decoder_rv{32,64}.cpp`) is generated from the instruction encodings of [riscv-opcodes](https://github.com/riscv/riscv-opcodes) by `scripts/codegen/gen-decoder.py`, and consists of a decision tree over the opcode bits as well as one small handler per instruction, which extracts the operands and calls `insn_<name>`.
riscv-opcodes only lists the fixed bits of an instruction, but some encodings of the C extension are reserved because an operand is 0, e.g. `c.jr` with `x0`.
The generator has a table of these, and the decoder treats them, like all encodings that match no instruction and floating-point instructions with a reserved rounding mode, as illegal.
The V extension has several hundred instructions, whose handlers are generated on top of softvector by `scripts/codegen/gen-instructions-v.py`.
`scripts/codegen/gen-all.sh` regenerates all of these files, and gives the same output for the same input.
