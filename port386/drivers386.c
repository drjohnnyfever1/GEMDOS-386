/*
 * drivers386.c - protected-mode PC drivers using I/O ports only:
 * PIC, PIT at 200 Hz, PS/2 keyboard and mouse, ATA PIO, VGA text output.
 * No PC BIOS calls.
 */
#include "port386.h"

extern void kbd_int(UBYTE scancode);
#ifdef PORT386
extern UBYTE pc_ikbd_paused;
void pc_mouse_report(signed char *rel, unsigned char ps2);
#endif
extern void call_mousevec(SBYTE *packet);

/* ---- PIC ------------------------------------------------------------- */
/* ~1 us I/O delay on the POST port: old ISA bridges lose back-to-back
 * writes to the 8259 PICs and the 8253 PIT. */
/* io_wait(): outb(0x80, 0), from port386.h */

static void eoi(int irq)
{
    if (irq >= 8) {
        outb(0xA0, 0x20);
        io_wait();
    }
    outb(0x20, 0x20);
    io_wait();
}

void pic_init(void)
{
    outb(0x20, 0x11); io_wait();          /* start init, expect 4 bytes */
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait();          /* master IRQs at 0x20 */
    outb(0xA1, 0x28); io_wait();          /* slave IRQs at 0x28 */
    outb(0x21, 0x04); io_wait();          /* slave is on master IRQ 2 */
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();          /* 8086 mode */
    outb(0xA1, 0x01); io_wait();
    outb(0x21, 0xF8); io_wait();          /* unmask timer, keyboard, cascade */
    outb(0xA1, 0xFF); io_wait();          /* all slave IRQs masked; ps2_init()
                                           * unmasks IRQ12 only for a PS/2 mouse */
}

/* ---- PIT ------------------------------------------------------------- */
void pit_init(void)
{
    UWORD div = 5966;                     /* 1193182 / 200 */
    outb(0x43, 0x36); io_wait();          /* channel 0, low then high byte, square wave */
    outb(0x40, div & 0xff); io_wait();
    outb(0x40, div >> 8); io_wait();
}

/* ---- PS/2 controller ------------------------------------------------- */
/* bounded waits so a missing controller cannot hang the boot */
static int kbc_wait_in(void)
{
    ULONG n = 100000;
    while ((inb(0x64) & 0x02) && --n) ;
    return n != 0;
}
static int kbc_wait_out(void)
{
    ULONG n = 100000;
    while (!(inb(0x64) & 0x01) && --n) ;
    return n != 0;
}

static void kbc_flush(void)
{
    int i;
    for (i = 0; i < 32 && (inb(0x64) & 0x01); i++)
        inb(0x60);
}

static int kbc_cmd(UBYTE c)
{
    if (!kbc_wait_in())
        return -1;
    outb(0x64, c);
    return 0;
}

static int kbc_read_config(UBYTE *c)
{
    if (kbc_cmd(0x20) < 0 || !kbc_wait_out())
        return -1;
    *c = inb(0x60);
    return 0;
}

static int kbc_write_config(UBYTE c)
{
    if (kbc_cmd(0x60) < 0 || !kbc_wait_in())
        return -1;
    outb(0x60, c);
    return 0;
}

/* wait for an output byte that came from the aux (mouse) port: status bit 5 */
static int kbc_read_aux(UBYTE *b)
{
    ULONG n = 100000;
    while (--n) {
        UBYTE st = inb(0x64);
        if (st & 0x01) {
            UBYTE v = inb(0x60);
            if (st & 0x20) {
                *b = v;
                return 0;
            }
            /* keyboard byte while waiting for the mouse: drop it */
        }
    }
    return -1;
}

/* send one byte to the mouse; returns 0 if the mouse answered 0xFA (ACK) */
static int mouse_cmd_ack(UBYTE cmd)
{
    UBYTE ack;
    int tries;
    if (kbc_cmd(0xD4) < 0 || !kbc_wait_in())
        return -1;
    outb(0x60, cmd);
    for (tries = 0; tries < 4; tries++) {
        if (kbc_read_aux(&ack) < 0)
            return -1;
        if (ack == 0xFA)
            return 0;
        if (ack == 0xFE) {              /* resend */
            if (kbc_cmd(0xD4) < 0 || !kbc_wait_in())
                return -1;
            outb(0x60, cmd);
        }
    }
    return -1;
}

int port386_ps2_mouse_present;

