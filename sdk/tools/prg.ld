/* prg.ld - link a GEMDOS 386 program at address 0.
 * Text and read-only data come first, then writable data, then bss.
 * Link with --emit-relocs so tools/mkprg.py can build the relocation table.
 */
OUTPUT_FORMAT("elf32-i386")
OUTPUT_ARCH(i386)
ENTRY(_start)

SECTIONS
{
  . = 0;
  .text : {
    KEEP(*(.text._start))
    *(.text .text.*)
  }
  .rodata : {
    *(.rodata .rodata.*)
  }
  . = ALIGN(4);
  .data : {
    *(.data .data.*)
  }
  . = ALIGN(4);
  __data_end = .;
  .bss : {
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(4);
  }
  __bss_end = .;

  /DISCARD/ : {
    *(.eh_frame)
    *(.eh_frame.*)
    *(.comment)
    *(.note.*)
    *(.note.GNU-stack)
  }
}
