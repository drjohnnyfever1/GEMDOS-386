/*
 * osbind.h - GEMDOS, BIOS and XBIOS bindings for the GEMDOS 386 port.
 *
 * Programs are 32-bit little-endian i386 code running in ring 3.
 * GEMDOS is int 0x30, BIOS is int 0x31, XBIOS is int 0x32.
 * The kernel reads a packed 68000-style argument buffer (16-bit function
 * number, then 16-bit words and 32-bit longs) at the caller's esp.
 * trap1()/trap13()/trap14() repack 32-bit cdecl arguments into that buffer.
 *
 * The macros below follow the usual Atari <osbind.h> names.
 */
#ifndef OSBIND_H
#define OSBIND_H

typedef short          WORD;
typedef unsigned short UWORD;
typedef long           LONG;
typedef unsigned long  ULONG;
typedef unsigned char  UBYTE;

/* Base page (process descriptor), 256 bytes, little-endian. */
typedef struct basepage {
    void  *p_lowtpa;        /* 0x00 start of the TPA */
    void  *p_hitpa;         /* 0x04 end of the TPA + 1 */
    void  *p_tbase;         /* 0x08 text */
    LONG   p_tlen;          /* 0x0c */
    void  *p_dbase;         /* 0x10 data */
    LONG   p_dlen;          /* 0x14 */
    void  *p_bbase;         /* 0x18 bss */
    LONG   p_blen;          /* 0x1c */
    void  *p_dta;           /* 0x20 */
    struct basepage *p_parent; /* 0x24 */
    ULONG  p_flags;         /* 0x28 */
    char  *p_env;           /* 0x2c environment */
    char   p_uft[6];        /* 0x30 standard handles */
    char   p_lddrv;         /* 0x36 */
    UBYTE  p_curdrv;        /* 0x37 */
    LONG   p_1fill[2];      /* 0x38 */
    UBYTE  p_curdir[32];    /* 0x40 (drive count dependent) */
    LONG   p_3fill[2];      /* 0x60 */
    LONG   p_dreg[1];       /* 0x68 */
    LONG   p_areg[5];       /* 0x6c */
    char   p_cmdlin[128];   /* 0x80 command tail: length byte, then text */
} BASEPAGE;

/* Disk transfer address used by Fsfirst()/Fsnext(). */
typedef struct _dta {
    char  d_reserved[21];   /* GEMDOS private */
    char  d_attrib;         /* 21 */
    UWORD d_time;           /* 22 */
    UWORD d_date;           /* 24 */
    LONG  d_length;         /* 26 */
    char  d_fname[14];      /* 30 */
} _DTA;

/* File attributes */
#define FA_RDONLY   0x01
#define FA_HIDDEN   0x02
#define FA_SYSTEM   0x04
#define FA_VOLUME   0x08
#define FA_SUBDIR   0x10
#define FA_ARCHIVE  0x20

/* Set by crt0 before main() is called. */
extern BASEPAGE *_basepage;
extern BASEPAGE *basepage;      /* same pointer, older name */
extern LONG _shrink_res;        /* result of the startup Mshrink() */
extern ULONG _stksize;          /* stack kept by the startup Mshrink(); default 32 KB */

LONG trap1(int fn, ...);        /* GEMDOS, int 0x30 */
LONG trap13(int fn, ...);       /* BIOS,   int 0x31 */
LONG trap14(int fn, ...);       /* XBIOS,  int 0x32 */

