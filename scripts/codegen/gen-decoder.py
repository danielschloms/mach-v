#!/usr/bin/env python3
"""
Generates the decoders (src/decoder/decoder_rv32.cpp, decoder_rv64.cpp) and the
instruction declarations (include/decoder/instructions.hpp) from the riscv-opcodes
dictionaries instr_dict_rv32.json and instr_dict_rv64.json (see
scripts/codegen/gen-encoding.sh).

RV32 and RV64 have different decode trees, so each XLEN has its own decoder
(the build compiles the one of its XLEN). instructions.hpp declares the
instructions of both.

The generated decoder consists of:
  - A fixed preamble: the decode cache and the threaded dispatch machinery of
    the interpreter.
  - One handler_<insn> per instruction, which extracts the operand fields and
    calls insn_<insn>, then (interpreter only) dispatches the next instruction.
  - decode_lookup(), a decision tree mapping an instruction to its handler.
  - decode(), which looks up and executes the handler of an instruction.

Usage: gen-decoder.py [--dict-dir PATH] [--out-dir-cpp PATH] [--out-hpp PATH]
                      [--no-format]
"""

import argparse
import datetime
import json
import pathlib
import shutil
import subprocess
from io import StringIO

SCRIPT_DIR = pathlib.Path(__file__).parent
MACHV_DIR = SCRIPT_DIR.parent.parent / "mach-v"
DECODER_SRC = MACHV_DIR / "src" / "decoder"
DECODER_INCL = MACHV_DIR / "include" / "decoder"
ONES = 0xFFFFFFFF
UTC_NOW = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")
JIT_TYPE = "Translator"
ILLEGAL_HANDLER = "handler_illegal"
# Handlers that return to the main loop instead of dispatching the next
# instruction: they jump to a PC from a CSR, which may be odd, which
# dispatch_next() does not check, or are rare (ebreak: semihosting).
NO_CHAIN = {"ebreak", "c_ebreak", "ecall", "mret"}
# Reserved encodings, which riscv-opcodes does not describe (it only has a mask
# and a match): the instruction is illegal if this operand (as in
# operand_fields()) is 0. The other zero operands of the C extension are HINTs
# (e.g. c.li with rd = x0, c.slli with shamt = 0) and stay legal.
RESERVED_IF_ZERO = {
    "c_addi4spn": "c_nzuimm10",  # Includes 0x0000, which is defined illegal
    "c_addi16sp": "c_nzimm10hilo",
    "c_lui": "c_nzimm18hilo",
    "c_addiw": "rd_rs1_n0",
    "c_lwsp": "rd_n0",
    "c_ldsp": "rd_n0",
    "c_jr": "rs1_n0",
}


def ctz(val: int) -> int:
    return (val & -val).bit_length() - 1


def compress_bits(value: int, mask: int) -> int:
    """Gather the bits of value selected by mask into the low bits."""
    result = 0
    out_bit = 0

    for bit in range(mask.bit_length()):
        if mask & (1 << bit):
            result |= ((value >> bit) & 1) << out_bit
            out_bit += 1

    return result


def insn_compress_cpp(x: int) -> str:
    """C++ expression that does compress_bits(insn, x) at runtime."""
    runs = []

    while x:
        # Skip zero bits.
        low = (x & -x).bit_length() - 1

        # Isolate the run starting at low.
        y = x >> low
        run_len = (~y & (y + 1)).bit_length() - 1

        high = low + run_len - 1
        runs.append((low, high))

        # Remove this run.
        x &= ~(((1 << run_len) - 1) << low)

    parts = []
    compress_start = 0
    for low, high in runs:
        width = high - low + 1
        if compress_start > 0:
            parts.append(f"(extract_bits(insn, {low}, {width}) << {compress_start})")
        else:
            parts.append(f"extract_bits(insn, {low}, {width})")
        compress_start += width

    return " | ".join(parts)


def operand_fields(varfields: list[str]) -> list[str]:
    """
    Operand fields as passed to the instruction functions. Split immediates
    (<name>hi + <name>lo) are passed as one combined operand, last.
    """
    fields = []
    hilo = ""
    for varfield in varfields:
        if varfield.endswith("hi") or varfield.endswith("lo"):
            hilo = varfield[:-2]
            continue
        fields.append(varfield)
    if hilo != "":
        fields.append(hilo + "hilo")
    return fields


# Operand fields of the same instruction that differ between RV32 and RV64
# (shift amounts of 5 or 6 bits): the declaration names the parameter after
# both.
PARAM_ALIASES = {
    "shamtw": "shamt",
    "shamtd": "shamt",
    "c_nzuimm5": "c_nzuimm",
    "c_nzuimm6": "c_nzuimm",
}


def decl_params(varfields: list[str]) -> list[str]:
    """Parameter names of insn_<name>: split immediates without the hilo
    suffix."""
    return [
        field[:-4] if field.endswith("hilo") else field
        for field in operand_fields(varfields)
    ]


def handler_name(insn: str) -> str:
    return f"handler_{insn}"


def required_states(info: dict) -> list[str]:
    """The states of mstatus (FS, VS) that must not be off, otherwise the
    instruction is illegal: FS for F and D, VS for V, both for the
    floating-point instructions of V."""
    extension = info["extension"][0].split("_", 1)[1]
    if extension in ("f", "d", "c_f", "c_d"):
        return ["mstatus_fs_mask"]
    if extension == "v":
        opcode = info["match_int"] & 0x7F
        funct3 = (info["match_int"] >> 12) & 0x7
        # OP-V with OPFVV or OPFVF
        is_fp = opcode == 0x57 and funct3 in (0b001, 0b101)
        return ["mstatus_vs_mask"] + (["mstatus_fs_mask"] if is_fp else [])
    return []


class Node:
    def __init__(
        self,
        insns: list[str],
        relevant_bits: int,
        instr_dict: dict,
        parent: "Node | None" = None,
    ):
        self.insns_ = insns
        self.relevant_bits_ = relevant_bits
        self.decider_ = ONES & relevant_bits
        self.instr_dict_ = instr_dict
        self.children_: dict[int, Node] = {}
        self.decided_insns_ = []
        # Instructions that can not be told apart by a switch, as they only
        # differ in bits that are not part of all masks of the group (e.g.
        # c.nop vs. c.addi). These are matched against their full mask first.
        self.zero_insns_ = []
        self.unique_groups_ = {}
        self.skip_ = False
        self.parent_ = parent
        # Bits decided by the parents
        self.known_bits_ = ONES & ~relevant_bits
        self._calc_decider()

    def _calc_decider(self):
        unique_masks = []
        for insn in self.insns_:
            mask = self.instr_dict_[insn]["mask_int"]
            if mask not in unique_masks:
                unique_masks.append(mask)

        # The decider consists of the bits that are fixed for all instructions
        # in this node, and haven't been decided by a parent yet
        self.decider_ = ONES & self.relevant_bits_
        for mask in unique_masks:
            self.decider_ &= mask

        for insn in self.insns_:
            group = self.instr_dict_[insn]["enc_int"] & self.decider_
            self.unique_groups_.setdefault(group, []).append(insn)

        if self.decider_ == 0:
            assert self.parent_ is not None, "Root node without decider"
            self.skip_ = True
            self.parent_.zero_insns_.extend(self.insns_)
            return

        for group, group_insns in self.unique_groups_.items():
            if len(group_insns) > 1:
                self.children_[group] = Node(
                    group_insns,
                    self.relevant_bits_ & ~self.decider_,
                    self.instr_dict_,
                    self,
                )
            else:
                self.decided_insns_.append(group_insns[0])

    def print_subtree(self, depth: int = 0):
        print(f"{'- ' * depth}Decider: {self.decider_:x}")
        print(f"{'- ' * depth}Decided: {self.decided_insns_}")
        for child in self.children_.values():
            child.print_subtree(depth + 1)


class DecoderWriter:
    """Writes decode_lookup() and collects the handlers in order of use."""

    def __init__(self, instr_dict: dict):
        self.instr_dict_ = instr_dict
        self.out_ = StringIO()
        self.handlers_: list[str] = []

    def _use_handler(self, insn: str) -> str:
        if insn not in self.handlers_:
            self.handlers_.append(insn)
        return handler_name(insn)

    def _write_return(self, insn: str, checked_bits: int, indent: str):
        """Return the handler of insn, or the illegal handler if one of its
        fixed bits that the tree has not checked is wrong, or its encoding is
        reserved."""
        info = self.instr_dict_[insn]
        illegal = []
        unchecked = info["mask_int"] & ~checked_bits
        if unchecked:
            illegal.append(
                f"(insn & 0x{unchecked:x}) != 0x{info['match_int'] & unchecked:x}"
            )
        if insn in RESERVED_IF_ZERO:
            field = RESERVED_IF_ZERO[insn]
            assert field in operand_fields(info["variable_fields"]), f"{insn}: {field}"
            illegal.append(f"extract_{field}(insn) == 0")
        if "rm" in info["variable_fields"]:
            illegal.append("is_reserved_rm(extract_rm(insn))")
        if illegal:
            self.out_.write(f"{indent}if ({' || '.join(illegal)}) {{\n")
            self.out_.write(f"{indent}  return &{ILLEGAL_HANDLER};\n")
            self.out_.write(f"{indent}}}\n")
        self.out_.write(f"{indent}return &{self._use_handler(insn)};\n")

    def _write_zero_insns(self, node: Node, depth: int):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)
        unique_masks: dict[int, list[str]] = {}

        for zi in node.zero_insns_:
            zi_mask = self.instr_dict_[zi]["mask_int"]
            unique_masks.setdefault(zi_mask, []).append(zi)

        # Largest mask first, so that more specific encodings take precedence
        # (e.g. c.ebreak before c.jalr before c.add)
        for mask, insns in sorted(
            unique_masks.items(), reverse=True, key=lambda item: item[0]
        ):
            for insn in insns:
                zi_match = self.instr_dict_[insn]["match_int"]
                self.out_.write(
                    f"{indent}if ((insn & 0x{mask:x}) == 0x{zi_match:x}) {{\n"
                )
                self._write_return(insn, mask, indent_p)
                self.out_.write(f"{indent}}}\n")

    def _write_decided_insns(self, node: Node, depth: int):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)
        if len(node.decided_insns_) > 0:
            self.out_.write(f"{indent}// Decided at depth {depth}\n")
            for insn in node.decided_insns_:
                insn_match = self.instr_dict_[insn]["match_int"]
                subdec = compress_bits(insn_match & node.decider_, node.decider_)
                self.out_.write(f"{indent}case 0x{subdec:x}:\n")
                self._write_return(
                    insn, node.known_bits_ | node.decider_, indent_p
                )

    def _write_children(self, node: Node, depth: int):
        indent = " " * (2 * depth + 2)
        for group, child in node.children_.items():
            if child.skip_:
                continue
            self.out_.write(
                f"{indent}case 0x{compress_bits(group, node.decider_):x}:\n"
            )
            self.write_node(child, depth + 1)
            self.out_.write(f"{indent}return &{ILLEGAL_HANDLER};\n")

    def write_node(self, node: Node, depth: int = 0):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)

        self._write_zero_insns(node, depth)
        # Nothing to switch on: the caller returns the illegal handler
        if depth > 0 and not node.decided_insns_ and all(
            child.skip_ for child in node.children_.values()
        ):
            return
        self.out_.write(f"{indent}switch ({insn_compress_cpp(node.decider_)}) {{\n")
        self._write_decided_insns(node, depth)
        self._write_children(node, depth)
        self.out_.write(f"{indent}default:\n")
        self.out_.write(f"{indent_p}// Illegal instruction\n")
        self.out_.write(f"{indent_p}return &{ILLEGAL_HANDLER};\n")
        self.out_.write(f"{indent}}}\n")

    def lookup_body(self) -> str:
        return self.out_.getvalue()

    def handlers(self) -> str:
        out = StringIO()
        for insn in self.handlers_:
            fields = operand_fields(self.instr_dict_[insn]["variable_fields"])
            states = " | ".join(required_states(self.instr_dict_[insn]))
            check = (
                f"  if (is_state_off(cpu, {states})) [[unlikely]] {{\n"
                f"    {ILLEGAL_HANDLER}(cpu, insn);\n"
                f"    return;\n"
                f"  }}\n"
            )
            require = f"  jit.require_states({states});\n"
            args = "".join(f", extract_{field}(insn)" for field in fields)
            out.write(
                f"auto {handler_name(insn)}(CPU &cpu, [[maybe_unused]] Instruction const insn)\n"
                f"    -> void {{\n"
                + (check if states else "")
                + "  auto &jit = jit_of(cpu);\n"
                + (require if states else "")
                + f"  MACHV_PERF_HOOK({insn});\n"
                f"  insn_{insn}(cpu, jit{args});\n"
                + ("" if insn in NO_CHAIN else "  MACHV_DISPATCH_NEXT();\n")
                + "}\n\n"
            )
        return out.getvalue()


