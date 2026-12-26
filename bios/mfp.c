/*
 * mfp.c - handling of the Multi-Function Peripheral MFP 68901
 *
 * Copyright (C) 2001 Martin Doering
 * Copyright (C) 2001-2022 The EmuTOS development team
 *
 * Authors:
 *  LVL   Laurent Vogel
 *  MAD   Martin Doering
 *
 * This file is distributed under the GPL, version 2 or at your
 * option any later version.  See doc/license.txt for details.
 */

#include "emutos.h"
#include "string.h"
#include "mfp.h"
#include "tosvars.h"
#include "vectors.h"
#include "coldfire.h"
#include "lisa.h"

#if CONF_WITH_MFP || CONF_WITH_TT_MFP

static void reset_mfp_regs(MFP *mfp)
{
    volatile UBYTE *p;
    /*
     * The following writes zeroes to everything except the UDR (anything
     * written to the UDR would be sent as soon as the baud rate clock
     * (Timer D) was enabled).  We avoid writing to the even addresses,
     * because some buggy emulators (I'm looking at you, STonXDOS)
     * generate bus errors there.
     */
    for (p = &mfp->gpip; p <= &mfp->tsr; p += 2)
        *p = 0;
}

static void disable_mfp_interrupt(MFP *mfp, WORD num)
{
    UBYTE mask;

    num &= 0x0F;
    if (num >= 8) {
        mask = ~(1<<(num-8));
        mfp->imra &= mask;
        mfp->iera &= mask;
        mfp->ipra = mask;   /* note: IPRA/ISRA ignore '1' bits */
        mfp->isra = mask;
    } else {
        mask = ~(1<<num);
        mfp->imrb &= mask;
        mfp->ierb &= mask;
        mfp->iprb = mask;   /* note: IPRB/ISRB ignore '1' bits */
        mfp->isrb = mask;
    }
}

static void enable_mfp_interrupt(MFP *mfp, WORD num)
{
    UBYTE mask;

    num &= 0x0F;
    if (num >= 8) {
        mask = 1 << (num - 8);
        mfp->iera |= mask;
        mfp->imra |= mask;
    } else {
        mask = 1 << num;
        mfp->ierb |= mask;
        mfp->imrb |= mask;
    }
}

#endif


#if CONF_WITH_TT_MFP

void tt_mfp_init(void)
{
    MFP *mfp = TT_MFP_BASE; /* set base address of MFP */

    reset_mfp_regs(mfp);    /* reset the MFP registers */
    mfp->vr = 0x58;         /* vectors 0x50 to 0x5F, software end of interrupt */
}

void tt_mfpint(WORD num, LONG vector)
{
    num &= 0x0F;
    disable_mfp_interrupt(TT_MFP_BASE, num);
    *(LONG *)((0x50L + num)*4) = vector;
    enable_mfp_interrupt(TT_MFP_BASE, num);
}

#endif


#if CONF_WITH_MFP

/*==== mfp_init - initialize the MFP ========================================*/

void mfp_init(void)
{
    MFP *mfp = MFP_BASE;    /* set base address of MFP */

    reset_mfp_regs(mfp);    /* reset the MFP registers */
    mfp->vr = 0x48;         /* vectors 0x40 to 0x4F, software end of interrupt */
}


#ifdef PORT386
/* PORT386: software stand-in for the MFP.  The 16 MFP interrupt vectors
 * live in the Atari vector slots 0x40-0x4f (addresses 0x100-0x13c, page 0,
 * supervisor only), so Setexc() sees them too.  An enable mask replaces
 * the MFP interrupt enable registers.  Timers A, B and D are counted from
 * the 200 Hz PC timer; see pc_mfp_tick(). */
UWORD pc_mfp_enable;
#define PC_MFP_VEC(n) (*(LONG *)((0x40L + ((n) & 0x0f)) * 4))
#endif

/*==== xbios functions ===========================================*/

#ifdef PORT386
/* Software timers A, B, D driven by the 200 Hz PC timer (IRQ0).
 * The MFP clock is 2457600 Hz, so one 200 Hz tick equals 12288 MFP clocks.
 * Delay mode only: prescaler from the control value, count 1-256.
 * Periods shorter than 5 ms fire once per tick.  Timer C stays the
 * system 200 Hz timer; Xbtimer(2,...) only sets its vector/enable bit. */
static const UWORD pc_mfp_pre[8] = { 0, 4, 10, 16, 50, 64, 100, 200 };
static ULONG pc_tmr_period[4];      /* in MFP clocks, 0 = stopped */
static ULONG pc_tmr_accum[4];
static const UBYTE pc_tmr_int[4] = { MFP_TIMERA, MFP_TIMERB, MFP_200HZ, MFP_TIMERD };

