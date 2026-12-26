/*
 * kernel386.c - bring-up after start386.S, then hand off toward EmuTOS.
 */
#include "port386.h"

extern ULONG boot_stack_top;
extern void biosmain(void);
extern UBYTE *phystop;
extern void vga_clear(void);

/* memory size, probed in protected mode with flat segments, before paging
 * is enabled.  No firmware call.
 *
 * Each megabyte from 2 MiB up to the paging limit (64 MiB) is tested with a
 * non-destructive write/read of the word 4 bytes below its top.  A dummy
 * access to POST port 0x80 discharges floating-bus capacitance on real ISA
 * boards.  A write that shows up at 0x100000 or at an earlier megabyte top
 * means the address wrapped or is aliased, so probing stops.  If the
 * 15-16 MiB ISA memory hole is present, probing stops at 15 MiB so the
 * GEMDOS pool stays one contiguous block. */
#define RAM_LIMIT   (64UL * 1024 * 1024)    /* page tables map at most 64 MiB */
#define RAM_FLOOR   (2UL * 1024 * 1024)
#define ISA_HOLE    (15UL * 1024 * 1024)

ULONG ram_bytes;                            /* detected top of RAM */

static int ram_aliased(ULONG addr, volatile ULONG *sentinel, ULONG sent,
                       ULONG prev_top, ULONG prev)
{
    if (addr != 0x100000 && *sentinel != sent)
        return 1;                           /* aliased onto 0x100000 */
    if (prev_top && prev_top != addr && *(volatile ULONG *)prev_top != prev)
        return 1;                           /* aliased onto an earlier MiB */
    return 0;
}

static int ram_probe_word(ULONG addr, volatile ULONG *sentinel, ULONG prev_top)
{
    volatile ULONG *p = (volatile ULONG *)addr;
    ULONG save = *p;
    ULONG sent = *sentinel;
    ULONG prev = prev_top ? *(volatile ULONG *)prev_top : 0;
    int ok = 1;

    *p = 0x55AA55AAUL;
    outb(0x80, 0);                          /* discharge a floating bus */
    if (*p != 0x55AA55AAUL)
        ok = 0;
    if (ram_aliased(addr, sentinel, sent, prev_top, prev))
        ok = 0;

    *p = 0xAA55AA55UL;
    outb(0x80, 0);
    if (*p != 0xAA55AA55UL)
        ok = 0;
    if (ram_aliased(addr, sentinel, sent, prev_top, prev))
        ok = 0;

    *p = save;                              /* non-destructive */
    if (*sentinel != sent)
        *sentinel = sent;
    if (prev_top && *(volatile ULONG *)prev_top != prev)
        *(volatile ULONG *)prev_top = prev;
    return ok;
}

static ULONG probe_memory(void)
{
    volatile ULONG *sentinel = (volatile ULONG *)0x100000;
    ULONG top, prev_top = 0;

    /* test the megabyte that starts at 'top' (2 MiB, 3 MiB, ...) */
    for (top = RAM_FLOOR; top < RAM_LIMIT; top += 0x100000) {
        ULONG addr = top + 0x100000 - 4;    /* word near the top of this MiB */
        if (!ram_probe_word(addr, sentinel, prev_top)) {
            if (top == ISA_HOLE)
                top = ISA_HOLE;             /* 15-16 MiB hole: keep 15 MiB */
            break;                          /* RAM ends where this MiB starts */
        }
        prev_top = addr;
    }
    if (top < RAM_FLOOR)
        top = RAM_FLOOR;
    if (top > RAM_LIMIT)
        top = RAM_LIMIT;
    ram_bytes = top;
    return top;
}

extern void fpu_init(void);
extern void serial_mouse_init(void);

void kernel_main(void)
{
    ULONG mem;

    fpu_init();                 /* x87: clear CR0.EM/TS, set CR0.MP, fninit */

    vga_clear();
    vga_puts("GEMDOS 386: protected mode entry\n");

    mem = probe_memory();
    desc_init((ULONG)&boot_stack_top);
    paging_init(mem);
    pic_init();
    pit_init();
    ps2_init();
    serial_mouse_init();
    ata_identify();

    vga_puts("memory top ");
    vga_puthex(mem);
    vga_puts("\n");

    /*
     * Hand off to the EmuTOS initialisation.  biosmain() is written for
     * the Atari and still contains 68000-specific setup; until it is
     * adapted, the standalone build links a stub (see stubs386.c).
     */
    /* EmuTOS startup expects phystop (top of RAM) to be set by the
     * assembly startup; do it here from the probe. */
    phystop = (UBYTE *)mem;

    /* PC cold boot: mark this as the first boot so bootdev is chosen (C: if present) */
    { extern UBYTE meminit_flags; meminit_flags |= 1; }
    biosmain();

    __asm__ volatile ("sti");
    for (;;)
        __asm__ volatile ("hlt");
}
