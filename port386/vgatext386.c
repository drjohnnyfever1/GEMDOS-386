/*
 * vgatext386.c - PORT386 native 80x25 VGA hardware text mode (0xB8000)
 * VT52 console, used by the text-mode CLI boot option of the regular
 * kernel and by the dedicated GEMDOS CLI text-mode kernel.
 *
 * When port386_text_mode == 0 nothing here is called and the graphics
 * VT52 console in bios/vt52.c behaves exactly as before.
 * No PC BIOS calls.
 */
#include "emutos.h"
#include "bios.h"
#include "fonthdr.h"
#include "lineavars.h"
#include "conout.h"
#include "sound.h"
#include "tosvars.h"
#include "string.h"
#include "port386.h"

extern int vga_gfx_active;

#ifdef PORT386_TEXT_ONLY
int port386_text_mode = 1;      /* dedicated CLI kernel: text mode from the start */
#else
int port386_text_mode = 0;      /* regular kernel: set when the user presses T */
#endif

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

/* Standard VGA mode 03h register values (OSDev "VGA Hardware") */
static const UBYTE seq03[5]   = { 0x03, 0x00, 0x03, 0x00, 0x03 };
static const UBYTE crtc03[25] = {
    0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF, 0x1F, 0x00, 0x4F,
    0x0D, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x28,
    0x1F, 0x96, 0xB9, 0xA3, 0xFF
};
static const UBYTE gc03[9]    = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0E, 0x00, 0xFF };
static const UBYTE ac03[21]   = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x04, 0x00, 0x0F, 0x08, 0x00
};
/* standard VGA DAC colours 0-15 (6-bit components) */
static const UBYTE dac03[16][3] = {
    { 0,  0,  0}, { 0,  0, 42}, { 0, 42,  0}, { 0, 42, 42},
    {42,  0,  0}, {42,  0, 42}, {42, 21,  0}, {42, 42, 42},
    {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63},
    {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63}
};

extern const struct font_head fnt_st_8x16;

/*
 * Load an 8x16 font into VGA plane 2.  The EmuTOS font raster is stored
 * row by row (form_width bytes per row, one byte per character).  On the
 * little-endian 386 the UWORD data is byte swapped until
 * fix_font_byte_order() has run (font_init), so swap pairs here if needed.
 */
static int font_fixed;
void port386_fonts_fixed(void) { font_fixed = 1; }

static void load_font(void)
{
    volatile UBYTE *vram = (volatile UBYTE *)0xA0000;
    const UBYTE *dat = (const UBYTE *)fnt_st_8x16.dat_table;
    UWORD fw = fnt_st_8x16.form_width;
    int c, r;

    voutb(0x3C4, 0x00); voutb(0x3C5, 0x01);      /* sequencer reset */
    voutb(0x3C4, 0x02); voutb(0x3C5, 0x04);      /* write plane 2 */
    voutb(0x3C4, 0x04); voutb(0x3C5, 0x06);      /* sequential addressing */
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x03);
    voutb(0x3CE, 0x04); voutb(0x3CF, 0x02);      /* read plane 2 */
    voutb(0x3CE, 0x05); voutb(0x3CF, 0x00);
    voutb(0x3CE, 0x06); voutb(0x3CF, 0x00);      /* map at A0000 */

    for (c = 0; c < 256; c++) {
        for (r = 0; r < 16; r++) {
            ULONG off = (ULONG)r * fw + c;
            UBYTE b = font_fixed ? dat[off] : dat[off ^ 1];
            vram[c * 32 + r] = b;
        }
        for (; r < 32; r++)
            vram[c * 32 + r] = 0;
    }

    voutb(0x3C4, 0x00); voutb(0x3C5, 0x01);
    voutb(0x3C4, 0x02); voutb(0x3C5, 0x03);
    voutb(0x3C4, 0x04); voutb(0x3C5, 0x03);
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x03);
    for (c = 0; c < 9; c++) { voutb(0x3CE, c); voutb(0x3CF, gc03[c]); }
}

#define COLS 80
#define ROWS 25
static volatile UWORD *const textmem = (volatile UWORD *)0xB8000;

/* Atari ST colour index -> VGA text colour */
static const UBYTE st2vga[16] = {
    15, 4, 2, 14, 1, 5, 3, 7, 8, 12, 10, 6, 9, 13, 11, 0
};

