/*
 * floppy386.c - PC floppy disk controller (Intel 8272A / 82077AA) driver
 * for the GEMDOS 386 port.
 *
 * Hardware is accessed directly through I/O ports 0x3F0-0x3F7 and the
 * ISA DMA controller (channel 2).  No BIOS calls.  Transfers use a
 * bounce buffer below 16 MiB that does not cross a 64 KiB DMA boundary.
 * Completion is detected by polling, so IRQ6 is left masked.
 *
 * The geometry is read from the FAT boot sector of the inserted disk
 * (sectors per track and sides); 1.44 MB (18 spt, 2 sides) is assumed
 * when the boot sector has no valid BPB.
 */
#include "emutos.h"
#include "bios.h"
#include "disk.h"
#include "blkdev.h"
#include "tosvars.h"
#include "gemerror.h"
#include "string.h"

#define FDC_DOR  0x3f2
#define FDC_MSR  0x3f4
#define FDC_DATA 0x3f5
#define FDC_CCR  0x3f7

#define MSR_RQM  0x80
#define MSR_DIO  0x40
#define MSR_CB   0x10

extern WORD nflops;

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

/* delay n ticks of 200 Hz.  Uses the 200 Hz system tick while interrupts
 * are enabled; otherwise (or if the tick does not advance) falls back to
 * PIT channel 2 in mode 0, polled through port 0x61 bit 5, so the delay
 * is bounded even before interrupts are enabled. */
static int irq_enabled(void)
{
    ULONG fl;
    __asm__ volatile ("pushfl; popl %0" : "=r"(fl));
    return (fl & 0x200) != 0;
}

static void pit2_delay_ms(ULONG ms)
{
    UBYTE save = inb(0x61);
    while (ms--) {
        UWORD count = 1193;             /* 1 ms of the 1.193182 MHz PIT clock */
        ULONG guard = 4000000;
        outb(0x61, save & ~0x03);       /* gate low, speaker off */
        outb(0x43, 0xB0);               /* channel 2, lo/hi, mode 0 */
        outb(0x80, 0);
        outb(0x42, count & 0xff);
        outb(0x80, 0);
        outb(0x42, count >> 8);
        outb(0x61, (save & ~0x02) | 0x01);  /* gate high */
        while (!(inb(0x61) & 0x20) && --guard)
            ;
    }
    outb(0x61, save & ~0x01);
}

static void delay_ticks(ULONG n)
{
    if (irq_enabled()) {
        ULONG start = hz_200;
        ULONG guard = 200000000;
        while ((hz_200 - start) < n) {
            __asm__ volatile ("sti; hlt");
            if (--guard == 0)
                break;
        }
        if ((hz_200 - start) >= n)
            return;
    }
    pit2_delay_ms(n * 5);
}

/* DMA bounce buffer for ISA DMA channel 2.
 * 18 sectors (one track) = 9216 bytes, aligned to 16 KiB.  Because
 * 9216 <= 16 KiB, a 16 KiB-aligned buffer can never cross a 64 KiB
 * physical boundary: its offset inside a 64 KiB block is 0, 16, 32 or
 * 48 KiB, and 48 KiB + 9216 < 64 KiB.  It lives in kernel bss
 * (0x100000..0x201000), far below the 16 MiB ISA DMA limit.
 * dma_buf_ok() checks both constraints at runtime before every DMA setup. */
#define DMA_BUF_SIZE (18 * 512)
static UBYTE dma_buf[DMA_BUF_SIZE] __attribute__((aligned(16384)));
typedef char dma_buf_fits_16k[(DMA_BUF_SIZE <= 16384) ? 1 : -1];

static int dma_buf_ok(void)
{
    ULONG a = (ULONG)dma_buf;
    if (a + DMA_BUF_SIZE > 0x01000000UL)
        return 0;                       /* must be below 16 MiB */
    if ((a & 0xFFFF) + DMA_BUF_SIZE > 0x10000UL)
        return 0;                       /* must not cross a 64 KiB boundary */
    return 1;
}

static int motor_on[2];
static WORD spt[2] = { 18, 18 };
static WORD sides[2] = { 2, 2 };
static int cur_track[2] = { -1, -1 };
static int fdc_ready;
/* CCR data rate per drive: 0 = 500 kbps (1.44 MB HD), 2 = 250 kbps (720 KB DD).
 * qemu rejects reads/writes whose rate does not match the inserted medium. */
static UBYTE drate[2] = { 0, 0 };
static void set_rate(WORD dev)
{
    outb(FDC_CCR, drate[dev] & 3);
}

static int wait_rqm(void)
{
    ULONG start = hz_200;
    while ((hz_200 - start) < 200) {
        if (inb(FDC_MSR) & MSR_RQM)
            return 0;
    }
    return -1;
}

static int fdc_out(UBYTE b)
{
    if (wait_rqm() < 0)
        return -1;
    if (inb(FDC_MSR) & MSR_DIO)
        return -1;
    outb(FDC_DATA, b);
    return 0;
}

static int fdc_in(void)
{
    if (wait_rqm() < 0)
        return -1;
    if (!(inb(FDC_MSR) & MSR_DIO))
        return -1;
    return inb(FDC_DATA);
}

static void fdc_reset(void)
{
    outb(FDC_DOR, 0x00);
    delay_ticks(1);
    outb(FDC_DOR, 0x0c);            /* not reset, DMA/IRQ enabled */
    delay_ticks(2);
    /* after reset: 4 sense interrupt commands */
    {
        int i;
        for (i = 0; i < 4; i++) {
            fdc_out(0x08);
            fdc_in();
            fdc_in();
        }
    }
    /* specify: step rate 6 ms, head unload 240 ms, head load 16 ms, DMA */
    fdc_out(0x03);
    fdc_out(0xaf);
    fdc_out(0x02);
    outb(FDC_CCR, 0x00);            /* 500 kbps */
    fdc_ready = 1;
}

/* Motor control.  When a motor goes from OFF to ON, wait ~450 ms (90 ticks
 * of 200 Hz) for spin-up before any RECALIBRATE/SEEK/READ/WRITE/FORMAT.
 * The motor is left running after an operation, so consecutive sector
 * transfers find it already on and do not wait again; the 200 Hz timer
 * interrupt switches it off after ~2 s without floppy activity. */
#define MOTOR_SPINUP_TICKS 90           /* 450 ms */
#define MOTOR_OFF_TICKS    400          /* 2 s idle */
static volatile ULONG motor_last_use;

static void motor(WORD dev, int on)
{
    UBYTE dor = 0x0c | (dev & 1);
    if (on) {
        dor |= (dev == 0) ? 0x10 : 0x20;
        outb(FDC_DOR, dor);
        if (!motor_on[dev]) {
            delay_ticks(MOTOR_SPINUP_TICKS);
            motor_on[dev] = 1;
            motor_on[dev ^ 1] = 0;      /* DOR select also drops the other motor bit */
        }
        motor_last_use = hz_200;
    } else {
        outb(FDC_DOR, dor);
        motor_on[dev] = 0;
    }
}

static void motor_release(WORD dev)
{
    (void)dev;
    motor_last_use = hz_200;            /* keep spinning for the next transfer */
}

/* called from the 200 Hz timer interrupt */
void pc_floppy_timer(void)
{
    if ((motor_on[0] || motor_on[1]) && (hz_200 - motor_last_use) > MOTOR_OFF_TICKS) {
        outb(FDC_DOR, 0x0c);
        motor_on[0] = motor_on[1] = 0;
    }
}

/* wait until the controller is no longer busy, with timeout (ticks) */
static int wait_not_busy(ULONG ticks)
{
    ULONG start = hz_200;
    while ((hz_200 - start) < ticks) {
        if (!(inb(FDC_MSR) & MSR_CB))
            return 0;
        __asm__ volatile ("sti; hlt");
    }
    return -1;
}

static int sense_interrupt(int *st0, int *cyl)
{
    int a, b;
    if (fdc_out(0x08) < 0)
        return -1;
    a = fdc_in();
    b = fdc_in();
    if (a < 0 || b < 0)
        return -1;
    if (st0) *st0 = a;
    if (cyl) *cyl = b;
    return 0;
}

static int recalibrate(WORD dev)
{
    int st0, tries;
    for (tries = 0; tries < 2; tries++) {
        if (fdc_out(0x07) < 0 || fdc_out(dev & 1) < 0)
            return -1;
        if (wait_not_busy(400) < 0)
            return -1;
        delay_ticks(1);
        if (sense_interrupt(&st0, NULL) < 0)
            return -1;
        if ((st0 & 0xc0) == 0) {
            cur_track[dev] = 0;
            return 0;
        }
    }
    return -1;
}

static int seek(WORD dev, WORD track, WORD side)
{
    int st0, cyl;
    if (cur_track[dev] == track)
        return 0;
    if (fdc_out(0x0f) < 0 || fdc_out(((side & 1) << 2) | (dev & 1)) < 0 || fdc_out(track) < 0)
        return -1;
    if (wait_not_busy(400) < 0)
        return -1;
    delay_ticks(1);
    if (sense_interrupt(&st0, &cyl) < 0)
        return -1;
    if ((st0 & 0xc0) || cyl != track) {
        cur_track[dev] = -1;
        return -1;
    }
    cur_track[dev] = track;
    delay_ticks(3);             /* head settle */
    return 0;
}

