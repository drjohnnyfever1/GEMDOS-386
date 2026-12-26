/*
 * ata386.c - multi-drive ATA PIO driver for the GEMDOS 386 port.
 *
 * Pure protected mode, I/O ports only (no PC BIOS calls).  Supports the
 * four standard PC IDE devices:
 *   unit 0: primary   master   command block 0x1F0, control 0x3F6
 *   unit 1: primary   slave
 *   unit 2: secondary master   command block 0x170, control 0x376
 *   unit 3: secondary slave
 * The unit numbers are the EmuTOS IDE relative device numbers (major - 16),
 * so bios/ide.c can hand its calls straight to this driver.
 *
 * ATAPI devices (CD-ROMs, signature 0x14/0xEB) are detected and skipped,
 * and absent channels (floating bus 0xFF) or empty slots bail out quickly.
 *
 * Part of the EmuTOS GEMDOS 386 port.  GPL, see ../doc/license.txt.
 */
#include "port386.h"
#include "gemerror.h"

#define ATA_UNITS 4

#define ST_ERR  0x01
#define ST_DRQ  0x08
#define ST_DF   0x20
#define ST_DRDY 0x40
#define ST_BSY  0x80

#define CMD_READ     0x20
#define CMD_WRITE    0x30
#define CMD_IDENTIFY 0xEC

struct ata_dev {
    UBYTE present;          /* 1 = ATA disk */
    UBYTE atapi;            /* 1 = ATAPI device (not used as a disk) */
    ULONG sectors;          /* sector count */
    UBYTE use_lba;          /* 1 = LBA28, 0 = CHS addressing */
    UWORD cyls;
    UWORD heads;
    UWORD spt;
    char  model[41];
};

/* Set to 1 to force CHS addressing on drives that also support LBA
 * (used to test the CHS path).  Normal builds leave it 0. */
#ifndef ATA_FORCE_CHS
#define ATA_FORCE_CHS 0
#endif
int ata_force_chs = ATA_FORCE_CHS;

static struct ata_dev ata_devs[ATA_UNITS];
static UBYTE ata_channel_present[2];
static int ata_detected;

static UWORD cb_base(int unit)  { return (unit >= 2) ? 0x170 : 0x1F0; }
static UWORD ctl_base(int unit) { return (unit >= 2) ? 0x376 : 0x3F6; }

/* about 400 ns: four reads of the channel's alternate status register
 * (0x3F6 primary, 0x376 secondary).  Real IDE drives need this after a
 * drive/head select and after a command before BSY/DRQ are valid. */
static void ata_delay_400ns(int unit)
{
    UWORD c = ctl_base(unit);
    inb(c); inb(c); inb(c); inb(c);
}

/* bounded poll: wait while BSY.  returns last status, or -1 on timeout */
static int ata_wait_not_bsy(int unit, ULONG limit)
{
    UWORD st = cb_base(unit) + 7;
    UBYTE s;
    while (limit--) {
        s = inb(st);
        if (s == 0xFF)
            return -1;
        if (!(s & ST_BSY))
            return s;
    }
    return -1;
}

/* wait for BSY clear and DRQ set; returns 0, or -1 on error/timeout */
static int ata_wait_drq(int unit)
{
    UWORD st = cb_base(unit) + 7;
    ULONG limit = 20000000UL;
    UBYTE s;
    ata_delay_400ns(unit);
    while (limit--) {
        s = inb(st);
        if (s == 0xFF)
            return -1;
        if (s & ST_BSY)
            continue;
        if (s & (ST_ERR | ST_DF))
            return -1;
        if (s & ST_DRQ)
            return 0;
    }
    return -1;
}

static void ata_select(int unit, UBYTE headbits)
{
    outb(cb_base(unit) + 6, (UBYTE)(0xA0 | ((unit & 1) << 4) | headbits));
    ata_delay_400ns(unit);
}

