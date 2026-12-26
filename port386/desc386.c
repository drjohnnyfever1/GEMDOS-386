/*
 * desc386.c - GDT (kernel and user segments, TSS) and IDT
 */
#include "port386.h"
#include "string.h"

struct gdt_entry {
    UWORD limit_lo, base_lo;
    UBYTE base_mid, access, gran, base_hi;
} __attribute__((packed));

struct dtr { UWORD limit; ULONG base; } __attribute__((packed));

struct tss {
    ULONG prev, esp0, ss0, esp1, ss1, esp2, ss2;
    ULONG cr3, eip, eflags;
    ULONG eax, ecx, edx, ebx, esp, ebp, esi, edi;
    ULONG es, cs, ss, ds, fs, gs, ldt;
    UWORD trap, iomap;
} __attribute__((packed));

static struct gdt_entry gdt[6] __attribute__((aligned(8)));
struct idt_gate idt[256] __attribute__((aligned(8)));
struct tss tss;
static UBYTE ring3_entry_stack[32768] __attribute__((aligned(16)));
static UBYTE *const ring3_entry_stack_top = ring3_entry_stack + sizeof ring3_entry_stack;

void exc_stub_0(void); void exc_stub_1(void); void exc_stub_2(void);
void exc_stub_3(void); void exc_stub_4(void); void exc_stub_5(void);
void exc_stub_6(void); void exc_stub_7(void); void exc_stub_8(void);
void exc_stub_9(void); void exc_stub_10(void); void exc_stub_11(void);
void exc_stub_12(void); void exc_stub_13(void); void exc_stub_15(void);
void exc_stub_16(void); void exc_stub_17(void); void exc_stub_18(void);
void exc_stub_19(void);
void irq_stub_2(void); void irq_stub_3(void); void irq_stub_4(void);
void irq_stub_5(void); void irq_stub_6(void); void irq_stub_7(void);
void irq_stub_8(void); void irq_stub_9(void); void irq_stub_10(void);
void irq_stub_11(void); void irq_stub_13(void); void irq_stub_14(void);
void irq_stub_15(void);

static void set_desc(int i, ULONG base, ULONG limit, UBYTE access, UBYTE flags)
{
    gdt[i].limit_lo = limit & 0xffff;
    gdt[i].base_lo = base & 0xffff;
    gdt[i].base_mid = (base >> 16) & 0xff;
    gdt[i].access = access;
    gdt[i].gran = ((limit >> 16) & 0x0f) | (flags & 0xf0);
    gdt[i].base_hi = (base >> 24) & 0xff;
}

static void set_gate_dpl(int n, void (*fn)(void), UBYTE type)
{
    ULONG a = (ULONG)fn;
    idt[n].off_lo = a & 0xffff;
    idt[n].off_hi = a >> 16;
    idt[n].sel = KERN_CS;
    idt[n].zero = 0;
    idt[n].type = type;
}

void set_gate(int n, void (*fn)(void)) { set_gate_dpl(n, fn, 0x8E); }
void set_user_gate(int n, void (*fn)(void)) { set_gate_dpl(n, fn, 0xEE); }

void init_tss(ULONG kernel_stack_top)
{
    memset(&tss, 0, sizeof tss);
    tss.ss0 = KERN_DS;
    /* Ring 3 entries must not start at the top of the kernel's own stack:
     * when the kernel starts a program through int 0x30 (Pexec from
     * autoexec or the desktop), its call frames are on that stack, and a
     * system call or interrupt from the ring 3 program would overwrite
     * them.  Use a separate stack for entries from ring 3. */
    (void)kernel_stack_top;
    tss.esp0 = (ULONG)ring3_entry_stack_top;
    tss.iomap = sizeof tss;       /* no I/O permission map: ring 3 cannot use ports */
    set_desc(5, (ULONG)&tss, sizeof tss - 1, 0x89, 0x00);
}

void desc_init(ULONG kernel_stack_top)
{
    struct dtr d;
    int i;
    void (*exc[20])(void) = {
        exc_stub_0, exc_stub_1, exc_stub_2, exc_stub_3, exc_stub_4,
        exc_stub_5, exc_stub_6, exc_stub_7, exc_stub_8, exc_stub_9,
        exc_stub_10, exc_stub_11, exc_stub_12, exc_stub_13, page_fault_entry,
        exc_stub_15, exc_stub_16, exc_stub_17, exc_stub_18, exc_stub_19 };

    memset(gdt, 0, sizeof gdt);
    set_desc(1, 0, 0xfffff, 0x9A, 0xC0);     /* kernel code */
    set_desc(2, 0, 0xfffff, 0x92, 0xC0);     /* kernel data */
    set_desc(3, 0, 0xfffff, 0xFA, 0xC0);     /* user code, DPL 3 */
    set_desc(4, 0, 0xfffff, 0xF2, 0xC0);     /* user data, DPL 3 */
    init_tss(kernel_stack_top);

    d.limit = sizeof gdt - 1;
    d.base = (ULONG)gdt;
    __asm__ volatile ("lgdt %0" : : "m"(d));
    __asm__ volatile (
        "ljmp %0, $1f\n1:\n"
        "movw %1, %%ax\n"
        "movw %%ax, %%ds\n movw %%ax, %%es\n"
        "movw %%ax, %%fs\n movw %%ax, %%gs\n movw %%ax, %%ss\n"
        : : "i"(KERN_CS), "i"(KERN_DS) : "eax");

    for (i = 0; i < 256; i++)
        set_gate(i, exc_default);
    for (i = 0; i < 20; i++)
        set_gate(i, exc[i]);

    set_gate(0x20, irq0_timer);
    set_gate(0x21, irq1_keyboard_entry);
    set_gate(0x22, irq_stub_2);
    set_gate(0x23, irq_stub_3);
    set_gate(0x24, irq_stub_4);
    set_gate(0x25, irq_stub_5);
    set_gate(0x26, irq_stub_6);
    set_gate(0x27, irq_stub_7);
    set_gate(0x28, irq_stub_8);
    set_gate(0x29, irq_stub_9);
    set_gate(0x2A, irq_stub_10);
    set_gate(0x2B, irq_stub_11);
    set_gate(0x2C, irq12_mouse_entry);
    set_gate(0x2D, irq_stub_13);
    set_gate(0x2E, irq_stub_14);
    set_gate(0x2F, irq_stub_15);

    set_user_gate(VEC_GEMDOS, gemdos_int30);
    set_user_gate(VEC_BIOS, bios_int31);
    set_user_gate(VEC_XBIOS, xbios_int32);
    set_user_gate(VEC_GEM, gem_int33);   /* CLI kernel: stub returning -1 */

    d.limit = sizeof idt - 1;
    d.base = (ULONG)idt;
    __asm__ volatile ("lidt %0" : : "m"(d));

    __asm__ volatile ("ltr %0" : : "r"((UWORD)TSS_SEL));
}
