/*
 * bind386.c - user-side system call bindings for programs compiled for 386.
 *
 * A 386 C caller passes every argument in a 32-bit slot.  The kernel
 * expects the packed 16-bit-word buffer of the 68000, so the binding
 * repacks the arguments according to a per-function signature and points
 * the stack at the packed buffer while the interrupt runs.
 *
 * trap1: GEMDOS int 0x30.  trap13: BIOS int 0x31.  trap14: XBIOS int 0x32.
 * trap2_gem: GEM int 0x33 with eax = opcode, edx = parameter block.
 */
#include "port386.h"
#include "string.h"

extern const char *xbios_sig386(int fn);

/* GEMDOS argument signatures: w = word, l = long */
static const char *gemdos_sig(int fn)
{
    switch (fn) {
    case 0x02: case 0x04: case 0x05: case 0x06: return "w";
    case 0x09: case 0x0a: return "l";
    case 0x0e: return "w";
    case 0x1a: return "l";
    case 0x20: return "l";
    case 0x2b: case 0x2d: return "w";
    case 0x31: return "lw";
    case 0x36: return "lw";
    case 0x39: case 0x3a: case 0x3b: return "l";
    case 0x3c: case 0x3d: return "lw";
    case 0x3e: return "w";
    case 0x3f: case 0x40: return "wll";
    case 0x41: return "l";
    case 0x42: return "lww";
    case 0x43: return "lww";
    case 0x44: return "lw";
    case 0x45: return "w";
    case 0x46: return "ww";
    case 0x47: return "lw";
    case 0x48: case 0x49: return "l";
    case 0x4a: return "wll";
    case 0x4b: return "wlll";
    case 0x4c: return "w";
    case 0x4e: return "lw";
    case 0x56: return "wll";
    case 0x57: return "lww";
    default: return "";
    }
}

/*
 * Pack fn and the cdecl arguments (each a ULONG slot) into buf.
 * Returns size in bytes.
 */
static int pack(UBYTE *buf, int fn, const char *sig, const ULONG *args)
{
    int off = 0, n = 0;
    UWORD w = fn;
    memcpy(buf + off, &w, 2); off += 2;
    for (; sig[n]; n++) {
        if (sig[n] == 'w') {
            w = (UWORD)args[n];
            memcpy(buf + off, &w, 2); off += 2;
        } else {
            ULONG l = args[n];
            memcpy(buf + off, &l, 4); off += 4;
        }
    }
    return off;
}

/* do_int() is in doint386.S */
extern LONG do_int(const UBYTE *buf, int vec);

LONG trap1(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    UBYTE buf[64] __attribute__((aligned(4)));
    pack(buf, fn, gemdos_sig(fn), args);
    return do_int(buf, 0x30);
}

LONG trap13(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    UBYTE buf[64] __attribute__((aligned(4)));
    static const char *sig[12] = { "l","w","w","ww","wlwwwl","wl","","w","w","w","","w" };
    pack(buf, fn, (fn >= 0 && fn < 12) ? sig[fn] : "", args);
    return do_int(buf, 0x31);
}

LONG trap14(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    UBYTE buf[64] __attribute__((aligned(4)));
    pack(buf, fn, xbios_sig386(fn), args);
    return do_int(buf, 0x32);
}

LONG trap2_gem(ULONG opcode, void *pb)
{
    LONG rc;
    __asm__ volatile ("int $0x33" : "=a"(rc) : "a"(opcode), "d"(pb) : "memory", "cc");
    return rc;
}
