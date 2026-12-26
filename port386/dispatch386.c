/*
 * dispatch386.c - BIOS (int 0x31) and XBIOS (int 0x32) dispatch.
 *
 * The packed argument buffer holds 16-bit words, like the 68000 stack.
 * Each function is called with 32-bit cdecl arguments rebuilt from it,
 * for the same reason as osif() (see bdos/bdosmain.c).
 *
 * Signature letters: 'w' = word argument, 'l' = long/pointer argument.
 */
#include "port386.h"
#include "string.h"

extern const PFLONG bios_vecs[];
extern const UWORD bios_ent;
extern const PFLONG xbios_vecs[];
extern const UWORD xbios_ent;

static UWORD arg_w(const char *pw, int i)
{
    UWORD v;
    memcpy(&v, pw + 2 * i, 2);
    return v;
}
static ULONG arg_l(const char *pw, int i)
{
    ULONG v;
    memcpy(&v, pw + 2 * i, 4);
    return v;
}

/* BIOS functions 0..11 */
static const char *bios_sig[12] = {
    "l",    /* 0 Getmpb */
    "w",    /* 1 Bconstat */
    "w",    /* 2 Bconin */
    "ww",   /* 3 Bconout */
    "wlwwwl",/* 4 Rwabs */
    "wl",   /* 5 Setexc */
    "",     /* 6 Tickcal */
    "w",    /* 7 Getbpb */
    "w",    /* 8 Bcostat */
    "w",    /* 9 Mediach */
    "",     /* 10 Drvmap */
    "w",    /* 11 Kbshift */
};

/* XBIOS signatures, taken from the xbios_* binding names in include/xbiosbind.h */
const char *xbios_sig386(int fn);
static const char *xbios_sig(int fn)
{
    switch (fn) {
    case 0x00: return "wll";
    case 0x01: return "w";       /* Ssbrk(amount) */
    case 0x02: return "";
    case 0x03: return "";
    case 0x04: return "";
    case 0x05: return "llww";
    case 0x06: return "l";
    case 0x07: return "ww";
    case 0x08: return "llwwwww";
    case 0x09: return "llwwwww";
    case 0x0a: return "llwwwwwlw";
    case 0x0c: return "wl";
    case 0x0d: return "wl";
    case 0x0e: return "w";
    case 0x0f: return "wwwwww";
    case 0x10: return "lll";
    case 0x11: return "";
    case 0x12: return "llww";
    case 0x13: return "llwwwww";
    case 0x14: return "";
    case 0x15: return "ww";
    case 0x16: return "l";
    case 0x17: return "";
    case 0x18: return "";
    case 0x19: return "wl";
    case 0x1a: return "w";
    case 0x1b: return "w";
    case 0x1c: return "ww";
    case 0x1d: return "w";
    case 0x1e: return "w";
    case 0x1f: return "wwwl";
    case 0x20: return "l";
    case 0x21: return "w";
    case 0x22: return "";
    case 0x23: return "ww";
    case 0x24: return "";
    case 0x25: return "";
    case 0x26: return "l";
    case 0x27: return "";
    case 0x29: return "ww";      /* Floprate(dev, rate) */
    case 0x2a: return "lwlw";    /* DMAread(sector, count, buf, dev) */
    case 0x2b: return "lwlw";    /* DMAwrite(sector, count, buf, dev) */
    case 0x2c: return "w";       /* Bconmap(dev) */
    case 0x2e: return "wwwl";    /* NVMaccess(op, start, count, buf) */
    case 0x40: return "w";
    case 0x51: return "";
    case 0x53: return "ww";
    case 0x58: return "w";
    case 0x59: return "";
    case 0x5b: return "w";
    case 0x5d: return "wwl";
    case 0x5e: return "wwl";
    default:   return "";
    }
}

typedef LONG (*fn0)(void);

static LONG call_sig(PFLONG f, const char *sig, const char *args)
{
    ULONG a[10];                /* Flopfmt has 9 arguments */
    int n = 0, i = 1;           /* word index 1 = first argument */
    for (; sig[n] && n < 10; n++) {
        if (sig[n] == 'w') {
            a[n] = arg_w(args, i);
            i += 1;
        } else {
            a[n] = arg_l(args, i);
            i += 2;
        }
    }
    switch (n) {
    case 0: return ((LONG (*)(void))f)();
    case 1: return ((LONG (*)(ULONG))f)(a[0]);
    case 2: return ((LONG (*)(ULONG, ULONG))f)(a[0], a[1]);
    case 3: return ((LONG (*)(ULONG, ULONG, ULONG))f)(a[0], a[1], a[2]);
    case 4: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3]);
    case 5: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4]);
    case 6: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4], a[5]);
    case 7: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    case 8: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    case 9: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]);
    default: return ((LONG (*)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG))f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
    }
}

LONG biosxbios_dispatch(int which, const short *pw)
{
    const char *args = (const char *)pw;
    UWORD fn = arg_w(args, 0);

    if (which == 0) {
        if (fn >= bios_ent)
            return fn;
        return call_sig(bios_vecs[fn], fn < 12 ? bios_sig[fn] : "", args);
    }
    if (fn >= xbios_ent)
        return fn;
    return call_sig(xbios_vecs[fn], xbios_sig(fn), args);
}

/* used by the user-side binding trap14() in bind386.c */
const char *xbios_sig386(int fn)
{
    return xbios_sig(fn);
}
