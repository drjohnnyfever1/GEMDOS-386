/* asmhello.S - pure assembly GEMDOS 386 program.
 *
 * Built with ASM_ONLY = 1, so there is no crt0 and no C library.
 * The program starts at _start, reads its basepage, shrinks its TPA,
 * prints a greeting and the GEMDOS version, and exits with Pterm(0).
 */
#include <gemdos386.inc>

        .code32

/* The loader jumps to the first byte of the text, so _start lives in
 * .text._start, which tools/prg.ld places before everything else. */
        .section .text._start,"ax",@progbits
        .globl  _start
_start:
        movl    4(%esp), %ebx           /* basepage */

        /* Keep the program image (basepage + text + data + bss) plus a
         * small stack, and give the rest of the TPA back. */
        movl    P_TLEN(%ebx), %eax
        addl    P_DLEN(%ebx), %eax
        addl    P_BLEN(%ebx), %eax
        addl    $0x100, %eax            /* basepage */
        addl    $4096, %eax             /* stack kept above the image */
        leal    (%ebx,%eax), %ecx       /* top of the retained area */
        andl    $-16, %ecx
        cmpl    %esp, %ecx
        jae     1f                      /* never move the stack up */
        movl    %ecx, %esp
1:      movl    %ebx, basepage
        movl    %eax, kept_size
        Mshrink %ebx, %eax
        movl    %eax, shrink_res

        Cconws  $msg_hello
        Cconws  $msg_base
        movl    basepage, %eax
        call    print_hex32
        Cconws  $msg_crlf

        Cconws  $msg_kept
        movl    kept_size, %eax
        call    print_hex32
        Cconws  $msg_shrink
        movl    shrink_res, %eax
        call    print_hex32
        Cconws  $msg_crlf

        Sversion
        movzwl  %ax, %eax
        movl    %eax, %esi
        Cconws  $msg_ver
        movl    %esi, %eax
        call    print_hex16
        Cconws  $msg_crlf

        Cconws  $msg_bye
        Pterm   $0
2:      jmp     2b                      /* not reached */

/* print_hex32 / print_hex16: print %eax in hexadecimal through Cconout. */
        .text
print_hex32:
        pushl   %ebx
        pushl   %ecx
        movl    %eax, %ebx
        movl    $8, %ecx
        jmp     print_hex_loop

print_hex16:
        pushl   %ebx
        pushl   %ecx
        movl    %eax, %ebx
        shll    $16, %ebx
        movl    $4, %ecx

print_hex_loop:
        roll    $4, %ebx
        movl    %ebx, %eax
        andl    $0x0f, %eax
        movzbl  hexdig(%eax), %eax
        pushl   %ecx
        Cconout %ax
        popl    %ecx
        decl    %ecx
        jnz     print_hex_loop
        popl    %ecx
        popl    %ebx
        ret

        .section .rodata
hexdig:         .ascii  "0123456789ABCDEF"
msg_hello:      .asciz  "Hello from a pure assembly GEMDOS 386 program!\r\n"
msg_base:       .asciz  "Basepage at 0x"
msg_kept:       .asciz  "TPA kept: 0x"
msg_shrink:     .asciz  " bytes, Mshrink result 0x"
msg_ver:        .asciz  "GEMDOS version 0x"
msg_bye:        .asciz  "Exiting with Pterm(0).\r\n"
msg_crlf:       .asciz  "\r\n"

        .bss
        .balign 4
basepage:       .long   0
kept_size:      .long   0
shrink_res:     .long   0
