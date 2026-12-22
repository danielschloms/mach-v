# Results

All measurements below were taken on an AMD Ryzen 5 5600X (6 cores, Linux 7.3) with Mach-V at commit `c2d089e`, built for RV32 in the Release configuration with Clang 23, and `libgccjit` 16.2.
The programs are the embench-iot benchmarks, compiled for `rv32gc`, and the JIT runs at its default settings (`-O2`, threshold 300 000) unless noted otherwise.
MIPS are the executed guest instructions divided by the wall time of the execution, i.e. without loading the ELF file.

## Short Programs

At their default size, the benchmarks execute between 2 and 41 million instructions.
The following table shows the geometric mean over 19 benchmarks, with the median of 3 runs each (`scripts/bench/bench.sh`).

| Simulator | MIPS (geometric mean) | Range |
|---|--:|--:|
| `mach-v-interpreted` | 353 | 268 to 469 |
| `mach-v`, default settings | 207 | 153 to 316 |
| `mach-v -s -t 1`, without compilation time (SIM MIPS) | 969 | 291 to 4067 |
| [QEMU](https://www.qemu.org/) 11.1 (`qemu-system-riscv32`, TCG) | 238 | 78 to 752 |

These programs are too short for the JIT.
With the default threshold, almost no block becomes hot before the program ends, so `mach-v` only interprets, and is 41 % slower than `mach-v-interpreted`, as it additionally records every new block and returns to the run loop at every block boundary.
The SIM MIPS of `-s -t 1`, where every block is compiled the first time it is entered again, show how fast the compiled code itself is, but the compilation takes about 60 to 370 times as long as the execution.
QEMU's numbers include its start-up time, which dominates for the shortest benchmarks.

## Long Programs

To see the behavior on long programs, the same benchmarks were scaled to run 20 and 1000 times as long (CMake option `EMBENCH_SCALE`), with one run each.
At 1000×, a benchmark executes 2 to 41 billion instructions.

| Scale | `mach-v-interpreted` | `mach-v` | Speedup (total) | Speedup (geometric mean) |
|---|--:|--:|--:|--:|
| 20× | 9.8 s | 6.8 s | 1.45 | 1.31 |
| 1000× | 481 s | 50 s | 9.6 | 9.1 |

At 20×, the result depends on the program.
Programs whose time is spent in a few small loops, e.g. matmult-int (5.7 times faster) or depthconv (4.6), already profit, while programs with more code, e.g. nettle-sha256, sglib-combined, or nsichneu, are still up to a third slower, as few or none of their blocks are compiled before the end, and interpreting is slower in `mach-v` than in `mach-v-interpreted`.
At 1000×, every benchmark is faster with the JIT, from 3.7 times (nsichneu) up to 28 times (matmult-int, which reaches 14 400 MIPS), and the other programs run at 1300 to 5900 MIPS.
The interpreter stays at 300 to 500 MIPS, independent of the program length.
In all runs, both binaries executed exactly the same number of instructions.

## Optimization Level and Threshold

During development, the code of `-O1` was 15 % slower than that of `-O2`, but as it compiles much faster, `-O1` was 20 to 23 % faster in total on 20× scaled embench-iot.
Still, `-O2` remains the default, as long programs, where the code quality matters more than the compilation time, are the main use of the JIT.
`-O3` produced code as fast as `-O2`, but compiled about 25 % slower.
Lowering the default threshold from 1 million to 300 000 instructions, together with disabling a few GCC passes that cost compile time without speeding up the code (`-fno-gcse`, `-fno-tree-vrp`, `-fno-schedule-insns2`), made 1000× scaled embench-iot 7.6 % faster.
