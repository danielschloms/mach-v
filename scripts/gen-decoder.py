#!/usr/bin/env python3

import json
import pathlib
import datetime


class BitMapping:
    def __init__(self, low: int, width: int, target_low: int):
        self.low = low
        self.width = width
        self.target_low = target_low


class VarField:
    def __init__(self, bitmappings: list[BitMapping], sext: bool, name: str):
        self.name = name
        self.sext = sext
        self.bitmappings = bitmappings
        self.target_width = [mapping.width for mapping in bitmappings]

    def extract_cpp(self):
        shift_masks: list[str] = []
        for mapping in self.bitmappings:
            pass


FIELD_DICT: dict = {
    "rd": VarField([BitMapping(7, 5, 0)], False, "rd"),
    "rs1": VarField([BitMapping(15, 5, 0)], False, "rs1"),
    "rs2": VarField([BitMapping(20, 5, 0)], False, "rs2"),
    "imm12": VarField([BitMapping(20, 12, 0)], True, "imm12"),
    "shamtw": VarField([BitMapping(20, 5, 0)], False, "shamtw"),
}

SCRIPT_DIR = pathlib.Path(__file__).parent
ROOT_DIR = SCRIPT_DIR.parent
DECODER_SRC = ROOT_DIR / "src" / "decoder"
DECODER_INCL = ROOT_DIR / "include" / "decoder"
DECODER_PATH = DECODER_SRC / "decoder_gen.cpp"
ONES = 0xFFFFFFFF
COMPRESSED_MASK = 0x3
OPCODE_MAJOR_MASK = 0x7C
UTC_NOW = datetime.datetime.now(datetime.timezone.utc)

decoder_cpp = open(DECODER_PATH, "w", encoding="utf-8")


def ctz(val: int) -> int:
    return (val & -val).bit_length() - 1


def clz(x: int, width: int = 32) -> int:
    return width - x.bit_length()


def compress_bits(value: int, mask: int) -> int:
    result = 0
    out_bit = 0

    for bit in range(mask.bit_length()):
        if mask & (1 << bit):
            result |= ((value >> bit) & 1) << out_bit
            out_bit += 1

    return result


def insn_compress_cpp(x: int) -> str:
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

    ex_str = ""
    compress_start = 0
    for run in runs:
        low, high = run
        width = high - low + 1
        if ex_str != "":
            if compress_start > 0:
                ex_str += f" | (extract_bits(insn, {low}, {width}) << {compress_start})"
            else:
                ex_str += f" | extract_bits(insn, {low}, {width})"
        else:
            if compress_start > 0:
                ex_str += f"(extract_bits(insn, {low}, {width}) << {compress_start})"
            else:
                ex_str += f"extract_bits(insn, {low}, {width})"
        compress_start += width

    return ex_str