static void ata_probe_unit(int unit)
{
    struct ata_dev *d = &ata_devs[unit];
    UWORD cb = cb_base(unit);
    UWORD id[256];
    int s, i;
    UBYTE cl, ch;

    d->present = 0;
    d->atapi = 0;
    d->sectors = 0;
    d->model[0] = 0;

    if (!ata_channel_present[unit >> 1])
        return;

    ata_select(unit, 0);
    s = ata_wait_not_bsy(unit, 2000000UL);
    if (s < 0)
        return;

    /* signature right after reset: ATAPI devices already show 0x14/0xEB */
    cl = inb(cb + 4);
    ch = inb(cb + 5);
    if (cl == 0x14 && ch == 0xEB) {
        d->atapi = 1;
        return;
    }

    outb(cb + 7, CMD_IDENTIFY);
    ata_delay_400ns(unit);
    s = inb(cb + 7);
    if (s == 0x00 || s == 0xFF)
        return;                         /* no device */

    s = ata_wait_not_bsy(unit, 20000000UL);
    if (s < 0)
        return;

    cl = inb(cb + 4);
    ch = inb(cb + 5);
    if ((cl == 0x14 && ch == 0xEB) || (cl == 0x69 && ch == 0x96)) {
        d->atapi = 1;                   /* IDENTIFY DEVICE aborted by ATAPI */
        return;
    }
    if (s & (ST_ERR | ST_DF))
        return;
    if (!(s & ST_DRQ))
        return;

    for (i = 0; i < 256; i++)
        id[i] = inw(cb);

    if (id[0] & 0x8000) {               /* ATAPI in IDENTIFY data */
        d->atapi = 1;
        return;
    }

    /* addressing mode and geometry */
    d->use_lba = (id[49] & 0x0200) ? 1 : 0;
    d->cyls = id[1];
    d->heads = id[3];
    d->spt = id[6];
    if ((id[53] & 0x0001) && id[54] && id[55] && id[56]) {
        d->cyls = id[54];               /* current translation */
        d->heads = id[55];
        d->spt = id[56];
    }
    if (ata_force_chs && d->cyls && d->heads && d->spt)
        d->use_lba = 0;
    if (d->use_lba) {
        d->sectors = (ULONG)id[60] | ((ULONG)id[61] << 16);
    } else if (d->cyls && d->heads && d->spt) {
        d->sectors = (ULONG)d->cyls * d->heads * d->spt;
    } else {
        d->use_lba = 1;                 /* no usable CHS geometry */
        d->sectors = (ULONG)id[60] | ((ULONG)id[61] << 16);
    }
    for (i = 0; i < 20; i++) {
        d->model[i * 2] = (char)(id[27 + i] >> 8);
        d->model[i * 2 + 1] = (char)(id[27 + i] & 0xff);
    }
    d->model[40] = 0;
    for (i = 39; i >= 0 && (d->model[i] == ' ' || d->model[i] == 0); i--)
        d->model[i] = 0;
    d->present = 1;
}

void ata_detect_all(void)
{
    int ch, u;
    if (ata_detected)
        return;
    ata_detected = 1;

    for (ch = 0; ch < 2; ch++) {
        UWORD cb = ch ? 0x170 : 0x1F0;
        UWORD ctl = ch ? 0x376 : 0x3F6;
        UBYTE s0, s1;
        /* disable interrupts on the channel (nIEN) */
        outb(ctl, 0x02);
        /* floating bus: no controller */
        s0 = inb(cb + 7);
        outb(cb + 6, 0xB0);             /* select slave */
        ata_delay_400ns(ch * 2);
        s1 = inb(cb + 7);
        ata_channel_present[ch] = !(s0 == 0xFF && s1 == 0xFF);
    }

    for (u = 0; u < ATA_UNITS; u++)
        ata_probe_unit(u);

    /* leave master selected on each present channel */
    for (ch = 0; ch < 2; ch++)
        if (ata_channel_present[ch])
            ata_select(ch * 2, 0);
}

