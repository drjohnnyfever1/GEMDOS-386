/*
 * vectors386.c - C replacements for routines in bios/vectors.S,
 * bios/aciavecs.S, bios/panicasm.S and parts of the AES/GEMDOS assembly
 * that the EmuTOS C code calls.
 *
 * The Atari exception vector table at addresses 0x08... is kept as data:
 * Setexc() reads and writes it, and the page fault handler looks at the
 * bus error slot (address 0x08).  The 386 IDT sends CPU exceptions to the
 * port's own handlers (fault386.c).
 */
#include "emutos.h"
#include "biosdefs.h"
#include "tosvars.h"
#include "bios.h"
#include "iorec.h"
#include "vectors.h"
#include "asm.h"
#include "port386.h"
#include "bdosbind.h"

/* ---- exception vectors ------------------------------------------------ */
void default_buserr(void) { }

void init_exc_vec(void)
{
    ULONG *v = (ULONG *)0x08;
    int i;
    for (i = 0; i < 62; i++)
        v[i] = (ULONG)default_buserr;
}

void init_user_vec(UWORD first_boot)
{
    ULONG *v = (ULONG *)0x100;
    int i, n = first_boot ? 192 : 64;
    for (i = 0; i < n; i++)
        v[i] = (ULONG)default_buserr;
}

LONG default_etv_critic(WORD err, WORD dev)
{
    (void)dev;
    return (LONG)err;
}

LONG call_etv_critic(WORD error, WORD device)
{
    if (etv_critic)
        return etv_critic(error, device);
    return error;
}

/* check_read_byte() is in probe386.S */

LONG supexec(LONG (*func)(void))
{
    return func();          /* the kernel already runs in ring 0 */
}

LONG xbios_do_unimpl(WORD number);
LONG xbios_unimpl(void)
{
    /* the dispatcher passes the function number in place of this call */
    return -1;
}

/* ---- keyboard / mouse vectors ---------------------------------------- */
struct kbdvecs kbdvecs;
PFVOID mousexvec;
static PFVOID kbdvec_main;
IOREC ikbdiorec, midiiorec;
static UBYTE ikbd_buf[256];
static UBYTE midi_buf[128];

void init_acia_vecs(void)
{
    kbdvec_main = (PFVOID)just_rts;
    kbdvecs.midivec = (PFVOID)just_rts;
    kbdvecs.vkbderr = (PFVOID)just_rts;
    kbdvecs.vmiderr = (PFVOID)just_rts;
    kbdvecs.statvec = (PFVOID)just_rts;
    kbdvecs.mousevec = (PFVOID)just_rts;
    kbdvecs.clockvec = (PFVOID)just_rts;
    kbdvecs.joyvec = (PFVOID)just_rts;
    kbdvecs.midisys = (PFVOID)just_rts;
    kbdvecs.ikbdsys = (PFVOID)just_rts;
    mousexvec = (PFVOID)just_rts;

    ikbdiorec.buf = ikbd_buf;
    ikbdiorec.size = sizeof ikbd_buf;
    ikbdiorec.head = ikbdiorec.tail = 0;
    ikbdiorec.low = sizeof ikbd_buf / 4;
    ikbdiorec.high = sizeof ikbd_buf * 3 / 4;
    midiiorec.buf = midi_buf;
    midiiorec.size = sizeof midi_buf;
    midiiorec.head = midiiorec.tail = 0;
    midiiorec.low = sizeof midi_buf / 4;
    midiiorec.high = sizeof midi_buf * 3 / 4;
}

void call_mousevec(SBYTE *packet)
{
    void (*f)(SBYTE *) = (void (*)(SBYTE *))kbdvecs.mousevec;
    if (f)
        f(packet);
}

/* ---- AES / GEMDOS assembly helpers ----------------------------------- */
void disable_interrupts(void) { __asm__ volatile ("cli" ::: "memory"); }
void enable_interrupts(void) { __asm__ volatile ("sti" ::: "memory"); }

LONG CMP_TICK, NUM_TICK;
PFVOID drwaddr;
PFVOID tiksav;   /* tikcod is a function below */
/* drawrat: call the cursor vector saved in drwaddr (aes/gemdosif.S) */
void drawrat(WORD x, WORD y)
{
    void (*f)(WORD, WORD) = (void (*)(WORD, WORD))drwaddr;
    if (f)
        f(x, y);
}
void aes_wheel(void) { }
/* environment for EmuCON2 is in cmdasm386.S */

LONG trap1_pexec(short mode, const char *path, const char *tail, const char *env)
{
    return trap1(0x4b, mode, path, tail, env);
}

/*
 * 386 versions of the AES interrupt helpers in aes/gemdosif.S.
 */
extern LONG CMP_TICK, NUM_TICK;
extern WORD forkq(void (*fcode)(LONG), LONG fdata);
extern void tchange(LONG c);
extern void b_delay(WORD amnt);
extern void b_click(WORD state);
extern void mchange(LONG fdata);

/* timer tick: count down CMP_TICK, queue tchange, run button delay */
#if WITH_AES
void tikcod(void)
{
    if (CMP_TICK) {
        NUM_TICK++;
        if (--CMP_TICK == 0) {
            if (forkq(tchange, NUM_TICK) != 0)
                CMP_TICK++;         /* fork ring full: try again next tick */
        }
    }
    b_delay(1);
    if (tiksav)
        ((void (*)(void))tiksav)();
}
#else
void tikcod(void) { }
#endif
