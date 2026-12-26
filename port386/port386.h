/*
 * port386.h - common definitions for the GEMDOS 386 (PC, protected mode) port
 *
 * Part of the EmuTOS GEMDOS 386 port.  GPL, see ../doc/license.txt.
 */
#ifndef PORT386_H
#define PORT386_H

#include "portab.h"

/* GDT selectors */
#define KERN_CS   0x08
#define KERN_DS   0x10
#define USER_CS   0x1B      /* index 3, RPL 3 */
#define USER_DS   0x23      /* index 4, RPL 3 */
#define TSS_SEL   0x28

/* interrupt vectors */
#define VEC_PAGEFAULT 14
#define IRQ_BASE      0x20
#define VEC_GEMDOS    0x30
#define VEC_BIOS      0x31
#define VEC_XBIOS     0x32
#define VEC_GEM       0x33

#define KERNEL_LOAD   0x10000

/* ---- port I/O -------------------------------------------------------- */
static inline UBYTE inb(UWORD port)
{
    UBYTE v;
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void outb(UWORD port, UBYTE v)
{
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(port));
}
static inline UWORD inw(UWORD port)
{
    UWORD v;
    __asm__ volatile ("inw %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void outw(UWORD port, UWORD v)
{
    __asm__ volatile ("outw %0, %1" : : "a"(v), "Nd"(port));
}
static inline void io_wait(void) { outb(0x80, 0); }

/*
 * saved program state ("save area"), one per process, kept in a side table
 * (see proc386.c).  Offsets are used by entry386.S.
 */
struct proc_save {
    ULONG edi;        /*  0 */
    ULONG esi;        /*  4 */
    ULONG ebp;        /*  8 */
    ULONG esp_orig;   /* 12  (pusha slot, unused) */
    ULONG ebx;        /* 16 */
    ULONG edx;        /* 20 */
    ULONG ecx;        /* 24 */
    ULONG eax;        /* 28  result */
    ULONG eip;        /* 32 */
    ULONG cs;         /* 36 */
    ULONG eflags;     /* 40 */
    ULONG esp;        /* 44  caller's stack pointer */
    ULONG ss;         /* 48 */
    ULONG ring3;      /* 52  caller came from ring 3 */
    ULONG in_ring0;   /* 56  ring 3 program moved to ring 0 by Super() */
    ULONG fpu_valid;  /* 60  fpu[] holds this process's x87 state */
    UBYTE fpu[108] __attribute__((aligned(4)));  /* 64  x87 state (fnsave format) */
};

struct pd;
struct proc_save *save_for(void *p);
void save_release(void *p);

/* entry points in entry386.S */
void gemdos_int30(void);
void bios_int31(void);
void xbios_int32(void);
void gem_int33(void);
void gouser(void);
void termuser(void);
void page_fault_entry(void);
void irq0_timer(void);
void irq1_keyboard_entry(void);
void irq12_mouse_entry(void);
void exc_default(void);

/* descriptor tables, desc386.c */
struct idt_gate {
    UWORD off_lo;
    UWORD sel;
    UBYTE zero;
    UBYTE type;
    UWORD off_hi;
} __attribute__((packed));
extern struct idt_gate idt[256];
void set_gate(int n, void (*fn)(void));
void set_user_gate(int n, void (*fn)(void));
void desc_init(ULONG kernel_stack_top);

/* paging386.c */
void paging_init(ULONG mem_top);
extern ULONG fault_addr_last;

/* drivers */
void pic_init(void);
void pit_init(void);
void ps2_init(void);
void irq1_keyboard(void);
void irq12_mouse(void);
LONG ata_read_sectors(ULONG lba, UWORD count, void *buf);
LONG ata_write_sectors(ULONG lba, UWORD count, const void *buf);
int  ata_identify(void);
void vga_puts(const char *s);
void vga_puthex(ULONG v);

ULONG page_fault_c(ULONG *frame);
ULONG exception_c(ULONG *frame);
void kill_current_program(void);

#endif