int ata_unit_present(int unit)
{
    if (unit < 0 || unit >= ATA_UNITS)
        return 0;
    ata_detect_all();
    return ata_devs[unit].present;
}

ULONG ata_unit_sectors(int unit)
{
    if (!ata_unit_present(unit))
        return 0;
    return ata_devs[unit].sectors;
}

const char *ata_unit_model(int unit)
{
    if (!ata_unit_present(unit))
        return "";
    return ata_devs[unit].model;
}

/*
 * ata_rw - read (write == 0) or write (write != 0) 'count' 512-byte
 * sectors at LBA 'lba' on IDE unit 0..3.  One sector per command.
 */
LONG ata_rw(int unit, UBYTE write, ULONG lba, UWORD count, void *buf)
{
    UWORD cb;
    UWORD *p = buf;
    UBYTE *b = buf;
    int i, s;

    if (!ata_unit_present(unit))
        return EUNDEV;
    if (count == 0)
        return E_OK;
    if (lba > 0x0FFFFFFFUL || (ULONG)count > 0x10000000UL - lba)
        return ESECNF;
    if (ata_devs[unit].sectors && lba + count > ata_devs[unit].sectors)
        return ESECNF;

    cb = cb_base(unit);

    while (count--) {
        if (ata_wait_not_bsy(unit, 20000000UL) < 0)
            return write ? EWRITF : EREADF;
        ata_select(unit, ata_devs[unit].use_lba ? 0x40 : 0x00);
        if (ata_wait_not_bsy(unit, 20000000UL) < 0)
            return write ? EWRITF : EREADF;
        outb(cb + 1, 0x00);
        outb(cb + 2, 1);                        /* one sector */
        if (ata_devs[unit].use_lba) {
            outb(cb + 3, (UBYTE)lba);
            outb(cb + 4, (UBYTE)(lba >> 8));
            outb(cb + 5, (UBYTE)(lba >> 16));
            outb(cb + 6, (UBYTE)(0xE0 | ((unit & 1) << 4) | ((lba >> 24) & 0x0F)));
        } else {
            ULONG spt = ata_devs[unit].spt;
            ULONG heads = ata_devs[unit].heads;
            ULONG sec = (lba % spt) + 1;
            ULONG tmp = lba / spt;
            ULONG head = tmp % heads;
            ULONG cyl = tmp / heads;
            outb(cb + 3, (UBYTE)sec);
            outb(cb + 4, (UBYTE)cyl);
            outb(cb + 5, (UBYTE)(cyl >> 8));
            outb(cb + 6, (UBYTE)(0xA0 | ((unit & 1) << 4) | (head & 0x0F)));
        }
        ata_delay_400ns(unit);                  /* after drive/head select */
        outb(cb + 7, write ? CMD_WRITE : CMD_READ);
        ata_delay_400ns(unit);                  /* BSY may take 400 ns to assert */

        if (ata_wait_drq(unit))
            return write ? EWRITF : EREADF;

        if (((ULONG)b & 1) == 0) {
            if (write) {
                for (i = 0; i < 256; i++)
                    outw(cb, p[i]);
            } else {
                for (i = 0; i < 256; i++)
                    p[i] = inw(cb);
            }
        } else {
            for (i = 0; i < 256; i++) {
                if (write) {
                    outw(cb, (UWORD)(b[2 * i] | (b[2 * i + 1] << 8)));
                } else {
                    UWORD w = inw(cb);
                    b[2 * i] = (UBYTE)w;
                    b[2 * i + 1] = (UBYTE)(w >> 8);
                }
            }
        }

        if (write) {
            /* wait for the write to complete */
            ata_delay_400ns(unit);
            s = ata_wait_not_bsy(unit, 20000000UL);
            if (s < 0 || (s & (ST_ERR | ST_DF)))
                return EWRITF;
        } else {
            s = inb(cb + 7);
            if (s & (ST_ERR | ST_DF))
                return EREADF;
        }

        p += 256;
        b += 512;
        lba++;
    }
    return E_OK;
}
