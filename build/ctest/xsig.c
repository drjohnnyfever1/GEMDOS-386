#include "emutos.h"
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

const char *xbios_sig386(int fn) { return xbios_sig(fn); }
