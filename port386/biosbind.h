/*
 * biosbind.h - 386 versions of the BIOS bindings (int 0x31).
 *
 * Overrides ../include/biosbind.h when port386/ is first on the include
 * path (-Iport386).  The 68000 inline assembly is replaced by calls to
 * trap13(), which repacks the 32-bit cdecl arguments into the packed
 * 16-bit-word buffer the BIOS dispatcher expects (see bind386.c).
 * The same macros work from ring 0 and from ring 3.
 */
#ifndef BIOSBIND_H
#define BIOSBIND_H

extern long trap13(int, ...);

#define Getmpb(a)                       ((void)trap13(0x0,(long)(a)))
#define Bconstat(a)                     ((short)trap13(0x1,(short)(a)))
#define Bconin(a)                       trap13(0x2,(short)(a))
#define Bconout(a,b)                    trap13(0x3,(short)(a),(short)(b))
#define Rwabs(a,b,c,d,e,lrec)           trap13(0x4,(short)(a),(long)(b),(short)(c),(short)(d),(short)(e),(long)(lrec))
#define Setexc(a,b)                     trap13(0x5,(short)(a),(long)(b))
#define Tickcal()                       trap13(0x6)
#define Getbpb(a)                       trap13(0x7,(short)(a))
#define Bcostat(a)                      trap13(0x8,(short)(a))
#define Mediach(a)                      trap13(0x9,(short)(a))
#define Drvmap()                        trap13(0xa)
#define Kbshift(a)                      trap13(0xb,(short)(a))

#endif /* BIOSBIND_H */
