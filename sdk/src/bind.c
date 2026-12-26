/*
 * bind.c - GEMDOS / BIOS / XBIOS / GEM trap bindings.
 *
 * A 386 cdecl caller passes every argument in a 32-bit slot.  The kernel
 * expects the packed 16-bit-word layout of the 68000 stack, so each
 * argument is repacked according to a per-function signature:
 *   'w' = 16-bit word, 'l' = 32-bit long or pointer.
 */
#include <osbind.h>

extern LONG do_int(const unsigned char *buf, int vec);
extern const char *xbios_sig386(int fn);

static void copy_bytes(unsigned char *d, const void *s, int n)
{
    const unsigned char *p = (const unsigned char *)s;
    while (n--)
        *d++ = *p++;
}

/* GEMDOS argument signatures, matching the kernel dispatcher. */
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

static const char *bios_sig(int fn)
{
    static const char *const sig[12] = {
        "l", "w", "w", "ww", "wlwwwl", "wl", "", "w", "w", "w", "", "w"
    };
    if (fn >= 0 && fn < 12)
        return sig[fn];
    return "";
}

/* Pack fn and the cdecl arguments (each one 32-bit slot) into buf. */
static void pack(unsigned char *buf, int fn, const char *sig, const ULONG *args)
{
    int off = 0, n = 0;
    UWORD w = (UWORD)fn;
    copy_bytes(buf + off, &w, 2); off += 2;
    for (; sig[n]; n++) {
        if (sig[n] == 'w') {
            w = (UWORD)args[n];
            copy_bytes(buf + off, &w, 2); off += 2;
        } else {
            ULONG l = args[n];
            copy_bytes(buf + off, &l, 4); off += 4;
        }
    }
}

LONG trap1(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    unsigned char buf[64] __attribute__((aligned(4)));
    pack(buf, fn, gemdos_sig(fn), args);
    return do_int(buf, 0x30);
}

LONG trap13(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    unsigned char buf[64] __attribute__((aligned(4)));
    pack(buf, fn, bios_sig(fn), args);
    return do_int(buf, 0x31);
}

LONG trap14(int fn, ...)
{
    ULONG *args = (ULONG *)(&fn + 1);
    unsigned char buf[64] __attribute__((aligned(4)));
    pack(buf, fn, xbios_sig386(fn), args);
    return do_int(buf, 0x32);
}

/* GEM: int 0x33, eax = selector (200 AES, 115 VDI), edx = parameter block. */
LONG trap2_gem(ULONG selector, void *pb)
{
    LONG rc;
    __asm__ volatile ("int $0x33"
                      : "=a"(rc)
                      : "a"(selector), "d"(pb)
                      : "memory", "cc");
    return rc;
}