/* ---------------- GEMDOS (int 0x30) ---------------- */
#define Pterm0()                        (void)trap1(0x00)
#define Cconin()                        trap1(0x01)
#define Cconout(c)                      (void)trap1(0x02, (short)(c))
#define Cauxin()                        trap1(0x03)
#define Cauxout(c)                      (void)trap1(0x04, (short)(c))
#define Cprnout(c)                      (void)trap1(0x05, (short)(c))
#define Crawio(c)                       trap1(0x06, (short)(c))
#define Crawcin()                       trap1(0x07)
#define Cnecin()                        trap1(0x08)
#define Cconws(s)                       trap1(0x09, (const char *)(s))
#define Cconrs(buf)                     (void)trap1(0x0a, (char *)(buf))
#define Cconis()                        ((short)trap1(0x0b))
#define Dsetdrv(d)                      trap1(0x0e, (short)(d))
#define Cconos()                        ((short)trap1(0x10))
#define Cprnos()                        ((short)trap1(0x11))
#define Cauxis()                        ((short)trap1(0x12))
#define Cauxos()                        ((short)trap1(0x13))
#define Dgetdrv()                       ((short)trap1(0x19))
#define Fsetdta(dta)                    (void)trap1(0x1a, (void *)(dta))
#define Super(stack)                    trap1(0x20, (void *)(stack))
#define Tgetdate()                      ((UWORD)trap1(0x2a))
#define Tsetdate(d)                     ((short)trap1(0x2b, (short)(d)))
#define Tgettime()                      ((UWORD)trap1(0x2c))
#define Tsettime(t)                     ((short)trap1(0x2d, (short)(t)))
#define Fgetdta()                       ((_DTA *)trap1(0x2f))
#define Sversion()                      ((UWORD)trap1(0x30))
#define Ptermres(keep,rc)               (void)trap1(0x31, (LONG)(keep), (short)(rc))
#define Dfree(buf,drv)                  trap1(0x36, (void *)(buf), (short)(drv))
#define Dcreate(path)                   trap1(0x39, (const char *)(path))
#define Ddelete(path)                   trap1(0x3a, (const char *)(path))
#define Dsetpath(path)                  trap1(0x3b, (const char *)(path))
#define Fcreate(name,attr)              ((short)trap1(0x3c, (const char *)(name), (short)(attr)))
#define Fopen(name,mode)                ((short)trap1(0x3d, (const char *)(name), (short)(mode)))
#define Fclose(h)                       ((short)trap1(0x3e, (short)(h)))
#define Fread(h,cnt,buf)                trap1(0x3f, (short)(h), (LONG)(cnt), (void *)(buf))
#define Fwrite(h,cnt,buf)               trap1(0x40, (short)(h), (LONG)(cnt), (const void *)(buf))
#define Fdelete(name)                   trap1(0x41, (const char *)(name))
#define Fseek(off,h,mode)               trap1(0x42, (LONG)(off), (short)(h), (short)(mode))
#define Fattrib(name,flag,attr)         ((short)trap1(0x43, (const char *)(name), (short)(flag), (short)(attr)))
#define Mxalloc(amt,mode)               ((void *)trap1(0x44, (LONG)(amt), (short)(mode)))
#define Fdup(h)                         ((short)trap1(0x45, (short)(h)))
#define Fforce(stdh,h)                  ((short)trap1(0x46, (short)(stdh), (short)(h)))
#define Dgetpath(buf,drv)               trap1(0x47, (char *)(buf), (short)(drv))
#define Malloc(amt)                     ((void *)trap1(0x48, (LONG)(amt)))
#define Mfree(blk)                      trap1(0x49, (void *)(blk))
#define Mshrink(blk,siz)                trap1(0x4a, (short)0, (void *)(blk), (LONG)(siz))
#define Pexec(mode,name,cmd,env)        trap1(0x4b, (short)(mode), (const char *)(name), (const void *)(cmd), (const char *)(env))
#define Pterm(rc)                       (void)trap1(0x4c, (short)(rc))
#define Fsfirst(spec,attr)              trap1(0x4e, (const char *)(spec), (short)(attr))
#define Fsnext()                        trap1(0x4f)
#define Frename(zero,old,new)           trap1(0x56, (short)(zero), (const char *)(old), (const char *)(new))
#define Fdatime(tp,h,flag)              (void)trap1(0x57, (void *)(tp), (short)(h), (short)(flag))

/* ---------------- BIOS (int 0x31) ---------------- */
#define Getmpb(p)                       (void)trap13(0x00, (void *)(p))
#define Bconstat(dev)                   ((short)trap13(0x01, (short)(dev)))
#define Bconin(dev)                     trap13(0x02, (short)(dev))
#define Bconout(dev,c)                  trap13(0x03, (short)(dev), (short)(c))
#define Rwabs(rw,buf,cnt,rec,dev,lrec)  trap13(0x04, (short)(rw), (void *)(buf), (short)(cnt), (short)(rec), (short)(dev), (LONG)(lrec))
#define Setexc(vec,addr)                ((void (*)(void))trap13(0x05, (short)(vec), (void (*)(void))(addr)))
#define Tickcal()                       trap13(0x06)
#define Getbpb(dev)                     ((void *)trap13(0x07, (short)(dev)))
#define Bcostat(dev)                    ((short)trap13(0x08, (short)(dev)))
#define Mediach(dev)                    ((short)trap13(0x09, (short)(dev)))
#define Drvmap()                        trap13(0x0a)
#define Kbshift(mode)                   ((short)trap13(0x0b, (short)(mode)))

/* BIOS device numbers */
#define DEV_PRINTER     0
#define DEV_AUX         1
#define DEV_CONSOLE     2
#define DEV_MIDI        3
#define DEV_IKBD        4
#define DEV_RAW         5