class Node:
    def __init__(
        self,
        insns: list[str],
        relevant_bits: int,
        instr_dict: dict,
        parent: Node | None = None,
        parent_decider: int = 0,
    ):
        self.insns_ = insns
        self.parent_decider_ = parent_decider
        self.relevant_bits_ = relevant_bits
        self.decider_ = ONES & relevant_bits
        self.instr_dict_ = instr_dict
        self.children_: dict[int, Node] = {}
        self.decided_insns_ = []
        self.zero_insns_ = []
        self.unique_groups_ = {}
        self.shift_ = 0
        self.skip_ = False
        self.parent_ = parent
        self._calc_decider()

    def _calc_decider(self):
        # print(f"Relbits 0x{self.relevant_bits_:x}")
        unique_masks = []
        for insn in self.insns_:
            mask = self.instr_dict_[insn]["mask_int"]
            if mask not in unique_masks:
                unique_masks.append(mask)
                # print(f"> UMask 0x{mask:x}")

        self.decider_ = ONES & self.relevant_bits_
        gdec = ONES
        for mask in unique_masks:
            self.decider_ &= mask
            gdec &= mask
        # print(f"Parent Decider 0x{self.parent_decider_:x}")
        # print(f"Decider 0x{self.decider_:x}")
        # print(f"GDec 0x{gdec:x}")
        self.shift_ = ctz(self.decider_)

        for insn in self.insns_:
            group = self.instr_dict_[insn]["enc_int"] & self.decider_
            if group not in self.unique_groups_.keys():
                self.unique_groups_[group] = [insn]
            else:
                self.unique_groups_[group].append(insn)

        if self.decider_ == 0:
            self.skip_ = True
            for insn in self.insns_:
                self.parent_.zero_insns_.append(insn)
            return

        for group, group_insns in self.unique_groups_.items():
            if len(group_insns) > 1:
                self.children_[group] = Node(
                    group_insns,
                    self.relevant_bits_ & ~self.decider_,
                    self.instr_dict_,
                    self,
                    self.decider_,
                )
            else:
                self.decided_insns_.append(group_insns[0])

    def print_subtree(self, depth: int):
        print(f"{"- "*depth}Decider: {self.decider_:x}")
        print(f"{"- "*depth}Decided: {self.decided_insns_}")
        for child in self.children_.values():
            child.print_subtree(depth + 1)

    def print_zero_insns(self, depth: int):
        # This is needed to handle compressed instructions, which are sometimes decided from
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)
        unique_masks = {}

        for zi in self.zero_insns_:
            zi_match = self.instr_dict_[zi]["match_int"]
            zi_mask = self.instr_dict_[zi]["mask_int"]
            if zi_mask not in unique_masks.keys():
                unique_masks[zi_mask] = [zi]
            else:
                unique_masks[zi_mask].append(zi)

        # Largest mask first
        unique_masks = dict(
            sorted(unique_masks.items(), reverse=True, key=lambda item: item[0])
        )
        for mask, insns in unique_masks.items():
            for insn in insns:
                zi_match = self.instr_dict_[insn]["match_int"]
                decoder_cpp.write(
                    f"{indent}if ((insn & 0x{mask:x}) == 0x{zi_match:x}) {{\n"
                )
                varfields = self.instr_dict_[insn]["variable_fields"]
                varfield_args = ""
                hilo=""
                for varfield in varfields:
                    if varfield.endswith("hi") or varfield.endswith("lo"):
                        # print(f"Hilo {varfield}")
                        hilo = varfield[:-2] + "hilo"
                        continue
                    varfield_args += f", extract_{varfield}(insn)"
                if hilo != "":
                    varfield_args += f", extract_{hilo}(insn)"
                # for varfield in varfields:
                #     varfield_args += f", extract_{varfield}(insn)"
                decoder_cpp.write(f"{indent_p}insn_{insn}(cpu, jit{varfield_args});\n")
                # decoder_cpp.write(f"{indent_p}break;\n")
                decoder_cpp.write(f"{indent}}}\n")

    def print_decided_insns(self, depth: int):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)
        if len(self.decided_insns_) > 0:
            decoder_cpp.write(f"{indent}// Decided at depth {depth}\n")
            for decided_insn in self.decided_insns_:
                insn_match = self.instr_dict_[decided_insn]["match_int"]
                subdec = insn_match & self.decider_
                decoder_cpp.write(
                    f"{indent}case 0x{compress_bits(subdec, self.decider_):x}:\n"
                )
                varfields = self.instr_dict_[decided_insn]["variable_fields"]
                varfield_args = ""
                hilo = ""
                for varfield in varfields:
                    if varfield.endswith("hi") or varfield.endswith("lo"):
                        # print(f"Hilo {varfield}")
                        hilo = varfield[:-2] + "hilo"
                        continue
                    varfield_args += f", extract_{varfield}(insn)"
                if hilo != "":
                    varfield_args += f", extract_{hilo}(insn)"
                decoder_cpp.write(
                    f"{indent_p}insn_{decided_insn}(cpu, jit{varfield_args});\n"
                )
                decoder_cpp.write(f"{indent_p}break;\n")

    def print_children(self, depth: int):
        indent = " " * (2 * depth + 2)
        for group, cnode in self.children_.items():
            if cnode.skip_:
                continue
            decoder_cpp.write(
                f"{indent}case 0x{compress_bits(group, self.decider_):x}:\n"
            )
            cnode.gen_decoder(depth + 1)
            decoder_cpp.write(f"{indent}break;\n")

    def gen_decoder(self, depth: int = 0):
        indent = " " * (2 * depth + 2)
        indent_p = " " * (2 * depth + 4)

        self.print_zero_insns(depth)
        decoder_cpp.write(f"{indent}switch ({insn_compress_cpp(self.decider_)}) {{\n")
        self.print_decided_insns(depth)
        self.print_children(depth)

        decoder_cpp.write(f"{indent}default:\n")
        decoder_cpp.write(f"{indent_p}// Illegal instruction\n")
        decoder_cpp.write(f"{indent_p}break;\n")
        decoder_cpp.write(f"{indent}}}\n")


