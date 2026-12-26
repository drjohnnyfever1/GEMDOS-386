/*
 * entry386.S - GEMDOS (int 0x30), BIOS (int 0x31), XBIOS (int 0x32) entries,
 *              gouser()/termuser() return paths and Super().
 *
 * Convention for system calls: the packed argument buffer (16-bit words,
 * function number first, as on the 68000) is on the caller's stack, and
 * the caller stack pointer at the interrupt points to it.  User bindings
 * build that buffer (see bind386.c).
 *
 * save area layout: see struct proc_save in port386.h.
 */
        .code32

.macro LOAD_KERN_DS
        pushl   %eax
        movw    $0x10, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %fs
        movw    %ax, %gs
        popl    %eax
.endm
.macro LOAD_USER_DS
        pushl   %eax
        movw    $0x23, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %fs
        movw    %ax, %gs
        popl    %eax
.endm
        .equ KERN_CS, 0x08
        .equ KERN_DS, 0x10
        .equ USER_CS, 0x1B
        .equ USER_DS, 0x23
        .text

/* Save the interrupted state into the save area of the current process.
 * On entry the CPU frame is on the stack:
 *   ring 3 caller: eip cs eflags esp ss
 *   ring 0 caller: eip cs eflags
 * Clobbers nothing on return except that it leaves esi = save area and
 * leaves the saved registers on the stack (removed by the caller later).
 */

/* =============== GEMDOS int 0x30 ===================================== */
        .globl gemdos_int30
gemdos_int30:
        LOAD_KERN_DS
        incl    gemdos_depth
        pusha                           /* edi..eax, 32 bytes */
        movl    %esp, %ebp              /* ebp -> pusha block */

        movl    run, %ebx
        pushl   %ebx
        call    save_for
        addl    $4, %esp
        movl    %eax, %esi

        /* copy pusha block: edi esi ebp esp_orig ebx edx ecx eax */
        movl    0(%ebp), %eax
        movl    %eax, 0(%esi)
        movl    4(%ebp), %eax
        movl    %eax, 4(%esi)
        movl    8(%ebp), %eax
        movl    %eax, 8(%esi)
        movl    16(%ebp), %eax
        movl    %eax, 16(%esi)
        movl    20(%ebp), %eax
        movl    %eax, 20(%esi)
        movl    24(%ebp), %eax
        movl    %eax, 24(%esi)
        movl    28(%ebp), %eax
        movl    %eax, 28(%esi)

        movl    32(%ebp), %eax
        movl    %eax, 32(%esi)          /* eip */
        movl    36(%ebp), %eax
        movl    %eax, 36(%esi)          /* cs */
        movl    40(%ebp), %eax
        movl    %eax, 40(%esi)          /* eflags */

        movl    36(%ebp), %eax
        andl    $3, %eax
        jz      gd_from_ring0
        /* ring 3 caller */
        movl    44(%ebp), %eax
        movl    %eax, 44(%esi)          /* user esp -> packed args */
        movl    48(%ebp), %eax
        movl    %eax, 48(%esi)          /* user ss */
        movl    $1, 52(%esi)
        movl    $0, 56(%esi)
        jmp     gd_saved
gd_from_ring0:
        /* ring 0 caller: either the kernel, or a program that used Super().
         * Keep ring3/in_ring0 from the previous call of this process. */
        leal    44(%ebp), %eax          /* caller's esp = frame end */
        movl    %eax, 44(%esi)
        movl    $KERN_DS, 48(%esi)
gd_saved:
        /* record the caller's CS/CPL and eip of calls that come from ring 3 */
        movl    36(%esi), %eax
        testl   $3, %eax
        jz      gd_not_r3
        incl    r3_calls
        movl    %eax, r3_last_cs
        movl    32(%esi), %eax
        movl    %eax, r3_last_eip
gd_not_r3:
        movl    %esi, cur_save
        movl    44(%esi), %ebx          /* packed argument buffer */
        movl    %ebx, cur_args

        movzwl  (%ebx), %eax            /* function number */
        cmpl    $0x20, %eax
        je      gd_super

        pushl   %ebx
        call    osif
        addl    $4, %esp
        /* fall through: result in eax */

        .globl gouser
gouser:
        movl    run, %ebx
        pushl   %eax
        pushl   %ebx
        call    save_for
        addl    $4, %esp
        movl    %eax, %esi
        popl    %eax
        movl    %eax, 28(%esi)          /* result in saved eax */
        jmp     gouser_build

        .globl termuser
termuser:
        /* restore the parent's x87 state saved when the child was started */
        pushl   %eax
        call    fpu_on_terminate
        popl    %eax
        movl    run, %ebx
        pushl   %ebx
        call    save_for
        addl    $4, %esp
        movl    %eax, %esi
        movl    0x68(%ebx), %eax        /* p_dreg[0], exit code stored by xterm() */
        movl    %eax, 28(%esi)

        .globl gouser_build
