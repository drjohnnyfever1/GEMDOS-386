/*
 * cmdasm386.S - 386 version of cli/cmdasm.S, the EmuCON2 startup.
 *
 * EmuCON2 is linked into the kernel, so like the desktop (deskstart386.S)
 * it is started in ring 0.  System calls use int $0x30 with the packed
 * 68000-style argument buffer on the stack.
 *
 * jmp_gemdos/jmp_bios/jmp_xbios are the same cdecl entry points as
 * trap1/trap13/trap14 in bind386.c, which repack the 32-bit cdecl
 * arguments into the packed buffer and issue int 0x30/0x31/0x32.
 */
        .code32
        .text
        .globl coma_start
coma_start:
        movl    4(%esp), %ebp           /* base page */
        movl    $clistack, %esp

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

        movl    0x2c(%ebp), %eax        /* p_env */
        movl    %eax, environment

        call    cmdmain

        pushw   $0
        int     $0x30                   /* Pterm0 */
        jmp     .

        .globl jmp_gemdos
jmp_gemdos:
        jmp     trap1
        .globl jmp_bios
jmp_bios:
        jmp     trap13
        .globl jmp_xbios
jmp_xbios:
        jmp     trap14

        .bss
        .balign 4
        .globl environment
environment:
        .long   0
        .space  16384                   /* 68000 EmuCON uses 4096 bytes */
clistack:
