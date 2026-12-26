/*
 * crt0.S - startup for a GEMDOS 386 .PRG.
 *
 * On entry the program is in ring 3 (CS 0x1B, DS/SS 0x23) and the
 * BASEPAGE pointer is at 4(%esp), as on Atari TOS (4(sp)).
 *
 * The stack starts at the top of the TPA, so the startup Mshrink() keeps
 * the program image plus _stksize bytes of stack and then moves esp down
 * into that retained area.  Memory above it can then be reused by
 * Malloc() without overwriting the stack.
 *
 * After that the bss is cleared (the GEMDOS loader already zeroes it; this
 * keeps the C startup safe regardless) and _crt0_start(basepage) in the
 * libc builds argc/argv and environ, initialises stdio, calls
 * main(argc, argv) and terminates with exit().
 */
        .code32
        .text
        .globl _start
_start:
        movl    4(%esp), %ebx           /* basepage */
        movl    0x0c(%ebx), %eax        /* p_tlen */
        addl    0x14(%ebx), %eax        /* p_dlen */
        addl    0x1c(%ebx), %eax        /* p_blen */
        addl    $0x100, %eax            /* basepage */
        movl    _stksize, %edx
        cmpl    $1024, %edx
        jae     1f
        movl    $1024, %edx             /* minimum stack */
1:      addl    %edx, %eax
        leal    (%ebx,%eax), %ecx       /* top of the retained area */
        andl    $-16, %ecx
        cmpl    %esp, %ecx
        jae     2f                      /* never move the stack up */
        movl    %ecx, %esp
2:      pushl   %eax                    /* new size */
        pushl   %ebx                    /* block = basepage */
        pushw   $0                      /* dummy word */
        pushw   $0x4a                   /* Mshrink */
        int     $0x30
        addl    $12, %esp
        movl    %eax, %esi              /* save Mshrink result across bss clear */
        /* clear bss: [__data_end, __bss_end) */
        movl    $__bss_end, %ecx
        subl    $__data_end, %ecx
        movl    $__data_end, %edi
        xorl    %eax, %eax
        cld
        rep stosb
        movl    %ebx, _basepage
        movl    %ebx, basepage
        movl    %esi, _shrink_res
        pushl   _basepage
        call    _crt0_start
3:      jmp     3b

        .data
        .weak   _stksize
        .globl  _stksize
        .balign 4
_stksize:
        .long   32768

        .bss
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
