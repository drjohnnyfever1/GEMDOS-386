/*
 * sound.c - PSG sound routines
 *
 * Copyright (C) 2001-2020 The EmuTOS development team
 *
 * Authors:
 *  LVL   Laurent Vogel
 *
 * This file is distributed under the GPL, version 2 or at your
 * option any later version.  See doc/license.txt for details.
 */

#include "emutos.h"
#include "sound.h"
#include "psg.h"
#include "tosvars.h"
#include "asm.h"
#include "vectors.h"
#include "machine.h"
#include "cookie.h"

/*
 * This is a straightforward implementation of PSG-related xbios routines.
 *
 * Note: some care has to be exerted when accessing the PSG registers.
 * Areas using the PSG are:
 * - xbios sound and floppy routines
 * - floppy VBL interrupt (to deselect floppy drives, in port A)
 * - RS232 interrupts (to handle RTS/CTS hardware flow control)
 * - timer C sound interrupt (play dosound)
 * - parallel port bios device
 * - IDE reset (on Falcon), currently not used
 * - LAN/serial port select on TT/Mega STe.
 * Since accessing a PSG register is a two step operation that requires
 * first writing control, then reading or writing control or data, it is
 * necessary that no interrupt which could also use the PSG occur when
 * using the PSG.
 */

/* internal routines */

static void do_bell(void);
static void do_keyclick(void);

#if CONF_WITH_YM2149

/* data used by dosound: */

static const UBYTE *sndtable;
static UBYTE snddelay;
static UBYTE sndtmp;

/*
 * Bit 7 of PSG port A was unused on the original ST, but has
 * conflicting meanings for subsequent systems:
 *  . for the TT & Mega STe, it is normally set, to enable the serial
 *    port rather than the LAN port
 *  . for the Falcon, it is normally clear; setting it applies a reset
 *    to the IDE interface
 *
 * Ideally we would detect the LAN interface, but there seems to be no
 * way to do this directly; we just know that it's present on the TT
 * and the Mega STe.
 */
#define HAS_LAN_PORT    ((cookie_mch==MCH_TT) || (cookie_mch==MCH_MSTE))

#endif

void snd_init(void)
{
#if CONF_WITH_YM2149 && !defined(PORT386)
    UBYTE porta_init = 0x07;    /* deselect both floppies & select side 0 */

    if (HAS_LAN_PORT)
        porta_init |= 0x80;     /* select serial, not LAN */

    /* set ports A and B to output */
    PSG->control = PSG_MULTI;
    PSG->data = PSG_PORTB_OUTPUT | PSG_PORTA_OUTPUT;

    /* initialise port A */
    PSG->control = PSG_PORT_A;
    PSG->data = porta_init;

    /* dosound init */
    sndtable = NULL;
#endif

    /* set bell_hook and kcl_hook */
    bell_hook = do_bell;
    kcl_hook = do_keyclick;
}

#ifdef PORT386
/*
 * PORT386: there is no YM2149. Giaccess keeps a software register file,
 * and the PC speaker (PIT channel 2, port 0x61) plays the tone of
 * registers 0/1 while the channel A tone is enabled in register 7.
 */
static UBYTE pc_psg[16] = { 0, 0, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0 };
static __inline__ UBYTE pc_inb(UWORD p) { UBYTE v; __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static __inline__ void pc_outb(UWORD p, UBYTE v) { __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(p)); }
/* Envelope (bell, key click): the speaker has no volume control, so a
 * channel that uses the envelope plays at full level while the envelope is
 * active.  One envelope cycle lasts 512 * EP / 2 MHz seconds; at 50 Hz that
 * is EP * 16 / 1250 ticks.  A one-shot shape (continue = 0, or hold = 1)
 * that ends at level 0 silences the channel after one cycle. */
static UWORD pc_env_left;        /* 50 Hz ticks left, 0 = not counting */
static UBYTE pc_env_done;        /* one-shot envelope has finished */
static UBYTE pc_env_ends_low;
static void pc_speaker_update(void);

