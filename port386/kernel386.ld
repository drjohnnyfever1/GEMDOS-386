OUTPUT_FORMAT(elf32-i386)
ENTRY(_start)
SECTIONS
{
    . = 0x100000;   /* above the VGA/ROM hole; boot.S copies it up from 0x10000 */
    __kernel_start = .;
    .text : {
        *(.text.start)
        *(.text*)
    }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .lineavars : { *(.lineavars) }
    . = ALIGN(4096);
    __bss_start = .;
    .bss : {
        *(.bss*)
        *(COMMON)
    }
    . = ALIGN(4096);
    __bss_end = .;
    __kernel_end = .;
    _etext = __kernel_start;
    _end_os_stram = __kernel_end;
    _ebss = __bss_end;
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
