/*
 * serial386.c - PC serial ports (16550 UART) for the GEMDOS 386 port.
 *
 * BIOS device 1 (AUX) is the serial port.  COM1 and COM2 are driven
 * directly through their I/O ports, no BIOS calls.  Received bytes are
 * moved into the RS-232 input buffer by polling (from the BIOS calls and
 * from the 200 Hz timer), transmitted bytes are written when the UART
 * transmitter is empty.
 *
 * BIOS device 1 is mapped to COM1 by default; XBIOS Bconmap(6) selects
 * COM1 and Bconmap(7) selects COM2 (same numbering as the Atari ports).
 */
#include "emutos.h"
#include "bios.h"
#include "serport.h"
#include "iorec.h"
#include "tosvars.h"

extern LONG (*bconstat_vec[])(void);
extern LONG (*bconin_vec[])(void);
extern LONG (*bcostat_vec[])(void);
extern LONG (*bconout_vec[])(WORD, WORD);

#define UART_DATA 0
#define UART_IER  1
#define UART_FCR  2
#define UART_LCR  3
#define UART_MCR  4
#define UART_LSR  5
#define UART_MSR  6
#define UART_SCR  7

#define LSR_DR   0x01
#define LSR_THRE 0x20

#define SER_BUFSIZE 256

struct pc_port {
    UWORD base;
    int present;
    UBYTE *ibuf;
    UBYTE *obuf;
    EXT_IOREC io;
    UBYTE lcr;
};

static UBYTE bufs[2][2][SER_BUFSIZE];
static struct pc_port ports[2];
static int cur_port;            /* port mapped to BIOS device 1 */
static int nports;

static __inline__ UBYTE inb(UWORD p)
{
    UBYTE v;
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
static __inline__ void outb(UWORD p, UBYTE v)
{
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(p));
}

static const ULONG baud_table[16] = {
    19200, 9600, 4800, 3600, 2400, 2000, 1800, 1200,
    600, 300, 200, 150, 134, 110, 75, 50
};

static int probe(UWORD base)
{
    UBYTE save, v;
    save = inb(base + UART_SCR);
    outb(base + UART_SCR, 0x5a);
    v = inb(base + UART_SCR);
    outb(base + UART_SCR, 0xa5);
    if (v != 0x5a || inb(base + UART_SCR) != 0xa5) {
        outb(base + UART_SCR, save);
        return 0;
    }
    outb(base + UART_SCR, save);
    return 1;
}

static void set_baud(struct pc_port *p, WORD code)
{
    ULONG div;
    if (code < 0 || code > 15)
        return;
    div = 115200 / baud_table[code];
    p->io.baudrate = code;
    outb(p->base + UART_LCR, inb(p->base + UART_LCR) | 0x80);
    outb(p->base + UART_DATA, div & 0xff);
    outb(p->base + UART_IER, (div >> 8) & 0xff);
    outb(p->base + UART_LCR, inb(p->base + UART_LCR) & 0x7f);
}

/* move received bytes from the UART (and its FIFO) into the input buffer */
extern int pc_com1_mouse;

void pc_serial_poll(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        struct pc_port *p = &ports[i];
        int guard = 64;
        if (!p->present)
            continue;
        if (i == 0 && pc_com1_mouse)
            continue;               /* COM1 belongs to the serial mouse */
        while (guard-- && (inb(p->base + UART_LSR) & LSR_DR)) {
            UBYTE c = inb(p->base + UART_DATA);
            IOREC *in = &p->io.in;
            /* IOREC convention: tail/head point to the last byte written/read */
            WORD tail = in->tail + 1;
            if (tail >= in->size)
                tail = 0;
            if (tail == in->head)
                continue;           /* buffer full: drop */
            in->buf[tail] = c;
            in->tail = tail;
        }
    }
}

static struct pc_port *mapped(void)
{
    return &ports[cur_port];
}

LONG pc_bconstat1(void)
{
    struct pc_port *p = mapped();
    pc_serial_poll();
    return (p->io.in.head == p->io.in.tail) ? 0 : -1;
}

LONG pc_bconin1(void)
{
    struct pc_port *p = mapped();
    IOREC *in = &p->io.in;
    UBYTE c;
    while (!pc_bconstat1())
        ;
    in->head++;
    if (in->head >= in->size)
        in->head = 0;
    c = in->buf[in->head];
    return c & p->io.datamask;
}

