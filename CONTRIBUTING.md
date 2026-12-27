# Contributing to Mach-V

This document describes what a commit has to look like, and which checks it has to pass before it is accepted.
The reasons behind the checks, and what each of them can and cannot find, are described in [Testing and Verification](docs/design/testing.md).

## Commits

A commit contains one idea.
Ideally, it is small enough to be understood at a glance and checked quickly, so a larger task is split into several commits, each of which builds and passes the tests on its own.
A commit may be larger if it only consists of many trivial replacements or of moved code, but then it does not change any behavior.

Formatting fixes do not need their own commit, and can go into any other one.

### Commit Messages

Messages follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/), with an optional scope:

```
<type>(<scope>): <what the commit does>
```

| Type | Used for |
|---|---|
| `feat` | A new feature |
| `fix` | A bug fix, which includes behavior that deviates from the RISC-V specification |
| `perf` | A change that makes the simulator faster |
| `refactor` | A change of the code that changes neither behavior nor speed |
| `test` | New or changed tests |
| `docs` | Documentation and comments |
| `build` | Build system, dependencies, and code generation |
| `ci` | GitHub Actions workflows |
| `chore` | Anything else, e.g. removing outdated files |

+ The scope is the part of the simulator that changes, usually the name of its directory, e.g. `decoder`, `gccjit`, `mmu`, `cpu`, or `semihosting`. It is left out if a commit affects several parts.
+ The description is in the imperative ("add", not "added" or "adds"), starts with a lowercase letter, and has no period at the end.
+ One line is usually enough. If the reason for a change is not obvious, it is explained in a body, separated by an empty line.

```
fix(decoder): trap on a reserved frm
perf(cpu): store the CSRs in the CPU object
refactor(mmu): use the shared region lookup in fetch
test: compare the register traces of both binaries
```

## Rules for Changes

+ **Correctness comes first.** The default behavior follows the RISC-V specification. Deviations are only possible as an option that is off by default.
+ **Performance does not regress if avoidable**, neither that of the interpreter nor that of the JIT.
+ **Every change works in both binaries and for both XLENs**, i.e. in `mach-v` and `mach-v-interpreted`, for RV32 and RV64.
+ **A fixed bug gets a test** in `tests/regression/`, which fails without the fix.
+ **Generated files are not edited by hand.** These are `decoder_rv32.cpp`, `decoder_rv64.cpp`, `instructions_v.cpp`, and `instructions.hpp`. The generators in `scripts/codegen/` are changed instead.
+ **No warnings.** The simulator is built with `-Werror`. A finding of clang-tidy or cppcheck is only suppressed inline, together with the reason.
+ **The documentation is updated in the same commit** if a change makes it outdated.

## Checklist

The commands are run from the root of the repository, with the change already committed locally, so that they check exactly what will be submitted.
If one of them fails, the commit is corrected with `git commit --amend`, and the affected steps are repeated.

Not every change needs every step, so each one states when it applies.
A pull request mentions the steps that were left out.

### 0. Setup (Once)

