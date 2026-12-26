/*
 * intmath.h - 386 versions of the inline integer math routines.
 * Overrides ../include/intmath.h when port386/ is first on the include path.
 */
#ifndef INTMATH386_H
#define INTMATH386_H

#include "portab.h"

ULONG Isqrt(ULONG x);

#define min(a,b) \
({ \
    __typeof__(a) _a = (a); \
    __typeof__(b) _b = (b); \
    _a <= _b ? _a : _b; \
})

#define max(a,b) \
({ \
    __typeof__(a) _a = (a); \
    __typeof__(b) _b = (b); \
    _a >= _b ? _a : _b; \
})

static __inline__ WORD mul_div(WORD m1, WORD m2, WORD d1)
{
    return (WORD)(((LONG)m1 * (LONG)m2) / (LONG)d1);
}

static __inline__ UWORD umul_shift(UWORD m1, UWORD m2)
{
    return (UWORD)(((ULONG)m1 * (ULONG)m2 + 32768UL) >> 16);
}

static __inline__ LONG muls(WORD m1, WORD m2)
{
    return (LONG)m1 * (LONG)m2;
}

static __inline__ UWORD divu(ULONG d1, UWORD d2)
{
    return (UWORD)(d1 / d2);
}

#endif /* INTMATH386_H */
