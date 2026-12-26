/*
 * start386.S - 32-bit kernel entry at 0x10000 and interrupt stubs
 *
 * Entered from boot.S in protected mode with flat selectors 0x08/0x10.
 */
        .code32

/* PORT386: a ring-3 IRET nulls DS/ES/FS/GS when they still hold the
 * DPL-0 kernel selector.  The next kernel entry would then #GP on the
 * first DS access (timer tick), and a faulting handler triple-faults
 * and resets a real 386.  Reload kernel data selectors on entry, and
 * give ring 3 the DPL-3 user data selector before returning. */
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
        .section .text.start, "ax"
        .globl _start
_start:
        cli
        cld
        movw    $0x10, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %fs
        movw    %ax, %gs
        movw    %ax, %ss
        movl    $boot_stack_top, %esp

        /* clear .bss */
        movl    $__bss_start, %edi
        movl    $__bss_end, %ecx
        subl    %edi, %ecx
        xorl    %eax, %eax
        rep stosb

        call    kernel_main
halt:   cli
        hlt
        jmp     halt

/* ---- exception stubs -------------------------------------------------
 * Exceptions without an error code push a dummy 0 so the frame is uniform.
 */
.macro EXC_NOERR n
        .globl exc_stub_\n
exc_stub_\n:
        pushl   $0
        pushl   $\n
        jmp     exc_common
.endm
.macro EXC_ERR n
        .globl exc_stub_\n
exc_stub_\n:
        pushl   $\n
        jmp     exc_common
.endm

        .text
EXC_NOERR 0
EXC_NOERR 1
EXC_NOERR 2
EXC_NOERR 3
EXC_NOERR 4
EXC_NOERR 5
EXC_NOERR 6
EXC_NOERR 7
EXC_ERR   8
EXC_NOERR 9
EXC_ERR   10
EXC_ERR   11
EXC_ERR   12
EXC_ERR   13
EXC_NOERR 15
EXC_NOERR 16
EXC_ERR   17
EXC_NOERR 18
EXC_NOERR 19

/* frame: vec, err, eip, cs, eflags [, esp, ss] */
exc_common:
        LOAD_KERN_DS
        pusha
        pushl   %esp
        call    exception_c
        addl    $4, %esp
        popa
        addl    $8, %esp
        LOAD_USER_DS
        iretl

/* page fault: error code is pushed by the CPU */
        .globl page_fault_entry
page_fault_entry:
        LOAD_KERN_DS
        pusha
        pushl   %esp
        call    page_fault_c
        addl    $4, %esp
        popa
        addl    $4, %esp                /* drop error code */
        LOAD_USER_DS
        iretl

/* ---- hardware interrupts --------------------------------------------- */
        .globl irq0_timer
irq0_timer:                             /* vector 0x20 */
        pusha
        incl    hz_200
        /* PORT386: mirror the 200 Hz counter at the TOS address 0x4BA so
         * programs can read it (through Supexec, page 0 is supervisor-only). */
        movl    hz_200, %eax
        movl    %eax, 0x4BA
        call    pc_mfp_tick             /* PORT386: software MFP timers A, B, D at 200 Hz */
        incl    frclock                 /* PORT386: stands in for the VBL counter */
        rolw    $1, timer_c_sieve
        /* PORT386: x86 rol does not update SF (68000 rol does set N), so test bit 15 */
        testw   $0x8000, timer_c_sieve
        jz      timer_done
        call    kb_timerc_int
        call    pc_sndirq               /* PORT386: Dosound player, 50 Hz */
        call    pc_env_tick             /* PORT386: YM envelope duration */
        movzwl  timer_ms, %eax
        pushl   %eax                    /* 386 cdecl slot */
        movl    etv_timer, %eax
        testl   %eax, %eax
        jz      1f
        call    *%eax
1:      addl    $4, %esp
        call    vbl_386                 /* PORT386: VBL queue (mouse cursor) at 50 Hz */
timer_done:
        /* PORT386: a full shadow compare/copy can take longer than one 200 Hz
         * tick once the host is busy or the screen has just changed.  Running
         * it on every tick then keeps IRQ0 pending and starves the foreground,
         * which is why an accessory form_alert() stopped after the box fill
         * and never drew its text.  Refresh at 25 Hz so the interrupted code
         * still runs between refreshes. */
        movl    hz_200, %eax
        andl    $7, %eax
        jnz     2f
        call    vga_refresh             /* PORT386: shadow buffer -> VGA mode 12h */
2:
        call    pc_serial_poll          /* PORT386: COM ports -> RS-232 input buffer */
        call    pc_floppy_timer         /* PORT386: floppy motor off after ~2 s idle */
        movb    $0x20, %al
        outb    %al, $0x20
        outb    %al, $0x80              /* PORT386: I/O delay after the EOI */
        popa
        LOAD_USER_DS
        iretl

        .globl irq1_keyboard_entry
irq1_keyboard_entry:                    /* vector 0x21 */
        pusha
        call    irq1_keyboard
        popa
        LOAD_USER_DS
        iretl

        .globl irq4_com1_entry
irq4_com1_entry:                        /* vector 0x24, COM1 serial mouse */
        pusha
        call    irq4_com1
        popa
        LOAD_USER_DS
        iretl

        .globl irq12_mouse_entry
irq12_mouse_entry:                      /* vector 0x2C */
        pusha
        call    irq12_mouse
        popa
        LOAD_USER_DS
        iretl

/* other IRQs: just acknowledge */
.macro IRQSTUB n
        .globl irq_stub_\n
irq_stub_\n:
        pushl   %eax
        movb    $0x20, %al
        .if \n >= 8
        outb    %al, $0xA0
        .endif
        outb    %al, $0x20
        popl    %eax
        LOAD_USER_DS
        iretl
.endm
IRQSTUB 2
IRQSTUB 3
IRQSTUB 4
IRQSTUB 5
IRQSTUB 6
IRQSTUB 7
IRQSTUB 8
IRQSTUB 9
IRQSTUB 10
IRQSTUB 11
IRQSTUB 13
IRQSTUB 14
IRQSTUB 15

        .globl exc_default
exc_default:                            /* spurious / unused vectors */
        LOAD_USER_DS
        iretl

        .bss
        .balign 16
boot_stack:
        .space  16384
        .globl boot_stack_top
boot_stack_top:
