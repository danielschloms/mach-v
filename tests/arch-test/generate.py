#!/usr/bin/env python3
"""Builds the RISC-V architecture tests (riscv-arch-test, ACT4) for Mach-V.

Writes the configuration of one XLEN (config/ plus what depends on XLEN) and
runs the framework of riscv-arch-test, which computes the expected results with
Sail and puts them into self-checking ELFs: <output>/mach-v/elfs/. Only what
changed is built again.

The sources of the vector tests are not part of riscv-arch-test. With --vector,
they are generated into <output>/tests first, once per version of
riscv-arch-test. --sources-only stops after that (for CMake, which needs the
names of the tests).

Needs uv, sail_riscv_sim (get-sail.sh) and a RISC-V GCC.
"""

import argparse
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONFIG = HERE / "config"
ARCH_TEST = HERE / "riscv-arch-test"

# As in mach-v/include/machine/config.hpp and config/link.ld
MEMORY_SIZE = 0x200000
VLEN = 128

# Vector tests that do not work on Mach-V: (XLEN or None, file name, reason)
VECTOR_EXCLUDED = (
    (None, "Zve*-vfmv.f.s-*.S", "turns off the FP unit with an ecall, needs traps (TASKS T5.1)"),
    (32, "Zve32x-vred*.vs-01.S", "more data than the 1 MiB RAM (fits on RV64)"),
)


def sail_config(sail: str, xlen: int) -> str:
    """Sail's default configuration with the memory and VLEN of Mach-V."""
    command = [sail, "--print-default-config", *(["--rv32"] if xlen == 32 else [])]
    text = subprocess.run(command, check=True, capture_output=True, text=True).stdout
    config = json.loads(re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE))

    # Sail's own devices stay where they are, outside of the memory
    boot_rom, devices, memory = config["memory"]["regions"]

    def place(region: dict, base: int, size: int) -> None:
        region["base"]["value"] = hex(base)
        region["size"]["value"] = hex(size)

    place(memory, 0, MEMORY_SIZE)
    # Sail writes its boot ROM and device tree here: not into the test
    place(boot_rom, MEMORY_SIZE, 0x1000)
    config["memory"]["dtb_address"]["value"] = hex(MEMORY_SIZE)
    config["memory"]["regions"] = [memory, boot_rom, devices]

    config["extensions"]["V"]["vlen_exp"] = VLEN.bit_length() - 1
    return json.dumps(config, indent=2)


def udb_config(xlen: int) -> str:
    text = (CONFIG / "udb.yaml").read_text()
    if xlen == 32:
        text = text.replace("params:\n", '  - { name: Zcf, version: "= 1.0.0" }\nparams:\n')
    return text + (
        f"  MXLEN: {xlen}\n"
        f"  VLEN: {VLEN}\n"
        f"  MTVAL_WIDTH: {xlen}\n"
        f"  PHYS_ADDR_WIDTH: {32 if xlen == 32 else 56}\n"
        f"  HPM_COUNTER_EN: [{', '.join(['false'] * 32)}]\n"
        f"  MCOUNTENABLE_EN: [{', '.join(['false'] * 32)}]\n"
    )


def write(path: Path, text: str) -> None:
    """Leave an unchanged file alone, so that nothing is built again."""
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def framework(venv: Path, *args: str) -> list[str]:
    """Command that runs a tool of riscv-arch-test, with its own packages."""
    # The Python environment goes to the output directory, not into the submodule
    uv = ("uv", "run", "--quiet", "--frozen", "--no-dev", "--project", str(ARCH_TEST))
    return ["env", f"UV_PROJECT_ENVIRONMENT={venv}", *uv, *args]


def generate_vector_sources(tests: Path, xlen: int, suites: str, venv: Path) -> None:
    """Generate the sources of the vector tests, unless they are up to date."""
    revision = ["git", "-C", str(ARCH_TEST), "rev-parse", "HEAD"]
    commit = subprocess.run(revision, check=True, capture_output=True, text=True).stdout.strip()
    version = f"{commit} rv{xlen} {suites} {VECTOR_EXCLUDED}"
    stamp = tests / "version"
    if stamp.exists() and stamp.read_text() == version:
        return

    if tests.exists():
        shutil.rmtree(tests)
    tests.mkdir(parents=True)
    command = framework(venv, "testgen", str(ARCH_TEST / "testplans"), "-o", str(tests), "--extensions", suites)
    subprocess.run(command, check=True)

    # It always generates both XLENs
    shutil.rmtree(tests / f"rv{96 - xlen}i")
    for only_xlen, pattern, _ in VECTOR_EXCLUDED:
        if only_xlen in (None, xlen):
            for source in tests.glob(f"rv{xlen}i/*/{pattern}"):
                source.unlink()
    (tests / "env").symlink_to(ARCH_TEST / "tests" / "env")
    stamp.write_text(version)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--xlen", type=int, choices=(32, 64), required=True)
    parser.add_argument("--output", type=Path, required=True, help="output directory")
    parser.add_argument("--suites", required=True, help="comma-separated, e.g. I,M,Zaamo")
    parser.add_argument("--gcc", default="riscv64-unknown-elf-gcc")
    parser.add_argument("--sail", default="sail_riscv_sim")
    parser.add_argument("--vector", action="store_true", help="the suites are vector tests: generate their sources")
    parser.add_argument("--sources-only", action="store_true", help="with --vector: do not build anything")
    parser.add_argument("--venv", type=Path, help="Python environment (default: <output>/venv)")
    parser.add_argument("--jobs", type=int, default=0, help="default: all CPUs")
    args = parser.parse_args()

    output = args.output.resolve()
    venv = args.venv.resolve() if args.venv else output / "venv"
    required = {"uv": "https://docs.astral.sh/uv"}
    if not args.sources_only:
        required |= {args.gcc: "--gcc", args.sail: "tests/arch-test/get-sail.sh"}
    for tool, hint in required.items():
        if shutil.which(tool) is None:
            print(f"Error: {tool} not found ({hint})", file=sys.stderr)
            return 1

    tests = ARCH_TEST / "tests"
    if args.vector:
        tests = output / "tests"
        generate_vector_sources(tests, args.xlen, args.suites, venv)
    if args.sources_only:
        return 0

    config = output / "config"
    config.mkdir(parents=True, exist_ok=True)
    for name in ("link.ld", "rvmodel_macros.h"):
        write(config / name, (CONFIG / name).read_text())
    write(config / "udb.yaml", udb_config(args.xlen))
    write(config / "sail.json", sail_config(args.sail, args.xlen))
    write(
        config / "test_config.yaml",
        "name: mach-v\n"
        f"compiler_exe: {shutil.which(args.gcc)}\n"
        f"ref_model_exe: {shutil.which(args.sail)}\n"
        "udb_config: udb.yaml\n"
        "linker_script: link.ld\n"
        "dut_include_dir: .\n"
        "include_priv_tests: False\n",
    )

    command = framework(
        venv,
        *("act", str(config / "test_config.yaml")),
        *("--workdir", str(output), "--test-dir", str(tests)),
        *("--coverpoint-dir", str(ARCH_TEST / "coverpoints")),
        *("--extensions", args.suites, "--jobs", str(args.jobs), "--keep-going"),
        # About 1 GB of files that are only needed once
        *(["--clean-intermediates"] if args.vector else []),
    )
    return subprocess.run(command, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
