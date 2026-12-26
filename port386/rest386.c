#include "config.h"
/*
 * rest386.c - remaining symbols from 68000 assembly files.
 *
 * Real replacements where the routine matters for startup, and stubs
 * that print nothing for hardware that does not exist on a PC (MFP, SCC,
 * DSP, blitter) or that is not ported yet (VDI assembly, desktop start).
 */
#include "emutos.h"
#include "biosdefs.h"
#include "tosvars.h"
#include "bdosbind.h"
#include "biosbind.h"
#include "port386.h"
#include "vectors.h"

/* ---- string helpers (util/optimopt.S) -------------------------------- */
const char *scasb(const char *str, char c)
{
    while (*str && *str != c)
        str++;
    return str;
}

WORD expand_string(WORD *dest, const char *src)
{
    WORD n = 0;
    while ((*dest++ = (UBYTE)*src++) != 0)
        n++;
    return n;
}

/* getwh() for EmuCON2 is in cli386.c */

/* ---- sound ----------------------------------------------------------- */
/* PORT386: replacement for _keyclick (bios/vectors.S): call the key click hook */
extern void (*kcl_hook)(void);
void keyclick(UWORD scancode)
{
    (void)scancode;
    if (kcl_hook)
        kcl_hook();
}

/* ---- GEMDOS trap #2 compatibility (bdos/rwa.S) ----------------------- */
void enter(void) { }
void bdos_trap2(void) { }

/* ---- AES assembly (aes/gemdosif.S, aes/gemstart.S) ------------------- */
WORD enable_ceh;
static LONG save_etv_critic;

void takeerr(void)
{
    enable_ceh = 0;
    save_etv_critic = Setexc(0x101, -1);
    Setexc(0x101, (LONG)default_etv_critic);   /* placeholder until the AES handler is ported */
}

void giveerr(void)
{
    Setexc(0x101, save_etv_critic);
}

#if WITH_AES
void retake(void)
{
    set_user_gate(0x33, gem_int33);
    Setexc(0x101, (LONG)default_etv_critic);
}

extern char D[];
extern void *rlr;

/* PORT386: 386 version of _dos_exec in aes/gemstart.S.
 * Pexec runs the child (desktop or application) while this AES process is
 * suspended inside the call, and the child's AES calls run on
 * rlr->p_uda->u_spsuper.  Point that below the stack frames of this call
 * (trap1 buffer, do_int copy and frame) so the child cannot overwrite them,
 * and restore it afterwards. */
LONG dos_exec(WORD mode, const char *s, const char *tail, const char *env)
{
    ULONG *spsuper = (ULONG *)(*(UBYTE **)((UBYTE *)rlr + 8) + 0x3c);  /* rlr->p_uda->u_spsuper */
    ULONG saved, sp;
    LONG rc;

    saved = *spsuper;
    __asm__ volatile ("movl %%esp, %0" : "=r"(sp));
    *spsuper = (sp - 0x400) & ~3UL;
    rc = trap1(0x4b, mode, s, tail, env);
    *spsuper = saved;
    return rc;
}

extern void run_accs_and_desktop(void);

void accdesk_start(LONG basepage)
{
    PD *p = (PD *)basepage;
    ULONG size = p->p_tlen + p->p_dlen + p->p_blen + 256;
    /* PORT386: as _accdesk_start in aes/gemstart.S, run on the AES process 0
     * supervisor stack instead of the process stack at the top of memory. */
    __asm__ volatile ("movl %0, %%esp" : : "r"(*(ULONG *)(D + 0x3c)) : "memory");
    Mshrink(p, size);
    trap1(0x20, 0L);            /* Super(0) */
    run_accs_and_desktop();
    trap1(0x00);
}

#endif /* WITH_AES */

/* deskstart is in deskstart386.S */

/* ---- VDI assembly ---------------------------------------------------- */
LONG vditrap(void) { return 0; }
/* PORT386: C versions of mov_cur and mouse_int from vdi/vdi_asm.S.
 * The 68000 passed the packet pointer in a0 and coordinates in d0/d1.
 * On the 386, call_mousevec() calls mousevec(packet) as a C function,
 * and the user vectors are called with C arguments. */
extern WORD GCURX, GCURY, HIDE_CNT, MOUSE_BT;
extern UBYTE cur_ms_stat, draw_flag;
extern WORD newx, newy;
extern WORD DEV_TAB[];
extern void (*user_but)(WORD);
extern void (*user_mot)(WORD *, WORD *);
extern void (*user_cur)(WORD, WORD);
extern void just_rts(void);

void mov_cur(WORD x, WORD y)
{
    if (HIDE_CNT)
        return;                 /* cursor hidden: do not draw now */
    __asm__ volatile ("cli");
    newx = x;
    newy = y;
    draw_flag |= 1;             /* vb_draw() redraws it on the next VBL */
    __asm__ volatile ("sti");
}

static void scrn_clip(WORD *x, WORD *y)
{
    if (*x < 0) *x = 0;
    else if (*x > DEV_TAB[0]) *x = DEV_TAB[0];
    if (*y < 0) *y = 0;
    else if (*y > DEV_TAB[1]) *y = DEV_TAB[1];
}

