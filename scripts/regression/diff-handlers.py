#!/usr/bin/env python3
"""Compare the machine code of two simulator binaries function by function.

Code placement alone moves benchmark results by a few percent, so for changes
that should not touch the hot paths (refactorings, cold paths) an identical
disassembly is the proof, not a benchmark (ROADMAP section 0).

Usage:
  cp build/src/mach-v-interpreted /tmp/old     # before the change
  ... change, cmake --build build ...
  scripts/regression/diff-handlers.py /tmp/old build/src/mach-v-interpreted
  scripts/regression/diff-handlers.py --filter handler_ --show /tmp/old build/src/mach-v-interpreted

Addresses are normalized: instruction addresses, rip-relative displacements
and absolute branch targets are dropped, symbol names (with offsets) are kept,
and alignment padding at the end of a function is removed. Exit status: 0 if
all compared functions are identical, 1 if any differ, 2 on errors.
"""

import argparse
import bisect
import difflib
import hashlib
import re
import subprocess
import sys

HEADER = re.compile(r"^([0-9a-f]+) <(.+)>:$")
INSN = re.compile(r"^\s*[0-9a-f]+:\t(.*)$")
RIP = re.compile(r"-?0x[0-9a-f]+\(%rip\)")
TARGET = re.compile(r"\b[0-9a-f]+ <")
COMMENT_ADDR = re.compile(r"#\s*[0-9a-f]+$")
COMMENT_TARGET = re.compile(r"#\s*([0-9a-f]+)(?: <[^>]*>)?$")
SECTION = re.compile(r"^\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)")
# Numbered local symbols (__cxx_global_var_init.1911, foo.lto_priv.0): the
# numbers depend on what else is in the binary
SYMBOL_NUMBER = re.compile(r"(\.(?:lto_priv|constprop|isra|part|cold|llvm))?\.\d+(?=[>+ ]|$)")
PMOVX = re.compile(r"^v?pmov[sz]x(bw|bd|bq|wd|wq|dq)\b")
GPR = re.compile(r"%(?!rip\b)(r\d+[dwb]?|r[a-z]{2}|e[a-z]{2}|[a-d]x|[sd]il?|[bs]pl?|[a-d][lh])\b")
# movzbl, movswq, movslq: the first suffix letter is the size of the source
MOVX = re.compile(r"^mov[sz]([bwl])[wlq]$")
BROADCAST = re.compile(r"broadcast(b|w|d|q|ss|sd|i128|f128)$")
PADDING = re.compile(r"^(nop\b|int3\b|cs nopw\b|data16\b|xchg\s+%ax,%ax\b|ud2\b)")


def access_size(insn: str) -> int:
    """Bytes a memory operand of @a insn reads, as far as the mnemonic and the
    registers tell (16 if unknown): a constant from a constant pool is
    compared only over these bytes, not its neighbours."""
    mnemonic = insn.split(None, 1)[0]
    wide = "%ymm" in insn
    if match := PMOVX.match(mnemonic):
        ratio = {"bw": 2, "bd": 4, "bq": 8, "wd": 2, "wq": 4, "dq": 2}[match.group(1)]
        return (32 if wide else 16) // ratio
    if match := BROADCAST.search(mnemonic):
        return {"b": 1, "w": 2, "d": 4, "ss": 4, "q": 8, "sd": 8, "i128": 16, "f128": 16}[match.group(1)]
    if match := MOVX.match(mnemonic):
        return {"b": 1, "w": 2, "l": 4}[match.group(1)]
    if re.search(r"(ss|movd)$", mnemonic):
        return 4
    if re.search(r"(sd|movq|movddup)$", mnemonic) and not wide:
        return 8
    if wide:
        return 32
    if "%xmm" in insn:
        return 16
    if match := GPR.search(insn):
        return gpr_size(match.group(1))
    # No register operand (cmpl $0, mem): the AT&T size suffix
    return {"b": 1, "w": 2, "l": 4, "q": 8}.get(mnemonic[-1], 16)


def gpr_size(reg: str) -> int:
    if match := re.fullmatch(r"r\d+([dwb]?)", reg):
        return {"": 8, "d": 4, "w": 2, "b": 1}[match.group(1)]
    if reg.startswith("r"):
        return 8
    if reg.startswith("e"):
        return 4
    if reg in ("ax", "bx", "cx", "dx", "si", "di", "sp", "bp"):
        return 2
    return 1


def rodata_reader(binary: str):
    """Returns a function that describes an address in a read-only data
    section by its contents (None for other addresses). objdump names such
    addresses by the nearest symbol and an offset, which changes whenever data
    is added anywhere (string literals, constant pools, jump tables)."""
    try:
        sections = subprocess.run(
            ["readelf", "-SW", binary], check=True, capture_output=True, text=True
        ).stdout
        with open(binary, "rb") as file:
            data = file.read()
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(f"Error: readelf {binary}: {error}")
    ranges = []
    # Other sections with an address (.data.rel.ro, .data, .bss, ...)
    others = []
    text_end = 0
    for line in sections.splitlines():
        if match := SECTION.match(line):
            name = match.group(1)
            addr, offset, size = (int(match.group(i), 16) for i in (2, 3, 4))
            if name.startswith(".rodata"):
                ranges.append((addr, offset, size))
            elif name == ".text":
                text_end = addr + size
            elif addr != 0:
                others.append((addr, size, name))

    def other_section(address: int) -> str | None:
        for addr, size, name in others:
            if addr <= address < addr + size:
                return name
        return None

    def in_rodata(address: int) -> int | None:
        """File offset of a read-only data address"""
        for addr, offset, size in ranges:
            if addr <= address < addr + size:
                return offset + address - addr
        return None

    def string_at(start: int) -> str | None:
        chunk = data[start : start + 64]
        text = chunk.split(b"\0", 1)[0]
        if len(text) < len(chunk) and all(32 <= c < 127 or c in (9, 10) for c in text):
            return text.decode()
        return None

    def relative_table(address: int, start: int, functions) -> str | None:
        """A table of 32-bit offsets from the table: a jump table (to code of
        one function) or a relative lookup table (to strings, or to objects
        in another data section). The next table starts where an entry points
        elsewhere."""
        targets: list[str] = []
        owner = None
        kind = None
        for i in range(0, 4096 * 4, 4):
            entry = int.from_bytes(data[start + i : start + i + 4], "little", signed=True)
            target = address + entry
            if (located := functions(target)) is not None:
                if kind not in (None, "code") or owner not in (None, located[0]):
                    break
                kind, owner = "code", located[0]
                targets.append(f"+{located[1]:#x}")
            elif (
                kind in (None, "strings")
                and (offset := in_rodata(target)) is not None
                and data[offset - 1] == 0
                and (text := string_at(offset))
            ):
                # The start of a non-empty string (else any data would do)
                kind = "strings"
                targets.append(repr(text))
            elif kind in (None, "data") and (section := other_section(target)) is not None:
                # Objects whose contents are relocations (PIE): only their
                # order is compared
                if owner not in (None, section):
                    break
                kind, owner = "data", section
                targets.append(str(i))
            else:
                break
        # Two entries at least: data that happens to look like one offset
        if len(targets) < 2:
            return None
        digest = hashlib.sha1(",".join(targets).encode()).hexdigest()[:12]
        what = {"code": f"jump table into {owner}", "strings": "string table", "data": f"table into {owner}"}[kind]
        return f"<{what}, {len(targets)} entries {digest}>"

    def describe(address: int, insn: str, functions) -> str | None:
        start = in_rodata(address)
        if start is None:
            return None
        if not insn.startswith("lea"):
            # A constant pool entry
            return "<rodata " + data[start : start + access_size(insn)].hex() + ">"
        # An address: a table or a string literal. Tables first: their
        # entries can look like a short string
        if table := relative_table(address, start, functions):
            return table
        if (text := string_at(start)) is not None:
            return "<rodata " + repr(text) + ">"
        # Its size is unknown, and the next table may follow
        return "<rodata " + data[start : start + 8].hex() + ">"

    return describe, text_end


