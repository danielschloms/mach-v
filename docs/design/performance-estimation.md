# Performance Estimation

Optionally, Mach-V can estimate the number of cycles a program would take on a specific processor.
The processor is described in CorePerfDSL, and [M2-ISA-R-Perf](https://github.com/danielschloms/M2-ISA-R-Perf) generates a C++ model from the description at build time (`scripts/build/tvbuild.sh --perf <model>`).
The model is called for every instruction with the instruction and the operands it uses, and updates the timing state of the pipeline stages.

As with the instruction semantics, the model is used by both binaries.
In the interpreter, the handlers call it before each instruction (`MACHV_PERF_HOOK`).
In `mach-v`, the generated model additionally emits its code into the translated block while the block is recorded (`perf::Emitter`), so compiled code updates the timing state itself and its timing state can be cached in locals, just like the guest registers.
Both binaries estimate the same number of cycles, and the CV32E40X model with the Vicuna 2 vector unit matches the cycle counts of the ETISS reference implementation exactly.
The generator, its language extensions, and the integration are described in `tools/M2-ISA-R-Perf/CHANGES.md`, and the C++ side in the [performance model reference](../reference/perf.md).
