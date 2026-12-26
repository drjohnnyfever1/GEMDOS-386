/*
 * xbiosbind.h - 386 versions of the XBIOS bindings (int 0x32).
 * Overrides ../include/xbiosbind.h when port386/ is first on the include path.
 * Each call goes through trap14(), which packs the arguments as 16-bit words
 * in the 68000 order (see bind386.c).
 */
#ifndef XBIOSBIND_H
#define XBIOSBIND_H

extern long trap14(int, ...);

#define Initmous(a,b,c) (void)trap14(0, a,b,c)
#define Ssbrk(a) trap14(1, a)
#define Physbase() trap14(2)
#define Logbase() trap14(3)
#define Getrez() (short)trap14(4)
#define Setscreen(a,b,c,d) (void)trap14(5, a,b,c,d)
#define Setpalette(a) (void)trap14(6, a)
#define Setcolor(a,b) (short)trap14(7, a,b)
#define Floprd(a,b,c,d,e,f,g) (short)trap14(8, a,b,c,d,e,f,g)
#define Flopwr(a,b,c,d,e,f,g) (short)trap14(9, a,b,c,d,e,f,g)
#define Flopfmt(a,b,c,d,e,f,g,h,i) (short)trap14(10, a,b,c,d,e,f,g,h,i)
#define Midiws(a,b) (void)trap14(12, a,b)
#define Mfpint(a,b) (void)trap14(13, a,b)
#define Iorec(a) trap14(14, a)
#define Rsconf(a,b,c,d,e,f) (void)trap14(15, a,b,c,d,e,f)
#define Keytbl(a,b,c) trap14(16, a,b,c)
#define Random() trap14(17)
#define Protobt(a,b,c,d) (void)trap14(18, a,b,c,d)
#define Flopver(a,b,c,d,e,f,g) (short)trap14(19, a,b,c,d,e,f,g)
#define Scrdmp() (void)trap14(20)
#define Cursconf(a,b) (short)trap14(21, a,b)
#define Settime(a) (void)trap14(22, a)
#define Gettime() trap14(23)
#define Bioskeys() (void)trap14(24)
#define Ikbdws(a,b) (void)trap14(25, a,b)
#define Jdisint(a) (void)trap14(26, a)
#define Jenabint(a) (void)trap14(27, a)
#define Giaccess(a,b) (short)trap14(28, a,b)
#define Offgibit(a) (void)trap14(29, a)
#define Ongibit(a) (void)trap14(30, a)
#define Xbtimer(a,b,c,d) (void)trap14(31, a,b,c,d)
#define Dosound(a) (void)trap14(32, a)
#define Setprt(a) (short)trap14(33, a)
#define Kbdvbase() trap14(34)
#define Kbrate(a,b) (short)trap14(35, a,b)
#define Prtblk() (void)trap14(36)
#define Vsync() (void)trap14(37)
#define Supexec(a) trap14(38, a)
#define Puntaes() (void)trap14(39)
#define Blitmode(a) (short)trap14(64, a)
#define EgetShift() (short)trap14(81)
#define EsetColor(a,b) (short)trap14(83, a,b)
#define VsetMode(a) (short)trap14(88, a)
#define VgetMonitor() (short)trap14(89)
#define VgetSize(a) trap14(91, a)
#define VsetRGB(a,b,c) (void)trap14(93, a,b,c)
#define VgetRGB(a,b,c) (void)trap14(94, a,b,c)

#define FLOPFMT_MAGIC   0x87654321UL

#endif /* XBIOSBIND_H */
