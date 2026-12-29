# Testing and Verification

A bug in a simulator is hard to notice from the outside.
If an instruction computes a wrong result, the guest program does not necessarily crash, but may simply print a wrong number, and the mistake is easily attributed to the program instead of the simulator.
In Mach-V, every instruction additionally exists twice, as interpreted code and as a translation for the JIT, and both have to behave the same.

No single kind of test covers all of this, so Mach-V is checked in several layers.
This chapter explains what each layer can and cannot find, how the tests decide between pass and fail, and how to run and extend them.

## The Layers

Each layer answers a different question, and compares the simulator with a different *reference*, i.e. the source of the expected result.

| Layer | Question | Reference | In CI |
|---|---|---|---|
| [Static analysis](#static-analysis) | Does the C++ code contain suspicious constructs? | Rules of clang-tidy and cppcheck | Yes |
| [Regression tests](#regression-tests) | Do bugs that were fixed stay fixed? | Written by hand | Yes |
| [riscv-tests](#riscv-tests) | Does every instruction work in the basic cases? | Part of the tests | Yes |
| [Architecture tests](#architecture-tests) | Does every instruction follow the specification, with all registers and edge cases? | Computed by Sail | Yes, without V |
| [embench-iot](#embench-iot) | Do real, compiled programs work? | Part of the programs | Yes |
| [riscv-vector-tests](#riscv-vector-tests) | Do the vector instructions work? | Recorded on Spike | No |
| [Random programs](#random-programs) | Do the JIT, the interpreter, and Spike agree on programs nobody thought of? | Each other | Fixed seeds |
| [Register trace](#register-trace) | Do the JIT and the interpreter print the same trace? | Each other | Yes |
| [Performance checks](#performance-checks) | Did a change make the simulator slower? | An earlier commit | No |

The reference decides which bugs a layer can find at all.
Comparing the JIT with the interpreter only shows bugs in one of them.
A mistake in code that both share, e.g. a floating-point function that compiled code calls as well, gives the same wrong result twice, and only an independent reference such as [Spike](https://github.com/riscv-software-src/riscv-isa-sim) or [Sail](https://github.com/riscv/sail-riscv) reveals it.

```{graphviz}
:caption: The simulators, and how the tests judge their results. Blue: random programs.

digraph testing {
  rankdir=LR;
  graph [fontname="sans-serif", fontsize=11, nodesep=0.3, ranksep=0.8, bgcolor="#ffffff", pad=0.2];
  node [shape=box, style="rounded,filled", fillcolor="#f4f4f4", color="#888888", fontname="sans-serif", fontsize=11];
  edge [color="#666666", fontname="sans-serif", fontsize=9, fontcolor="#444444"];

  checking [label="Self-checking programs\nregression, riscv-tests,\nembench-iot"];
  arch [label="Architecture tests"];
  vector [label="riscv-vector-tests"];
  random [label="Random programs\n(llvm-snippy)"];

  jit [label="mach-v -s -t 1"];
  int [label="mach-v-interpreted"];
  sail [label="Sail", fillcolor="#ffffff"];
  spike [label="Spike", fillcolor="#ffffff"];

  code [label="Exit code", shape=note, fillcolor="#ffffff"];
  state [label="Final state and\ninstruction count", shape=note, fillcolor="#ffffff"];

  checking -> jit;
  checking -> int;
  sail -> arch [label=" expected results", style=dashed];
  arch -> jit;
  arch -> int;
  spike -> vector [label=" expected results", style=dashed];
  vector -> jit;
  vector -> int;
  random -> jit [color="#3366aa"];
  random -> int [color="#3366aa"];
  random -> spike [color="#3366aa"];
  jit -> code;
  int -> code;
  jit -> state [color="#3366aa"];
  int -> state [color="#3366aa"];
  spike -> state [color="#3366aa", label=" state only"];
}
```

With one exception, there are no unit tests in C++.
Guest programs reach nearly all parts of the simulator through its actual interface, the instruction set, so they keep working when the C++ code behind it is restructured, which unit tests would not.

The exception is `tests/host-float/`, a small program that runs on the host.
Mach-V computes some floating-point operations on the FPU of the host (see [Instruction Semantics](instruction-semantics.md)), and has to recognize the rare cases in which this would give another result or other exception flags than SoftFloat.
These cases are more likely to be found by comparing millions of operations directly than by guest programs.
The program therefore calls both implementations with special values in all combinations, and with random operands whose results are close to the smallest and the largest number.
It is built together with the simulators, and takes about 2 seconds as the test `host_float`.

## Common Principles

### Both Binaries, Both XLENs

Every guest test is registered twice, with the suffix `_jit` for `mach-v` and `_int` for `mach-v-interpreted`.
As XLEN is fixed when the simulator is built, RV32 and RV64 have separate simulators and separate test programs (`build/` and `programs/build/`, `build-rv64/` and `programs/build-rv64/`).
A change to the semantics of an instruction therefore has 4 results.
Some embench-iot programs have further variants for other settings of the JIT (see [Background Compilation and Optimization Levels](#background-compilation-and-optimization-levels)).

### Making Sure the JIT Is Tested

A JIT that never compiles anything passes every test.
By default, Mach-V only compiles a block after it executed 300 000 instructions (see [Tiered Execution](dbt.md#tiered-execution)), which most tests never reach, so they would only test the interpreter part of `mach-v`.

The `_jit` tests therefore run with `-s -t 1`.
With the threshold 1, a block is compiled the first time it is entered again, and with `-s`, this happens on the execution thread, so the compiled code is used right away and every run behaves the same.

One restriction remains: code that is executed only once is still only interpreted.
A test for compiled code has to run it repeatedly, which is why the regression tests, the architecture tests, and the random programs execute their code 3 times.
riscv-tests are mostly straight-line code, and their `_jit` variants say little about the translations.

### Pass and Fail

A program reports its result by writing its exit code to `tohost`, or with a semihosting call (see [Ending the Simulation](semihosting.md#ending-the-simulation)), and `ctest` checks the exit code of the simulator.

The most dangerous kind of bug here is a *false pass*, i.e. a test that fails but is counted as passed.
Several details of the simulator exist to prevent it.

+ Embench-iot, the floating-point and vector loops, and the architecture tests run with `--stop-on-trap`, as they are not supposed to trap. The runtime of the first 2 groups has a trap handler that skips the instruction and continues, so a program that executes an illegal instruction could still pass, and the architecture tests have no handler and would start again.
+ An exit code whose lowest 8 bits are 0 would look like a success to the host, and becomes 1.
+ A semihosting exit with an error as its reason is a failure, whatever the subcode is.
+ The regression tests do not rely on the exit code alone. They have to print the message of a `tohost` exit with code 0, so a program that stops for another reason fails.

### Known Bugs

A test for a bug that is known but not fixed yet stays in the suite with the label `known_bug`.
It documents the bug, and shows when it is fixed.
`ctest -LE known_bug` leaves these tests out, and has to pass completely.

## Static Analysis

[clang-tidy](https://clang.llvm.org/extra/clang-tidy/) and [cppcheck](https://cppcheck.sourceforge.io/) check every source file of the simulator, and any finding fails the build.
The compiler itself runs with `-Wall -Wextra -Wpedantic -Werror`.
Both tools are used, as they find different things.

They run as part of a build with the CMake options `ENABLE_CLANG_TIDY` and `ENABLE_CPPCHECK`, which should have a directory of its own.

```sh
CC=clang CXX=clang++ cmake -S . -B build-analysis -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DXLEN=32 -DENABLE_CLANG_TIDY=ON -DENABLE_CPPCHECK=ON
cmake --build build-analysis -- -k 0
```

The tools only see code that is compiled, so each configuration has to be analyzed on its own.
CI checks 4 of them, both XLENs with the default options, and both with `PRINT_ASM` and `PRINT_RW`.

Since every file is compiled once for each binary, a finding can be right for one and wrong for the other, e.g. that a parameter could be `const`, while it is changed in the other binary.
Such a finding is suppressed in the code, with a comment that gives the reason.

## Regression Tests

The regression tests (`tests/regression/`) are small assembly programs, each written for one bug that no other suite had found.
Every bug that is found gets such a test, whose header comment describes the bug, not only the test.

They use no runtime library, only the macros of `test.h`:

| Macro | Purpose |
|---|---|
| `START` | Entry point. Turns on the floating-point and vector units, and makes any trap fail the test |
| `CASE_BEGIN(n)`, `CASE_END(n)` | Run the code between them 3 times: interpreted at first, compiled afterwards |
| `CHECK(reg, value, n)` | End with exit code `n` unless the register has the value |
| `CHECK_REG(reg, expected, n)` | The same, compared with another register |
| `PASS`, `FAIL(n)` | End the test |

The exit code of a failing test is thus the number of the check that failed.
As an example, the following case tests `csrrs` with the same source and destination register, where compiled code overwrote the source before it was used.

```c
  // csrrs: mscratch 2 | 5 = 7, t0 = old mscratch
  CASE_BEGIN(1)
  li t1, 2
  csrw mscratch, t1
  li t0, 5
  csrrs t0, mscratch, t0
  CHECK(t0, 2, 1)
  csrr a0, mscratch
  CHECK(a0, 7, 2)
  CASE_END(1)
```

### Adding a Regression Test

A new test is a file `tests/regression/<name>.S` and a line `add_regression_test(<name>)` in the `CMakeLists.txt` next to it.
The options cover tests that do not end with a normal `tohost` exit, or that check more than that.

| Option | Meaning |
|---|---|
| `RV64` | Only built for RV64 |
| `WILL_FAIL` | The simulator has to report an error, e.g. for a semihosting exit with an error |
| `EXIT_STATUS` | Check the exit code of the simulator instead of the `tohost` message, for semihosting exits |
| `OUTPUT <regex>` | The program has to print this first |
| `INSTRUCTIONS <n>` | The simulator has to report this instruction count |
| `KNOWN_BUG <task>` | The bug is still open. Removed together with the bug |
| `LINK_OPTIONS <option>...` | Additional linker options, e.g. to place a section at the end of the ROM |

A new test should be run once on a simulator that still has the bug, to see that it fails there.
Otherwise, it is not known whether it tests anything.

## riscv-tests

[riscv-tests](https://github.com/riscv-software-src/riscv-tests) are the common basic tests for RISC-V implementations, with one program per instruction.
Mach-V uses the user-level suites of I, M, A, F, D, and C for both XLENs (`rv32ui`, `rv64um`, and so on), and builds those whose extension is part of the architecture the programs are compiled for.

They show quickly that an instruction is not fundamentally broken, but contain only a small number of operand values.

Some assumptions of the original tests do not hold for Mach-V.
The tests for compressed instructions store to the code section, which is read-only here, so a patched copy in `tests/riscv-tests/patches/` keeps this data in the RAM.
`fence_i` executes code in the RAM, which is not possible yet, and is labeled as a known bug.

The suites `rv32mi` and `rv64mi` test machine mode, i.e. traps and CSRs.
`breakpoint` and `pmpaddr` are excluded, as they need debug triggers and physical memory protection, which are optional and not implemented, so accesses to their CSRs trap.

## Architecture Tests

The [architecture tests](https://github.com/riscv/riscv-arch-test) are the official tests of RISC-V International.
They are generated from a plan that lists, for every instruction, which registers, register combinations, and operand values have to occur, e.g. each of the 32 registers as the destination, or the largest and smallest integer as an operand.
Compared to riscv-tests, they thus contain far more cases, and compared to random programs, these cases are chosen on purpose.

The expected results come from *Sail*, a formal model of the specification that can be executed.
This is a further independent reference, which matters especially for floating-point instructions: Mach-V and Spike both compute most of them with [Berkeley SoftFloat](https://github.com/ucb-bar/berkeley-softfloat-3), so comparing the two can not reveal an error in this library.

### How They Are Built

The framework of the tests, ACT4, builds every program twice.
The first version stores its results to the memory and runs on Sail.
The second version contains these results, and compares its own ones with them while it runs on Mach-V.
If they differ, it prints the instruction, the register, and both values.

```text
RVCP: Test Info: "test: 1; cg: Zifencei_fence.i_cg; cp: cp_custom_fencei; bin: fencei"
RVCP: Instruction: 0x0000100f
RVCP: Approximate address (failure may be slightly after this): 0x00001040
RVCP: Register: x17
RVCP: Bad Value:      0x00000004
RVCP: Expected Value: 0x00000008
```

The framework needs a description of the machine, which is in `tests/arch-test/config/`:

| File | Contents |
|---|---|
| `udb.yaml` | The supported extensions and the behavior where the specification leaves a choice |
| `rvmodel_macros.h` | How a program ends, and how it prints a string |
| `link.ld` | The memory layout |

`generate.py` adds what depends on XLEN and the configuration of Sail, and starts the framework.
The programs are straight-line code, so `rvmodel_macros.h` lets each of them start again until it was executed 3 times, and the JIT compiles it.

### Running Them

The tests are only built with `--arch-tests`, as they need [uv](https://docs.astral.sh/uv/) for the Python packages of the framework, and Sail, which `get-sail.sh` downloads into `tools/sail/`.

```sh
git submodule update --init --depth 1 tests/arch-test/riscv-arch-test  # once
tests/arch-test/get-sail.sh                                            # once
scripts/build/pbuild.sh --arch-tests
ctest --test-dir programs/build -R _act_ -LE known_bug -j$(nproc)
```

The suites I, M, Zaamo, Zalrsc, Zca, Zcf, Zcd, F, D, Zicsr, Zifencei, and Zicclsm (misaligned loads and stores) are used, about 300 programs for RV32 and 350 for RV64.

The F and D programs are large, and GCC needs 10 seconds and more to compile one of them, while the interpreter executes it in milliseconds.
An instruction such as `fmadd.s` has up to 10 programs.
The first one (`-00`) contains all registers, rounding modes, and edge cases, and the others only further combinations of operand values, which do not test the translation any further, as both binaries compute the result with the same function.
By default, only the first program therefore runs on the JIT, at the optimization level `-O0` (`_jitO0`), while the interpreter runs all of them.
After changes to the floating-point translations, `ctest -C full` adds all F and D programs at the default level.
This takes several minutes, and each of these runs needs up to 1.6 GB of memory.

### Vector Instructions

The vector tests are not part of the repository of the architecture tests, only the generator that creates them.
They are therefore a separate option, which includes the other architecture tests.

```sh
scripts/build/pbuild.sh --arch-vector-tests
ctest --test-dir programs/build -R '^(V|Zve).*_act_' -j$(nproc)
```

`generate.py` generates the sources when CMake configures the build, as the names of the tests are not known before, and only again for another version of the tests.
Together with the build, this takes about 2 minutes and 1.5 GB of disk space for each XLEN.
The result is a set of about 1200 programs for RV32 and 1300 for RV64, which cover the complete V extension with a VLEN of 128, which is the default of the simulator.
They do not work with any other VLEN.

These programs are even larger than those for F and D, and the JIT needs minutes and up to 5 GB of memory to compile one of them.
However, it translates all vector instructions in the same way, i.e. to a call of the function that the interpreter uses as well.
What can go wrong in the translation are thus the operands, not the calculation.
The interpreter runs all programs, and the JIT 12 small ones, which cover the kinds of operands (vector, integer, and floating-point registers, immediates, and memory).

The tests overlap with [riscv-vector-tests](#riscv-vector-tests), but have been written independently of them, and their expected results come from Sail instead of Spike.

### Excluded Tests

Some tests are left out for now, because Mach-V does not support what they need.
They are neither built nor listed by `ctest`, not even as skipped, so a successful run says nothing about them.

| Tests | XLEN | Reason |
|---|---|---|
| Traps, interrupts, and privilege levels | Both | Mach-V has to support these first |
| `Zicntr` | Both | Mach-V does not have the counters yet |
| `Zmmul` | Both | The same tests are part of M |
| `ZicclsmZilx-*` | Both | Misaligned loads of `Zilx`, an extension that Mach-V does not have |
| `Zve32f-vfmv.f.s-00`, `Zve64d-vfmv.f.s-00` | Both | Need a trap handler |
| `Zve32x-vred*.vs-01` (`and`, `max`, `maxu`, `min`, `minu`, `or`, `sum`, `xor`) | RV32 | The data does not fit into the RAM |

The suites of other extensions that Mach-V does not implement, e.g. `Zba`, are not used either.

`vfmv.f.s` copies the first element of a vector register to a floating-point register.
One of the checks in its 2 programs turns the floating-point unit off and on again, for which it changes `mstatus` with an `ecall`.
Without a trap handler, this `ecall` jumps to address 0, where the program starts again, so it never ends, not even on Sail.
The other checks, about 170 in each program, do not need a trap handler, but they are left out as well, since `generate.py` only excludes whole programs.
The related instructions `vfmv.s.f` and `vfmv.v.f` are tested, and `vfmv.f.s` itself is covered by [riscv-vector-tests](#riscv-vector-tests).

The 8 programs of the integer reductions need up to 65 KiB more than the 1 MiB of RAM.
They run on RV64, where the calculation is the same, and the first program of each reduction (`-00`) runs on both.

The vector programs are listed with their reasons in `VECTOR_EXCLUDED` in `generate.py`, which deletes their sources after generating them.
The other suites are selected in `tests/arch-test/CMakeLists.txt`.

### Limits

+ `Zifencei-fence.i-00` is built and runs, but fails and is labeled as a known bug, as it changes its own code, which is in the read-only ROM.
+ The CSR tests only use `fflags`, for which the JIT has a separate path. An error in the translation for ordinary CSRs is not found by them, but by the regression test `csr_rd_rs1` and the random programs.

## embench-iot

[embench-iot](https://github.com/embench/embench-iot) is a set of small, but real C programs, such as AES, CRC32, or a matrix multiplication, which are also used as the benchmarks in [Results](results.md).
Each program verifies its own result, and returns it from `main()`.

In contrast to the other suites, these programs come from a compiler, use the C library, and consist of nested loops and calls.
They exercise what a test for a single instruction does not: large graph-based blocks, chaining, and the caching of guest registers in compiled code.
When one of them fails, however, the result says little about where the bug is.

### Background Compilation and Optimization Levels

With `-s -t 1`, the `_jit` tests leave out what `mach-v` does by default: it interprets while another thread compiles, and switches to the compiled code while the program is running.
The variants `_jitbg` run the programs in this way, with a threshold of 1000 instructions.

This requires longer programs.
At their original size, all of them end after about 20 ms, before the first compilation has finished, so they would pass without executing any compiled code.
The `_jitbg` tests therefore use separate builds of the programs (`<name>_long`), which repeat their work 200 times, and additionally fail if the simulator reports that no compiled block was executed.
`nsichneu` has no such variant, as its main loop is one huge block that takes longer to compile than the program runs.
The regression tests have none either, since they only execute a few hundred instructions.

`crc32`, `wikisort`, and `xgboost` also run at the optimization levels `-O0` and `-O3` (`_jitO0`, `_jitO3`), as a translation that contains undefined behavior may only fail at some levels.

## riscv-vector-tests

The V extension has several hundred instructions, each of which behaves differently depending on the element width, the register grouping, the mask, and the tail policy.
Tests for it can not be written by hand, so [riscv-vector-tests](https://github.com/chipsalliance/riscv-vector-tests) generates them, about 3900 programs for the complete extension.

They are built in 2 stages.
The first stage only executes the instructions and runs on Spike, which records the results.
The second stage is the same program with these results as the expected values, and runs on Mach-V.
The VLEN that the programs are generated for has to match the one of the simulator, as the results depend on it.

Generating and building the tests takes long, and needs Go and an installation of Spike, so they are only built with `--vector-tests`.
The CMake variable `RVVT_PATTERN` restricts them to some instructions.

The vector instructions are implemented in [softvector](https://github.com/danielschloms/softvector), which both binaries call, so these tests check softvector more than the 2 execution modes.

## Random Programs

All of the suites above consist of cases that somebody thought of.
Several bugs of Mach-V were not among them, e.g. CSR instructions whose source and destination are the same register, which are perfectly legal, but do not occur in any of the suites.
Random programs find such cases without anyone having to think of them first.

This technique is called *differential testing*.
A program is generated at random, runs on several simulators, and all of them have to end in the same state.
Nobody has to know what the correct state is, it is sufficient that they disagree.

The programs are generated by [llvm-snippy](https://github.com/syntacore/snippy).
It creates valid programs that always terminate, from a configuration with the relative frequency of the instructions, the accessed memory, and the shape of loops and calls.
The same configuration and *seed* result in the same program, so a failure can be repeated.

### Running Them

`tests/random/get-snippy.sh` downloads a fixed version of llvm-snippy into `tools/snippy/` once.
In addition, `spike` and the RISC-V GCC have to be in the `PATH`.

```sh
tests/random/get-snippy.sh                                # once
tests/random/difftest.py                                  # seeds 1 to 50, all configurations
tests/random/difftest.py --seeds 1000-1999 -B build-rv64  # other programs, only RV64
tests/random/difftest.py --configs mixed --seeds 42       # a single program again
tests/random/difftest.py --background --seeds 1-20        # with background compilation
tests/random/difftest.py --jit-args "-s -t 1 -O0"         # another optimization level
```

By default, the script uses `build/` and `build-rv64/`, as far as they exist.
`--no-spike` only compares the 2 binaries of Mach-V.
A missing Spike without this option is an error, as the run would otherwise silently check less than expected.

Each configuration in `tests/random/configs/` concentrates on one part of the ISA:

| Configuration | Contents |
|---|---|
| `integer` | I, M, and C, with special operand values such as the smallest and largest integers |
| `memory` | Loads, stores, and atomic operations on a small memory region, so that they often access the same addresses |
| `single` | F, with all rounding modes and changes of `fcsr` |
| `double` | D, in the same way |
| `mixed` | Some of everything, together with CSR instructions and function calls |

### What Is Compared

A small startup program (`tests/random/start.S`) fills the data memory with a pattern that depends on the seed, and runs the generated code 3 times, so that code outside of loops is also compiled.
After each of the 3 passes, it stores the integer and floating-point registers, `fcsr`, and `mscratch` to the memory.
In the end, it computes a checksum over the data memory and all of these registers, and passes it as the exit code to `tohost`, which works in the same way on all 3 simulators.
`ra` is left out, as the startup program needs a register for itself.

Additionally, `mach-v` and `mach-v-interpreted` have to report the same number of executed instructions.
A program that does not end, or that ends in any other way than through `tohost`, is a failure as well, even if all simulators agree.

### Background Compilation

With `--background`, `mach-v` compiles on its background thread.
For the same reason as above, the programs have to run longer.
The startup program repeats the generated code before the 3 passes that are compared, often enough to execute about 300 million instructions, and `-O1` shortens the compilation.
In the end, the script reports how many programs executed compiled code, which are nearly all of them, but not every single one.

The moment of the switch depends on the timing of both threads, and is different in every run.
A failure may thus need several attempts to appear again, but on the other hand, repeated runs of the same programs also test different moments.

### Reading a Failure

If the checksums differ, the script runs the program again and lets it print its complete state, to name the registers and addresses that differ.
The following output comes from a version of Mach-V in which the bug in `csrrs` was put back in on purpose:

```text
FAILED: RV32 mixed, seed 5 (build/random/mixed-5)
the final state differs (jit | int = spike)
  x6 after pass 2: jit 8f93386801700000, int 8f93386837700000, spike 8f93386837700000
  x7 after pass 2: jit 36f5bc8401700000, int 36f5bc8437700000, spike 36f5bc8437700000
```

The second line already tells where to look:

| Result | Likely cause |
|---|---|
| `jit \| int = spike` | A bug in the translation or in the JIT |
| `jit = int \| spike` | A bug in code that both binaries share, or a behavior the specification leaves open |
| `jit = spike \| int` | A bug in the interpreter |

In the example, the first difference is after pass 2.
In pass 1, most of the code is still interpreted, so this also points to compiled code.
On RV32, the upper 8 digits of an integer register belong to the pattern in the memory, not to the register.

All files are kept in `<build>/random/<configuration>-<seed>/`, namely the programs, the disassembly (`machv_dump.txt`), the output of each simulator, and the complete list of differences (`summary.txt`).
Once the cause is known, the bug gets a small regression test, as a random program with thousands of instructions is not suited as a permanent one.

### Limits

Some behavior is left out of the random programs, as the simulators may differ in it without any of them being wrong, or because Mach-V does not support it yet.

+ `lr` and `sc`: an implementation may lose a reservation at any time, and Spike does.
+ Misaligned accesses, on which Spike traps, while Mach-V performs them.
+ Illegal instructions, including those with a reserved rounding mode, which require a trap handler.
+ Vector instructions, which are covered by riscv-vector-tests and the architecture tests.

### Testing the Tester

If all programs agree, the simulator may be correct, or the comparison may be blind.
The first versions of the configurations were in fact blind in several ways: they agreed on everything, as the results were overwritten before they were stored, or as nearly all floating-point values had become NaN, which hides any wrong result.

Therefore, a new or changed configuration is tested with a *mutation*, i.e. a bug that is put into the simulator on purpose.
Making `fmin.s` return the larger value, for example, was found by 1 of 80 programs at first, and by 37 of 40 after `single` and `double` were separated.
Separating them helps, as an F instruction reads a register that holds a double as NaN.
In a configuration that rarely finds a mutation, the results probably do not reach the final state.

## Register Trace

A simulator built with `tvbuild.sh -pp` prints every executed instruction together with the integer registers and the memory it reads and writes.
This trace is the main tool to investigate a failing test, so it has to be reliable itself.
However, the interpreter and the JIT produce it in different ways, as the former records the accesses while it executes an instruction, and the latter has to generate code that does so.
Compiled code still accesses the memory directly, as without the trace, and only records the access in addition.
If one of them omits an access, a comparison of the traces points to an instruction that works correctly.

`tests/trace/tracetest.py` therefore runs the regression tests, riscv-tests, embench-iot, and the floating-point and vector loops on both binaries, and compares the traces instruction by instruction.
As for the other tests, `mach-v` runs with `-s -t 1`, and only the first 40000 instructions of a program are compared.

```sh
scripts/build/tvbuild.sh -pp -B build-trace
tests/trace/tracetest.py

# RV64
scripts/build/tvbuild.sh -pp --xlen 64 -B build-trace-rv64
tests/trace/tracetest.py -B build-trace-rv64 -P programs/build-rv64
```

The comparison alone would not notice an access that is missing in both traces.
The script therefore also checks that every value read from a register or a byte in memory is the last one that was read or written there, which fails if a write in between was not printed.
A read that is missing in both traces is not found in this way.
It also checks that the printed encoding of an instruction is as long as the instruction, i.e. 4 digits for a compressed one and 8 for the others.

5 regression tests are left out.
`csr_time` reads the real time, which is different in every run, and `c_hints` contains instructions that write to `x0`, whose translation does nothing and therefore does not print the registers they read.
In `semihosting_read`, the host writes to the memory, which the trace does not show.
`elf_entry` is rejected by the ELF loader, so it has no trace.
In `vector_access_fault`, compiled code repeats a vector load after an access fault, and reads the first fields of the segment that failed again.
The floating-point and vector registers are not part of the trace.

## Performance Checks

The purpose of Mach-V is to be fast, so a change that makes it slower is also considered a regression.
`scripts/bench/compare-commit.sh` builds an earlier commit (by default the last one) and compares the working tree with it.

Measuring the time alone is not enough.
A change in one function moves all code behind it, which can make unrelated benchmarks several percent faster or slower.
The script therefore compares the generated machine code first, and measures afterwards.

+ `diff-handlers.py` compares the machine code of the simulator function by function, without the addresses. If the hot functions are identical, the change did not affect them, whatever a benchmark says.
+ `diff-jit.py` compares the code that the JIT generates for a fixed set of programs.
+ `ab-bench.py` runs both versions alternately on embench-iot, and compares the cycles counted by `perf`. Alternating the runs means that other load on the host affects both.

embench-iot contains hardly any floating-point operations, so changes to them are measured with the programs in `programs/src/fp-loop/`.
Each of them repeats one loop, which either adds, subtracts, and multiplies, or divides and takes square roots, or uses the fused multiply-add, with `float` or `double`.
They also run as tests (`ctest -R '^fp_'`), as each program compares its result with the one that a host computed with its own floating-point unit.

The same goes for vector instructions, which are measured with the programs in `programs/src/vector-loop/`: a memory copy, a saxpy, a dot product, a matrix multiplication, and a loop that mixes integer vector instructions with scalar ones.
As tests (`ctest -R '^vec_'`), they compare the result of the vector instructions with that of the same calculation with scalar instructions, so they work with any VLEN.
They are the only programs in `programs/` that are compiled for V, and are therefore also built if the architecture given to `pbuild.sh` does not contain it.

```sh
scripts/bench/compare-commit.sh --no-bench          # only the machine code, about a minute
scripts/bench/compare-commit.sh                     # with the benchmarks
scripts/bench/compare-commit.sh --jit-scale 1000    # longer programs, for changes in the JIT
scripts/bench/ab-bench.py --scale 1 --programs $PWD/programs/build/src/fp-loop/fp_arith_double <old> <new>
scripts/bench/ab-bench.py --scale 1 --programs $PWD/programs/build/src/vector-loop/vec_saxpy <old> <new>
```

The estimated cycles of a modelled processor are a different matter, and are checked by comparing traces with a reference (see [Performance Estimation](performance-estimation.md)).

## Running the Tests

The guest programs are built once, and only again after they or the tests change.
The simulator is not part of that build, so after a change to it, rebuilding the simulator is sufficient.

```sh
# RV32
scripts/build/tvbuild.sh
scripts/build/pbuild.sh
ctest --test-dir programs/build -LE known_bug -j$(nproc) --output-on-failure

# RV64
scripts/build/tvbuild.sh --xlen 64
scripts/build/pbuild.sh --xlen 64
ctest --test-dir programs/build-rv64 -LE known_bug -j$(nproc) --output-on-failure
```

The name of a test consists of the program, the suite, and the mode, so `-R` with a regular expression selects any part of them.

| Command | Selected tests |
|---|---|
| `ctest -R '^add_rv32ui_jit$'` | A single test |
| `ctest -R rv32um` | A suite, both modes |
| `ctest -R 'embench_int$'` | A suite, only the interpreter |
| `ctest -R _act_` | The architecture tests (only built with `--arch-tests`) |
| `ctest -R '^(V\|Zve).*_act_'` | The vector architecture tests (only built with `--arch-vector-tests`) |
| `ctest -C full -R '^[FD]-.*_act_'` | The architecture tests of F and D, all of them also on the JIT |
| `ctest -R host_float` | The comparison of the host's FPU with SoftFloat |
| `ctest -R jitbg` | The tests with background compilation |
| `ctest -R _regression_` | All regression tests |
| `ctest -L known_bug` | The tests of open bugs |

To investigate a failing test, its disassembly is next to the program (`<name>_dump.txt`), and a simulator built with `tvbuild.sh -p` prints every instruction it executes (`-pp` also the registers).
Comparing the output of `_jit` and `_int` then shows where they start to differ, which `tests/trace/tracetest.py --filter <name>` does automatically (see [Register Trace](#register-trace)).

### Which Checks for Which Change

| Change | Checks |
|---|---|
| Any change to the simulator | Static analysis, the regression tests and the affected suites on both XLENs, `compare-commit.sh --no-bench` |
| Semantics of an instruction | Also the architecture tests and the random programs |
| Floating-point translations | Also the architecture tests with `-C full` |
| The JIT, or hot parts of the interpreter | Also a few hundred new seeds of the random programs, some of them with `--background`, and the benchmarks |
| Register accesses of an instruction or its translation | Also the comparison of the register traces |
| Vector instructions | Also riscv-vector-tests and the vector architecture tests |
| Only guest programs or tests | The affected tests |

### Continuous Integration

On every push to `main` and every pull request, GitHub Actions (`.github/workflows/ci.yml`) runs the following jobs:

+ *Formatting*, with a fixed version of clang-format, as the output differs between versions.
+ *Generated sources*: `scripts/codegen/gen-all.sh` runs again, and the job fails if the result differs from the files in the repository, i.e. if one was edited by hand or not regenerated.
+ *Builds* with GCC and Clang, for both XLENs.
+ *Static analysis* in the 4 configurations mentioned above.
+ *Guest tests*, i.e. the comparison of the host's FPU with SoftFloat, the regression tests, riscv-tests, the architecture tests without V, and embench-iot on both binaries, for both XLENs.
+ *Register traces*, in the same job, with an additional build of the simulator.
+ *Random programs*, also in the same job: 20 seeds of each configuration, and 4 with background compilation. Spike is built from a fixed commit, and the result is cached.

A last job, *All CI jobs passed*, only succeeds if all others did.
It is the one that a pull request requires, together with the build of the documentation.

The seeds in CI are always the same.
With new ones, a push could fail at random, for a bug that it did not cause.
New seeds are therefore left to local runs, which use other seeds by default.

If a test fails, the job uploads the log and the directories of the failed random programs, which contain everything described in [Reading a Failure](#reading-a-failure).

The documentation is built by a separate workflow (`.github/workflows/docs.yml`), in which warnings are errors, so a broken link is noticed as well.
Pull requests only build it, and a push to `main` also publishes it.

## What Is Not Covered

Passing all of these checks does not mean that the simulator is free of bugs.
The following parts are currently tested little or not at all.

+ *Traps, interrupts, and privilege levels*, which are not implemented yet.
+ *Memory errors and data races in the simulator itself.* No regular run uses the sanitizers of the compiler.
+ *The devices* other than `tohost`.

riscv-vector-tests, the vector architecture tests, and new seeds of the random programs do not run in CI, so they depend on someone starting them.
