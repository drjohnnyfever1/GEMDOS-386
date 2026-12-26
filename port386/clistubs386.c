/*
 * clistubs386.c - PORT386 stubs for the dedicated GEMDOS CLI text-mode
 * kernel, which is linked without the VDI (and without AES/EmuDesk).
 * Only built by build/link_cli.sh.
 */
#include "emutos.h"
#include "lineavars.h"
#include "fonthdr.h"

/* from vdi/vdi_text.c: undo the little-endian byte swap of font raster data */
void fix_font_byte_order(const Fonthead *f)
{
    static const Fonthead *done[32];
    static int ndone;
    int i;
    UBYTE *p;
    ULONG n;

    for (i = 0; i < ndone; i++)
        if (done[i] == f)
            return;
    if (ndone < 32)
        done[ndone++] = f;
    p = (UBYTE *)f->dat_table;
    n = (ULONG)f->form_width * f->form_height;
    for (; n >= 2; n -= 2, p += 2) {
        UBYTE t = p[0];
        p[0] = p[1];
        p[1] = t;
    }
}

/* from vdi/vdi_control.c (reduced to the line-A line width) */
void update_rez_dependent(void)
{
    BYTES_LIN = v_lin_wr = V_REZ_HZ / 8 * v_planes;
}

/* VDI dispatcher target (vdi/vdi_main.c): no VDI in the CLI kernel */
void screen(void)
{
}

/* No AES/VDI in the CLI kernel: int 0x33 returns -1 (except Pterm0,
 * GEMDOS compatibility) so a GEM program such as CTEST.PRG gets an error
 * from appl_init() instead of faulting on a missing IDT gate. */
extern void xterm(LONG code);
__asm__ (
"        .text\n"
"        .globl gem_int33\n"
"gem_int33:\n"
"        pushl   %eax\n"
"        movw    $0x10, %ax\n"
"        movw    %ax, %ds\n"
"        movw    %ax, %es\n"
"        movw    %ax, %fs\n"
"        movw    %ax, %gs\n"
"        popl    %eax\n"
"        cmpw    $0, %ax\n"
"        je      1f\n"
"        movl    $-1, %eax\n"
"        pushl   %eax\n"
"        movw    $0x23, %ax\n"
"        movw    %ax, %ds\n"
"        movw    %ax, %es\n"
"        movw    %ax, %fs\n"
"        movw    %ax, %gs\n"
"        popl    %eax\n"
"        iretl\n"
"1:      pushl   $0\n"
"        call    xterm\n"
"        pushl   %eax\n"
"        movw    $0x23, %ax\n"
"        movw    %ax, %ds\n"
"        movw    %ax, %es\n"
"        movw    %ax, %fs\n"
"        movw    %ax, %gs\n"
"        popl    %eax\n"
"        iretl\n"
);
