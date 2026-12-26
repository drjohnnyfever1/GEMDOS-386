/*
 * vgamode12.c - VGA mode 12h (640x480, 16 colours, planar) set directly
 * through the VGA registers, and a refresh that de-interleaves the
 * 640x480x4 VDI shadow buffer (Atari ST low format: for every 16 pixels,
 * four big-endian words, plane 0 first) into the four VGA planes.
 * No PC BIOS calls.
 */
#include "port386.h"

extern UBYTE *v_bas_ad;

static inline UBYTE vinb(UWORD port)
{
    UBYTE v;
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void voutb(UWORD port, UBYTE v)
{
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(port));
}

static const UBYTE seq12[5]  = { 0x03, 0x01, 0x0F, 0x00, 0x06 };
static const UBYTE crtc12[25] = {
    0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0x0B, 0x3E, 0x00, 0x40,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEA, 0x8C, 0xDF, 0x28,
    0x00, 0xE7, 0x04, 0xE3, 0xFF
};
static const UBYTE gc12[9]   = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x0F, 0xFF };
/* PORT386: identity palette mapping, pixel value i -> DAC entry i, so the
 * Atari hardware colour register numbers match the VGA colours directly. */
static const UBYTE ac12[21]  = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x01, 0x00, 0x0F, 0x00, 0x00
};

int vga_gfx_active;
void vga_load_default_palette(void);
static UBYTE prev[320 * 480];        /* PORT386: 640x480, 4 planes */
static int prev_valid;

static void pc_mono_palette(UWORD c0);

void vga_set_mode12(void)
{
    int i;
    volatile UBYTE *vram = (volatile UBYTE *)0xA0000;

    /* blank the display and hold the sequencer in synchronous reset while
     * the clocks (misc output) and sequencer registers are programmed */
    vinb(0x3DA);
    voutb(0x3C0, 0x00);
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x01);   /* sequencer synchronous reset */
    voutb(0x3C2, 0xE3);                 /* misc output */
    for (i = 1; i < 5; i++) { voutb(0x3C4, i); voutb(0x3C5, seq12[i]); }
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x03);   /* release reset */

    /* unlock CRTC registers 0x00..0x07 (clear CRTC 0x11 bit 7) */
    voutb(0x3D4, 0x11); voutb(0x3D5, vinb(0x3D5) & 0x7F);
    for (i = 0; i < 25; i++) {
        voutb(0x3D4, i);
        /* keep bit 7 clear while writing, so 0x00..0x07 stay writable */
        voutb(0x3D5, i == 0x11 ? (crtc12[i] & 0x7F) : crtc12[i]);
    }
    for (i = 0; i < 9; i++) { voutb(0x3CE, i); voutb(0x3CF, gc12[i]); }
    for (i = 0; i < 21; i++) {
        vinb(0x3DA);
        voutb(0x3C0, i); voutb(0x3C0, ac12[i]);
    }
    vinb(0x3DA);
    voutb(0x3C0, 0x20);                 /* enable video output */

    /* clear all planes */
    voutb(0x3C4, 0x02); voutb(0x3C5, 0x0F);
    for (i = 0; i < 80 * 480; i++)
        vram[i] = 0x00;
    /* PORT386: default Atari ST 16-colour palette until the VDI sets its own */
    prev_valid = 0;
    voutb(0x3C6, 0xFF);                 /* DAC pixel mask: all bits pass */
    vga_load_default_palette();
    vga_gfx_active = 1;
}

/*
 * De-interleave changed lines of the 4-plane buffer into the VGA planes.
 * Source line: 40 groups of 8 bytes; group g holds plane p as the
 * big-endian word at g*8 + p*2, i.e. bytes g*8+p*2 (left 8 pixels) and
 * g*8+p*2+1 (right 8 pixels).  VGA plane p holds 80 bytes per line.
 */
#define SRC_STRIDE 320