static int cx, cy;
static int fg = 15, bg = 0;         /* Atari indices: 15 black, 0 white */
static int revid, wrap, cursor_visible = 1, disab;
static int saved_x, saved_y, have_saved;
static int st_state, st_row;        /* 0 normal, 1 esc, 2 Y row, 3 Y col, 4 fg, 5 bg */

static UBYTE attr(void)
{
    UBYTE f = st2vga[fg & 15], b = st2vga[bg & 15];
    if (revid) { UBYTE t = f; f = b; b = t; }
    return (UBYTE)((b << 4) | f);
}

static UBYTE blank_attr(void)
{
    return (UBYTE)((st2vga[bg & 15] << 4) | st2vga[fg & 15]);
}

static void hw_cursor_shape(void)
{
    voutb(0x3D4, 0x0A);
    voutb(0x3D5, cursor_visible && !disab ? 0x0D : 0x20);
    voutb(0x3D4, 0x0B);
    voutb(0x3D5, 0x0F);
}

static void hw_cursor_pos(void)
{
    UWORD p = (UWORD)(cy * COLS + cx);
    voutb(0x3D4, 0x0E); voutb(0x3D5, p >> 8);
    voutb(0x3D4, 0x0F); voutb(0x3D5, p & 0xFF);
}

static void fill(int x0, int y0, int x1, int y1)
{
    int x, y;
    UWORD v = (UWORD)((blank_attr() << 8) | ' ');
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > COLS - 1) x1 = COLS - 1;
    if (y1 > ROWS - 1) y1 = ROWS - 1;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            textmem[y * COLS + x] = v;
}

static void move(int x, int y)
{
    if (x < 0) x = 0;
    if (x > COLS - 1) x = COLS - 1;
    if (y < 0) y = 0;
    if (y > ROWS - 1) y = ROWS - 1;
    cx = x; cy = y;
    hw_cursor_pos();
}

/* scroll lines top..ROWS-1 up by one, blank bottom line */
static void t_scroll_up(int top)
{
    int i;
    for (i = top * COLS; i < (ROWS - 1) * COLS; i++)
        textmem[i] = textmem[i + COLS];
    fill(0, ROWS - 1, COLS - 1, ROWS - 1);
}

/* scroll lines start..ROWS-1 down by one, blank the start line */
static void t_scroll_down(int start)
{
    int i;
    for (i = ROWS * COLS - 1; i >= (start + 1) * COLS; i--)
        textmem[i] = textmem[i - COLS];
    fill(0, start, COLS - 1, start);
}

static void lf(void)
{
    if (cy != ROWS - 1)
        move(cx, cy + 1);
    else
        t_scroll_up(0);
}

static void put_char(UBYTE ch)
{
    textmem[cy * COLS + cx] = (UWORD)((attr() << 8) | ch);
    if (cx == COLS - 1) {
        if (wrap) {
            cx = 0;
            lf();
            hw_cursor_pos();
        }
    } else {
        move(cx + 1, cy);
    }
}

static void clear_home(void)
{
    fill(0, 0, COLS - 1, ROWS - 1);
    move(0, 0);
}

static void erase_eol(void)
{
    fill(cx, cy, COLS - 1, cy);
}

static void erase_bol(void)
{
    fill(0, cy, cx, cy);
}

static void insert_line(void)
{
    t_scroll_down(cy);
    move(0, cy);
}

static void delete_line(void)
{
    t_scroll_up(cy);
    move(0, cy);
}

static void esc_cmd(UBYTE ch)
{
    switch (ch) {
    case 'A': if (cy) move(cx, cy - 1); break;
    case 'B': if (cy != ROWS - 1) move(cx, cy + 1); break;
    case 'C': if (cx != COLS - 1) move(cx + 1, cy); break;
    case 'D': if (cx) move(cx - 1, cy); break;
    case 'E': clear_home(); break;
    case 'H': move(0, 0); break;
    case 'I':                                   /* reverse line feed */
        if (cy) move(cx, cy - 1);
        else { int sx = cx; t_scroll_down(0); move(sx, 0); }
        break;
    case 'J':
        erase_eol();
        if (cy != ROWS - 1) fill(0, cy + 1, COLS - 1, ROWS - 1);
        break;
    case 'K': erase_eol(); break;
    case 'L': insert_line(); break;
    case 'M': delete_line(); break;
    case 'Y': st_state = 2; return;
    case 'b': st_state = 4; return;
    case 'c': st_state = 5; return;
    case 'd':
        erase_bol();
        if (cy) fill(0, 0, COLS - 1, cy - 1);
        break;
    case 'e': disab = 0; cursor_visible = 1; hw_cursor_shape(); break;
    case 'f': cursor_visible = 0; hw_cursor_shape(); break;
    case 'j': saved_x = cx; saved_y = cy; have_saved = 1; break;
    case 'k': if (have_saved) move(saved_x, saved_y); else move(0, 0); have_saved = 0; break;
    case 'l': fill(0, cy, COLS - 1, cy); move(0, cy); break;
    case 'o': erase_bol(); break;
    case 'p': revid = 1; break;
    case 'q': revid = 0; break;
    case 'v': wrap = 1; break;
    case 'w': wrap = 0; break;
    default: break;
    }
    st_state = 0;
}