LONG pc_bcostat1(void)
{
    struct pc_port *p = mapped();
    if (!p->present)
        return -1;                  /* nothing connected: pretend ready */
    return (inb(p->base + UART_LSR) & LSR_THRE) ? -1 : 0;
}

LONG pc_bconout1(WORD dev, WORD b)
{
    struct pc_port *p = mapped();
    long guard = 2000000;
    (void)dev;
    if (!p->present)
        return 1;
    while (!(inb(p->base + UART_LSR) & LSR_THRE) && --guard)
        ;
    outb(p->base + UART_DATA, (UBYTE)b);
    return 1;
}

/*
 * Rsconf for the mapped port.  ucr is the MFP USART control register value:
 * bits 6-5 word length (00=8, 01=7, 10=6, 11=5), bits 4-3 stop bits
 * (01=1, 1x=2), bits 2-1 parity (00 none, 10 odd, 11 even).
 */
ULONG pc_rsconf1(WORD baud, WORD ctrl, WORD ucr, WORD rsr, WORD tsr, WORD scr)
{
    struct pc_port *p = mapped();
    ULONG old = ((ULONG)p->lcr << 24);
    (void)rsr; (void)tsr; (void)scr;

    if (baud == -2)
        return p->io.baudrate;
    if (baud >= 0 && baud <= 15 && p->present)
        set_baud(p, baud);
    if (ctrl >= 0 && ctrl <= 3)
        p->io.flowctrl = ctrl;
    if (ucr >= 0) {
        UBYTE lcr = 0;
        int len = (ucr >> 5) & 3;           /* 0=8,1=7,2=6,3=5 bits */
        lcr |= (3 - len) & 3;     /* LCR bits 1-0: 3=8 bits ... 0=5 bits */
        if (((ucr >> 3) & 3) >= 2)
            lcr |= 0x04;                    /* 2 stop bits */
        switch ((ucr >> 1) & 3) {
        case 2: lcr |= 0x08; break;         /* odd parity */
        case 3: lcr |= 0x18; break;         /* even parity */
        }
        p->lcr = lcr;
        p->io.ucr = ucr;
        p->io.datamask = (len == 0) ? 0xff : (0xff >> len);
        if (p->present)
            outb(p->base + UART_LCR, lcr);
    }
    return old;
}

LONG pc_bconmap(WORD dev)
{
    WORD old = 6 + cur_port;
    if (dev == -1)
        return old;
    if (dev == -2)
        return 0;
    if (dev == 6 || dev == 7) {
        cur_port = dev - 6;
        rs232iorecptr = &ports[cur_port].io;
        return old;
    }
    return 0;
}

static void init_port(int i, UWORD base)
{
    struct pc_port *p = &ports[i];
    p->base = base;
    p->ibuf = bufs[i][0];
    p->obuf = bufs[i][1];
    p->io.in.buf = p->ibuf;
    p->io.in.size = SER_BUFSIZE;
    p->io.in.head = p->io.in.tail = 0;
    p->io.in.low = SER_BUFSIZE / 4;
    p->io.in.high = 3 * SER_BUFSIZE / 4;
    p->io.out.buf = p->obuf;
    p->io.out.size = SER_BUFSIZE;
    p->io.out.head = p->io.out.tail = 0;
    p->io.flowctrl = 0;
    p->io.ucr = 0x88;
    p->io.datamask = 0xff;
    p->lcr = 0x03;
    p->present = probe(base);
    if (i == 0 && pc_com1_mouse) {
        p->present = 0;             /* COM1 is the serial mouse: do not touch it */
        return;
    }
    if (!p->present)
        return;
    nports++;
    outb(base + UART_IER, 0x00);        /* polling, no UART interrupts */
    outb(base + UART_FCR, 0xc7);        /* FIFO enable, clear both FIFOs */
    outb(base + UART_LCR, 0x03);        /* 8N1 */
    outb(base + UART_MCR, 0x0b);        /* DTR, RTS, OUT2 */
    set_baud(p, 1);                     /* 9600 baud, the TOS default */
}

void pc_serial_init(void)
{
    nports = 0;
    init_port(0, 0x3f8);
    init_port(1, 0x2f8);
    cur_port = 0;
    rs232iorecptr = &ports[0].io;
    rsconfptr = pc_rsconf1;
    bconstat_vec[1] = pc_bconstat1;
    bconin_vec[1] = pc_bconin1;
    bcostat_vec[1] = pc_bcostat1;
    bconout_vec[1] = pc_bconout1;
}
