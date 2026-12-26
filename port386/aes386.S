/*
 * aes386.S - GEM (AES/VDI) entry on int 0x33, AES process switching.
 *
 * Calling convention chosen for the 386: eax = 0xC8 (AES) or 0xC9 (VDI),
 * edx = pointer to the parameter block.  Other values in eax return
 * immediately (the 68000 chained to the old trap #2 handler instead).
 *
 * The interrupt arrives on the kernel stack (TSS.esp0).  The register
 * frame and the iret frame are copied onto the AES supervisor stack of
 * the running process, and the call runs there, so a later interrupt or
 * another process can reuse the kernel stack without destroying a
 * waiting process's frame.
 *
 * UDA offsets (aes/asmstruct.h):
 *   0x3C UDA_SPSUPER, 0x40 UDA_SPUSER, 0x44 UDA_OLDSPSUPER
 * AESPD offset 0x08 PD_UDA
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
        .globl gem_int33
/*
 * Selector in eax (compared as a word, like the 68000):
 *   0        Pterm0 (GEMDOS compatibility, bdos_trap2 in rwa.S)
 *   200, 201 AES / VDI-through-AES
 *   115      VDI call (0x73)
 *   -1       return the VDI dispatcher address in eax
 *   -2       GDOS query: leave eax unchanged
 *   other    leave eax unchanged
 * edx = parameter block pointer.
 */
gem_int33:
        LOAD_KERN_DS
        cmpw    $0, %ax
        je      gem_pterm0
        cmpw    $0xC8, %ax
        je      gem_aes
        cmpw    $0xC9, %ax
        je      gem_aes
        cmpw    $0x73, %ax
        je      gem_vdi
        cmpw    $0xffff, %ax
        je      gem_query
        LOAD_USER_DS
        iretl

gem_pterm0:
        pushl   $0
        call    xterm                   /* Pterm(0), does not return */
        LOAD_USER_DS
        iretl

gem_query:
        movl    $GSX_ENTRY, %eax
        LOAD_USER_DS
        iretl

/* VDI: run GSX_ENTRY on the kernel stack.  The 68000 passed the
 * parameter block in d1; on the 386 it is in edx. */
gem_vdi:
        pusha
        pushl   %edx
        call    gsx_entry_386
        addl    $4, %esp
        popa
        LOAD_USER_DS
        iretl

gem_aes:
        pusha                           /* edi esi ebp esp ebx edx ecx eax */
        movl    %esp, %ebp

        /* locate the caller's stack pointer (top of the packed frame) */
        movl    36(%ebp), %ecx
        andl    $3, %ecx
        jz      gem_from_r0
        movl    44(%ebp), %ebx          /* user esp */
        movl    $52, %ecx               /* frame size on kernel stack */
        jmp     gem_have_usp
gem_from_r0:
        leal    44(%ebp), %ebx
        movl    $40, %ecx
gem_have_usp:
        /* PORT386: before the AES has started (AUTO folder programs) rlr is 0
         * or -1 and there is no AES process. Return -1 instead of faulting. */
        movl    rlr, %edi
        testl   %edi, %edi
        jz      gem_aes_noproc
        cmpl    $-1, %edi
        je      gem_aes_noproc
        movl    0x08(%edi), %edi        /* UDA */
        movl    %ebx, 0x40(%edi)        /* UDA_SPUSER */
        movl    %esp, 0x44(%edi)        /* UDA_OLDSPSUPER: kernel stack frame */

        movl    0x3C(%edi), %esi        /* AES supervisor stack top */
        subl    %ecx, %esi
        /* copy ecx bytes from ebp to esi */
        pushl   %ecx
        pushl   %edi
        movl    %ebp, %edi
1:      movb    (%edi), %al
        movb    %al, (%esi)
        incl    %edi
        incl    %esi
        decl    %ecx
        jnz     1b
        popl    %edi
        popl    %ecx
        subl    %ecx, %esi              /* esi = copied frame base */

        movl    %esi, %esp              /* now on the AES process stack */
        movl    %esp, %ebp

        /* PORT386: the copied interrupt frame sits below the AES stack top
         * (u_spsuper).  Remember that top and point u_spsuper below the frame
         * so a nested AES call cannot overwrite it.  The top is restored when
         * this call returns; otherwise every AES call leaks the frame and the
         * desktop's rsrc_obfix loop runs the stack down into the UDA. */
        movl    0x3C(%edi), %eax        /* stack top before this call */
        pushl   %eax
        movl    %esp, 0x3C(%edi)

        sti
        pushl   20(%ebp)                /* saved edx: parameter block */
        pushl   28(%ebp)                /* saved eax: opcode */
        call    super                   /* AES supervisor entry */
        addl    $8, %esp
        cli
        movl    %eax, 28(%ebp)          /* result */

        /* the running AES process may have changed (dsptch), reload rlr */
        movl    rlr, %edi
        movl    0x08(%edi), %edi
        popl    %eax                    /* PORT386: AES stack top before this call */
        movl    %eax, 0x3C(%edi)

        /* go back to the kernel stack frame */
        movl    0x44(%edi), %ebx
        /* copy result eax from AES copy to kernel frame */
        movl    28(%ebp), %eax
        movl    %eax, 28(%ebx)
        movl    %ebx, %esp
        movl    0x40(%edi), %eax
        /* restore user stack pointer into the iret frame if ring 3 */
        movl    36(%esp), %ecx
        andl    $3, %ecx
        jz      gem_ret_regs
        movl    %eax, 44(%esp)
        jmp     gem_ret_regs            /* PORT386: do not fall into the no-process return */
