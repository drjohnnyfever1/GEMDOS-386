/*
 * fault386.c - page fault handler and other exceptions
 *
 * Delivered behaviour:
 *  - page fault from ring 3 (see deliver_buserr below): if the bus error handler stored at address
 *    0x08 (Atari vector 2, set with Setexc) is nonzero and differs from
 *    default_buserr, call it with the fault address (CR2).  A nonzero
 *    return retries the faulting instruction; zero ends the program with
 *    xterm(-1).  If no handler is installed, the program is ended.
 *  - page fault in ring 0: dopanic().
 *  - other exceptions from ring 3 end the program; in ring 0 they panic.
 *
 * Called from start386.S with a pointer to the pusha block.  Above it:
 *   exceptions:   vector, error, eip, cs, eflags [, esp, ss]
 *   page fault:   error, eip, cs, eflags [, esp, ss]
 */
#include "port386.h"

extern void xterm(WORD rc);
extern void default_buserr(void);
extern ULONG probe_active;
extern void check_read_recover(void);
extern void dopanic(const char *fmt, ...) __attribute__((noreturn));

#define VEC_BUSERR_ADDR  ((volatile ULONG *)8)

/* offsets from the pusha block */
static ULONG *frame_eip(ULONG *p, int vec_words) { return p + 8 + vec_words; }
static ULONG *frame_cs(ULONG *p, int vec_words)  { return p + 9 + vec_words; }

void kill_current_program(void)
{
    xterm((UWORD)-1);          /* does not return: ends in termuser() */
    for (;;)
        __asm__ volatile ("cli; hlt");
}

static void halt_kernel(const char *what, ULONG a, ULONG b, ULONG c)
{
    vga_puts("\nkernel ");
    vga_puts(what);
    vga_puts(" ");
    vga_puthex(a);
    vga_puts(" ");
    vga_puthex(b);
    vga_puts(" ");
    vga_puthex(c);
    vga_puts("\n");
    for (;;)
        __asm__ volatile ("cli; hlt");
}

/* returns handler to enter, or 0 to iret unchanged */
/*
 * PORT386: deliver a 68000-style bus error frame to a ring 3 handler.
 *
 * User stack on entry to the handler (low to high):
 *   +0   LONG  return address of a trampoline written on the user stack
 *   +4   WORD  status (function code; bit 4 set for a read, clear for write)
 *   +6   LONG  access address (CR2)
 *   +10  WORD  instruction register (0)
 *   +12  WORD  status register (low 16 bits of EFLAGS)
 *   +14  LONG  program counter (the faulting EIP; the handler may change it)
 *   +18  LONG  original user ESP
 *   +22  trampoline: mov 0xa(%esp),%eax; mov 0xe(%esp),%esp; jmp *%eax
 *
 * A 386 handler returns with RET, which enters the trampoline; it resumes
 * at the saved PC (possibly changed by the handler) with the original ESP.
 * If the cause is not removed the instruction faults again.
 */
static void put16(UBYTE *p, UWORD v) { p[0] = (UBYTE)v; p[1] = (UBYTE)(v >> 8); }
static void put32(UBYTE *p, ULONG v) { p[0] = (UBYTE)v; p[1] = (UBYTE)(v >> 8); p[2] = (UBYTE)(v >> 16); p[3] = (UBYTE)(v >> 24); }

static const UBYTE trampoline[] = {
    0x8b, 0x44, 0x24, 0x0a,     /* mov 0xa(%esp), %eax */
    0x8b, 0x64, 0x24, 0x0e,     /* mov 0xe(%esp), %esp */
    0xff, 0xe0                  /* jmp *%eax */
};

static int deliver_buserr(ULONG *p, ULONG handler, ULONG cr2, ULONG error)
{
    ULONG uesp = p[12];
    ULONG eip = p[9];
    ULONG eflags = p[11];
    ULONG top;
    UBYTE *f;
    int i;

    if (uesp < 64)
        return 0;
    top = (uesp - 22 - sizeof(trampoline)) & ~3UL;
    /* the frame must lie in user-accessible memory */
    if (top < 0x1000)
        return 0;
    f = (UBYTE *)top;
    put32(f + 0, top + 22);
    put16(f + 4, (UWORD)((error & 2) ? 0x0001 : 0x0011));
    put32(f + 6, cr2);
    put16(f + 10, 0);
    put16(f + 12, (UWORD)eflags);
    put32(f + 14, eip);
    put32(f + 18, uesp);
    for (i = 0; i < (int)sizeof(trampoline); i++)
        f[22 + i] = trampoline[i];

    p[9] = handler;             /* iret to the handler */
    p[12] = top;                /* with the frame on the user stack */
    return 1;
}

ULONG page_fault_c(ULONG *p)
{
    ULONG error = p[8];
    ULONG eip = *frame_eip(p, 1);
    ULONG cs = *frame_cs(p, 1);
    ULONG cr2;
    __asm__ volatile ("movl %%cr2, %0" : "=r"(cr2));

    if (cs & 3) {
        ULONG h = *VEC_BUSERR_ADDR;
        if (h != 0 && h != (ULONG)default_buserr) {
            if (deliver_buserr(p, h, cr2, error))
                return 0;
        }
        kill_current_program();
    }
    if (probe_active) {
        probe_active = 0;
        *frame_eip(p, 1) = (ULONG)check_read_recover;
        return 0;
    }
    (void)error;
    halt_kernel("page fault cr2/eip/err", cr2, eip, error);
    dopanic("page fault at %08lx, eip %08lx\n", cr2, eip);
    halt_kernel("page fault", cr2, eip, error);
    return 0;
}

ULONG exception_c(ULONG *p)
{
    ULONG vec = p[8];
    ULONG err = p[9];
    ULONG eip = *frame_eip(p, 2);
    ULONG cs = *frame_cs(p, 2);

    if (cs & 3)
        kill_current_program();
    dopanic("exception %lu at eip %08lx\n", vec, eip);
    halt_kernel("exception", vec, eip, err);
    return 0;
}
