#!/usr/bin/env python3
"""Compares the register and memory trace (-pp) of mach-v and mach-v-interpreted.

Runs guest programs on both binaries of a build with PRINT_ASM and PRINT_RW.
For every instruction, both have to print the same registers and memory accesses
with the same values. mach-v runs with -s -t 1, so every re-entered block is compiled, and the
trace comes from compiled code. In addition, a register or byte in memory has to be
read with the value that the trace wrote last: this also finds a write that both
leave out. The encoding of an instruction has to have 4 digits if it is compressed,
else 8.

Usage:
  scripts/build/tvbuild.sh -pp -B build-trace  # RV64: --xlen 64
  tests/trace/tracetest.py                     # build-trace, programs/build
  tests/trace/tracetest.py -B build-trace64 -P programs/build-rv64
  tests/trace/tracetest.py --filter 'csr|amo'  # only some programs

Exit status: 0 if all traces agree, 1 if any differs, 2 on errors of the setup.
"""

import argparse
import concurrent.futures
import dataclasses
import os
import pathlib
import re
import subprocess
import sys
import threading

ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent.parent
# Those that exist are compared
PROGRAMS = ("tests/regression/*_regression", "tests/riscv-tests/*_rv*", "src/embench-iot/*", "src/fp-loop/fp_*",
            "src/vector-loop/vec_*")
# Traces that differ for a good reason
EXCLUDED = {
    "csr_time_regression": "reads the time",
    "c_hints_regression": "hints with rd = x0 are translated as nop, without their reads",
    "elf_entry_regression": "the ELF loader rejects it",
    "semihosting_read_regression": "the host writes to the memory, which is not traced",
    "vector_access_fault_regression": "after a fault in compiled code, the first fields of a segment are read again",
}
SEPARATOR = "=========="  # After each instruction
STATISTICS = ("[Main]", "-----")
REGISTER = re.compile(r"(Read|Write) ([\w/]+) (?:->|<-) \[ (0x[0-9a-f]+) ")
# Up to 8 bytes as a number with all its digits, more as single bytes
MEMORY = re.compile(r"(Read|Write) M\[(0x[0-9a-f]+)\] (?:->|<-) \[ (?:0x([0-9a-f]+) \||((?:[0-9a-f]{2} )+)\])")
# PC, encoding, disassembly. Output of the program may be before it in the line.
INSTRUCTION = re.compile(r"[0-9a-f]{8,16}    ([0-9a-f]+)(?:    |$)")
COMPILED = re.compile(r"Total compiled blocks executed: (\d+)")


@dataclasses.dataclass
class Trace:
    instructions: list[list[str]]  # The lines of each
    compiled: bool  # Compiled blocks ran (only known if the program ended)


@dataclasses.dataclass
class Result:
    program: pathlib.Path
    failure: str | None
    compiled: bool = False


def fail(message: str) -> None:
    print(f"tracetest.py: {message}", file=sys.stderr)
    sys.exit(2)


def run(command: list[str], limit: int, timeout: float) -> Trace:
    """The trace of the first limit instructions"""
    trace = Trace([], False)
    lines: list[str] = []
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                          text=True, errors="replace") as process:
        timer = threading.Timer(timeout, process.kill)
        timer.start()
        for line in process.stdout:
            line = line.rstrip("\n")
            if line == SEPARATOR:
                trace.instructions.append(lines)
                lines = []
                if len(trace.instructions) == limit:
                    process.kill()
                    break
            elif line.startswith(STATISTICS):
                if (match := COMPILED.search(line)) is not None:
                    trace.compiled = int(match.group(1)) > 0
            else:
                lines.append(line)
        timer.cancel()
    return trace


def values(line: str) -> tuple[str, dict[str, str]] | None:
    """Read or Write, and the value of the register or of each byte in memory"""
    if (match := REGISTER.match(line)) is not None:
        access, register, value = match.groups()
        return access, {register: value}
    if (match := MEMORY.match(line)) is not None:
        access, address, number, single_bytes = match.groups()
        data = bytes.fromhex(number)[::-1] if number is not None else bytes.fromhex(single_bytes)
        return access, {f"M[{int(address, 16) + i:#x}]": f"{byte:#04x}" for i, byte in enumerate(data)}
    return None