static void pc_env_start(void)
{
    ULONG ep = ((ULONG)pc_psg[12] << 8) | pc_psg[11];
    UBYTE shape = pc_psg[13] & 0x0f;
    int cont = shape & 8, attack = shape & 4, alt = shape & 2, hold = shape & 1;
    if (ep == 0)
        ep = 1;
    if (!cont)
        pc_env_ends_low = 1;
    else if (hold)
        pc_env_ends_low = (attack ^ alt) ? 0 : 1;
    else
        pc_env_ends_low = 0;    /* repeating */
    pc_env_left = (UWORD)((ep * 16 + 1249) / 1250);
    pc_env_done = 0;
}

/* called every 50 Hz tick */
void pc_env_tick(void)
{
    if (pc_env_left && --pc_env_left == 0 && pc_env_ends_low) {
        pc_env_done = 1;
        pc_speaker_update();
    }
}

static void pc_speaker_update(void)
{
    ULONG period = ((ULONG)(pc_psg[1] & 0x0f) << 8) | pc_psg[0];
    UBYTE p61 = pc_inb(0x61);
    int loud = (pc_psg[8] & 0x10) ? !(pc_env_done && pc_env_ends_low) : ((pc_psg[8] & 0x0f) != 0);
    if ((pc_psg[7] & 0x01) == 0 && period != 0 && loud) {
        /* YM tone frequency = 2 MHz / (16 * period); PIT input 1193182 Hz */
        ULONG div = period * 1193182UL / 125000UL;
        if (div > 0xffff) div = 0xffff;
        if (div < 1) div = 1;
        pc_outb(0x43, 0xb6);
        pc_outb(0x42, div & 0xff);
        pc_outb(0x42, (div >> 8) & 0xff);
        pc_outb(0x61, p61 | 0x03);
    } else {
        pc_outb(0x61, p61 & ~0x03);
    }
}
#endif

LONG giaccess(WORD data, WORD reg)
{
#ifdef PORT386
    WORD r = reg & 0x0f;
    if (reg & GIACCESS_WRITE) {
        pc_psg[r] = (UBYTE)data;
        if (r == 13)
            pc_env_start();
        else if ((r == 11 || r == 12) && pc_env_left)
            pc_env_start();     /* period written after the shape (key click) */
        if (r <= 1 || r == 7 || r == 8 || r == 13)
            pc_speaker_update();
    }
    return pc_psg[r];
#endif
#if CONF_WITH_YM2149
    WORD old_sr;
    LONG value = 0;

    old_sr = set_sr(0x2700);
    PSG->control = reg & 0xF;
    if (reg & GIACCESS_WRITE)
    {
        PSG->data = data;
    }
    value = PSG->control;
    set_sr(old_sr);

    return value;
#else
    return 0;
#endif
}

void ongibit(WORD data)
{
#ifdef PORT386
    pc_psg[14] |= (UBYTE)data;
    return;
#endif
#if CONF_WITH_YM2149
    WORD old_sr;
    WORD tmp;

    old_sr = set_sr(0x2700);
    PSG->control = PSG_PORT_A;
    tmp = PSG->control;
    tmp |= data;
    PSG->data = tmp;
    set_sr(old_sr);
#endif
}

void offgibit(WORD data)
{
#ifdef PORT386
    pc_psg[14] &= (UBYTE)data;
    return;
#endif
#if CONF_WITH_YM2149
    WORD old_sr;
    WORD tmp;

    old_sr = set_sr(0x2700);
    PSG->control = PSG_PORT_A;
    tmp = PSG->control;
    tmp &= data;
    PSG->data = tmp;
    set_sr(old_sr);
#endif
}

#ifdef PORT386
const UBYTE *pc_sndtable;
static UBYTE pc_snddelay;
static UBYTE pc_sndtmp;

/* called every 50 Hz timer C tick (see irq0_timer) */
void pc_sndirq(void)
{
    const UBYTE *code = pc_sndtable;
    UBYTE instr, data;
    int guard = 0;

    if (code == NULL)
        return;
    if (pc_snddelay) {
        pc_snddelay--;
        return;
    }
    while ((instr = *code++) <= 0x80 && guard++ < 64) {
        data = *code++;
        if (instr == 0x80) {
            pc_sndtmp = data;
            continue;
        }
        if (instr < 16) {
            if (instr == 7)     /* mixer: keep port directions as stored */
                data = (pc_psg[7] & 0xc0) | (data & 0x3f);
            giaccess(data, instr | GIACCESS_WRITE);
        }
    }
    if (instr == 0x81) {
        UBYTE reg = *code++;
        UBYTE inc = *code++;
        UBYTE end = *code++;
        pc_sndtmp += inc;
        if (reg < 16)
            giaccess(pc_sndtmp, reg | GIACCESS_WRITE);
        if (pc_sndtmp != end)
            code -= 4;
    } else if (instr > 0x81) {
        pc_snddelay = *code++;
        if (pc_snddelay == 0)
            code = NULL;
    }
    pc_sndtable = code;
}
#endif

LONG dosound(const UBYTE *table)
{
#ifdef PORT386
    /* PORT386: Dosound is played by pc_sndirq() from the 50 Hz timer C tick. */
    {
        const UBYTE *oldtable = pc_sndtable;
        if ((LONG)table >= 0)
        {
            pc_sndtable = table;
            pc_snddelay = 0;
        }
        return (LONG)oldtable;
    }
#endif
#if CONF_WITH_YM2149
    const UBYTE *oldtable = sndtable;

    if ((LONG)table >= 0)
    {
        sndtable = table;
        snddelay = 0;
    }

    return (LONG)oldtable;
#else
    return 0;
#endif
}

#if CONF_WITH_YM2149
void sndirq(void)
{
    const UBYTE *code;
    UBYTE instr, data;

    code = sndtable;
    if (code == NULL)
        return;

    if (snddelay)
    {
        snddelay--;
        return;
    }

    while((instr = *code++) <= 0x80)
    {
        data = *code++;
        if (instr == 0x80)
        {
            sndtmp = data;          /* starting register value for 0x81 command */
            continue;
        }
        /* other values are assumed to be PSG register numbers (0-15) */
        PSG->control = instr;
        if (instr == PSG_MULTI)
        {
            UBYTE tmp = PSG->control;
            PSG->data = (tmp & PSG_PORT_MASK) | (data & PSG_MIXER_MASK);
        } else {
            PSG->data = data;
        }
    }

    if (instr == 0x81)
    {
        PSG->control = *code++;     /* register number */
        sndtmp += *code++;          /* increment register value */
        PSG->data = sndtmp;         /*  & send to register      */
        if (sndtmp != *code++)      /* if current value != ending value, */
            code -= 4;              /*  rewind to run again next time    */
    }
    else                    /* all remaining commands (> 0x81) just set the delay */
    {
        snddelay = *code++;
        if (snddelay == 0)
            code = NULL;        /* end play */
    }

    sndtable = code;
}

static const UBYTE bellsnd[] = {
  0, 0x34,    /* channel A pitch */
  1, 0,
  2, 0,       /* no channel B */
  3, 0,
  4, 0,       /* no channel C */
  5, 0,
  6, 0,       /* no noise */
  7, 0xFE,    /* no sound or noise except channel A */
  8, 0x10,    /* channel A amplitude */
  9, 0,
  10, 0,
  11, 0,      /* envelope */
  12, 16,
  13, 9,
  0xFF, 0,    /* stop sound */
};

static const UBYTE keyclicksnd[] = {
  0, 0x3B,
  1, 0,
  2, 0,
  3, 0,
  4, 0,
  5, 0,
  6, 0,
  7, 0xFE,
  8, 16,
  13, 3,
  11, 0x80,
  12, 1,
  0xFF, 0,
};

#endif /* CONF_WITH_YM2149 */

void bell(void)
{
    protect_v((PFLONG) bell_hook);
}

static void do_bell(void)
{
#if CONF_WITH_YM2149
    dosound(bellsnd);
#endif
}

static void do_keyclick(void)
{
#if CONF_WITH_YM2149
    dosound(keyclicksnd);
#endif
}