def extensions_comment(unique_exts: list[str]) -> str:
    return f"// Extensions: {', '.join(unique_exts)}\n"


# Everything before the handlers. Not instruction dependent.
DECODER_PREAMBLE = f"""\
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cpu/trap.hpp>
#include <algorithm>
#include <cstdlib>
#include <decoder/decoder_util.hpp>
#include <decoder/instructions.hpp>
#include <jit/translator.hpp>
#include <machine/machine.hpp>
#include <mmu/mmu.hpp>
#include <perf/perf.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <format>
#include <string>
#endif

// --- Decode cache & threaded dispatch ---

auto decode_cache_init() -> void {{
  auto &decode_cache = machine::instance.decode_cache;
  auto const ranges = MMU::get_direct_access_ranges();
  decode_cache.exec_begin = ranges.exec_begin;
  decode_cache.exec_end = std::min(ranges.exec_end, DecodeCache::limit);
}}

// Each handler directly tail calls the handler of the next instruction if it
// is in the decode cache ("threaded" dispatch), instead of returning to the
// main loop. Guaranteed tail calls keep the stack flat. In DBT mode, only
// instructions of the known (not yet compiled) block jit.dispatch_block are
// chained, at most jit.dispatch_budget of them, so the main loop still sees
// every block boundary and regularly gets back control.
#ifndef PRINT_ASM
#ifdef __clang__
#define MACHV_MUSTTAIL [[clang::musttail]]
#define MACHV_THREADED_DISPATCH
#elifdef __has_cpp_attribute
#if __has_cpp_attribute(gnu::musttail)
#define MACHV_MUSTTAIL [[gnu::musttail]]
#define MACHV_THREADED_DISPATCH
#endif
#endif
#endif

namespace {{

#ifdef MACHV_THREADED_DISPATCH
[[gnu::always_inline]] inline auto
dispatch_next(CPU &cpu, [[maybe_unused]] Instruction const insn) -> void {{
  // Fall back to the main loop on uncached or out of range PCs. Handlers that
  // jump to a PC from a CSR (possibly odd) do not chain (NO_CHAIN in
  // gen-decoder.py), so the PC is even here.
#ifndef INTERPRETED
  auto &jit = jit_of(cpu);
  if (jit.dispatch_budget == 0 ||
      cpu.pc_target_map.find(cpu.pc) != jit.dispatch_block) {{
    return;
  }}
  --jit.dispatch_budget;
#endif
  if (cpu.pc >= DecodeCache::limit) {{
    return;
  }}
  // pc < limit
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access,cppcoreguidelines-pro-bounds-constant-array-index)
  auto const &entry = machine::instance.decode_cache.entries[cpu.pc >> 1U];
  if (entry.handler == nullptr) {{
    return;
  }}
  cpu.instruction_count++;
  // A tail call: musttail needs the return of the (void) call
  // NOLINTNEXTLINE(readability-avoid-return-with-void-value)
  MACHV_MUSTTAIL return entry.handler(cpu, entry.insn);
}}
// A macro: the tail call has to return from the handler
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MACHV_DISPATCH_NEXT()                                                  \\
  MACHV_MUSTTAIL return dispatch_next(cpu, insn)
#else
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MACHV_DISPATCH_NEXT() (void)0
#endif

// Illegal instructions and reserved encodings
auto {ILLEGAL_HANDLER}(CPU &cpu, Instruction const insn) -> void {{
  // Not translated: ends the block before it, so it is always interpreted
  jit_of(cpu).end_block();
  // mtval is the instruction. The upper half does not belong to a compressed
  // one.
  auto const compressed = (insn & 3U) != 3U;
  take_instruction_trap(&cpu, m_illegal_instruction,
                        compressed ? insn & 0xffffU : insn);
}}

"""