void port386_text_cputc(WORD wch)
{
    UBYTE ch = LOBYTE(wch);

    switch (st_state) {
    case 1: esc_cmd(ch); return;
    case 2: st_row = ch - 32; st_state = 3; return;
    case 3: move(ch - 32, st_row); st_state = 0; return;
    case 4: fg = ch & 15; st_state = 0; return;
    case 5: bg = ch & 15; st_state = 0; return;
    default: break;
    }

    if (ch >= ' ') {
        put_char(ch);
    } else if (ch == 0x1b) {
        st_state = 1;
    } else {
        switch (ch) {
        case 7:  if (conterm & 4) bell(); break;
        case 8:  if (cx) move(cx - 1, cy); break;
        case 9:  move((cx & ~7) + 8, cy); break;
        case 10: case 11: case 12: lf(); break;
        case 13: move(0, cy); break;
        default: break;
        }
    }
}

void port386_text_vt52_init(void)
{
    cx = cy = 0;
    fg = 15; bg = 0;
    revid = 0; wrap = 0; disab = 0;
    cursor_visible = 1;
    have_saved = 0;
    st_state = 0;
    v_cel_mx = COLS - 1;
    v_cel_my = ROWS - 1;
    v_cel_ht = 16;
    v_col_fg = 15;
    v_col_bg = 0;
    clear_home();
    hw_cursor_shape();
    hw_cursor_pos();
}

WORD port386_text_cursconf(WORD function, WORD operand)
{
    (void)operand;
    switch (function) {
    case 0: cursor_visible = 0; hw_cursor_shape(); break;
    case 1: cursor_visible = 1; disab = 0; hw_cursor_shape(); break;
    default: break;
    }
    return 0;
}

/*
 * Switch the VGA to 80x25 colour text mode 03h with the EmuTOS 8x16 font.
 */
void vga_set_mode03(void)
{
    int i;

    vga_gfx_active = 0;                 /* vga_refresh() must not touch 0xA0000 */

    vinb(0x3DA);
    voutb(0x3C0, 0x00);                 /* disable video output */

    /* hold the sequencer in synchronous reset while clocks and sequencer
     * registers are programmed, then release it */
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x01);
    voutb(0x3C2, 0x67);                 /* misc output: colour, 28 MHz clock */
    for (i = 1; i < 5; i++) { voutb(0x3C4, i); voutb(0x3C5, seq03[i]); }
    voutb(0x3C4, 0x00); voutb(0x3C5, 0x03);

    /* unlock CRTC registers 0x00..0x07 (clear CRTC 0x11 bit 7) */
    voutb(0x3D4, 0x11); voutb(0x3D5, vinb(0x3D5) & 0x7F);
    for (i = 0; i < 25; i++) {
        voutb(0x3D4, i);
        /* keep bit 7 clear while writing, so 0x00..0x07 stay writable */
        voutb(0x3D5, i == 0x11 ? (crtc03[i] & 0x7F) : crtc03[i]);
    }
    for (i = 0; i < 9; i++) { voutb(0x3CE, i); voutb(0x3CF, gc03[i]); }
    for (i = 0; i < 21; i++) {
        vinb(0x3DA);
        voutb(0x3C0, i); voutb(0x3C0, ac03[i]);
    }

    load_font();

    /* standard text DAC colours (mode 12h may have loaded the ST palette) */
    voutb(0x3C6, 0xFF);
    for (i = 0; i < 16; i++) {
        voutb(0x3C8, i);
        voutb(0x3C9, dac03[i][0]);
        voutb(0x3C9, dac03[i][1]);
        voutb(0x3C9, dac03[i][2]);
    }

    for (i = 0; i < COLS * ROWS; i++)
        textmem[i] = 0x0F20;

    vinb(0x3DA);
    voutb(0x3C0, 0x20);                 /* enable video output */
    cursor_visible = 1;
    hw_cursor_shape();
}
