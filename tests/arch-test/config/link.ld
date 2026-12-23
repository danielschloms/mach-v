/* Memory layout of Mach-V (mach-v/include/machine/config.hpp). The ELF for
   Sail, which computes the expected results, uses it too: code and data must
   have the same addresses in both. */

ENTRY(rvtest_entry_point)

MEMORY
{
  ROM (rx) : ORIGIN = 0x00000000, LENGTH = 0x00100000
  RAM (rw) : ORIGIN = 0x00100000, LENGTH = 0x00100000
}

PHDRS
{
  text PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
}

/* Set by the framework for assembly tests */
PROVIDE(__stack_size = 0x1000);

SECTIONS
{
  .text.init ORIGIN(ROM) : { *(.text.init) } > ROM : text
  .text.rvtest : { *(.text.rvtest .text.rvtest.*) } > ROM : text
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } > ROM : text
  /* The code of rvmodel_macros.h (and what Sail has instead of it) differs in
     size, so it comes last in the ROM. */
  .text.rvmodel : { *(.text.rvmodel .text.rvmodel.*) *(.text .text.*) } > ROM : text

  .data : { *(.data .data.* .sdata .sdata.*) } > RAM : data
  .bss : {
    __bss_start = .;
    *(.sbss .sbss.* .bss .bss.* COMMON)
    . = ALIGN(16);
    __bss_end = .;
    __stack_bottom = .;
    . += __stack_size;
    __stack_top = .;
  } > RAM : data
  /* Pass counter of rvmodel_macros.h, or Sail's tohost. Last, like the code. */
  .rvmodel_data : { *(.rvmodel_data) *(.tohost) } > RAM : data
  _end = .;
}