DECODER_POSTAMBLE = f"""\
auto decode(CPU &cpu, Instruction const insn) -> void {{

#ifdef PRINT_ASM
  auto const compressed = (insn & 3) != 3;
  if (compressed) {{
    cpu.asm_string = std::format("{{:08x}}    {{:04x}}", cpu.pc, insn);
  }} else {{
    cpu.asm_string = std::format("{{:08x}}    {{:08x}}", cpu.pc, insn);
  }}
#endif
  decode_lookup(insn)(cpu, insn);
}}
"""


def doxygen_header(brief: str) -> str:
    """File header of a generated file, like the hand-written ones."""
    return f"/**\n * @file\n * @author Daniel Schloms\n * @brief {brief}\n */\n\n"


def gen_decoder(
    root: Node, instr_dict: dict, unique_exts: list[str], xlen: int
) -> str:
    writer = DecoderWriter(instr_dict)
    # Has to run first, the handlers are collected while writing the tree
    writer.write_node(root)

    out = StringIO()
    out.write(doxygen_header(f"Decoder of RV{xlen}: decode tree, instruction handlers (threaded\n"
                             " * dispatch) and the decode cache."))
    out.write(f"// AUTO-GENERATED by scripts/codegen/gen-decoder.py {UTC_NOW}\n")
    out.write(extensions_comment(unique_exts))
    out.write("\n")
    out.write(DECODER_PREAMBLE)
    out.write(writer.handlers())
    out.write("} // namespace\n\n")
    out.write("// A generated decision tree\n")
    out.write("// NOLINTNEXTLINE(readability-function-size,readability-function-cognitive-complexity)\n")
    out.write("auto decode_lookup(Instruction const insn) -> DecodeHandler {\n\n")
    out.write(writer.lookup_body())
    out.write("}\n\n")
    out.write(DECODER_POSTAMBLE)
    return out.getvalue()


def gen_insn_decls(sorted_dict: dict, unique_exts: list[str]) -> str:
    """sorted_dict: instruction -> {"extension": ..., "params": [...]}"""
    out = StringIO()
    out.write(doxygen_header("Declarations of the instruction semantics (insn_<name>)."))
    out.write(f"// AUTO-GENERATED by scripts/codegen/gen-decoder.py {UTC_NOW}\n")
    out.write(extensions_comment(unique_exts))
    out.write("\n")
    out.write("#pragma once\n\n")
    out.write("#include <architecture/riscv.hpp>\n")
    out.write("#include <cpu/cpu.hpp>\n")
    out.write("#include <cstdint>\n")
    out.write("#include <jit/translator.hpp>\n")
    # Compile-time instruction id, e.g. for the performance model hook
    # (include/perf/perf.hpp). Prefixed, as some names are C++ keywords.
    out.write("\n// NOLINTNEXTLINE(performance-enum-size)\n")
    out.write("enum class InsnId : uint16_t {\n")
    for key in sorted_dict:
        out.write(f"  i_{key},\n")
    out.write("};\n")
    current_ext = ""
    for key, value in sorted_dict.items():
        if value["extension"][0] != current_ext:
            current_ext = value["extension"][0]
            out.write(f"\n// Extension: {current_ext}\n\n")
        args = "".join(f", reg_t {param}" for param in value["params"])
        out.write(
            f"auto insn_{key}(CPU &cpu, [[maybe_unused]] {JIT_TYPE} &jit{args}) -> void;\n"
        )
    return out.getvalue()