/*
 * AT keyboard + optional PS/2 mouse on the 8042.
 * Many 386/486 AT boards have no auxiliary port.  The aux channel is only
 * trusted if enabling it (0xA8) clears command-byte bit 5 (aux clock
 * disabled), the aux interface test (0xA9) returns 0x00, and the mouse
 * acknowledges Set Defaults (0xF6) with 0xFA.  Otherwise the aux port is
 * disabled again, aux IRQ12 stays off in the 8042 and masked on the slave
 * PIC, and the keyboard is left enabled.
 */
void ps2_init(void)
{
    UBYTE cfg = 0, t = 0xFF;
    int aux = 1, i;

    port386_ps2_mouse_present = 0;
    kbc_cmd(0xAD);                        /* disable keyboard */
    kbc_cmd(0xA7);                        /* disable mouse */
    kbc_flush();

    if (kbc_read_config(&cfg) < 0)
        cfg = 0x40;                       /* no readable config: assume AT keyboard */
    /* both IRQs off during probing, translation on, keyboard clock on, aux clock off */
    cfg &= ~(0x01 | 0x02 | 0x10);
    cfg |= 0x40 | 0x20;
    kbc_write_config(cfg);

    kbc_cmd(0xA8);                        /* enable aux port */
    if (kbc_read_config(&t) < 0 || (t & 0x20))
        aux = 0;                          /* bit 5 still set: no aux channel */
    if (aux) {
        kbc_cmd(0xA9);                    /* aux interface test */
        if (!kbc_wait_out() || inb(0x60) != 0x00)
            aux = 0;
    }
    if (aux) {
        kbc_flush();
        if (mouse_cmd_ack(0xF6) < 0)      /* set defaults, expect ACK */
            aux = 0;
    }
    if (aux && mouse_cmd_ack(0xF4) < 0)   /* enable reporting */
        aux = 0;

    if (aux) {
        port386_ps2_mouse_present = 1;
        cfg |= 0x01 | 0x02;               /* keyboard IRQ1 + aux IRQ12 */
        cfg &= ~(0x10 | 0x20);
        kbc_write_config(cfg);
        kbc_cmd(0xAE);
        kbc_cmd(0xA8);
    } else {
        kbc_cmd(0xA7);                    /* disable aux port */
        /* No auxiliary mouse.  On PS/2 controllers bit 5 disables the aux
         * clock, but on AT-class 8042 firmware (IBM AT and many 386 boards)
         * bit 5 selects XT keyboard mode, which turns off set-2 to set-1
         * translation.  Leave bit 5 clear so an AT keyboard keeps delivering
         * translated set-1 scancodes; the aux port itself stays disabled by
         * command 0xA7 and IRQ12 stays masked. */
        cfg |= 0x01;                      /* keyboard IRQ1 on, aux IRQ12 off */
        cfg &= ~(0x02 | 0x10 | 0x20);
        kbc_write_config(cfg);
        kbc_cmd(0xAE);                    /* keyboard stays enabled */
    }

    /* Drain any reply still in the controller output buffer, so the first
     * mouse interrupt does not store an ACK as packet byte 0 (that left
     * midx at 1 and every later packet was misaligned). */
    for (i = 0; i < 1000 && (inb(0x64) & 0x01); i++)
        inb(0x60);

    if (aux) {
        outb(0xA1, inb(0xA1) & ~0x10);     /* unmask IRQ12 */
        io_wait();
    } else {
        outb(0xA1, inb(0xA1) | 0x10);      /* keep IRQ12 masked */
        io_wait();
    }
}

static int extended;

void irq1_keyboard(void)                  /* vector 0x21 */
{
    UBYTE b = inb(0x60);
    if (b == 0xE0) {
        extended = 1;
    } else if (b == 0xE1) {
        extended = 2;                     /* Pause sends a long sequence: drop it */
    } else if (extended == 2) {
        extended = 0;
    } else {
        if (!(extended && (b == 0x2A || b == 0xAA || b == 0x36 || b == 0xB6)))
#ifdef PORT386
            if (!pc_ikbd_paused)    /* PORT386: IKBD command 0x13 pauses output */
#endif
            kbd_int(b);
        extended = 0;
    }
    eoi(1);
}

static UBYTE mpkt[3];
static int midx;

