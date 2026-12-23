#!/usr/bin/env python3
"""Differential testing with random programs.

llvm-snippy generates a random, terminating program from a configuration
(configs/<name>.yaml and <name>.rv<xlen>.yaml, if there is one) and a seed.
start.S runs it 3 times. It runs on mach-v (-s -t 1, so every re-entered block
is compiled), on mach-v-interpreted and on Spike, and has to end with the same
data memory, and the same registers, fcsr and mscratch after each of the 3
passes. start.S reduces them to a checksum, the exit code. mach-v and
mach-v-interpreted also have to execute the same number of instructions.

Usage:
  tests/random/get-snippy.sh                           # once
  tests/random/difftest.py                             # seeds 1-50, build and build-rv64
  tests/random/difftest.py --seeds 1000-1999 -B build-rv64
  tests/random/difftest.py --configs mixed --seeds 42  # one program again

For a program that differs, the script reports the registers and memory that
differ, and keeps the program, its disassembly and all outputs in
<build>/random/<config>-<seed>/. Exit status: 0 if all programs agree, 1 if
any fails, 2 on errors of the setup.
"""

import argparse
import concurrent.futures
import dataclasses
import os
import pathlib
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
ROOT_DIR = SCRIPT_DIR.parent.parent
SNIPPY = ROOT_DIR / "tools" / "snippy" / "bin" / "llvm-snippy"
CONFIG_DIR = SCRIPT_DIR / "configs"

SNIPPY_OPTIONS = [
    # Misaligned accesses trap or not, depending on the implementation
    "--riscv-disable-misaligned-access",
    # Return to start.S. Every register gets a random value at the start, so
    # snippy has to save the return address
    "--last-instr=RET",
    "--preserve-ra",
    "--redefine-ra=RA",
    "--init-regs-in-elf",
    "--riscv-init-fregs-from-memory",
]

# Extensions a configuration is generated for, if not GC. With D, snippy
# overwrites NaNs in F registers with fld on RV64: not NaN-boxed, so F
# instructions read NaN again. The float ABI is part of the object file, and
# has to match when linking
SNIPPY_EXTENSIONS = {"single": "imafc_zicsr_zifencei"}

# Layout of the memory start.S reduces to the checksum (link.ld): the data
# memory of the generated code, then 8 bytes per register after every pass
DATA_BASE = 0x110000
DATA_SIZE = 0x1000
PASSES = 3
REGISTERS = [f"x{n}" for n in range(32)] + [f"f{n}" for n in range(32)] + ["fcsr", "mscratch"]
STATE = [f"{name} after pass {n}" for n in range(1, PASSES + 1) for name in REGISTERS]
STATE_SIZE = DATA_SIZE + 8 * len(STATE)

# Printing the state takes longer, above all on Spike
DUMP_TIMEOUT = 60
DUMP_WORD = re.compile(r"[0-9a-f]{8}")
# Differences shown on the terminal (all are in summary.txt)
MAX_DIFFERENCES = 12

MACHV_CODE = re.compile(r"Writing to host, code (-?\d+)")
MACHV_COUNT = re.compile(r"Executed (\d+) instructions")
SPIKE_CODE = re.compile(r"tohost = (-?\d+)")


@dataclasses.dataclass(frozen=True)
class Target:
    """The simulators of one XLEN."""

    xlen: int
    build: pathlib.Path
    jit: list[str]
    interpreter: list[str]
    spike: list[str] | None
    gcc: str

    @property
    def march(self) -> str:
        return f"rv{self.xlen}gc_zicsr_zifencei"

    @property
    def simulators(self) -> dict[str, list[str]]:
        simulators = {"jit": self.jit, "int": self.interpreter}
        if self.spike:
            simulators["spike"] = self.spike
        return simulators


@dataclasses.dataclass(frozen=True)
class Run:
    """How a program ended on a simulator."""

    code: int | None  # the checksum; None: no regular exit
    count: int | None  # executed instructions (Mach-V only)
    output: str
    problem: str = ""


