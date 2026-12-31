# Machine and architecture

The simulated machine is fixed at build time: the memory layout and the devices
are in `machine/config.hpp`, XLEN, FLEN and VLEN in `architecture/config.hpp`.
`isa/traits.hpp` derives the register and address types from the latter.
`architecture/riscv.hpp` defines the constants of
RISC-V: register names, interrupt and exception causes.

## Headers

- {doc}`machine/config.hpp <../api/file_mach-v_include_machine_config.hpp>`: memory layout and devices ({cpp:struct}`machine::Device`)
- {doc}`machine/machine.hpp <../api/file_mach-v_include_machine_machine.hpp>`: {cpp:struct}`machine::Machine`, the state of the machine outside of its hart
- {doc}`machine/device_map.hpp <../api/file_mach-v_include_machine_device_map.hpp>`: {cpp:class}`machine::DeviceMap`, finds the device at an address
- {doc}`machine/clock.hpp <../api/file_mach-v_include_machine_clock.hpp>`: the real-time clock (`read_clock()`), read by the CSR `time`
- {doc}`isa/traits.hpp <../api/file_mach-v_isa_riscv_include_isa_traits.hpp>`: what the rest of the simulator has to know about the ISA (namespace `isa`)
- {doc}`isa/decode.hpp <../api/file_mach-v_isa_riscv_include_isa_decode.hpp>`: the handler of an instruction (`isa::decode()`)
- {doc}`isa/elf.hpp <../api/file_mach-v_isa_riscv_include_isa_elf.hpp>`: which ELF files are programs for the ISA (`isa::elf_machine`, `isa::elf_class`)
- {doc}`isa/fetch.hpp <../api/file_mach-v_isa_riscv_include_isa_fetch.hpp>`: fetching an instruction (`isa::fetch()`)
- {doc}`isa/interrupt.hpp <../api/file_mach-v_isa_riscv_include_isa_interrupt.hpp>`: interrupts that devices report (`isa::set_timer_interrupt()`)
- {doc}`isa/trap.hpp <../api/file_mach-v_isa_riscv_include_isa_trap.hpp>`: traps that the run loops take (`isa::take_instruction_access_fault()`)
- {doc}`isa/state.hpp <../api/file_mach-v_isa_riscv_include_isa_state.hpp>`: {cpp:struct}`isa::State`, the registers, CSRs and the LR/SC reservation
- {doc}`architecture/config.hpp <../api/file_mach-v_isa_riscv_include_architecture_config.hpp>`: register widths (`isa::xlen`, `isa::flen`, `isa::vlen`)
- {doc}`architecture/riscv.hpp <../api/file_mach-v_isa_riscv_include_architecture_riscv.hpp>`: short names of the register types, ABI names, mcause values
- {doc}`architecture/float.hpp <../api/file_mach-v_isa_riscv_include_architecture_float.hpp>`: floating-point register type, rounding modes, canonical NaNs
- {doc}`architecture/operations.hpp <../api/file_mach-v_isa_riscv_include_architecture_operations.hpp>`: integer operations and comparisons (`Op`, `Cmp`) shared by the interpreter and the translator
- {doc}`architecture/csr_access.hpp <../api/file_mach-v_isa_riscv_include_architecture_csr_access.hpp>`: reading and writing CSRs (`csr_read()`, `csr_write()`)
- {doc}`architecture/trap.hpp <../api/file_mach-v_isa_riscv_include_architecture_trap.hpp>`: taking a trap (`take_trap()`)