static int dma_setup(int write, ULONG addr, ULONG len)
{
    if (!dma_buf_ok() || addr != (ULONG)dma_buf || len > DMA_BUF_SIZE)
        return -1;
    UBYTE mode = write ? 0x48 : 0x44;   /* single mode, channel 2, read=from mem */
    outb(0x0a, 0x06);                   /* mask channel 2 */
    outb(0x0c, 0xff);                   /* clear flip-flop */
    outb(0x0b, mode | 0x02);
    outb(0x04, addr & 0xff);
    outb(0x04, (addr >> 8) & 0xff);
    outb(0x81, (addr >> 16) & 0xff);
    len -= 1;
    outb(0x05, len & 0xff);
    outb(0x05, (len >> 8) & 0xff);
    outb(0x0a, 0x02);                   /* unmask channel 2 */
    return 0;
}

/*
 * transfer count sectors starting at sector sect (1-based) of track/side.
 * buf is the caller buffer; count <= spt.
 */
static int xfer(WORD dev, int write, UBYTE *buf, WORD sect, WORD track, WORD side, WORD count)
{
    int i, st0, st1;
    ULONG len = (ULONG)count * 512;
    int result[7];

    if (count <= 0 || count > 18)
        return -1;
    if (write)
        memcpy(dma_buf, buf, len);
    if (dma_setup(write, (ULONG)dma_buf, len) < 0)
        return -1;

    if (fdc_out(write ? 0xc5 : 0xe6) < 0) return -1;    /* write / read data, MFM */
    if (fdc_out(((side & 1) << 2) | (dev & 1)) < 0) return -1;
    if (fdc_out(track) < 0) return -1;
    if (fdc_out(side & 1) < 0) return -1;
    if (fdc_out(sect) < 0) return -1;
    if (fdc_out(2) < 0) return -1;                      /* 512 byte sectors */
    if (fdc_out(spt[dev]) < 0) return -1;               /* EOT */
    if (fdc_out(0x1b) < 0) return -1;                   /* GPL */
    if (fdc_out(0xff) < 0) return -1;

    /* the command ends in the result phase (CB and DIO set), not idle */
    {
        ULONG start = hz_200;
        int ok = 0;
        while ((hz_200 - start) < 600) {
            UBYTE m = inb(FDC_MSR);
            if ((m & (MSR_RQM | MSR_DIO)) == (MSR_RQM | MSR_DIO)) { ok = 1; break; }
            __asm__ volatile ("sti; hlt");
        }
        if (!ok) {
            fdc_reset();
            cur_track[0] = cur_track[1] = -1;
            return -1;
        }
    }
    for (i = 0; i < 7; i++) {
        result[i] = fdc_in();
    }
    st0 = result[0];
    st1 = result[1];
    if (st0 < 0 || (st0 & 0xc0)) {
        (void)st1;
        return -1;
    }
    if (!write)
        memcpy(buf, dma_buf, len);
    return 0;
}

static int rw_sectors(WORD dev, int write, UBYTE *buf, WORD sect, WORD track, WORD side, WORD count)
{
    int rc = -1, attempt;
    if (dev < 0 || dev > 1 || !units[dev].valid)
        return EUNDEV;
    if (!fdc_ready)
        fdc_reset();
    motor(dev, 1);
    for (attempt = 0; attempt < 6 && rc < 0; attempt++) {
        if (attempt == 3)
            drate[dev] ^= 2;        /* try the other density (DD <-> HD) */
        set_rate(dev);
        if (attempt)
            recalibrate(dev);
        if (cur_track[dev] < 0 && recalibrate(dev) < 0)
            continue;
        if (seek(dev, track, side) < 0)
            continue;
        rc = xfer(dev, write, buf, sect, track, side, count);
    }
    motor_release(dev);
    return rc < 0 ? (write ? EWRITF : EREADF) : 0;
}

/* PC CMOS register 0x10: high nibble = drive A type, low nibble = drive B
 * type (0 = no drive).  A recalibration alone succeeds on a missing drive
 * in qemu, so the drive type byte decides whether a drive exists. */
static UBYTE cmos_floppy_types(void)
{
    outb(0x70, 0x10 & 0x7f);            /* keep NMI enabled */
    return inb(0x71);
}