void mouse_int(SBYTE *pkt)
{
    UBYTE b, d0, prev;

    b = (UBYTE)pkt[0];
    if ((b & 0xf8) != 0xf8)
        return;
    d0 = b & 3;
    d0 = (UBYTE)((d0 >> 1) | ((d0 & 1) << 1));   /* swap button bits */
    prev = cur_ms_stat & 3;
    if (prev != d0) {
        MOUSE_BT = (WORD)((MOUSE_BT & ~3) | d0);
        if (user_but && (void *)user_but != (void *)just_rts)
            user_but(d0);
        cur_ms_stat = (UBYTE)(d0 | (((prev ^ d0) & 3) << 6));
    }
    if (pkt[1] == 0 && pkt[2] == 0) {
        cur_ms_stat &= ~(1 << 5);
        return;
    }
    cur_ms_stat |= (1 << 5);
    {
        WORD x = (WORD)(GCURX + pkt[1]);
        WORD y = (WORD)(GCURY + pkt[2]);
        scrn_clip(&x, &y);
        if (user_mot && (void *)user_mot != (void *)just_rts)
            user_mot(&x, &y);
        scrn_clip(&x, &y);
        GCURX = x;
        GCURY = y;
        if (user_cur)
            user_cur(x, y);
    }
}
void wheel_int(void) { }
void call_user_but(void) { }
void call_user_wheel(void) { }
/* normal_blit() is implemented in C in vdi/vdi_textblit.c (PORT386) */
#if WITH_AES
extern void b_click(WORD state);
void far_bcha(WORD state) { b_click(state); }
#else
void far_bcha(WORD state) { (void)state; }
#endif
#if WITH_AES
extern WORD forkq(void (*fcode)(LONG), LONG fdata);
extern void mchange(LONG fdata);
/* user_mot is called as user_mot(&x, &y) by mouse_int() above */
void far_mcha(WORD *x, WORD *y)
{
    forkq(mchange, ((LONG)(UWORD)*x << 16) | (UWORD)*y);
}
#else
void far_mcha(WORD *x, WORD *y) { (void)x; (void)y; }
#endif
/* fast_bit_blt() is not used: PORT386 selects the C bit_blt() in vdi/vdi_raster.c */

/* ---- hardware interrupt stubs for devices a PC does not have --------- */
#define STUB(name) void name(void) { }
STUB(int_hbl)
STUB(int_vbl)
STUB(int_timerc)
STUB(int_linea)
STUB(int_illegal)
STUB(int_priv)
STUB(int_unimpint)
STUB(biostrap)
STUB(xbiostrap)
/* jmp_bios is in cmdasm386.S */
/* jmp_gemdos is in cmdasm386.S */
/* jmp_xbios is in cmdasm386.S */
STUB(mfp_rs232_rx_interrupt)
STUB(mfp_rs232_tx_interrupt)
STUB(mfp_tt_rx_interrupt)
STUB(mfp_tt_tx_interrupt)
STUB(scca_rx_interrupt)
STUB(scca_tx_interrupt)
STUB(scca_es_interrupt)
STUB(sccb_rx_interrupt)
STUB(sccb_tx_interrupt)
STUB(sccb_es_interrupt)
STUB(dsp_inout_asm)
STUB(dsp_io_asm)
STUB(dsp_sv_asm)
STUB(run_cartridge_applications)

/* extended palette save area (VIDEL/TT builds only, referenced weakly) */
UWORD req_col2[720];
UBYTE ext_mouse_cursor_save[64];

/* VDI dispatcher (vdi/vdi_asm.S GSX_ENTRY) is 68000 assembly and not ported.
 * The address is still returned by the trap 0x33 query (-1). */
void GSX_ENTRY(void) { }
/*
 * 386 version of _GSX_ENTRY in vdi/vdi_asm.S.
 * pb is the caller's VDIPB: pointers to contrl, intin, ptsin, intout, ptsout.
 * The pointers are copied into the local parameter block (local_pb =
 * CONTRL, INTIN, PTSIN, INTOUT, PTSOUT), except PTSIN, which points to a
 * local copy of the caller's coordinate pairs, limited to MAX_VERTICES.
 * Then the screen driver is called.
 */
extern void screen(void);
extern ULONG local_pb;
static WORD lcl_ptsin_386[2 * MAX_VERTICES];

void gsx_entry_386(void *p)
{
    WORD **pb = (WORD **)p;
    WORD **lpb = (WORD **)&local_pb;
    WORD *contrl = pb[0];
    WORD *user_ptsin = pb[2];
    WORD saved;
    int n, i;

    lpb[0] = contrl;
    lpb[1] = pb[1];
    lpb[2] = lcl_ptsin_386;
    lpb[3] = pb[3];
    lpb[4] = pb[4];

    saved = contrl[1];
    n = saved;
    if (n > MAX_VERTICES) {
        n = MAX_VERTICES;
        contrl[1] = n;
    }
    for (i = 0; i < 2 * n; i++)
        lcl_ptsin_386[i] = user_ptsin[i];

    screen();

    ((WORD **)(&local_pb))[0][1] = saved;
}