def write_file(path: pathlib.Path, content: str, clang_format: bool):
    if clang_format:
        clang_format_exe = shutil.which("clang-format")
        if clang_format_exe is None:
            print("clang-format not found, writing unformatted output")
        else:
            content = subprocess.run(
                [clang_format_exe, f"--assume-filename={path}"],
                input=content,
                capture_output=True,
                text=True,
                check=True,
                cwd=MACHV_DIR,
            ).stdout
    with open(path, "w", encoding="utf-8") as file:
        file.write(content)
    print(f"Wrote {path}")


def load_dict(path: pathlib.Path) -> dict:
    with open(path, "r", encoding="utf-8") as instr_json:
        instr_dict: dict = json.load(instr_json)
    for info in instr_dict.values():
        info["enc_int"] = int(info["encoding"].replace("-", "0"), 2)
        info["mask_int"] = int(info["mask"][2:], 16)
        info["match_int"] = int(info["match"][2:], 16)
    return instr_dict


def merge_decls(dicts: list[dict]) -> dict:
    """Declarations of the instructions of all dictionaries. An instruction of
    several has to take the same number of operands in each."""
    decls: dict = {}
    for instr_dict in dicts:
        for key, value in instr_dict.items():
            params = decl_params(value["variable_fields"])
            if key not in decls:
                decls[key] = {"extension": value["extension"], "params": params}
                continue
            known = decls[key]["params"]
            assert len(known) == len(params), f"{key}: {known} vs. {params}"
            decls[key]["params"] = [
                old if old == new else PARAM_ALIASES[old]
                for old, new in zip(known, params)
            ]
            assert all(
                old == new or PARAM_ALIASES.get(new) == merged
                for old, new, merged in zip(known, params, decls[key]["params"])
            ), f"{key}: {known} vs. {params}"
    return decls


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--dict-dir", type=pathlib.Path, default=SCRIPT_DIR)
    parser.add_argument("--out-dir-cpp", type=pathlib.Path, default=DECODER_SRC)
    parser.add_argument(
        "--out-hpp", type=pathlib.Path, default=DECODER_INCL / "instructions.hpp"
    )
    parser.add_argument(
        "--no-format", action="store_true", help="Don't run clang-format"
    )
    args = parser.parse_args()

    dicts = []
    for xlen in (32, 64):
        instr_dict = load_dict(args.dict_dir / f"instr_dict_rv{xlen}.json")
        dicts.append(instr_dict)
        root = Node(list(instr_dict.keys()), ONES, instr_dict)
        unique_exts = sorted({value["extension"][0] for value in instr_dict.values()})
        write_file(
            args.out_dir_cpp / f"decoder_rv{xlen}.cpp",
            gen_decoder(root, instr_dict, unique_exts, xlen),
            not args.no_format,
        )

    decls = merge_decls(dicts)
    sorted_decls = dict(sorted(decls.items(), key=lambda item: item[1]["extension"]))
    unique_exts = sorted({value["extension"][0] for value in decls.values()})
    write_file(
        args.out_hpp, gen_insn_decls(sorted_decls, unique_exts), not args.no_format
    )


if __name__ == "__main__":
    main()