def cpp_header() -> str:
    headers = """\
#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <utility/utility.hpp>
#include <decoder/decoder_util_v2.hpp>
#include <decoder/instructions.hpp>
#include <decoder/decoder_compressed.hpp>
#include <jit/jit.hpp>
#include <jit/jit_im.hpp>
#include <jit/jit_zicsr.hpp>\n
"""
    return headers


def gen_insn_decls(sorted_dict: dict, unique_exts: set) -> None:

    with open(DECODER_INCL / "instructions_gen.hpp", "w", encoding="utf-8") as insn_hpp:
        insn_hpp.write(f"// AUTO-GENERATED {UTC_NOW}\n")
        insn_hpp.write(f"// Extensions {unique_exts}\n\n")
        insn_hpp.write("#pragma once\n\n")
        insn_hpp.write("#include <cpu/cpu.hpp>\n")
        insn_hpp.write("#include <architecture/riscv.hpp>\n")
        insn_hpp.write("#include <jit/jit.hpp>\n")
        current_ext = ""
        for key, value in sorted_dict.items():
            if value["extension"][0] != current_ext:
                current_ext = value["extension"][0]
                insn_hpp.write(f"\n// Extension: {current_ext}\n\n")
            varfield_args = ""
            hilo = ""
            for varfield in value["variable_fields"]:
                if varfield.endswith("hi") or varfield.endswith("lo"):
                    hilo = varfield[:-2]
                    continue
                varfield_args += ", reg_t const " + varfield
            if hilo != "":
                varfield_args += ", reg_t const " + hilo
            insn_hpp.write(
                f"auto insn_{key} (CPU &cpu, [[maybe_unused]] JIT &jit{varfield_args}) -> void;\n"
            )


def main():
    dict_file = SCRIPT_DIR / "instr_dict.json"
    with open(dict_file, "r", encoding="utf-8") as instr_json:
        instr_dict: dict = json.load(instr_json)

        for info in instr_dict.values():
            info["enc_int"] = int(info["encoding"].replace("-", "0"), 2)
            info["mask_int"] = int(info["mask"][2:], 16)
            info["match_int"] = int(info["match"][2:], 16)

        root: Node = Node(list(instr_dict.keys()), ONES, instr_dict)
        sorted_dict = dict(
            sorted(instr_dict.items(), key=lambda item: item[1]["extension"])
        )
        unique_exts = set([value["extension"][0] for value in sorted_dict.values()])
        decoder_cpp.write(f"// AUTO-GENERATED {UTC_NOW}\n")
        decoder_cpp.write(f"// Extensions {unique_exts}\n\n")
        decoder_cpp.write(cpp_header())
        decoder_cpp.write(
            "auto decode(CPU &cpu, JIT &jit, Instruction const insn) -> void {\n"
        )
        decoder_cpp.write("  if ((insn & 0x3) != 0x3) {\n    decode_compressed(cpu, jit, insn);\n    return;\n  }\n\n")
        root.gen_decoder()
        decoder_cpp.write("}\n")

        gen_insn_decls(sorted_dict, unique_exts)


if __name__ == "__main__":
    main()
