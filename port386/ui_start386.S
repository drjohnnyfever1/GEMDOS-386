/*
 * ui_start386.S - AES startup for the 386.
 *
 * Differs from the 68000: on the 386 the stack used in ring 0 must be
 * supervisor memory, so aes_restart does not switch back to gemusp.
 * System calls use int $0x30 with the packed argument buffer on the stack.
 */
        .code32
        .text
        .globl ui_start
ui_start:
        movl    4(%esp), %ebp           /* base page */
        movl    $gemusp_top, %esp

        leal    0x80(%ebp), %eax
        movl    %eax, ad_stail

        /* Mshrink(0, basepage, text + data + bss + 256) */
        movl    0x0c(%ebp), %eax
        addl    0x14(%ebp), %eax
        addl    0x1c(%ebp), %eax
        addl    $0x100, %eax
        pushl   %eax                    /* long at word index 4 */
        pushl   %ebp                    /* long at word index 2 */
        pushw   $0                      /* word at word index 1 */
        pushw   $0x4a                   /* function */
        int     $0x30
        addl    $12, %esp

        /* Super(0): enter ring 0. Returns 0, passed back later. */
        pushl   $0
        pushw   $0x20
        int     $0x30
        addl    $6, %esp
        movl    %eax, old_gem_ssp

        movl    0x2c(%ebp), %eax
        movl    %eax, save_ad_envrn

aes_restart:
        /* stay on the current ring 0 stack */
        movl    save_ad_envrn, %eax
        movl    %eax, ad_envrn

        call    size_theglo
        pushl   %eax
        pushl   $D
        call    bzero_nobuiltin
        addl    $8, %esp

        movl    $just_rts, drwaddr

        call    init_p0_stkptr          /* returns the UDA supervisor stack offset */
        leal    D(%eax), %esp
        call    gem_main

        cmpw    $0, gl_changerez
        jne     aes_restart

        pushl   old_gem_ssp             /* 0: back to ring 3, same stack */
        pushw   $0x20
        int     $0x30
        addl    $6, %esp

        pushw   $0
        int     $0x30                   /* Pterm0 */

        .bss
        .balign 4
old_gem_ssp:    .long 0
/* 68000 GEM uses 256 bytes here, but 386 C code (gem_main and what it
 * calls before switching to the process 0 stack) needs much more; with
 * 256 bytes the stack ran down into the BIOS vectors below gemusp. */
gemusp:         .space 16384
gemusp_top:
save_ad_envrn:  .long 0