/* ---------------- XBIOS (int 0x32) ---------------- */
#define Initmous(type,par,vec)          (void)trap14(0x00, (short)(type), (void *)(par), (void *)(vec))
#define Ssbrk(n)                        ((void *)trap14(0x01, (short)(n)))
#define Physbase()                      ((void *)trap14(0x02))
#define Logbase()                       ((void *)trap14(0x03))
#define Getrez()                        ((short)trap14(0x04))
#define Setscreen(log,phys,rez,mode)    (void)trap14(0x05, (void *)(log), (void *)(phys), (short)(rez), (short)(mode))
#define Setpalette(pal)                 (void)trap14(0x06, (const void *)(pal))
#define Setcolor(n,c)                   ((short)trap14(0x07, (short)(n), (short)(c)))
#define Floprd(buf,x,dev,sec,trk,side,cnt) (short)trap14(0x08, (void *)(buf), (LONG)(x), (short)(dev), (short)(sec), (short)(trk), (short)(side), (short)(cnt))
#define Flopwr(buf,x,dev,sec,trk,side,cnt) (short)trap14(0x09, (void *)(buf), (LONG)(x), (short)(dev), (short)(sec), (short)(trk), (short)(side), (short)(cnt))
#define Flopfmt(buf,x,dev,spt,trk,side,ilv,mag,vr) (short)trap14(0x0a, (void *)(buf), (LONG)(x), (short)(dev), (short)(spt), (short)(trk), (short)(side), (short)(ilv), (LONG)(mag), (short)(vr))
#define Midiws(cnt,ptr)                 (void)trap14(0x0c, (short)(cnt), (const void *)(ptr))
#define Mfpint(n,vec)                   (void)trap14(0x0d, (short)(n), (void *)(vec))
#define Iorec(dev)                      ((void *)trap14(0x0e, (short)(dev)))
#define Rsconf(baud,flow,uc,rs,ts,sc)   (void)trap14(0x0f, (short)(baud), (short)(flow), (short)(uc), (short)(rs), (short)(ts), (short)(sc))
#define Keytbl(unshift,shift,caps)      ((void *)trap14(0x10, (void *)(unshift), (void *)(shift), (void *)(caps)))
#define Random()                        trap14(0x11)
#define Protobt(buf,serial,type,exec)   (void)trap14(0x12, (void *)(buf), (LONG)(serial), (short)(type), (short)(exec))
#define Flopver(buf,x,dev,sec,trk,side,cnt) (short)trap14(0x13, (void *)(buf), (LONG)(x), (short)(dev), (short)(sec), (short)(trk), (short)(side), (short)(cnt))
#define Scrdmp()                        (void)trap14(0x14)
#define Cursconf(func,rate)             ((short)trap14(0x15, (short)(func), (short)(rate)))
#define Settime(t)                      (void)trap14(0x16, (LONG)(t))
#define Gettime()                       trap14(0x17)
#define Bioskeys()                      (void)trap14(0x18)
#define Ikbdws(cnt,ptr)                 (void)trap14(0x19, (short)(cnt), (const void *)(ptr))
#define Jdisint(n)                      (void)trap14(0x1a, (short)(n))
#define Jenabint(n)                     (void)trap14(0x1b, (short)(n))
#define Giaccess(data,reg)              ((short)trap14(0x1c, (short)(data), (short)(reg)))
#define Offgibit(mask)                  (void)trap14(0x1d, (short)(mask))
#define Ongibit(mask)                   (void)trap14(0x1e, (short)(mask))
#define Xbtimer(timer,ctrl,data,vec)    (void)trap14(0x1f, (short)(timer), (short)(ctrl), (short)(data), (void *)(vec))
#define Dosound(ptr)                    (void)trap14(0x20, (const void *)(ptr))
#define Setprt(cfg)                     ((short)trap14(0x21, (short)(cfg)))
#define Kbdvbase()                      ((void *)trap14(0x22))
#define Kbrate(delay,reprate)           ((short)trap14(0x23, (short)(delay), (short)(reprate)))
#define Prtblk(par)                     (void)trap14(0x24, (void *)(par))
#define Vsync()                         (void)trap14(0x25)
#define Supexec(func)                   trap14(0x26, (LONG (*)(void))(func))
#define Puntaes()                       (void)trap14(0x27)
#define Floprate(dev,rate)              ((short)trap14(0x29, (short)(dev), (short)(rate)))
#define Blitmode(mode)                  ((short)trap14(0x40, (short)(mode)))

#define FLOPFMT_MAGIC   0x87654321UL

/* Additional names used by Pure C / Turbo C / MiNT sources. */
typedef struct basepage BASPAG;
typedef _DTA DTA;

typedef struct {
    LONG b_free;        /* free clusters */
    LONG b_total;       /* total clusters */
    LONG b_secsiz;      /* bytes per sector */
    LONG b_clsiz;       /* sectors per cluster */
} _DISKINFO;
typedef _DISKINFO DISKINFO;

typedef struct {
    UWORD time;         /* bits 0-4 seconds/2, 5-10 minutes, 11-15 hours */
    UWORD date;         /* bits 0-4 day, 5-8 month, 9-15 year-1980 */
} _DOSTIME;
typedef _DOSTIME DOSTIME;

typedef struct {
    LONG ib_magic;
    LONG ib_tos;
    void *ib_reset;
} _sysbase;

/* Pexec modes */
#define PE_LOADGO     0
#define PE_LOAD       3
#define PE_GO         4
#define PE_BASEPAGE   5
#define PE_GOTHENFREE 6
#define PE_BASEPAGEFLAGS 7
#define PE_RELOCATE  50

/* GEMDOS file open modes */
#define FO_READ       0
#define FO_WRITE      1
#define FO_RW         2

extern BASPAG *_base;           /* Pure C name, set by the libc startup */

#endif /* OSBIND_H */