The requirements and how to clone the repository with its submodules are described in the [README](README.md#requirements).
The checks additionally need:

+ clang-format 21, clang-tidy, and cppcheck. The output of clang-format differs between versions, so another one may fail in CI
+ [uv](https://docs.astral.sh/uv/), for the architecture tests
+ [Spike](https://github.com/riscv-software-src/riscv-isa-sim), for the random programs. It has to be in the `PATH`, together with the RISC-V toolchain
+ Doxygen and Graphviz, for the documentation
+ `perf`, for the benchmarks

```sh
tests/arch-test/get-sail.sh    # Expected results of the architecture tests
tests/random/get-snippy.sh     # Generator of the random programs
python3 -m venv docs/_build/venv && docs/_build/venv/bin/pip install -r docs/requirements.txt
```

### 1. Formatting

*For every change to the simulator.*

```sh
find mach-v/src mach-v/include -name '*.[ch]pp' -print0 | xargs -0 clang-format-21 --dry-run --Werror
```

With `-i` instead of `--dry-run --Werror`, the files are formatted.

### 2. Generated Sources

*For changes to a generator, or a new version of `riscv-opcodes` or `softvector`.*

```sh
scripts/codegen/gen-all.sh
git diff --exit-code -- mach-v/src mach-v/include
```

The second command fails if the committed files are not the ones that the generators produce.

### 3. Build

*For every change to the simulator.*

```sh
# Clang
scripts/build/tvbuild.sh
scripts/build/tvbuild.sh --xlen 64

# GCC
for xlen in 32 64; do
  cmake -S . -B build-gcc-rv$xlen -G Ninja -DCMAKE_BUILD_TYPE=Release -DXLEN=$xlen \
    -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ &&
  cmake --build build-gcc-rv$xlen || break
done
```

### 4. Static Analysis

*For every change to the simulator, also if it only affects comments.*

clang-tidy and cppcheck run as part of the build, and any finding fails it.
Code is only analyzed if it is compiled, so there are 4 configurations: both XLENs, each with and without the instruction trace.

```sh
for xlen in 32 64; do
  for trace in OFF ON; do
    CC=clang CXX=clang++ cmake -S . -B build-analysis-rv$xlen-$trace -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DXLEN=$xlen -DPRINT_ASM=$trace -DPRINT_RW=$trace \
      -DENABLE_CLANG_TIDY=ON -DENABLE_CPPCHECK=ON &&
    cmake --build build-analysis-rv$xlen-$trace -- -k 0 || break 2
  done
done
```

### 5. Tests

*For every change to the simulator, the guest programs, or the tests.*

The guest programs only have to be built once, and again after a change in `programs/` or `tests/`.

```sh
scripts/build/pbuild.sh --arch-tests
scripts/build/pbuild.sh --arch-tests --xlen 64

ctest --test-dir programs/build -LE known_bug -j$(nproc) --output-on-failure
ctest --test-dir programs/build-rv64 -LE known_bug -j$(nproc) --output-on-failure
```

Tests with the label `known_bug` belong to open bugs and fail.
The label is removed together with the bug.

### 6. Register Traces and Random Programs

*For changes to the semantics of instructions, their translations, the run loops, or the MMU.*

The first check compares the registers and memory accesses of both binaries after every instruction, the second one compares both binaries with Spike.

```sh
scripts/build/tvbuild.sh -pp -B build-trace
scripts/build/tvbuild.sh -pp -B build-trace-rv64 --xlen 64
tests/trace/tracetest.py -B build-trace -P programs/build
tests/trace/tracetest.py -B build-trace-rv64 -P programs/build-rv64

tests/random/difftest.py -B build
tests/random/difftest.py -B build-rv64

# Also after changes to the run loops or the background compilation
tests/random/difftest.py -B build --background
tests/random/difftest.py -B build-rv64 --background
```

Changes to vector instructions or to the translation of floating-point instructions need [further tests](docs/design/testing.md#which-checks-for-which-change).

### 7. Performance

*For every change to the simulator.*

The machine code and the compiled guest code are compared with those of the previous commit.

```sh
scripts/bench/compare-commit.sh --no-bench HEAD~1
scripts/bench/compare-commit.sh --no-bench -B build-rv64 HEAD~1
```

These commands only fail if a comparison could not run, so the summary has to be read: no function may differ that the commit is not supposed to change.
If hot functions or the compiled guest code differ, the benchmarks are needed as well, and their total may not get worse by more than the noise of about 1 %.

```sh
scripts/bench/compare-commit.sh HEAD~1
```

### 8. Documentation

*For changes to `docs/`, or to the comments and declarations in the headers.*

```sh
docs/_build/venv/bin/sphinx-build -W --keep-going -b html docs docs/_build/html
```

### 9. Pull Request and CI

Changes only reach `main` through a pull request, nothing is pushed to it directly.
The branch is pushed, and a pull request is opened against `main`.
It can be merged once all jobs of the [CI](.github/workflows/ci.yml) and [documentation](.github/workflows/docs.yml) workflows are green, which repeat steps 1 to 5, parts of step 6, and step 8.
CI does not check performance, so step 7 depends on the local run.

Pull requests are merged by rebasing, so that the individual commits stay in the history.

## AI Usage

Usage of LLMs and other AI tools is allowed.
However, *all* changes must be checked by a human, as these tools are fallible.
Therefore, listing AI tools (e.g. Claude) as (co-)authors is disallowed.
