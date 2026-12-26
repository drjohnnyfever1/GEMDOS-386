/*
 * asm.h - 386 versions of the assembler helper macros.
 *
 * Overrides ../include/asm.h when port386/ is first on the include path.
 * Prototypes are the same as the original; the macros use 386 code or C.
 *
 * set_sr()/get_sr(): the 68000 status register is emulated only in its
 * interrupt mask (bits 8-10) and the supervisor bit (0x2000, always set
 * for kernel code).  Mask 7 means interrupts disabled, anything lower
 * means enabled.  The value returned by set_sr() can be passed back to
 * restore the previous interrupt state, as EmuTOS does.
 */
#ifndef ASM_H
#define ASM_H

#include "portab.h"

extern void just_rts(void);
extern void stop_until_interrupt(void);

WORD mul_div_round(WORD mult1, WORD mult2, WORD divisor);

LONG protect_v(LONG (*func)(void));
LONG protect_w(LONG (*func)(WORD), WORD);
LONG protect_ww(LONG (*func)(void), WORD, WORD);
LONG protect_wlwwwl(LONG (*func)(void), WORD, LONG, WORD, WORD, WORD, LONG);

/* endian swaps: same meaning as on the 68000 (swap the byte order) */
#define swpw(a)  ((a) = (UWORD)(((UWORD)(a) >> 8) | ((UWORD)(a) << 8)))
#define swpl(a)  ((a) = __builtin_bswap32(a))
#define swpw2(a) ((a) = (((a) & 0x00ff00ffUL) << 8) | (((a) & 0xff00ff00UL) >> 8))

static __inline__ void swpcopyw(const UWORD* src, UWORD* dest)
{
    const UBYTE_ALIAS* s = (const UBYTE_ALIAS*)src;
    UBYTE_ALIAS* d = (UBYTE_ALIAS*)dest;
    d[0] = s[1];
    d[1] = s[0];
}

#define rolw1(x) ((x) = (UWORD)(((UWORD)(x) << 1) | ((UWORD)(x) >> 15)))
#define rorw1(x) ((x) = (UWORD)(((UWORD)(x) >> 1) | ((UWORD)(x) << 15)))
#define roll(x,n) ((x) = (ULONG)(((ULONG)(x) << (n)) | ((ULONG)(x) >> (32 - (n)))))
#define rorl(x,n) ((x) = (ULONG)(((ULONG)(x) >> (n)) | ((ULONG)(x) << (32 - (n)))))

static __inline__ ULONG port386_get_eflags(void)
{
    ULONG f;
    __asm__ volatile ("pushfl\n\tpopl %0" : "=r"(f));
    return f;
}

#define get_sr() ((WORD)(0x2000 | ((port386_get_eflags() & 0x200) ? 0x0000 : 0x0700)))

static __inline__ WORD port386_set_sr(WORD sr)
{
    WORD old = get_sr();
    if ((sr & 0x0700) == 0x0700)    /* only mask 7 disables all */
        __asm__ volatile ("cli" ::: "memory");
    else
        __asm__ volatile ("sti" ::: "memory");
    return old;
}
#define set_sr(a) port386_set_sr(a)

/* the 386 C compiler preserves the callee-saved registers itself */
#define regsafe_call(addr) \
__extension__ ({ void (*_f)(void) = (void (*)(void))(addr); _f(); })

#define delay_loop(count) \
__extension__ ({ ULONG _count = (count); \
    __asm__ volatile ("1:\n\tdecl %0\n\tjns 1b" : "+r"(_count) : : "cc"); })

#endif /* ASM_H */
