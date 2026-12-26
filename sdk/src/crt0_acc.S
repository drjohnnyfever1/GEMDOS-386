/*
 * crt0_acc.S - startup for a GEMDOS 386 desk accessory (.ACC).
 *
 * The AES loads an accessory with Pexec(3) and shrinks it to the size of
 * the program image (text + data + bss + basepage), so the initial stack
 * at the top of the TPA sits right above the bss.  An accessory therefore
 * does not call Mshrink() (unlike a .PRG), and this startup switches to a
 * private stack (_acc_stack, default 16 KB) in the accessory's own bss
 * before calling the C startup.
 *
 * On entry the accessory is in ring 3 (CS 0x1B) and the BASEPAGE pointer
 * is at 4(%esp), as for a .PRG.  _crt0_start() (libc) builds argc/argv and
 * environ, initialises stdio and calls main(argc, argv).  main() of an
 * accessory normally never returns; if it does, exit() ends it with
 * Pterm(return value).
 */
        .code32
        .text
        .globl _start
_start:
        movl    4(%esp), %ebx           /* basepage */
        movl    $_acc_stack_top, %esp
        andl    $-16, %esp
        movl    $__bss_end, %ecx
        subl    $__data_end, %ecx
        movl    $__data_end, %edi
        xorl    %eax, %eax
        cld
        rep stosb
        movl    %ebx, _basepage
        movl    %ebx, basepage
        movl    $0, _shrink_res         /* no Mshrink for an accessory */
        pushl   _basepage
        call    _crt0_start
3:      jmp     3b

        .bss
        .balign 16
        .globl  _acc_stack
_acc_stack:
        .space  16384
        .globl  _acc_stack_top
_acc_stack_top:
        .balign 4
        .globl  _basepage
_basepage:
        .long   0
        .globl  basepage
basepage:
        .long   0
        .globl  _shrink_res
_shrink_res:
        .long   0