void irq12_mouse(void)                    /* vector 0x2C */
{
    UBYTE b = inb(0x60);
    SBYTE out[3];

    if (midx == 0 && (b == 0xFA || b == 0xAA)) {  /* leftover ACK / self-test reply */
        eoi(12);
        return;
    }
    if (midx == 0 && !(b & 0x08)) {       /* first byte always has bit 3 set */
        eoi(12);
        return;
    }
    mpkt[midx++] = b;
    if (midx == 3) {
        midx = 0;
        if (!(mpkt[0] & 0xC0)) {          /* ignore overflow */
            out[0] = (SBYTE)0xF8;
            if (mpkt[0] & 0x01) out[0] |= 0x02;   /* left */
            if (mpkt[0] & 0x02) out[0] |= 0x01;   /* right */
            out[1] = (SBYTE)mpkt[1];
            out[2] = (SBYTE)-mpkt[2];
#ifdef PORT386
            pc_mouse_report(out, mpkt[0]);
#else
            call_mousevec(out);
#endif
        }
    }
    eoi(12);
}


#ifdef PORT386
/* PORT386: mouse reports follow the mode set by IKBD commands (bios/ikbd.c). */
extern UBYTE pc_mouse_mode, pc_ikbd_paused, pc_mouse_sx, pc_mouse_sy;
extern UBYTE pc_mouse_kx, pc_mouse_ky, pc_mouse_ytop;
extern UWORD pc_mouse_xmax, pc_mouse_ymax, pc_mouse_x, pc_mouse_y;
extern void call_mousevec(SBYTE *packet);
static UBYTE pc_last_btn = 0xff;
static WORD pc_kacc_x, pc_kacc_y;

static void pc_key_tap(UBYTE sc)
{
    kbd_int(sc);
    kbd_int(sc | 0x80);
}

void pc_mouse_report(SBYTE *rel, UBYTE ps2)
{
    int dx = rel[1], dy = rel[2];        /* dy positive downwards */
    UBYTE btn = ps2 & 0x03;              /* bit 0 left, bit 1 right */
    if (pc_ikbd_paused || pc_mouse_mode == 0)
        return;
    if (pc_mouse_mode == 1) {
        call_mousevec(rel);
        return;
    }
    if (pc_mouse_mode == 2) {
        /* absolute: 0xf7, buttons, x hi, x lo, y hi, y lo */
        SBYTE pkt[6];
        LONG x = pc_mouse_x + dx / pc_mouse_sx;
        LONG y = pc_mouse_y + (pc_mouse_ytop ? dy : -dy) / pc_mouse_sy;
        if (x < 0) x = 0;
        if (x > pc_mouse_xmax) x = pc_mouse_xmax;
        if (y < 0) y = 0;
        if (y > pc_mouse_ymax) y = pc_mouse_ymax;
        pc_mouse_x = (UWORD)x;
        pc_mouse_y = (UWORD)y;
        pkt[0] = (SBYTE)0xf7;
        pkt[1] = (SBYTE)(((btn & 1) << 2) | ((btn & 2) >> 1));
        pkt[2] = (SBYTE)(x >> 8);
        pkt[3] = (SBYTE)x;
        pkt[4] = (SBYTE)(y >> 8);
        pkt[5] = (SBYTE)y;
        call_mousevec(pkt);
        pc_last_btn = btn;
        return;
    }
    /* keycode mode: cursor keys after enough motion, button keys */
    pc_kacc_x += dx;
    pc_kacc_y += dy;
    while (pc_kacc_x >= pc_mouse_kx) { pc_kacc_x -= pc_mouse_kx; pc_key_tap(0x4d); }
    while (pc_kacc_x <= -pc_mouse_kx) { pc_kacc_x += pc_mouse_kx; pc_key_tap(0x4b); }
    while (pc_kacc_y >= pc_mouse_ky) { pc_kacc_y -= pc_mouse_ky; pc_key_tap(0x50); }
    while (pc_kacc_y <= -pc_mouse_ky) { pc_kacc_y += pc_mouse_ky; pc_key_tap(0x48); }
    if (pc_last_btn != 0xff) {
        if ((btn ^ pc_last_btn) & 1)
            kbd_int((btn & 1) ? 0x74 : 0xf4);    /* left button: Insert */
        if ((btn ^ pc_last_btn) & 2)
            kbd_int((btn & 2) ? 0x75 : 0xf5);    /* right button: Home */
    }
    pc_last_btn = btn;
}
#endif
/* ---- ATA PIO, primary master ---------------------------------------- */
#define IDE_DATA     0x1F0
#define IDE_ERROR    0x1F1
#define IDE_SECCNT   0x1F2
#define IDE_SECNUM   0x1F3
#define IDE_CYLLOW   0x1F4
#define IDE_CYLHIGH  0x1F5
#define IDE_HEAD     0x1F6
#define IDE_STATUS   0x1F7
#define IDE_CONTROL  0x3F6

static void ata_legacy_delay_400ns(void)
{
    inb(IDE_CONTROL); inb(IDE_CONTROL); inb(IDE_CONTROL); inb(IDE_CONTROL);
}

static int ata_wait(int need_drq)
{
    ULONG n = 10000000;
    UBYTE s;
    ata_legacy_delay_400ns();
    do {
        s = inb(IDE_STATUS);
        if (!(s & 0x80)) {
            if (s & 0x21)
                return -1;
            if (!need_drq || (s & 0x08))
                return 0;
        }
    } while (--n);
    return -1;
}

static void ata_setup(ULONG lba, UWORD count)
{
    outb(IDE_HEAD, 0xE0 | ((lba >> 24) & 0x0f));
    ata_legacy_delay_400ns();
    outb(IDE_SECCNT, count & 0xff);
    outb(IDE_SECNUM, lba & 0xff);
    outb(IDE_CYLLOW, (lba >> 8) & 0xff);
    outb(IDE_CYLHIGH, (lba >> 16) & 0xff);
}

LONG ata_read_sectors(ULONG lba, UWORD count, void *buf)
{
    UWORD *p = buf;
    UWORD s;
    while (count--) {
        ata_setup(lba++, 1);
        outb(IDE_STATUS, 0x20);
        if (ata_wait(1))
            return -1;
        for (s = 0; s < 256; s++)
            *p++ = inw(IDE_DATA);
    }
    return 0;
}

LONG ata_write_sectors(ULONG lba, UWORD count, const void *buf)
{
    const UWORD *p = buf;
    UWORD s;
    while (count--) {
        ata_setup(lba++, 1);
        outb(IDE_STATUS, 0x30);
        if (ata_wait(1))
            return -1;
        for (s = 0; s < 256; s++)
            outw(IDE_DATA, *p++);
        if (ata_wait(0))
            return -1;
    }
    return 0;
}

int ata_identify(void)
{
    UWORD buf[256];
    outb(IDE_HEAD, 0xE0);
    ata_legacy_delay_400ns();
    if (inb(IDE_STATUS) == 0xff)
        return 0;                         /* no device */
    outb(IDE_STATUS, 0xEC);
    ata_legacy_delay_400ns();
    if (inb(IDE_STATUS) == 0)
        return 0;
    if (ata_wait(1))
        return 0;
    for (int i = 0; i < 256; i++)
        buf[i] = inw(IDE_DATA);
    return 1;
}

/* ---- VGA text console for early messages ----------------------------- */
static volatile UWORD *const vga_text = (volatile UWORD *)0xB8000;
static int vga_pos;

void vga_putc(char c)
{
    if (c == '\n') {
        vga_pos = (vga_pos / 80 + 1) * 80;
    } else {
        vga_text[vga_pos++] = 0x0F00 | (UBYTE)c;
    }
    if (vga_pos >= 80 * 25)
        vga_pos = 0;
}

void vga_puts(const char *s)
{
    while (*s)
        vga_putc(*s++);
}

void vga_puthex(ULONG v)
{
    static const char hex[] = "0123456789ABCDEF";
    int i;
    vga_puts("0x");
    for (i = 28; i >= 0; i -= 4)
        vga_putc(hex[(v >> i) & 0xf]);
}

void vga_clear(void)
{
    int i;
    for (i = 0; i < 80 * 25; i++)
        vga_text[i] = 0x0F20;
    vga_pos = 0;
}

#ifdef PORT386
/* ---- COM1 Microsoft serial mouse -------------------------------------
 *
 * COM1 = 0x3F8, IRQ4.  Pure port I/O.  COM1 is claimed only when a
 * Microsoft mouse answers the DTR/RTS reset with 'M'; otherwise COM1 is
 * left exactly as serial386.c configures it for AUX:/BIOS serial I/O.
 */
#define COM1            0x3F8
#define COM_DATA        0
#define COM_IER         1
#define COM_FCR         2
#define COM_LCR         3
#define COM_MCR         4
#define COM_LSR         5
#define COM_SCR         7

int pc_com1_mouse;              /* 1 = COM1 belongs to a serial mouse */

/* delay using PIT channel 2 in mode 0 (polled through port 0x61 bit 5) */
static void pit2_delay_ms(ULONG ms)
{
    UBYTE save = inb(0x61);
    while (ms--) {
        UWORD count = 1193;             /* 1 ms of the 1.193182 MHz PIT clock */
        ULONG guard = 4000000;
        outb(0x61, save & ~0x03);       /* gate low, speaker off */
        outb(0x43, 0xB0);               /* channel 2, lo/hi, mode 0 */
        outb(0x42, count & 0xff);
        outb(0x42, count >> 8);
        outb(0x61, (save & ~0x02) | 0x01);  /* gate high */
        while (!(inb(0x61) & 0x20) && --guard)
            ;
    }
    outb(0x61, save & ~0x01);
}

static int com1_present(void)
{
    UBYTE save = inb(COM1 + COM_SCR), v1, v2;
    outb(COM1 + COM_SCR, 0x5A);
    v1 = inb(COM1 + COM_SCR);
    outb(COM1 + COM_SCR, 0xA5);
    v2 = inb(COM1 + COM_SCR);
    outb(COM1 + COM_SCR, save);
    if (v1 == 0x5A && v2 == 0xA5)
        return 1;
    /* 8250 has no scratch register: check that LSR is not a floating 0xFF */
    return inb(COM1 + COM_LSR) != 0xFF && inb(COM1 + COM_IER) != 0xFF;
}

static UBYTE sm_pkt[3];
static int sm_idx;

void irq4_com1(void)
{
    int guard = 64;
    if (!pc_com1_mouse) {
        eoi(4);
        return;
    }
    while (guard-- && (inb(COM1 + COM_LSR) & 0x01)) {
        UBYTE b = inb(COM1 + COM_DATA) & 0x7F;
        SBYTE out[3];
        int dx, dy, lb, rb;
        UBYTE btn;

        if (b & 0x40) {                 /* first byte of a packet */
            sm_pkt[0] = b;
            sm_idx = 1;
            continue;
        }
        if (sm_idx == 0)
            continue;                   /* waiting for a first byte */
        if (sm_idx == 1) {
            sm_pkt[1] = b;
            sm_idx = 2;
            continue;
        }
        sm_pkt[2] = b;
        sm_idx = 0;

        lb = (sm_pkt[0] >> 5) & 1;
        rb = (sm_pkt[0] >> 4) & 1;
        dx = (signed char)(((sm_pkt[0] & 0x03) << 6) | (sm_pkt[1] & 0x3F));
        dy = (signed char)(((sm_pkt[0] & 0x0C) << 4) | (sm_pkt[2] & 0x3F));
        btn = (UBYTE)(lb | (rb << 1));  /* PS/2 layout: bit 0 left, bit 1 right */

        /* same IKBD relative packet the PS/2 handler builds:
         * dy positive downwards (Microsoft serial dy is already down) */
        out[0] = (SBYTE)0xF8;
        if (lb) out[0] |= 0x02;
        if (rb) out[0] |= 0x01;
        out[1] = (SBYTE)dx;
        out[2] = (SBYTE)dy;
        pc_mouse_report(out, btn);
    }
    eoi(4);
}

void serial_mouse_init(void)
{
    int i, got = 0;
    pc_com1_mouse = 0;
    if (!com1_present())
        return;

    /* 1200 baud, 7 data bits, no parity, 1 stop bit */
    outb(COM1 + COM_IER, 0x00);
    outb(COM1 + COM_LCR, 0x80);
    outb(COM1 + COM_DATA, 96);          /* divisor 96 = 1200 baud */
    outb(COM1 + COM_IER, 0x00);
    outb(COM1 + COM_LCR, 0x02);         /* 7N1 */
    outb(COM1 + COM_FCR, 0x01);         /* FIFO, 1-byte trigger */

    /* discard stale bytes before the reset */
    for (i = 0; i < 64 && (inb(COM1 + COM_LSR) & 0x01); i++)
        (void)inb(COM1 + COM_DATA);

    /* power-cycle the mouse: DTR/RTS low, then DTR+RTS+OUT2 */
    outb(COM1 + COM_MCR, 0x00);
    pit2_delay_ms(20);
    outb(COM1 + COM_MCR, 0x0B);

    for (i = 0; i < 250; i++) {         /* up to 250 ms for the signature */
        if (inb(COM1 + COM_LSR) & 0x01) {
            UBYTE b = inb(COM1 + COM_DATA) & 0x7F;
            if (b == 'M') {
                got = 1;
                break;
            }
        }
        pit2_delay_ms(1);
    }
    if (!got)
        return;                         /* leave COM1 for serial386.c */

    pc_com1_mouse = 1;
    sm_idx = 0;
    outb(COM1 + COM_IER, 0x01);         /* received-data interrupt */
    {
        extern void irq4_com1_entry(void);
        set_gate(0x24, irq4_com1_entry);
    }
    outb(0x21, inb(0x21) & ~0x10);      /* unmask IRQ4 */
    outb(0x80, 0);
}
#endif
