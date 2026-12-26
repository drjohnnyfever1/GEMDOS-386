/*
 * stubs386.c - placeholders for EmuTOS symbols used by the port, for the
 * standalone link test only.  They let the port files link into a kernel
 * image before the EmuTOS C sources are ported and compiled for the 386.
 * A real kernel must NOT link this file.
 */
#include "port386.h"

#define WEAK __attribute__((weak))

typedef struct _pd PD;
WEAK PD *run;
WEAK void *rlr;

WEAK volatile LONG hz_200;
WEAK UWORD timer_c_sieve = 0x1111;
WEAK WORD timer_ms = 20;
WEAK void (*etv_timer)(WORD ms);

WEAK void kbd_int(UBYTE scancode) { (void)scancode; }
WEAK void call_mousevec(SBYTE *packet) { (void)packet; }
WEAK void kb_timerc_int(void) { }

WEAK long osif(short *pw) { (void)pw; return -32; }
WEAK void xterm(WORD rc) { (void)rc; termuser(); }
WEAK void biosmain(void) { vga_puts("biosmain stub: EmuTOS startup not ported yet\n"); }

WEAK const PFLONG bios_vecs[1];
WEAK const UWORD bios_ent;
WEAK const PFLONG xbios_vecs[1];
WEAK const UWORD xbios_ent;
WEAK LONG biosxbios_dispatch_unused;

WEAK LONG super(WORD cx, void *pb) { (void)cx; (void)pb; return 0; }
WEAK UBYTE indisp;
WEAK void disp(void) { }

WEAK LONG ad_stail, ad_envrn;
WEAK WORD gl_changerez;
WEAK char D[4];
WEAK void just_rts(void) { }
WEAK void *drwaddr;
WEAK LONG size_theglo(void) { return 0; }
WEAK void bzero_nobuiltin(void *p, LONG n) { (void)p; (void)n; }
WEAK LONG init_p0_stkptr(void) { return 0; }
WEAK void gem_main(void) { }