void vga_refresh(void)
{
    volatile UBYTE *vram = (volatile UBYTE *)0xA0000;
    extern UBYTE *pc_phys_ad;
    const UBYTE *src = pc_phys_ad ? pc_phys_ad : v_bas_ad;   /* PORT386: Setscreen physical address */
    int y, x, g, plane, off, changed;

    if (!vga_gfx_active || !src)
        return;

    for (y = 0; y < 480; y++) {
        const UBYTE *s = src + y * SRC_STRIDE;
        UBYTE *p = prev + y * SRC_STRIDE;
        changed = !prev_valid;
        if (!changed) {
            const ULONG *a = (const ULONG *)s, *b = (const ULONG *)p;
            for (x = 0; x < SRC_STRIDE / 4; x++)
                if (a[x] != b[x]) { changed = 1; break; }
        }
        if (!changed)
            continue;
        off = y * 80;
        for (plane = 0; plane < 4; plane++) {
            voutb(0x3C4, 0x02);
            voutb(0x3C5, 1 << plane);
            for (g = 0; g < 40; g++) {
                vram[off + 2 * g]     = s[g * 8 + plane * 2];
                vram[off + 2 * g + 1] = s[g * 8 + plane * 2 + 1];
            }
        }
        for (x = 0; x < SRC_STRIDE; x++)
            p[x] = s[x];
    }
    prev_valid = 1;
}

extern WORD nvbls;
extern void (**vblqueue)(void);
extern volatile WORD vblsem;

/* 386 replacement for the VBL queue part of _int_vbl (bios/vectors.S). */
void vbl_386(void)
{
    int i;
    if (vblsem < 1)
        return;
    for (i = 0; i < nvbls; i++) {
        if (vblqueue && vblqueue[i])
            vblqueue[i]();
    }
}


/*
 * Palette.  The attribute controller maps pixel value i to DAC entry i.
 * Atari ST colours are 0x0RGB with 3 bits per component (scaled by 9 to
 * the 6-bit VGA DAC).  STe colours use 4 bits per component, with the
 * least significant bit stored in bit 3 of the nibble; a set bit 3 in any
 * nibble identifies an STe value, which is reordered and scaled by 63/15.
 */
static UWORD st_palette[16];
static int st_palette_valid;

static UBYTE comp_to_dac(UBYTE n)
{
    if (n & 8) {                        /* STe: bits 0 3 2 1 -> intensity */
        UBYTE v = (UBYTE)(((n & 7) << 1) | 1);
        return (UBYTE)((v * 63 + 7) / 15);
    }
    return (UBYTE)((n & 7) * 9);
}

static void dac_write(int idx, UWORD c)
{
    voutb(0x3C8, idx & 15);
    voutb(0x3C9, comp_to_dac((c >> 8) & 15));
    voutb(0x3C9, comp_to_dac((c >> 4) & 15));
    voutb(0x3C9, comp_to_dac(c & 15));
}

static const UWORD st_default_palette[16] = {
    0x0FFF, 0x0F00, 0x00F0, 0x0FF0, 0x000F, 0x0F0F, 0x00FF, 0x0555,
    0x0333, 0x0F33, 0x03F3, 0x0FF3, 0x033F, 0x0F3F, 0x03FF, 0x0000
};

void vga_load_default_palette(void)
{
    int i;
    for (i = 0; i < 16; i++) {
        st_palette[i] = st_default_palette[i];
        dac_write(i, st_palette[i]);
    }
    st_palette_valid = 1;
}

/* colour index, ST colour word; returns the previous colour */
WORD vga_set_color(WORD idx, WORD c)
{
    WORD old;
    idx &= 15;
    old = st_palette_valid ? st_palette[idx] : 0;
    if (c >= 0) {
        st_palette[idx] = c & 0x0FFF;
        st_palette_valid = 1;
        dac_write(idx, c & 0x0FFF);
    }
    return old;
}

void vga_set_palette(const UWORD *p)
{
    int i;
    if (!p)
        return;
    for (i = 0; i < 16; i++) {
        st_palette[i] = p[i] & 0x0FFF;
        dac_write(i, st_palette[i]);
    }
    st_palette_valid = 1;
}