def wrong_read(instructions: list[list[str]]) -> str | None:
    """The first read of another value than the last one written"""
    state: dict[str, str] = {}
    for index, lines in enumerate(instructions):
        for line in lines:
            if (traced := values(line)) is None:
                if line.startswith(("Read ", "Write ")):
                    return f"instruction {index}: unknown format of the trace\n  {line}"
                continue
            access, accessed = traced
            for name, value in accessed.items():
                if access == "Read" and state.get(name, value) != value:
                    return (f"instruction {index}: {name} was {state[name]} before, "
                            "so a write is missing\n  " + "\n  ".join(lines))
            state.update(accessed)
    return None


def wrong_encoding(instructions: list[list[str]]) -> str | None:
    """The first instruction without an encoding, or with one that does not have its length"""
    for index, lines in enumerate(instructions):
        encodings = [match.group(1) for line in lines if (match := INSTRUCTION.search(line)) is not None]
        if len(encodings) != 1 or len(encodings[0]) != (8 if int(encodings[0], 16) & 3 == 3 else 4):
            return f"instruction {index}: wrong encoding\n  " + "\n  ".join(lines)
    return None


def check(program: pathlib.Path, args: argparse.Namespace) -> Result:
    binaries = args.build / "src"
    jit = run([str(binaries / "mach-v"), "-s", "-t", "1", str(program)], args.limit, args.timeout)
    interpreted = run([str(binaries / "mach-v-interpreted"), str(program)], args.limit, args.timeout)
    failure = None
    if not interpreted.instructions:
        failure = "no trace"
    for index, (a, b) in enumerate(zip(interpreted.instructions, jit.instructions)):
        if a != b:
            failure = "\n  ".join([f"instruction {index} differs", "mach-v-interpreted:", *a, "mach-v:", *b])
            break
    else:
        if len(interpreted.instructions) != len(jit.instructions):
            failure = (f"mach-v-interpreted executed {len(interpreted.instructions)} instructions, "
                       f"mach-v {len(jit.instructions)}")
    failure = failure or wrong_read(interpreted.instructions) or wrong_encoding(interpreted.instructions)
    return Result(program, failure, jit.compiled)


def find_programs(directory: pathlib.Path, name_filter: str) -> list[pathlib.Path]:
    programs = []
    for pattern in PROGRAMS:
        for path in sorted(directory.glob(pattern)):
            # Long embench programs start like the others
            if path.name in EXCLUDED or path.name.endswith("_long") or not re.search(name_filter, path.name):
                continue
            if path.is_file():
                with path.open("rb") as file:
                    if file.read(4) == b"\x7fELF":
                        programs.append(path)
    return programs


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-B", "--build", type=pathlib.Path, default=ROOT_DIR / "build-trace", metavar="DIR",
                        help="build of the simulators with -pp (default: build-trace)")
    parser.add_argument("-P", "--programs", type=pathlib.Path, default=ROOT_DIR / "programs" / "build", metavar="DIR",
                        help="build of the guest programs, for the same XLEN (default: programs/build)")
    parser.add_argument("--filter", default="", metavar="REGEX", help="only programs with a matching name")
    parser.add_argument("--limit", type=int, default=40000, metavar="N",
                        help="instructions per program (default: %(default)s)")
    parser.add_argument("--timeout", type=float, default=60, metavar="S", help="per run (default: %(default)s s)")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count(), help="programs at the same time")
    args = parser.parse_args()

    cache = args.build / "CMakeCache.txt"
    if not cache.is_file() or "PRINT_RW:BOOL=ON" not in cache.read_text():
        fail(f"{args.build} is no build with -pp (scripts/build/tvbuild.sh -pp)")
    programs = find_programs(args.programs, args.filter)
    if not programs:
        fail(f"no programs in {args.programs} (scripts/build/pbuild.sh)")

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
        results = list(executor.map(lambda program: check(program, args), programs))
    failures = [result for result in results if result.failure]
    for result in failures:
        print(f"\nFAILED: {result.program}\n{result.failure}")
    n_compiled = sum(result.compiled for result in results)
    print(f"\n{len(results) - len(failures)} of {len(results)} traces agree "
          f"(at least {n_compiled} programs executed compiled code)")
    if n_compiled == 0 and not failures:
        fail("no program executed compiled code, so the JIT was not tested")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
