/**
 * @file
 * @author Daniel Schloms
 * @brief Traps: illegal instructions, access faults, and ending the simulation
 * at a trap (--stop-on-trap).
 */

#include <architecture/riscv.hpp>
#include <architecture/trap.hpp>
#include <cpu/cpu.hpp>
#include <cstdio>
#include <isa/fetch.hpp>
#include <isa/traits.hpp>
#include <isa/trap.hpp>
#include <mmu/mmu.hpp>
#include <print>
#include <runner/exit.hpp>
#include <string_view>

namespace {

constexpr auto exception_name(reg_t const cause) -> std::string_view {
  switch (cause) {
  case m_instruction_address_misaligned:
    return "instruction address misaligned";
  case m_instruction_access_fault:
    return "instruction access fault";
  case m_illegal_instruction:
    return "illegal instruction";
  case m_breakpoint:
    return "breakpoint";
  case m_load_address_misaligned:
    return "load address misaligned";
  case m_load_access_fault:
    return "load access fault";
  case m_store_amo_address_misaligned:
    return "store/AMO address misaligned";
  case m_store_amo_access_fault:
    return "store/AMO access fault";
  case m_environment_call_m:
    return "environment call from M-mode";
  default:
    return "unknown";
  }
}

} // namespace

auto stop_at_trap(reg_t const pc, reg_t const cause, reg_t const tval) -> void {
  std::println(stderr,
               "[Trap] Stopped at pc=0x{:x}: {} (mcause {}, mtval 0x{:x})", pc,
               exception_name(cause), cause, tval);
  machine::request_exit(machine::exit_code_trap);
}

auto isa::take_instruction_access_fault(CPU &cpu) -> void {
  take_trap(&cpu, m_instruction_access_fault,
            instruction_access_fault_address(cpu.pc));
}

auto take_illegal_instruction(CPU &cpu) -> void {
  // mtval is the instruction
  isa::Insn instruction = 0;
  isa::fetch(cpu.pc, instruction);
  take_instruction_trap(&cpu, m_illegal_instruction, instruction);
}

auto take_load_access_fault(CPU &cpu) -> void {
  take_instruction_trap(&cpu, m_load_access_fault,
                        MMU::memory_access_fault_address());
}

auto take_store_access_fault(CPU &cpu) -> void {
  take_instruction_trap(&cpu, m_store_amo_access_fault,
                        MMU::memory_access_fault_address());
}