gouser_build:
        cmpl    $0, 56(%esi)            /* in_ring0, set by Super() */
        jne     gouser_ring0
        cmpl    $0, 52(%esi)            /* ring3 caller? */
        je      gouser_ring0

        pushl   48(%esi)                /* ss */
        pushl   44(%esi)                /* user esp */
        pushl   40(%esi)                /* eflags */
        pushl   36(%esi)                /* cs */
        pushl   32(%esi)                /* eip */
        jmp     gouser_regs

gouser_ring0:
        movl    44(%esi), %esp          /* continue on the program's own stack */
        pushl   40(%esi)
        pushl   $KERN_CS
        pushl   32(%esi)

gouser_regs:
        cmpl    $0, gemdos_depth
        je      9f
        decl    gemdos_depth
9:
        movl    %esi, restore_area
        movl    0(%esi), %edi
        movl    8(%esi), %ebp
        movl    16(%esi), %ebx
        movl    20(%esi), %edx
        movl    24(%esi), %ecx
        movl    28(%esi), %eax
        movl    restore_area, %esi
        movl    4(%esi), %esi
        LOAD_USER_DS
        iretl

/* =============== Super(), function 0x20 ===============================
 * ebx = packed args: word fn, long argument.
 *
 *  - inquiry (arg == 1): 0 in ring 3 / user state, -1 in supervisor state
 *  - from ring 3: move to ring 0 and return 0 (so that the later
 *    Super(old) with old == 0 means "back to ring 3, keep the stack")
 *  - from ring 0, arg == 0, program previously moved up by Super():
 *    return to ring 3 keeping the current stack
 *  - from ring 0, other arg: use arg as the new stack (like setting ssp)
 */
gd_super:
        movl    %ebx, %edi
        movl    2(%edi), %eax           /* argument (may be unaligned) */
        movl    cur_save, %esi

        cmpl    $1, %eax
        je      gd_super_inq

        /* PORT386: decide by the CPL of this call, not by the ring3 flag, which
         * stays set while a ring 3 program runs in supervisor mode after Super(). */
        testl   $3, 36(%esi)
        jz      gd_super_from_r0
        /* ring 3 -> ring 0 */
        movl    $1, 56(%esi)
        testl   %eax, %eax
        jz      gd_super_done
        movl    %eax, 44(%esi)          /* caller supplied a supervisor stack */
        jmp     gd_super_done

gd_super_from_r0:
        testl   %eax, %eax
        jnz     gd_super_setstack
        cmpl    $0, 56(%esi)
        je      gd_super_done           /* plain ring 0 caller: stay */
        movl    $0, 56(%esi)            /* back to ring 3, same stack */
        /* PORT386: the Super(old) call was made from ring 0, so the saved CS/SS
         * are the kernel selectors; restore the user selectors for the iret. */
        movl    $USER_CS, 36(%esi)
        movl    $USER_DS, 48(%esi)
        jmp     gd_super_done
gd_super_setstack:
        movl    %eax, 44(%esi)
        jmp     gd_super_done

gd_super_inq:
        cmpl    $0, 52(%esi)
        je      gd_super_inq_sup
        cmpl    $0, 56(%esi)
        jne     gd_super_inq_sup
        xorl    %eax, %eax              /* user state */
        movl    %eax, 28(%esi)
        jmp     gouser_build
gd_super_inq_sup:
        movl    $-1, %eax
        movl    %eax, 28(%esi)
        jmp     gouser_build

gd_super_done:
        xorl    %eax, %eax
        movl    cur_save, %esi
        movl    %eax, 28(%esi)
        jmp     gouser_build

/* =============== BIOS int 0x31 / XBIOS int 0x32 ====================== */
/*
 * These calls do not switch GEMDOS processes, so they save the caller
 * state on the stack and return with iret directly.
 */
        .globl bios_int31
bios_int31:
        LOAD_KERN_DS
        pusha
        movl    $0, %eax                /* 0 = BIOS */
        jmp     bx_common
        .globl xbios_int32
xbios_int32:
        LOAD_KERN_DS
        pusha
        movl    $1, %eax                /* 1 = XBIOS */
bx_common:
        movl    %esp, %ebp
        movl    36(%ebp), %ecx
        andl    $3, %ecx
        jz      bx_r0
        movl    44(%ebp), %ebx          /* user esp */
        jmp     bx_call
bx_r0:
        leal    44(%ebp), %ebx
bx_call:
        pushl   %ebx                    /* packed args */
        pushl   %eax                    /* which */
        call    biosxbios_dispatch
        addl    $8, %esp
        movl    %eax, 28(%ebp)          /* result into saved eax */
        popa
        LOAD_USER_DS
        iretl

        .data
        .globl cur_save
        .globl gemdos_depth
gemdos_depth:   .long 0
cur_save:       .long 0
        .globl cur_args
cur_args:       .long 0
        .globl r3_calls
        .globl r3_last_cs
        .globl r3_last_eip
r3_calls:       .long 0
r3_last_cs:     .long 0
r3_last_eip:    .long 0
restore_area:   .long 0