/* detect a drive: recalibrate and check that it reaches track 0 */
static int detect(WORD dev)
{
    int ok;
    if (!fdc_ready)
        fdc_reset();
    motor(dev, 1);
    ok = recalibrate(dev) == 0;
    motor_release(dev);
    return ok;
}

static void read_geometry(WORD dev)
{
    UBYTE *b = dma_buf;
    UBYTE tmp[512];
    /* read boot sector into tmp through bounce buffer */
    if (rw_sectors(dev, 0, tmp, 1, 0, 0, 1) == 0) {
        UWORD bps = tmp[11] | (tmp[12] << 8);
        UWORD s = tmp[24] | (tmp[25] << 8);
        UWORD h = tmp[26] | (tmp[27] << 8);
        if (bps == 512 && s >= 8 && s <= 36 && h >= 1 && h <= 2) {
            spt[dev] = s;
            sides[dev] = h;
        }
    }
}

void pc_floppy_detect(WORD dev)
{
    UBYTE types;
    if (dev < 0 || dev > 1)
        return;
    types = cmos_floppy_types();
    if (((dev == 0) ? (types >> 4) : (types & 0x0f)) == 0)
        return;                     /* no such drive installed */
    if (detect(dev)) {
        BLKDEV *b = &blkdev[dev];
        units[dev].valid = 1;
        units[dev].byteswap = 0;
        units[dev].psshift = 9;
        units[dev].size = 0;
        units[dev].last_access = 0;
        b->flags = DEVICE_VALID | GETBPB_ALLOWED;
        b->start = 0;
        b->size = 0;
        b->geometry.sides = 2;
        b->geometry.spt = 18;
        b->unit = dev;
        b->bpb.recsiz = 512;
        nflops++;
        drvbits |= (1L << dev);
        read_geometry(dev);
    }
}

/* XBIOS Floprd/Flopwr/Flopver entry: returns 0 or negative error */
LONG pc_flopio(UBYTE *buf, WORD rw, WORD dev, WORD sect, WORD track, WORD side, WORD count)
{
    WORD done = 0;
    if (dev < 0 || dev > 1 || !units[dev].valid)
        return EUNDEV;
    while (count > 0) {
        WORD n = spt[dev] - sect + 1;   /* sectors left on this track */
        UBYTE tmp[18 * 512];
        int rc;
        if (n > count)
            n = count;
        if (n > 18)
            n = 18;
        if ((rw & 1) == 0) {
            rc = rw_sectors(dev, 0, tmp, sect, track, side, n);
            if (rc == 0)
                memcpy(buf, tmp, n * 512);
        } else {
            memcpy(tmp, buf, n * 512);
            rc = rw_sectors(dev, 1, tmp, sect, track, side, n);
        }
        if (rc)
            return rc;
        buf += n * 512;
        count -= n;
        done += n;
        sect = 1;
        if (sides[dev] == 2 && side == 0)
            side = 1;
        else {
            side = 0;
            track++;
        }
    }
    (void)done;
    return 0;
}

LONG pc_flop_mediach(WORD dev)
{
    UBYTE dir;
    if (dev < 0 || dev > 1 || !units[dev].valid)
        return EUNDEV;
    /* select the drive (without changing its motor bit) so that DIR reports it */
    {
        UBYTE dor = 0x0c | (dev & 1);
        if (motor_on[0]) dor |= 0x10;
        if (motor_on[1]) dor |= 0x20;
        outb(FDC_DOR, dor);
    }
    dir = inb(FDC_CCR);         /* bit 7: disk changed */
    if (dir & 0x80) {
        /* the change line is cleared by a seek with a disk inserted */
        if (!fdc_ready)
            fdc_reset();
        motor(dev, 1);
        if (cur_track[dev] < 0)
            recalibrate(dev);
        seek(dev, cur_track[dev] == 1 ? 2 : 1, 0);
        motor_release(dev);
        cur_track[dev] = -1;
        read_geometry(dev);
        return MEDIACHANGE;
    }
    return MEDIANOCHANGE;
}

/* XBIOS Flopver: read every sector and report those that cannot be read.
 * bad is a word list of bad sector numbers terminated by 0. */
LONG pc_flopver(WORD *bad, WORD dev, WORD sect, WORD track, WORD side, WORD count)
{
    UBYTE tmp[512];
    WORD i;
    if (dev < 0 || dev > 1 || !units[dev].valid)
        return EUNDEV;
    for (i = 0; i < count; i++, sect++) {
        if (rw_sectors(dev, 0, tmp, sect, track, side, 1) != 0)
            *bad++ = sect ? sect : -1;
    }
    *bad = 0;
    return 0;
}