@dataclasses.dataclass(frozen=True)
class Failure:
    target: Target
    config: str
    seed: int
    summary: str
    directory: pathlib.Path


class ToolError(Exception):
    """snippy or the compiler failed."""


def fail(message: str) -> None:
    print(f"Error: {message}", file=sys.stderr)
    sys.exit(2)


def run_tool(command: list[str]) -> None:
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    if result.returncode != 0:
        # snippy has a remark for every opcode an option does not apply to
        output = "\n".join(line for line in result.stdout.splitlines() if not line.startswith("remark:"))
        raise ToolError(f"{shlex.join(command)}\n{output}")


def generate(target: Target, config: str, seed: int, num_instrs: int, work: pathlib.Path) -> None:
    march = f"rv{target.xlen}{SNIPPY_EXTENSIONS[config]}" if config in SNIPPY_EXTENSIONS else target.march
    files = [CONFIG_DIR / f"{config}.yaml", CONFIG_DIR / f"{config}.rv{target.xlen}.yaml"]
    run_tool([
        str(SNIPPY), *(str(file) for file in files if file.is_file()),
        f"-mtriple=riscv{target.xlen}", f"-march={march}",
        *SNIPPY_OPTIONS, f"-seed={seed}", f"-num-instrs={num_instrs}", "-o", str(work / "snippet.elf")
    ])


def link(target: Target, config: str, seed: int, work: pathlib.Path, spike: bool, dump: bool = False) -> pathlib.Path:
    """Links the generated code with start.S, for Mach-V or for Spike."""
    simulator = "spike" if spike else "machv"
    # The devices of Mach-V are at sign extended 32 bit addresses
    tohost = "0xffffffff80000000" if target.xlen == 64 and not spike else "0x80000000"
    defines = [f"-DSEED={seed & 0x7fffffff}", f"-DFRM={seed % 5}", f"-DTOHOST={tohost}"]
    if dump:
        defines.append(f"-DDUMP={simulator.upper()}")
    abi = ("ilp32" if target.xlen == 32 else "lp64") + ("f" if config in SNIPPY_EXTENSIONS else "d")
    elf = work / f"{simulator}{'-dump' if dump else ''}.elf"
    run_tool([
        target.gcc, f"-march={target.march}", f"-mabi={abi}", "-nostdlib", "-nostartfiles", *defines,
        str(SCRIPT_DIR / "start.S"), str(work / "snippet.elf"),
        f"-T{SCRIPT_DIR / 'link.ld'}", "-Wl,--no-relax", "-o", str(elf)
    ])
    return elf


