/* INSTALL.PRG - install GEMDOS 386 from the boot floppy onto the
 * primary IDE master hard disk.
 *
 * Raw sector access uses BIOS Rwabs() in physical mode (rwflag bit 3),
 * physical unit 18 = IDE primary master.  ATA IDENTIFY is issued directly
 * after Super(0) switches the program to ring 0.  Drives that do not
 * support LBA are written with ATA PIO CHS addressing by the kernel
 * driver, which selects CHS itself from IDENTIFY word 49 bit 9; the
 * installer uses the same geometry for the MBR CHS fields.
 *
 * Build: ARCH=i386 FPU=0 or FPU=1 with the GEMDOS 386 SDK.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <osbind.h>

#define IDE_UNIT   18          /* physical unit: IDE primary master */
#define PART_START 960L        /* kernel occupies LBA 1..959 */
#define KERN_MAX   959L
#define MAX_PART   4194240L    /* keep FAT16 cluster counts sane (~2 GiB) */

static unsigned char sec[512];
static unsigned char mbr[512];
static unsigned char buf[512 * 64];
static unsigned short id[256];

static int use_lba;
static unsigned short geo_cyls, geo_heads, geo_spt;
static unsigned long disk_sectors;
static char model[41];

static inline unsigned char inb(unsigned short p)
{
    unsigned char v;
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline unsigned short inw(unsigned short p)
{
    unsigned short v;
    __asm__ volatile ("inw %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline void outb(unsigned short p, unsigned char v)
{
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(p));
}

static void delay400(void)
{
    inb(0x3F6); inb(0x3F6); inb(0x3F6); inb(0x3F6);
}

/* ATA IDENTIFY primary master.  Returns 0 on success.  Caller is ring 0. */
static int ata_identify(void)
{
    unsigned long t;
    unsigned char s;
    int i;

    s = inb(0x1F7);
    if (s == 0xFF || s == 0x00)
        return -1;
    outb(0x1F6, 0xA0);
    delay400();
    for (t = 0; t < 20000000UL; t++) {
        s = inb(0x1F7);
        if (!(s & 0x80))
            break;
    }
    if (s & 0x80)
        return -1;
    outb(0x1F7, 0xEC);
    delay400();
    for (t = 0; t < 40000000UL; t++) {
        s = inb(0x1F7);
        if (!(s & 0x80))
            break;
    }
    if ((s & 0x80) || (s & 0x21) || !(s & 0x08))
        return -1;
    for (i = 0; i < 256; i++)
        id[i] = inw(0x1F0);
    if (id[0] & 0x8000)
        return -1;              /* ATAPI */
    return 0;
}

static long rdsec(unsigned long lba, void *b, int n)
{
    return Rwabs(8, b, n, -1, IDE_UNIT, (long)lba);
}
static long wrsec(unsigned long lba, const void *b, int n)
{
    return Rwabs(9, b, n, -1, IDE_UNIT, (long)lba);
}

static void put16(unsigned char *p, unsigned v) { p[0] = v & 0xff; p[1] = (v >> 8) & 0xff; }
static void put32(unsigned char *p, unsigned long v)
{
    p[0] = v & 0xff; p[1] = (v >> 8) & 0xff; p[2] = (v >> 16) & 0xff; p[3] = (v >> 24) & 0xff;
}

/* MBR CHS field from LBA using the drive geometry */
static void chs_field(unsigned long lba, unsigned char *out)
{
    unsigned long spt = geo_spt ? geo_spt : 63;
    unsigned long heads = geo_heads ? geo_heads : 16;
    unsigned long c, h, s;
    s = (lba % spt) + 1;
    h = (lba / spt) % heads;
    c = (lba / spt) / heads;
    if (c > 1023 || h > 255) {
        out[0] = 0xFE; out[1] = 0xFF; out[2] = 0xFF;
        return;
    }
    out[0] = (unsigned char)h;
    out[1] = (unsigned char)(s | ((c >> 8) << 6));
    out[2] = (unsigned char)(c & 0xff);
}

static long fsize(short h)
{
    long cur = Fseek(0, h, 1);
    long end = Fseek(0, h, 2);
    Fseek(cur, h, 0);
    return end;
}

static int exists(const char *name)
{
    short h = Fopen(name, 0);
    if (h < 0)
        return 0;
    Fclose(h);
    return 1;
}

static void dirent(unsigned char *e, const char *n8, const char *e3, unsigned attr,
                   unsigned clus, unsigned long size)
{
    memset(e, 0, 32);
    memset(e, ' ', 11);
    memcpy(e, n8, strlen(n8));
    memcpy(e + 8, e3, strlen(e3));
    e[11] = (unsigned char)attr;
    put16(e + 26, clus);
    put32(e + 28, size);
}

int main(int argc, char **argv)
{
    int yes = 0, i;
    long old;
    short h;
    long ksize, csize;
    unsigned long psize, spc, fatsz, clusters, rootsecs, data_start;
    unsigned long ksecs;
    char line[16];

    for (i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-y") || !strcmp(argv[i], "-Y"))
            yes = 1;

    printf("\r\nGEMDOS 386 hard disk installer\r\n");
    printf("------------------------------\r\n");

    if (!exists("A:\\KERNEL.SYS") || !exists("A:\\HDDBOOT.BIN")) {
        printf("A:\\KERNEL.SYS or A:\\HDDBOOT.BIN is missing.  Cannot install.\r\n");
        return 1;
    }

    old = Super(0L);
    i = ata_identify();
    Super((void *)old);

    if (i != 0) {
        printf("No IDE hard disk found on the primary master.\r\n");
        return 1;
    }

    for (i = 0; i < 20; i++) {
        model[i * 2] = (char)(id[27 + i] >> 8);
        model[i * 2 + 1] = (char)(id[27 + i] & 0xff);
    }
    model[40] = 0;
    for (i = 39; i >= 0 && (model[i] == ' ' || model[i] == 0); i--)
        model[i] = 0;

    use_lba = (id[49] & 0x0200) ? 1 : 0;
    geo_cyls = id[1];
    geo_heads = id[3];
    geo_spt = id[6];
    if ((id[53] & 1) && id[54] && id[55] && id[56]) {
        geo_cyls = id[54];
        geo_heads = id[55];
        geo_spt = id[56];
    }
    if (use_lba) {
        disk_sectors = (unsigned long)id[60] | ((unsigned long)id[61] << 16);
        if (disk_sectors == 0)
            disk_sectors = (unsigned long)geo_cyls * geo_heads * geo_spt;
    } else if (geo_cyls && geo_heads && geo_spt) {
        disk_sectors = (unsigned long)geo_cyls * geo_heads * geo_spt;
    } else {
        printf("The IDE disk reports no usable geometry.\r\n");
        return 1;
    }

    printf("Primary IDE master: %s\r\n", model);
    printf("  %lu sectors, %lu MB, %s addressing\r\n", disk_sectors,
           disk_sectors / 2048UL, use_lba ? "LBA" : "CHS-only");
    printf("  geometry: %u cylinders, %u heads, %u sectors/track\r\n",
           geo_cyls, geo_heads, geo_spt);

    if (disk_sectors < PART_START + 4200UL) {
        printf("The disk is too small for GEMDOS 386 (needs about 3 MB).\r\n");
        return 1;
    }

    printf("\r\nWARNING: installing ERASES the primary hard disk.\r\n");
    printf("All partitions and files on it will be overwritten.\r\n");
    if (!yes) {
        printf("Type YES to install (or anything else to cancel): ");
        line[0] = 8;
        line[1] = 0;
        Cconrs(line);
        printf("\r\n");
        if (!(line[1] >= 3 && (line[2] == 'Y' || line[2] == 'y') &&
              (line[3] == 'E' || line[3] == 'e') && (line[4] == 'S' || line[4] == 's'))) {
            printf("Installation cancelled.  Nothing was written.\r\n");
            return 0;
        }
    }

    /* kernel size */
    h = Fopen("A:\\KERNEL.SYS", 0);
    ksize = fsize(h);
    Fclose(h);
    ksecs = ((unsigned long)ksize + 511UL) / 512UL;
    if (ksecs == 0 || ksecs > KERN_MAX) {
        printf("KERNEL.SYS has an invalid size (%ld bytes).\r\n", ksize);
        return 1;
    }

    psize = disk_sectors - PART_START;
    if (psize > MAX_PART)
        psize = MAX_PART;
    if (psize > 65535UL * 64UL)
        psize = 65535UL * 64UL;

    /* FAT16 layout */
    rootsecs = 32;                  /* 512 root entries */
    spc = 1;
    for (;;) {
        unsigned long overhead;
        fatsz = 1;
        for (;;) {
            unsigned long nf;
            overhead = 1 + 2 * fatsz + rootsecs;
            if (psize <= overhead) { clusters = 0; break; }
            clusters = (psize - overhead) / spc;
            nf = ((clusters + 2) * 2 + 511) / 512;
            if (nf == fatsz)
                break;
            fatsz = nf;
        }
        if (clusters <= 65524UL || spc >= 64)
            break;
        spc *= 2;
    }
    if (clusters < 4085UL)
        printf("Note: small partition (%lu clusters).\r\n", clusters);
    data_start = 1 + 2 * fatsz + rootsecs;

    /* 1. MBR: HDDBOOT.BIN + partition table + kernel sector count */
    h = Fopen("A:\\HDDBOOT.BIN", 0);
    if (h < 0 || Fread(h, 512, mbr) != 512) {
        printf("Cannot read A:\\HDDBOOT.BIN.\r\n");
        return 1;
    }
    Fclose(h);
    memset(mbr + 446, 0, 64);
    mbr[446] = 0x80;
    chs_field(PART_START, mbr + 447);
    mbr[450] = 0x06;
    chs_field(PART_START + psize - 1, mbr + 451);
    put32(mbr + 454, PART_START);
    put32(mbr + 458, psize);
    put16(mbr + 436, (unsigned)ksecs);
    mbr[510] = 0x55;
    mbr[511] = 0xAA;
    printf("Writing boot sector and partition table...\r\n");
    if (wrsec(0, mbr, 1) != 0) {
        printf("Write error at LBA 0.\r\n");
        return 1;
    }

    /* clear sectors between MBR and kernel end, and the gap before partition */
    memset(buf, 0, sizeof buf);

    /* 2. kernel -> LBA 1.. */
    printf("Writing KERNEL.SYS (%ld bytes, %lu sectors)...\r\n", ksize, ksecs);
    h = Fopen("A:\\KERNEL.SYS", 0);
    {
        unsigned long lba = 1, left = ksecs;
        while (left) {
            int n = left > 32 ? 32 : (int)left;
            long want = (long)n * 512;
            long got;
            memset(buf, 0, sizeof buf);
            got = Fread(h, want, buf);
            if (got < 0) {
                printf("Read error on A:\\KERNEL.SYS.\r\n");
                Fclose(h);
                return 1;
            }
            if (wrsec(lba, buf, n) != 0) {
                printf("Write error at LBA %lu.\r\n", lba);
                Fclose(h);
                return 1;
            }
            lba += n;
            left -= n;
        }
    }
    Fclose(h);
    /* zero gap from end of kernel to partition start */
    {
        unsigned long lba = 1 + ksecs;
        memset(buf, 0, sizeof buf);
        while (lba < PART_START) {
            int n = (PART_START - lba) > 32 ? 32 : (int)(PART_START - lba);
            if (wrsec(lba, buf, n) != 0) {
                printf("Write error at LBA %lu.\r\n", lba);
                return 1;
            }
            lba += n;
        }
    }

    /* 3. FAT16 partition */
    printf("Formatting FAT16 partition at LBA %lu (%lu sectors, %lu sectors/cluster)...\r\n",
           (unsigned long)PART_START, psize, spc);
    /* partition boot sector */
    memset(sec, 0, 512);
    sec[0] = 0xEB; sec[1] = 0x3C; sec[2] = 0x90;
    memcpy(sec + 3, "GEMDOS38", 8);
    put16(sec + 11, 512);
    sec[13] = (unsigned char)spc;
    put16(sec + 14, 1);
    sec[16] = 2;
    put16(sec + 17, 512);
    if (psize < 65536UL)
        put16(sec + 19, (unsigned)psize);
    else
        put16(sec + 19, 0);
    sec[21] = 0xF8;
    put16(sec + 22, (unsigned)fatsz);
    put16(sec + 24, geo_spt ? geo_spt : 63);
    put16(sec + 26, geo_heads ? geo_heads : 16);
    put32(sec + 28, PART_START);
    if (psize >= 65536UL)
        put32(sec + 32, psize);
    sec[510] = 0x55; sec[511] = 0xAA;
    if (wrsec(PART_START, sec, 1) != 0) goto werr;

    /* FATs: cluster 0/1 reserved, cluster 2 = AUTO dir (end) */
    csize = 0;
    h = Fopen("A:\\CTEST.PRG", 0);
    if (h >= 0) {
        csize = fsize(h);
        Fclose(h);
    }
    {
        unsigned long ctest_clusters = csize > 0 ? ((unsigned long)csize + spc * 512 - 1) / (spc * 512) : 0;
        unsigned long fatno, s;
        for (fatno = 0; fatno < 2; fatno++) {
            for (s = 0; s < fatsz; s++) {
                unsigned long base = s * 256;   /* first FAT entry in this sector */
                unsigned long e;
                memset(sec, 0, 512);
                for (e = 0; e < 256; e++) {
                    unsigned long c = base + e;
                    unsigned v = 0;
                    if (c == 0) v = 0xFFF8;
                    else if (c == 1) v = 0xFFFF;
                    else if (c == 2) v = 0xFFFF;
                    else if (c >= 3 && c < 3 + ctest_clusters)
                        v = (c + 1 < 3 + ctest_clusters) ? (unsigned)(c + 1) : 0xFFFF;
                    put16(sec + e * 2, v);
                }
                if (wrsec(PART_START + 1 + fatno * fatsz + s, sec, 1) != 0) goto werr;
            }
        }

        /* root directory */
        for (s = 0; s < rootsecs; s++) {
            memset(sec, 0, 512);
            if (s == 0) {
                dirent(sec, "AUTO", "", 0x10, 2, 0);
                if (csize > 0)
                    dirent(sec + 32, "CTEST", "PRG", 0x20, 3, (unsigned long)csize);
            }
            if (wrsec(PART_START + 1 + 2 * fatsz + s, sec, 1) != 0) goto werr;
        }

        /* AUTO directory in cluster 2 (first sector of cluster) */
        {
            unsigned long auto_lba = PART_START + data_start;
            unsigned long k;
            for (k = 0; k < spc; k++) {
                memset(sec, 0, 512);
                if (k == 0) {
                    dirent(sec, ".", "", 0x10, 2, 0);
                    dirent(sec + 32, "..", "", 0x10, 0, 0);
                }
                if (wrsec(auto_lba + k, sec, 1) != 0) goto werr;
            }
            /* CTEST.PRG in clusters 3.. */
            if (csize > 0) {
                unsigned long lba = auto_lba + spc;
                unsigned long left = (unsigned long)csize;
                h = Fopen("A:\\CTEST.PRG", 0);
                while (left) {
                    unsigned long chunk = spc * 512;
                    long want = left < chunk ? (long)left : (long)chunk;
                    memset(buf, 0, chunk > sizeof buf ? sizeof buf : chunk);
                    if (Fread(h, want, buf) != want) {
                        printf("Read error on A:\\CTEST.PRG.\r\n");
                        Fclose(h);
                        return 1;
                    }
                    for (k = 0; k < spc; k++) {
                        if (wrsec(lba + k, buf + k * 512, 1) != 0) { Fclose(h); goto werr; }
                    }
                    lba += spc;
                    left -= (unsigned long)want;
                }
                Fclose(h);
                printf("Copied A:\\CTEST.PRG to C:\\CTEST.PRG.\r\n");
            }
        }
    }

    printf("\r\nInstallation complete! Remove the floppy disk and reboot.\r\n");
    return 0;
werr:
    printf("Write error while formatting the partition.\r\n");
    return 1;
}
