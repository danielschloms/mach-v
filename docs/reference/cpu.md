# CPU and memory

{cpp:class}`CPU` is the hart: the PC and the instruction count, which every ISA
has, and the state that the ISA defines ({cpp:struct}`isa::State`). Guest memory is one host array
behind the `MMU` namespace, which checks access rights per memory region and
routes accesses above `machine::mmio_low_address` to the devices. ELF programs
are loaded with `load_elf()`.

## Headers

- {doc}`cpu/cpu.hpp <../api/file_mach-v_include_cpu_cpu.hpp>`: {cpp:class}`CPU` and {cpp:class}`PcTargetMap`
- {doc}`cpu/csr_access.hpp <../api/file_mach-v_include_cpu_csr_access.hpp>`: reading and writing CSRs (`csr_read()`, `csr_write()`)
- {doc}`cpu/trap.hpp <../api/file_mach-v_include_cpu_trap.hpp>`: taking a trap (`take_trap()`)
- {doc}`mmu/mmu.hpp <../api/file_mach-v_include_mmu_mmu.hpp>`: memory regions and guest accesses, also of devices
- {doc}`mmu/memory.hpp <../api/file_mach-v_include_mmu_memory.hpp>`: {cpp:struct}`MMU::Memory`, the memory array and its regions ({cpp:struct}`MMU::DirectAccessRanges`)
- {doc}`elfloader/elfloader.hpp <../api/file_mach-v_include_elfloader_elfloader.hpp>`: ELF loading and access flags
- {doc}`utility/utility.hpp <../api/file_mach-v_include_utility_utility.hpp>`: sign extension, bit masks, literals
- {doc}`utility/message.hpp <../api/file_mach-v_include_utility_message.hpp>`: messages of the simulator itself