def execute(name: str, command: list[str], elf: pathlib.Path, timeout: float) -> Run:
    try:
        result = subprocess.run([*command, str(elf)], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired as error:
        output = (error.stdout or b"").decode(errors="replace")
        return Run(None, None, output, f"no exit after {timeout:g} s")
    if name == "spike":
        code = SPIKE_CODE.search(result.stdout)
        # Spike prints nothing for exit code 0
        value = int(code.group(1)) if code else 0 if result.returncode == 0 else None
        count = None
    else:
        code = MACHV_CODE.search(result.stdout)
        value = int(code.group(1)) if code else None
        match = MACHV_COUNT.search(result.stdout)
        count = int(match.group(1)) if match else None
    if value is None:
        return Run(None, count, result.stdout, f"ended without tohost exit (status {result.returncode})")
    return Run(value & 0x7fffffff, count, result.stdout)


def run_all(target: Target, config: str, seed: int, work: pathlib.Path, timeout: float,
            dump: bool = False) -> dict[str, Run]:
    """Links the program and runs it on all simulators of the target."""
    program = link(target, config, seed, work, spike=False, dump=dump)
    runs = {}
    for name, command in target.simulators.items():
        elf = link(target, config, seed, work, spike=True, dump=dump) if name == "spike" else program
        runs[name] = execute(name, command, elf, timeout)
    return runs


def find_differences(target: Target, config: str, seed: int, work: pathlib.Path, timeout: float) -> list[str]:
    """Runs the program again, printing its final state, and lists what differs."""
    runs = run_all(target, config, seed, work, max(timeout, DUMP_TIMEOUT), dump=True)
    states = {}
    for name, run in runs.items():
        words = [line for line in run.output.splitlines() if DUMP_WORD.fullmatch(line)]
        if len(words) != STATE_SIZE // 4:
            return [f"no state from {name}: {run.problem or f'{len(words)} words'}"]
        # As values of 64 bits (little endian)
        states[name] = [high + low for low, high in zip(words[::2], words[1::2])]
    differences = []
    for index, values in enumerate(zip(*states.values())):
        if len(set(values)) == 1:
            continue
        if index < DATA_SIZE // 8:
            place = f"memory {DATA_BASE + 8 * index:#x}"
        else:
            place = STATE[index - DATA_SIZE // 8]
        differences.append(f"{place}: " + ", ".join(f"{name} {value}" for name, value in zip(states, values)))
    return differences or ["the printed states are equal: the difference depends on the code in start.S"]


def check(target: Target, config: str, seed: int, args: argparse.Namespace) -> Failure | None:
    with tempfile.TemporaryDirectory(prefix="difftest-") as directory:
        work = pathlib.Path(directory)
        runs: dict[str, Run] = {}
        try:
            generate(target, config, seed, args.num_instrs, work)
            runs = run_all(target, config, seed, work, args.timeout)
            summary = compare(target, config, seed, work, runs, args.timeout)
        except ToolError as error:
            summary = f"cannot build the program\n{error}"
        if not summary:
            return None

        # Keep everything
        for name, run in runs.items():
            (work / f"{name}.log").write_text(run.output)
        (work / "summary.txt").write_text(summary + "\n")
        if (work / "machv.elf").exists():
            with open(work / "machv_dump.txt", "w") as dump:
                subprocess.run([target.gcc.removesuffix("gcc") + "objdump", "-d", str(work / "machv.elf")],
                               stdout=dump, stderr=subprocess.DEVNULL)
        keep = target.build / "random" / f"{config}-{seed}"
        shutil.copytree(work, keep, dirs_exist_ok=True)
        return Failure(target, config, seed, summary, keep)


def which_differs(runs: dict[str, Run]) -> str:
    """The simulators by result: 'jit | int = spike'."""
    by_code: dict[int | None, list[str]] = {}
    for name, run in runs.items():
        by_code.setdefault(run.code, []).append(name)
    return " | ".join(" = ".join(names) for names in by_code.values())


def compare(target: Target, config: str, seed: int, work: pathlib.Path, runs: dict[str, Run], timeout: float) -> str:
    """What is wrong, or an empty string."""
    # Also if all simulators agree: every program has to end regularly
    problems = [f"{name}: {run.problem}" for name, run in runs.items() if run.problem]
    if problems:
        return "\n".join(problems)
    messages = []
    if len({run.code for run in runs.values()}) > 1:
        messages.append(f"the final state differs ({which_differs(runs)})")
        messages += [f"  {difference}" for difference in find_differences(target, config, seed, work, timeout)]
    if runs["jit"].count != runs["int"].count:
        messages.append(f"the instruction count differs: jit {runs['jit'].count}, int {runs['int'].count}")
    return "\n".join(messages)


def shorten(summary: str) -> str:
    lines = summary.splitlines()
    if len(lines) > MAX_DIFFERENCES + 1:
        lines[MAX_DIFFERENCES + 1:] = [f"  ... and {len(lines) - MAX_DIFFERENCES - 1} more lines in summary.txt"]
    return "\n".join(lines)


def parse_seeds(text: str) -> range:
    match = re.fullmatch(r"(\d+)(?:-(\d+))?", text)
    if not match:
        raise argparse.ArgumentTypeError("expected a seed or a range such as 1-50")
    first = int(match.group(1))
    last = int(match.group(2) or first)
    if last < first:
        raise argparse.ArgumentTypeError("empty range")
    return range(first, last + 1)


def make_target(build: pathlib.Path, spike: str | None, args: argparse.Namespace) -> Target:
    cache = build / "CMakeCache.txt"
    match = re.search(r"^XLEN:\w+=(\d+)$", cache.read_text(), re.MULTILINE) if cache.is_file() else None
    if not match:
        fail(f"{build} is not a build directory of Mach-V (scripts/build/tvbuild.sh first)")
    xlen = int(match.group(1))
    jit = build / "src" / "mach-v"
    interpreter = build / "src" / "mach-v-interpreted"
    for binary in (jit, interpreter):
        if not binary.is_file():
            fail(f"{binary} does not exist")
    spike_command = None
    if spike:
        spike_command = [spike, f"--isa=rv{xlen}gc_zicsr_zifencei", "-m0x8000:0x1f8000,0x80000000:0x1000"]
    return Target(xlen, build, [str(jit), *shlex.split(args.jit_args)], [str(interpreter)], spike_command, args.gcc)


def main() -> int:
    configs = sorted(path.stem for path in CONFIG_DIR.glob("*.yaml") if path.stem != "layout" and "." not in path.stem)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-B", "--build", action="append", type=pathlib.Path, metavar="DIR",
                        help="build directory of the simulators, can be repeated "
                        "(default: build and build-rv64, those that exist)")
    parser.add_argument("--seeds", type=parse_seeds, default=range(1, 51), metavar="A-B",
                        help="seeds, per configuration (default: 1-50)")
    parser.add_argument("--configs", default=",".join(configs), metavar="NAME,...",
                        help=f"configurations (default: {','.join(configs)})")
    parser.add_argument("--num-instrs", type=int, default=2000, metavar="N",
                        help="random instructions per program (default: 2000)")
    parser.add_argument("--jit-args", default="-s -t 1", help="options of mach-v (default: '-s -t 1')")
    parser.add_argument("--spike", help="Spike (default: the one in PATH)")
    parser.add_argument("--no-spike", action="store_true", help="only compare mach-v and mach-v-interpreted")
    parser.add_argument("--gcc", default="riscv64-unknown-elf-gcc", help="RISC-V GCC (default: %(default)s)")
    parser.add_argument("--timeout", type=float, default=20, metavar="S", help="per run (default: 20 s)")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count(), help="programs at the same time")
    args = parser.parse_args()

    if not SNIPPY.is_file():
        fail("llvm-snippy is not installed (tests/random/get-snippy.sh)")
    if not shutil.which(args.gcc):
        fail(f"{args.gcc} not found")
    selected = args.configs.split(",")
    for config in selected:
        if config not in configs:
            fail(f"unknown configuration '{config}' ({', '.join(configs)})")
    spike = None
    if not args.no_spike:
        spike = shutil.which(args.spike or "spike")
        if not spike:
            # Not a silent fallback: the run would check less than asked for
            fail(f"{args.spike or 'spike'} not found (--no-spike to only compare mach-v and mach-v-interpreted)")
    builds = args.build or [path for path in (ROOT_DIR / "build", ROOT_DIR / "build-rv64") if path.is_dir()]
    if not builds:
        fail("no build directory (scripts/build/tvbuild.sh first)")
    targets = [make_target(build.resolve(), spike, args) for build in builds]

    for target in targets:
        print(f"RV{target.xlen}: {', '.join(selected)}, seeds {args.seeds[0]}-{args.seeds[-1]}, "
              f"{' / '.join(target.simulators)}, {target.build}", flush=True)
    failures: list[Failure] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
        jobs = [executor.submit(check, target, config, seed, args)
                for target in targets for config in selected for seed in args.seeds]
        for job in concurrent.futures.as_completed(jobs):
            failure = job.result()
            if failure:
                failures.append(failure)
                print(f"\nFAILED: RV{failure.target.xlen} {failure.config}, seed {failure.seed} "
                      f"({failure.directory})\n{shorten(failure.summary)}", flush=True)

    print(f"\n{len(jobs) - len(failures)} of {len(jobs)} programs agree")
    if failures:
        print("Failed: " +
              ", ".join(f"RV{failure.target.xlen} {failure.config} {failure.seed}" for failure in failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
