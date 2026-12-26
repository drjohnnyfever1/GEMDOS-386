/*
 * deskstart386.S - 386 version of desk/deskstart.S, the desktop startup.
 * Same packed-argument system call convention as ui_start386.S.
 * The desktop is linked into the kernel, so it runs in ring 0.
 */
        .code32
        .text
        .globl deskstart
deskstart:
        movl    4(%esp), %ebp           /* base page */
        movl    $deskustack, %esp

        movl    0x0c(%ebp), %eax        /* p_tlen */
        addl    0x14(%ebp), %eax        /* p_dlen */
        addl    0x1c(%ebp), %eax        /* p_blen */
        addl    $0x100, %eax
        pushl   %eax
        pushl   %ebp
        pushw   $0
        pushw   $0x4a                   /* Mshrink */
        int     $0x30
        addl    $12, %esp

desk_restart:
        call    deskmain
        testw   %ax, %ax
        je      desk_restart

        pushw   $0
        int     $0x30                   /* Pterm0 */
        jmp     .

        .bss
        .balign 4
deskstackbottom:
        .space  16384                   /* 68000 desktop uses 2560 bytes */
deskustack:
