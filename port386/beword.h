/*
 * beword.h - PORT386: big-endian 16-bit access to screen/bitmap words.
 *
 * The VDI treats a screen word as on the 68000: the leftmost pixel is bit
 * 15 and the first byte in memory holds the left 8 pixels.  The C line,
 * fill and mouse code reads and writes such words through UWORD pointers,
 * which on the little-endian 386 swaps the two bytes.  These helpers
 * access the words in memory byte order instead.
 */
#ifndef BEWORD_H
#define BEWORD_H

static __inline__ UWORD be_getw(const void *p)
{
    const UBYTE *b = (const UBYTE *)p;
    return (UWORD)((b[0] << 8) | b[1]);
}

static __inline__ void be_setw(void *p, UWORD v)
{
    UBYTE *b = (UBYTE *)p;
    b[0] = (UBYTE)(v >> 8);
    b[1] = (UBYTE)v;
}

static __inline__ void be_or(void *p, UWORD v)  { be_setw(p, (UWORD)(be_getw(p) | v)); }
static __inline__ void be_and(void *p, UWORD v) { be_setw(p, (UWORD)(be_getw(p) & v)); }
static __inline__ void be_xor(void *p, UWORD v) { be_setw(p, (UWORD)(be_getw(p) ^ v)); }

#endif
