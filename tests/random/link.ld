/* Random programs (difftest.py). The addresses have to match
   configs/layout.yaml. Nothing is below 0x8000: Spike has its debug module and
   boot ROM there. */

ENTRY(_start)

MEMORY
{
  ROM (rx) : ORIGIN = 0x00008000, LENGTH = 0x000f8000
  RAM (rw) : ORIGIN = 0x00100000, LENGTH = 0x00100000
}

PHDRS
{
  text PT_LOAD FLAGS(5);
  rodata PT_LOAD FLAGS(4);
  data PT_LOAD FLAGS(6);
}

/* Data memory of the generated code, then the registers after every pass
   (3 times, as in difftest.py), stored by start.S */
__data_start = 0x00110000;
__state = __data_start + 0x1000;
__state_end = __state + 3 * 528;
/* Where start.S stores the registers next (not part of the checksum) */
__next_state = 0x00118000;

SECTIONS
{
  .text.init 0x8000 : { *(.text.init) } > ROM : text
  .snippy.text.rx 0x10000 : { KEEP(*(.snippy.text.rx)) } > ROM : text
  .snippy.ro.r 0x70000 : { KEEP(*(.snippy.ro.r)) } > ROM : rodata
  .snippy.data.rw 0x00110000 (NOLOAD) : { KEEP(*(.snippy.data.rw)) } > RAM : data
  .snippy.stack.rw 0x00120000 (NOLOAD) : { KEEP(*(.snippy.stack.rw)) } > RAM : data
}

/* Spike looks for these symbols (Mach-V has the device at a fixed address) */
tohost = 0x80000000;
fromhost = 0x80000040;