/*
 * XBIOS Flopfmt for the PC controller: the format track command (0x4D)
 * takes one 4-byte CHRN field per sector through DMA.
 * skew/interleave as on TOS: interleave > 0 uses the interleave factor,
 * otherwise the skew table gives the sector numbers in order.
 */
LONG pc_flopfmt(WORD *skew, WORD dev, WORD nspt, WORD track, WORD side,
                WORD interleave, ULONG magic, WORD virgin)
{
    UBYTE ids[36 * 4];
    int result[7];
    int i, rc = -1, attempt;
    ULONG used = 0;
    int offset;

    if (dev < 0 || dev > 1 || !units[dev].valid)
        return EUNDEV;
    if (magic != 0x87654321UL)
        return EBADSF;
    if (nspt < 1 || nspt > 36)
        return EBADSF;
    if (interleave > 0) {
        interleave = interleave % nspt;
        if (interleave == 0)
            interleave = 1;
    }
    offset = -interleave;
    for (i = 0; i < nspt; i++) {
        int sec;
        if (interleave > 0) {
            offset = (offset + interleave) % nspt;
            while (used & (1UL << offset))
                offset = (offset + 1) % nspt;
            sec = offset + 1;
            used |= (1UL << offset);
        } else {
            sec = skew[i];
        }
        ids[4 * i + 0] = (UBYTE)track;
        ids[4 * i + 1] = (UBYTE)(side & 1);
        ids[4 * i + 2] = (UBYTE)sec;
        ids[4 * i + 3] = 2;
    }

    if (!fdc_ready)
        fdc_reset();
    motor(dev, 1);
    drate[dev] = nspt <= 10 ? 2 : 0;     /* 720 KB DD : 1.44 MB HD */
    for (attempt = 0; attempt < 6 && rc < 0; attempt++) {
        if (attempt == 3)
            drate[dev] ^= 2;
        set_rate(dev);
        if (attempt || cur_track[dev] < 0)
            recalibrate(dev);
        if (seek(dev, track, side) < 0)
            continue;
        memcpy(dma_buf, ids, nspt * 4);
        if (dma_setup(1, (ULONG)dma_buf, nspt * 4) < 0)
            continue;
        if (fdc_out(0x4d) < 0) continue;
        if (fdc_out(((side & 1) << 2) | (dev & 1)) < 0) continue;
        if (fdc_out(2) < 0) continue;
        if (fdc_out(nspt) < 0) continue;
        if (fdc_out(nspt > 10 ? 0x54 : 0x50) < 0) continue;   /* GAP3 */
        if (fdc_out(virgin & 0xff) < 0) continue;
        {
            ULONG start = hz_200;
            int ok = 0;
            while ((hz_200 - start) < 600) {
                UBYTE m = inb(FDC_MSR);
                if ((m & (MSR_RQM | MSR_DIO)) == (MSR_RQM | MSR_DIO)) { ok = 1; break; }
                __asm__ volatile ("sti; hlt");
            }
            if (!ok) {
                fdc_reset();
                cur_track[0] = cur_track[1] = -1;
                continue;
            }
        }
        for (i = 0; i < 7; i++)
            result[i] = fdc_in();
        if (result[0] >= 0 && (result[0] & 0xc0) == 0) {
            /*
             * On a real controller FORMAT TRACK writes the filler byte into
             * every sector.  qemu's FDC only reports success ("TODO: implement
             * format" in hw/block/fdc.c) and leaves the old data, so write the
             * filler to sectors 1..nspt of this track explicitly.  TOS fills
             * each sector with the alternating bytes HIBYTE(virgin),
             * LOBYTE(virgin).
             */
            UBYTE fill[18 * 512];
            WORD saved = spt[dev], done = 0;
            UBYTE hi = (UBYTE)((virgin >> 8) & 0xff), lo = (UBYTE)(virgin & 0xff);
            for (i = 0; i < (int)sizeof fill; i += 2) {
                fill[i] = hi;
                fill[i + 1] = lo;
            }
            if (nspt > saved)
                spt[dev] = nspt;         /* EOT must cover the last sector */
            rc = 0;
            while (done < nspt) {
                WORD n = nspt - done;
                if (n > 18)
                    n = 18;
                if (xfer(dev, 1, fill, done + 1, track, side, n) < 0) {
                    rc = -1;
                    break;
                }
                done += n;
            }
            spt[dev] = saved;
        }
    }
    motor_release(dev);
    return rc < 0 ? EWRITF : 0;
}
