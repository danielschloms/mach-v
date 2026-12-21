# Mach-V

Mach-V is a fast instruction set simulator (ISS) for RISC-V.
In contrast to other ISSs such as [Spike](https://github.com/riscv-software-src/riscv-isa-sim), [ETISS](https://github.com/tum-ei-eda/etiss), [VP++](https://github.com/ics-jku/riscv-vp-plusplus), or [QEMU](https://www.qemu.org/), this simulator can run both in an interpreted mode, i.e. a fetch, decode, dispatch loop, as well as with dynamic binary translation using `libgccjit` as the JIT-backend, with both versions currently being built separately.

## Requirements

+ `gcc`/`g++` with C++23 support
+ `libgccjit`
+ `qemu-system-riscv32` (only for the `scripts/bench/bench.sh` QEMU comparison)
+ The [RISC-V GNU Compiler Toolchain](https://github.com/riscv-collab/riscv-gnu-toolchain) for your desired architecture

## Features

+ Interpreted execution of RISC-V programs
+ DBT execution of RISC-V programs
+ CLINT (interpreted only currently)
+ Arbitrary memory mapped devices through `MemoryMappedDevice`
+ [Semihosting](https://github.com/ARM-software/abi-aa/blob/main/semihosting/semihosting.rst) (RISC-V re-uses ARM specification) - Partial

## Setup & Running Programs

```sh
# Clone the repository.
git clone git@github.com:danielschloms/risc-v-machine.git

# Build the simulators (scripts/build/tvbuild.sh -h lists the options).
scripts/build/tvbuild.sh

# Optional: build with a performance model (cycle estimation) into build-perf/.
scripts/build/tvbuild.sh --perf cv32e40p

# Build the example programs.
scripts/build/pbuild.sh

# Run.
build/mach-v(-interpreted) <path-to-risc-v-elf>

# Alternatively, run example programs with ctest.
ctest --test-dir programs/build -j$(nproc)

# RV64: simulators in build-rv64/, programs in programs/build-rv64/.
scripts/build/tvbuild.sh --xlen 64
scripts/build/pbuild.sh --xlen 64
ctest --test-dir programs/build-rv64 -j$(nproc)
```

XLEN is fixed at build time, and a simulator only runs programs of its XLEN.
On RV64, the memory mapped devices are at their 32 bit addresses sign extended
(e.g. `tohost` at 0xffffffff80000000), which code in the lowest 2 GiB reaches
with `lui` or `auipc`.

### Profile-Guided Optimization

Profile-Guided Optimization utilizes 2 compiler passes with a profiling run inbetween, so the first compiler pass instruments the code, while the second uses the profile generated during the run to build to optimize the final program.
For now, the embench-iot benchmark suite is used to generate the profile.

```sh
# Build the example programs (includes embench-iot).
scripts/build/pbuild.sh

# Build with instrumentation (-fprofile-generate), then run the simulator over
# every embench-iot benchmark to write .gcda profiles.
scripts/build/pgo.sh generate

# Rebuild with the collected profiles (-fprofile-use).
scripts/build/pgo.sh use

# Or, after building the programs, call the PGO script once with "all" to both
# generate and use the profile.
scripts/build/pgo.sh all
```
The training set can be restricted with with `--targets crc32 md5sum`, to skip the
interpreted simulator use `--skip-interpreted`.

The PGO mode is also exposed as a CMake cache variable (`OFF`, `GENERATE`, or
`USE`) and can set directly with `scripts/build/tvbuild.sh --pgo <mode>`.
The `USE` phase passes `-fprofile-partial-training`, so code paths outside the
training set are not treated as never-executed and the simulator stays correct
for workloads other than the embench-iot benchmarks.

### JIT Tuning

Compiling a translation block with `libgccjit` is expensive (about 10-50 ms per block,
mostly spent in GCC's optimizer, plus a fixed cost of about 12 ms per compilation, mostly
for setting up GCC inside `libgccjit`), so `mach-v` uses tiered execution:
blocks are interpreted until they have proven to be hot, and are then compiled on a
background thread while interpretation continues.
Known blocks are interpreted with threaded dispatch through the decode cache, at about
60% of the speed of `mach-v-interpreted` (geometric mean on embench-iot), as the run loop
checks every block boundary for compiled code.
Blocks are recorded in batches (one `libgccjit` context): when a block becomes hot, all
hot blocks of the batch are compiled together, so they share the fixed cost and call
each other directly. The other blocks of the batch are dropped and recorded again once
they are hot.

Compiling only pays off for blocks that execute several million instructions, hence the
high default threshold. Short programs (such as the embench-iot benchmarks, 2-41 M
instructions at their default size) mostly finish before compilation does, while on long
programs the JIT pays off: on embench-iot scaled to run 1000 times as long, `mach-v` is
9.6 times faster than `mach-v-interpreted` in total. See the
[design document](https://github.com/danielschloms/mach-v/blob/main/docs/design.md#results)
for the measurements.
The behaviour can be tuned with command line options (`mach-v [-O<n>] [-t <n>] [-s] <elf>`).
`mach-v-interpreted` accepts and ignores them.

| Setting              | Default | Description |
|----------------------|---------|-------------|
| `-t <n>`             | `300000` | Compile threshold: number of instructions interpreted inside a block before it is compiled. `1` compiles every block the first time it is re-entered (used by the `_jit` tests, with `-s`). |
| `-O0` ... `-O3`      | `-O2`   | Optimization level of libgccjit. `-O2` generates code as fast as `-O3` and compiles about 25% faster; `-O1` compiles about twice as fast as `-O3`, but its code is about 15% slower than that of `-O2`. |
| `-s`                 | off     | Compile on the execution thread instead of the background thread. Compilation time is then excluded from SIM MIPS. |

## Performance Estimation

Mach-V can estimate the cycle count of a program for a processor described in
CorePerfDSL. The model is generated at build time by `tools/M2-ISA-R-Perf` (Python
requirements in its `requirements.txt`; a `venv` in that directory is used if present)
and compiled into both simulators, which report the same estimate.

```sh
# Build with a model into build-perf/: a name from processor-models/<model>/
# (cv32e40p, cv32e40x_vicuna2) or the path of a .corePerfDsl file. Each model
# has its own directory (descriptions, C++ models in external_models/); shared
# C++ models are in processor-models/common/.
scripts/build/tvbuild.sh --perf cv32e40p

# Run as usual. At exit, the estimate is printed:
#   [Perf] Estimated cycles: ...
#   [Perf] CPI: ...
build-perf/src/mach-v programs/build/src/embench-iot/crc32
```

`--perf-variant <name>` selects a variant if the description contains several.
Reference: `tools/M2-ISA-R-Perf/CHANGES.md`.

### Timing trace

A build with `--perf-trace` (CMake option `PERF_TRACE`, which defines `MACHV_PERF_TRACE`)
can write the stage times of every executed instruction to a CSV file. The trace is only
written if the environment variable `MACHV_PERF_TRACE` names the file:

```sh
scripts/build/tvbuild.sh --perf cv32e40x_vicuna2 --perf-trace
MACHV_PERF_TRACE=crc32.csv build-perf/src/mach-v programs/build/src/embench-iot/crc32
```

- The file is opened when execution starts and closed when it ends. An existing file is
  overwritten. If the file cannot be opened, the simulator prints a warning and runs
  without a trace.
- The header row lists the timing variables that the description marks as traced (the
  primary stages). Each following row has their values after one instruction: one row per
  executed instruction, written after the instruction's scheduling function has run. For
  a stage with several elements, the row has the current value.
- The interpreter and the JIT write the same rows: the interpreted path writes a row from
  the decoder's perf hook, and compiled blocks call the same function after the model
  code of each instruction.
- The format is the same as the trace of the ETISS performance estimator.
  `scripts/perf-model/perf-compare.py <machv.csv> <reference.csv>` compares two traces and reports
  the first mismatch. With `--run "<simulator> [options]" --elf-dir <dir> --ref-dir <dir>`
  it runs the simulator on many ELFs and compares each trace with its reference (see the
  docstring at the top of the script).
- Writing the trace costs one line of output per instruction, so files get large. Without
  `MACHV_PERF_TRACE` set, a trace build only checks whether the file is open, once per
  instruction.

## Benchmarking

`scripts/bench/bench.sh` runs every embench-iot benchmark on `mach-v-interpreted`, on
`qemu-system-riscv32` (`virt` machine, MIPS = target instructions / wall time), and on `mach-v` in
several JIT modes, each with every optimization level (`OPT_LEVELS`, default `0 1 2 3`):

| Mode     | Description |
|----------|-------------|
| `sync`   | Every re-entered block is compiled on the execution thread (`-s -t 1`). `sync sim` excludes the compilation time. |
| `t<n>`   | Tiered, background compilation with compile threshold `-t <n>` (`THRESHOLDS`, default `1000 100000 1000000`). |

It writes Markdown tables to `bench-results.md` (also printed to stdout): a summary of the
speedup over the interpreter (geometric mean), and per optimization level the MIPS, the speedup and
the JIT block counts (created, compiled, executed).
Binaries for QEMU are built separately in programs/build-qemu.

```sh
scripts/bench/bench.sh
```

Run a subset and tune timing with `--targets`, `--runs`, `--runs-machv` and `--out`.
The target instruction count used for the QEMU MIPS figure is reported by the Mach-V JIT run
(the same target code, just linked at a different address).

To check the working tree against a commit (default: the last one), run
`scripts/regression/run.sh [commit]`. It builds the commit in `build-regression/` with the same
options as `build/` and runs the code diffs and A/B benchmarks below in a row, ending with a
summary. The scripts also compare any two binaries:

```sh
scripts/regression/diff-handlers.py /tmp/old/mach-v-interpreted build/src/mach-v-interpreted  # machine code, per function
scripts/regression/diff-jit.py /tmp/old/mach-v build/src/mach-v                               # code generated by the JIT
scripts/regression/ab-bench.py /tmp/old/mach-v-interpreted build/src/mach-v-interpreted       # interleaved perf stat runs
```

Code placement alone moves benchmark results by several percent, so for changes that should not
affect hot code, identical machine code (and identical generated code) is the stronger check.
`MACHV_JIT_DUMP=<dir>` makes `mach-v` write every compiled batch (libgccjit's C-like dump and the
assembly) into `<dir>`.

## Goals

+ Full semihosting implementation
+ Alternative JIT backends
+ Support RV32GCV and RV64GCV
+ Virtual addressing
+ Run RTOS (e.g. Zephyr)
+ Run Linux
+ Multi-core
+ Performance estimation with CorePerfDSL

## Supported Architectures/Extensions

### Base

+ [x] RV32I
+ [ ] RV32E
+ [x] RV64I
+ [ ] RV64E

### Extensions

+ M
+ A (Zalrsc, Zaamo; single hart)
+ F
+ D (FLEN 64, single-precision values NaN-boxed)
+ C
+ V
+ Zicsr
+ Zifencei (currently as NOP)

## AI Usage Disclosure

The base version of this project was built without AI usage, excluding a few commits whose code was almost fully rewritten later by hand, up until and excluding commit [928074d](https://github.com/danielschloms/mach-v/commit/928074d389bed0910ce4cc8ce42b9a26e88392b2).
Claude Opus 5.5 was subsequently used for further review, refactoring, performance improvements, the implementation of the performance estimation backend, integration of the already implemented F and V extensions, and implementation of the A and D extensions.