void pc_xbtimer(WORD timer, WORD control, WORD data, LONG vector);
void pc_xbtimer(WORD timer, WORD control, WORD data, LONG vector)
{
    WORD mode;
    if (timer < 0 || timer > 3)
        return;
    mode = (timer == 2) ? ((control >> 4) & 7) : (control & 7);   /* C uses high bits, D low bits */
    if (timer != 2) {
        ULONG count = data & 0xff;
        if (count == 0)
            count = 256;
        pc_tmr_period[timer] = (ULONG)pc_mfp_pre[mode] * count;
        pc_tmr_accum[timer] = 0;
    }
    mfpint(pc_tmr_int[timer], vector);
}

void pc_mfp_tick(void);
void pc_mfp_tick(void)
{
    int t;
    for (t = 0; t < 4; t += (t == 1 ? 2 : 1)) {   /* A, B, D */
        ULONG period = pc_tmr_period[t];
        UBYTE n = pc_tmr_int[t];
        if (period == 0)
            continue;
        pc_tmr_accum[t] += 12288;
        if (pc_tmr_accum[t] < period)
            continue;
        pc_tmr_accum[t] %= period;
        if ((pc_mfp_enable & (1 << n)) && PC_MFP_VEC(n)) {
            void (*h)(void) = (void (*)(void))PC_MFP_VEC(n);
            h();
        }
    }
}
#endif



void mfpint(WORD num, LONG vector)
{
#ifdef PORT386
    num &= 0x0f;
    pc_mfp_enable &= ~(1 << num);
    PC_MFP_VEC(num) = vector;
    pc_mfp_enable |= 1 << num;
    return;
#endif
    num &= 0x0F;
    jdisint(num);
    *(LONG *)((0x40L + num)*4) = vector;
    jenabint(num);
}

void jdisint(WORD num)
{
#ifdef PORT386
    pc_mfp_enable &= ~(1 << (num & 0x0f));
    return;
#endif
    disable_mfp_interrupt(MFP_BASE, num);
}

void jenabint(WORD num)
{
#ifdef PORT386
    pc_mfp_enable |= 1 << (num & 0x0f);
    return;
#endif
    enable_mfp_interrupt(MFP_BASE, num);
}

/* setup the timer, but do not activate the interrupt */
void setup_timer(MFP *mfp, WORD timer, WORD control, WORD data)
{
    switch(timer) {
    case 0:  /* timer A */
        mfp->tacr = 0;
        mfp->tadr = data;
        mfp->tacr = control;
        break;
    case 1:  /* timer B */
        mfp->tbcr = 0;
        mfp->tbdr = data;
        mfp->tbcr = control;
        break;
    case 2:  /* timer C */
        mfp->tcdcr &= 0x0F;
        mfp->tcdr = data;
        mfp->tcdcr |= control & 0xF0;
        break;
    case 3:  /* timer D */
        mfp->tcdcr &= 0xF0;
        mfp->tddr = data;
        mfp->tcdcr |= control & 0x0F;
        break;
    default:
        return;
    }
}

static const WORD timer_num[] = { MFP_TIMERA, MFP_TIMERB, MFP_200HZ, MFP_TIMERD };

void xbtimer(WORD timer, WORD control, WORD data, LONG vector)
{
#ifdef PORT386
    pc_xbtimer(timer, control, data, vector);
    return;
#endif
    if(timer < 0 || timer > 3)
        return;
    setup_timer(MFP_BASE,timer, control, data);
    mfpint(timer_num[timer], vector);
}

/* returns 1 if the timeout (in clock ticks) elapsed before gpip went low */
int timeout_gpip(LONG delay)
{
    MFP *mfp = MFP_BASE;
    LONG next = hz_200 + delay;

    while(hz_200 < next) {
        if((mfp->gpip & 0x20) == 0) {
            return 0;
        }
    }
    return 1;
}

#endif /* CONF_WITH_MFP */

/*
 * "sieve", to get only the fourth interrupt.  because this is
 * a global variable, it is automatically initialised to zero.
 */
WORD timer_c_sieve;

void init_system_timer(void)
{
    /* The system timer is initially disabled since the sieve is zero (see note above) */
    timer_ms = 20;

#if !CONF_WITH_MFP
    vector_5ms = int_timerc;
#endif

#if CONF_COLDFIRE_TIMER_C
    coldfire_init_system_timer();
#elif defined(MACHINE_LISA)
    lisa_init_system_timer();
#elif CONF_WITH_MFP && !defined(PORT386)
    /* Timer C: ctrl = divide 64, data = 192 */
    xbtimer(2, 0x50, 192, (LONG)int_timerc);
#endif

    /* The timer will really be enabled when sr is set to 0x2500 or lower. */
}