gem_aes_noproc:
        /* write -1 to int_out[0] (int_out pointer at pb+12); appl_init returns int_out[0] */
        movl    20(%esp), %edx          /* saved edx: parameter block */
        testl   %edx, %edx
        jz      1f
        movl    12(%edx), %edx
        testl   %edx, %edx
        jz      1f
        movw    $-1, (%edx)
1:      popa
        movl    $-1, %eax
        LOAD_USER_DS
        iretl

gem_ret_regs:
        /* restore registers except eax (result) from the frame; the
         * 68000 restored d1-d7/a0-a6 from the user stack copy.  Here the
         * registers are kept as saved on entry, which is equivalent for
         * caller-saved registers only if the AES does not change them;
         * AES calls return their result in eax, other registers are
         * preserved by the C compiler except ecx/edx. */
        popa
        LOAD_USER_DS
        iretl

/* ================= AES dispatcher support ============================ */
/*
 * dsptch(): if not already dispatching, save the C context of the
 * running AES process in its UDA and jump to disp().
 * UDA_REGS holds the 386 registers:
 *   0x00 ebx 0x04 esi 0x08 edi 0x0C ebp 0x10 eflags ...
 */
        .globl dsptch
dsptch:
        cmpb    $0, indisp
        je      savestate
        ret
savestate:
        incb    indisp
        /* save the x87 state of the AES process being switched out */
        pushl   %eax
        pushl   %ecx
        pushl   %edx
        movl    rlr, %eax
        pushl   0x08(%eax)
        call    fpu_aes_save
        addl    $4, %esp
        popl    %edx
        popl    %ecx
        popl    %eax
        pushfl
        cli
        movl    rlr, %eax
        movl    0x08(%eax), %eax
        movl    %ebx, 0x00(%eax)
        movl    %esi, 0x04(%eax)
        movl    %edi, 0x08(%eax)
        movl    %ebp, 0x0C(%eax)
        popl    %ebx
        movl    %ebx, 0x10(%eax)        /* eflags */
        /* return address is on the stack: save esp including it */
        movl    %esp, 0x3C(%eax)        /* UDA_SPSUPER */
        movl    0x10(%eax), %ebx
        pushl   %ebx
        popfl
        movl    $gemasm_stack_top, %esp
        jmp     disp

/* switchto(UDA *puda): restore context and return into it */
        .globl switchto
switchto:
        movl    4(%esp), %eax
        cli
        /* restore the x87 state of the AES process being switched in */
        pushl   %eax
        pushl   %ecx
        pushl   %edx
        pushl   %eax
        call    fpu_aes_restore
        addl    $4, %esp
        popl    %edx
        popl    %ecx
        popl    %eax
        movl    0x00(%eax), %ebx
        movl    0x04(%eax), %esi
        movl    0x08(%eax), %edi
        movl    0x0C(%eax), %ebp
        movl    0x3C(%eax), %esp
        pushl   0x10(%eax)
        movb    $0, indisp
        popfl
        ret

/* psetup(PD *p, PFVOID codevalue): push codevalue on the process stack */
        .globl psetup
psetup:
        pushfl
        cli
        /* a newly set up AES process starts with a clean x87 state */
        pushl   %eax
        pushl   %ecx
        pushl   %edx
        pushl   20(%esp)        /* PD argument (3 pushes + return address) */
        call    fpu_aes_new
        addl    $4, %esp
        popl    %edx
        popl    %ecx
        popl    %eax
        movl    8(%esp), %eax           /* PD */
        movl    12(%esp), %edx          /* code */
        movl    0x08(%eax), %eax        /* UDA */
        movl    0x3C(%eax), %ecx
        subl    $4, %ecx
        movl    %edx, (%ecx)
        movl    %ecx, 0x3C(%eax)
        /* A new process has never saved its flags, so u_regs[4] is 0.
         * switchto() restores it with popfl; 0 would clear IF and the
         * process would run with interrupts disabled.  Start it with
         * interrupts enabled (and the reserved bit 1 set). */
        movl    $0x00000202, 0x10(%eax)
        popfl
        ret

/*
 * gotopgm(): start the accessory at the top of the ready list in ring 3.
 * eax receives the basepage (the 68000 passed it in a0).
 */
        .globl gotopgm
gotopgm:
        movl    rlr, %eax
        movl    0x08(%eax), %edx
        movl    %esp, %ecx
        subl    $64, %ecx               /* room for later trap frames */
        movl    %ecx, 0x3C(%edx)
        movl    0x18(%eax), %ebx        /* PD_LDADDR: basepage */
        movl    0x08(%ebx), %ecx        /* p_tbase */
        pushl   $USER_DS
        movl    0x04(%ebx), %edx        /* p_hitpa */
        subl    $4, %edx
        movl    %ebx, (%edx)            /* basepage at 4(esp) on entry */
        subl    $4, %edx
        movl    $0, (%edx)              /* dummy return address */
        pushl   %edx
        pushfl
        popl    %edx
        orl     $0x200, %edx
        pushl   %edx
        pushl   $USER_CS
        pushl   %ecx
        movl    %ebx, %eax
        LOAD_USER_DS
        iretl

        .bss
        .balign 16
gemasm_stack:
        .space  0x800
gemasm_stack_top:
