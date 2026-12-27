# Mach-V

Mach-V is a fast instruction set simulator (ISS) for RISC-V.
In contrast to other ISSs such as [Spike](https://github.com/riscv-software-src/riscv-isa-sim), [ETISS](https://github.com/tum-ei-eda/etiss), [VP++](https://github.com/ics-jku/riscv-vp-plusplus), or [QEMU](https://www.qemu.org/), this simulator can run both in an interpreted mode, i.e. a fetch, decode, dispatch loop, as well as with dynamic binary translation using `libgccjit` as the JIT-backend, with both versions currently being built separately.

## Requirements

+ A C++23 compiler, either Clang with `lld` (tested with versions 21 and 22) or GCC (tested with version 15). `scripts/build/tvbuild.sh` uses Clang, for GCC call CMake directly (see below)
+ `libgccjit` (tested with versions 15 and 16), also when building with Clang, as `mach-v` compiles the guest code with it
+ CMake 3.20 or newer, and Ninja
+ The [RISC-V GNU Compiler Toolchain](https://github.com/riscv-collab/riscv-gnu-toolchain) (`riscv64-unknown-elf`, with newlib), to build the guest programs. For RV32 programs it needs multilib support with `rv32gc`/`ilp32d` libraries, which are not in the standard set of `--enable-multilib` (see below), or a separate `riscv32-unknown-elf` toolchain. The CI uses the prebuilt releases
+ `qemu-system-riscv32` (only for the `scripts/bench/bench.sh` QEMU comparison)

```sh
# Build with GCC instead of Clang.
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build
```

```sh
# Configure the RISC-V toolchain for RV32 and RV64 programs, with and without V.
./configure --prefix=<path> --with-arch=rv64gcv --with-abi=lp64d --with-cmodel=medany \
  --with-multilib-generator="rv64gcv-lp64d--;rv64gc-lp64d--;rv32gcv-ilp32d--;rv32gc-ilp32d--;rv32imac-ilp32--"
```

## Features

+ Interpreted execution of RISC-V programs
+ DBT execution of RISC-V programs
+ RV32 and RV64, chosen at build time
+ Optional cycle estimation with a performance model of a processor
+ Arbitrary memory mapped devices through `MemoryMappedDevice` (a CLINT exists, but is disabled, as interrupts are not implemented yet)
+ [Semihosting](https://github.com/ARM-software/abi-aa/blob/main/semihosting/semihosting.rst) (RISC-V re-uses ARM specification) - Partial

## Setup & Running Programs

```sh
# Clone the repository with its submodules. Their URLs are SSH URLs, the option
# fetches them over HTTPS, so no GitHub key is needed.
git -c url."https://github.com/".insteadOf="git@github.com:" \
  clone --recurse-submodules https://github.com/danielschloms/mach-v.git
cd mach-v

# Build the simulators (scripts/build/tvbuild.sh -h lists the options).
scripts/build/tvbuild.sh

# Build the example programs with riscv64-unknown-elf-gcc for rv32gc/ilp32d
# (--xlen 64: rv64gc/lp64d). For a toolchain with other libraries, set
# --arch <arch> and --abi <abi>, and --gccw 32 to use riscv32-unknown-elf-gcc.
scripts/build/pbuild.sh

# Run.
build/src/mach-v <path-to-risc-v-elf>
build/src/mach-v-interpreted <path-to-risc-v-elf>

# Alternatively, run example programs with ctest (known_bug: tests of open bugs,
# which fail).
ctest --test-dir programs/build -LE known_bug -j$(nproc)

# RV64: simulators in build-rv64/, programs in programs/build-rv64/.
scripts/build/tvbuild.sh --xlen 64
scripts/build/pbuild.sh --xlen 64
ctest --test-dir programs/build-rv64 -LE known_bug -j$(nproc)
```

The official [architecture tests](https://github.com/riscv/riscv-arch-test) are built on request.
They need [uv](https://docs.astral.sh/uv/) and [Sail](https://github.com/riscv/sail-riscv), which
computes the expected results:

```sh
tests/arch-test/get-sail.sh  # once
scripts/build/pbuild.sh --arch-tests
ctest --test-dir programs/build -R _act_ -LE known_bug -j$(nproc)
```

`--arch-vector-tests` also builds those of the V extension (about 1.5 GB).

Random programs ([llvm-snippy](https://github.com/syntacore/snippy)) can be compared between
`mach-v`, `mach-v-interpreted` and [Spike](https://github.com/riscv-software-src/riscv-isa-sim),
with `spike` and the RISC-V toolchain in the `PATH`:

```sh
tests/random/get-snippy.sh  # once
tests/random/difftest.py
```

XLEN is fixed at build time, and a simulator only runs programs of its XLEN.
On RV64, the memory mapped devices are at their 32 bit addresses sign extended
(e.g. `tohost` at 0xffffffff80000000), which code in the lowest 2 GiB reaches
with `lui` or `auipc`.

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
[design document](https://github.com/danielschloms/mach-v/blob/main/docs/design/results.md)
for the measurements.
The behaviour can be tuned with command line options (`mach-v [-O<n>] [-t <n>] [-s] [--stop-on-trap] <elf>`).
`mach-v-interpreted` accepts all of them, but ignores those for the JIT (`-O`, `-t` and `-s`).

| Setting              | Default | Description |
|----------------------|---------|-------------|
| `-t <n>`             | `300000` | Compile threshold: number of instructions interpreted inside a block before it is compiled. `1` compiles every block the first time it is re-entered (used by the `_jit` tests, with `-s`). |
| `-O0` ... `-O3`      | `-O2`   | Optimization level of libgccjit. `-O2` generates code as fast as `-O3` and compiles about 25% faster; `-O1` compiles about twice as fast as `-O3`, but its code is about 15% slower than that of `-O2`. |
| `-s`                 | off     | Compile on the execution thread instead of the background thread. Compilation time is then excluded from SIM MIPS. |
| `--stop-on-trap`     | off     | End the simulation at the first trap (e.g. `ecall` or a breakpoint) with a message and exit code 5, instead of jumping to the trap handler. |

## Performance Estimation

Mach-V can estimate the cycle count of a program for a processor described in
CorePerfDSL. The model is generated at build time by `tools/M2-ISA-R-Perf` (Python
requirements in its `requirements.txt`; a `venv` in that directory is used if present)
and compiled into the simulator.

The processor models are not part of this repository. `--perf` takes the path of a
`.corePerfDsl` file, or the name of a model in the directory `processor-models/` (which can
be a symbolic link), e.g. `cv32e40p` for `processor-models/cv32e40p/CV32E40P.corePerfDsl`.
Each model has its own directory (descriptions, C++ models in `external_models/`), shared
C++ models are in `processor-models/common/`.

```sh
# Once: generate the instruction dictionaries that the generator reads.
scripts/codegen/gen-encoding.sh

# Build both simulators with the model, into build-perf/.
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
  `scripts/perf-model/compare-traces.py <machv.csv> <reference.csv>` compares two traces and reports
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
`scripts/bench/compare-commit.sh [commit]`. It builds the commit in `build-baseline/` with the same
options as `build/` and runs the code diffs and A/B benchmarks below in a row, ending with a
summary. The scripts also compare any two binaries:

```sh
scripts/bench/diff-handlers.py /tmp/old/mach-v-interpreted build/src/mach-v-interpreted  # machine code, per function
scripts/bench/diff-jit.py /tmp/old/mach-v build/src/mach-v                               # code generated by the JIT
scripts/bench/ab-bench.py /tmp/old/mach-v-interpreted build/src/mach-v-interpreted       # interleaved perf stat runs
```

Code placement alone moves benchmark results by several percent, so for changes that should not
affect hot code, identical machine code (and identical generated code) is the stronger check.
`MACHV_JIT_DUMP=<dir>` makes `mach-v` write every compiled batch (libgccjit's C-like dump and the
assembly) into `<dir>`.

## Goals

+ Full semihosting implementation
+ Alternative JIT backends
+ Virtual addressing
+ Run RTOS (e.g. Zephyr)
+ Run Linux
+ Multi-core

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
+ V (VLEN 128 by default, `scripts/build/tvbuild.sh --vlen <bits>`)
+ Zicsr
+ Zifencei (`fence.i` is a NOP, as code in RAM can not be executed)

## Contributing

The rules for commits and the checks they have to pass are described in [CONTRIBUTING.md](https://github.com/danielschloms/mach-v/blob/main/CONTRIBUTING.md).

## AI Usage Disclosure

The base version, i.e. everything before commit [928074d](https://github.com/danielschloms/mach-v/commit/928074d389bed0910ce4cc8ce42b9a26e88392b2), was written by hand, except for a few commits that were later almost fully rewritten by hand.
Since then, Claude has been used for reviews, refactoring, performance improvements, and new features, e.g. the A and D extensions and the performance estimation.
