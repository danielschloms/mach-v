# The Interpreter

`mach-v-interpreted` follows the interpreted approach from the [background chapter](background.md#interpreted-simulation), with 2 major improvements.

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
  auto const &entry = machine::instance.decode_cache.entries[cpu.pc >> 1];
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