def disassemble(binary: str) -> dict[str, list[str]]:
    describe, text_end = rodata_reader(binary)
    try:
        out = subprocess.run(
            ["objdump", "-d", "-C", "--no-show-raw-insn", "-j", ".text", binary],
            check=True,
            capture_output=True,
            text=True,
        ).stdout
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(f"Error: objdump {binary}: {error}")

    # Functions with their start address and raw instructions
    raw: list[tuple[str, int, list[str]]] = []
    for line in out.splitlines():
        if match := HEADER.match(line):
            raw.append((match.group(2), int(match.group(1), 16), []))
        elif raw and (match := INSN.match(line)):
            raw[-1][2].append(match.group(1))

    starts = [start for _, start, _ in raw]
    names = [SYMBOL_NUMBER.sub(lambda m: m.group(1) or "", name) for name, _, _ in raw]

    def locate(address: int) -> tuple[str, int] | None:
        """(function, offset) of a code address"""
        index = bisect.bisect_right(starts, address) - 1
        end = starts[index + 1] if index + 1 < len(starts) else text_end
        if index < 0 or address >= end:
            return None
        return names[index], address - starts[index]

    functions: dict[str, list[str]] = {}
    for name, (_, _, insns) in zip(names, raw):
        # Local functions of different translation units can share a name
        unique, n = name, 1
        while unique in functions:
            n += 1
            unique = f"{name} #{n}"
        body = functions.setdefault(unique, [])
        for insn in insns:
            if (target := COMMENT_TARGET.search(insn)) and (
                content := describe(int(target.group(1), 16), insn, locate)
            ):
                insn = insn[: target.start()] + "# " + content
            insn = RIP.sub("X(%rip)", insn)
            insn = TARGET.sub("<", insn)
            insn = COMMENT_ADDR.sub("# ADDR", insn)
            insn = SYMBOL_NUMBER.sub(lambda m: m.group(1) or "", insn)
            body.append(" ".join(insn.split()))
        while body and PADDING.match(body[-1]):
            body.pop()
    return functions


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("old", help="baseline binary")
    parser.add_argument("new", help="changed binary")
    parser.add_argument("--filter", help="only functions whose (demangled) name matches this regex")
    parser.add_argument("--show", action="store_true", help="print a diff of every changed function")
    parser.add_argument("--context", type=int, default=3, help="diff context lines (--show)")
    parser.add_argument("--list", type=int, default=40, help="list at most this many names per category (0: all)")
    args = parser.parse_args()

    old = disassemble(args.old)
    new = disassemble(args.new)
    if args.filter:
        pattern = re.compile(args.filter)
        old = {k: v for k, v in old.items() if pattern.search(k)}
        new = {k: v for k, v in new.items() if pattern.search(k)}

    common = sorted(old.keys() & new.keys())
    changed = [name for name in common if old[name] != new[name]]
    removed = sorted(old.keys() - new.keys())
    added = sorted(new.keys() - old.keys())

    print(f"functions: {len(common) - len(changed)} identical, {len(changed)} changed, "
          f"{len(added)} added, {len(removed)} removed")

    def listing(title: str, names: list[str], sizes) -> None:
        if not names:
            return
        print(f"\n{title}:")
        shown = names if args.list == 0 else names[: args.list]
        for name in shown:
            print(f"  {name} {sizes(name)}")
        if len(shown) < len(names):
            print(f"  ... {len(names) - len(shown)} more (--list 0)")

    listing("changed", changed, lambda n: f"({len(old[n])} -> {len(new[n])} instructions)")
    listing("added", added, lambda n: f"({len(new[n])} instructions)")
    listing("removed", removed, lambda n: f"({len(old[n])} instructions)")

    if args.show:
        for name in changed:
            print(f"\n=== {name}")
            sys.stdout.writelines(
                line + "\n"
                for line in difflib.unified_diff(
                    old[name], new[name], "old", "new", n=args.context, lineterm=""
                )
            )

    return 0 if not (changed or added or removed) else 1


if __name__ == "__main__":
    sys.exit(main())
