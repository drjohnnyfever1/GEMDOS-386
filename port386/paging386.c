/*
 * paging386.c - minimal paging for memory protection.
 *
 * Identity map, one address space, tables built once at boot.
 * Page 0 and the kernel image (including its bss and stacks) are
 * supervisor-only; everything else mapped is user accessible, including
 * the VGA memory at 0xA0000.  No per-process tables, no CR3 switch.
 */
#include "port386.h"

#define PAGE 4096
#define PTE_P  0x001
#define PTE_W  0x002
#define PTE_U  0x004

static ULONG page_dir[1024] __attribute__((aligned(PAGE)));
/* up to 64 MiB of page tables would map 64 GiB; map at most 64 MiB */
#define MAX_TABLES 16
static ULONG page_tabs[MAX_TABLES][1024] __attribute__((aligned(PAGE)));

extern char __kernel_start[], __kernel_end[];

void paging_init(ULONG mem_top)
{
    ULONG tables, t, i, addr;
    ULONG kstart = (ULONG)__kernel_start & ~(PAGE - 1);
    ULONG kend = ((ULONG)__kernel_end + PAGE - 1) & ~(PAGE - 1);

    /* Map only the RAM that was detected.  The first megabyte (low RAM,
     * VGA memory at 0xA0000, BIOS area) is always mapped.  Pages at and
     * above mem_top, and page-directory entries past the last table, stay
     * not-present so an access past the end of RAM faults. */
    if (mem_top < 2 * 1024 * 1024)
        mem_top = 2 * 1024 * 1024;
    if (mem_top > MAX_TABLES * 4 * 1024 * 1024)
        mem_top = MAX_TABLES * 4 * 1024 * 1024;
    tables = (mem_top + (4 * 1024 * 1024) - 1) / (4 * 1024 * 1024);

    for (t = 0; t < 1024; t++)
        page_dir[t] = 0;

    for (t = 0; t < tables; t++) {
        for (i = 0; i < 1024; i++) {
            addr = t * 4 * 1024 * 1024 + i * PAGE;
            if (addr >= mem_top && addr >= 0x100000) {
                page_tabs[t][i] = 0;                /* past the end of RAM */
                continue;
            }
            page_tabs[t][i] = addr | PTE_P | PTE_W | PTE_U;
            if (addr == 0)
                page_tabs[t][i] &= ~PTE_U;          /* first page: supervisor */
            if (addr >= kstart && addr < kend)
                page_tabs[t][i] &= ~PTE_U;          /* kernel: supervisor */
        }
        page_dir[t] = (ULONG)page_tabs[t] | PTE_P | PTE_W | PTE_U;
    }

    __asm__ volatile ("movl %0, %%cr3" : : "r"(page_dir) : "memory");
    __asm__ volatile (
        "movl %%cr0, %%eax\n"
        "orl $0x80000000, %%eax\n"      /* PG */
        "movl %%eax, %%cr0\n"
        : : : "eax", "memory");
}

/* make a range user accessible or supervisor only (used if needed later) */
void paging_set_user(ULONG start, ULONG len, int user)
{
    ULONG a;
    for (a = start & ~(PAGE - 1); a < start + len; a += PAGE) {
        ULONG t = a >> 22, i = (a >> 12) & 0x3ff;
        if (t >= MAX_TABLES)
            continue;
        if (user)
            page_tabs[t][i] |= PTE_U;
        else
            page_tabs[t][i] &= ~PTE_U;
    }
    __asm__ volatile ("movl %%cr3, %%eax\n movl %%eax, %%cr3" : : : "eax", "memory");
}
