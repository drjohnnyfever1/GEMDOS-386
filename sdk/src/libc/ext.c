/* ext.c - Pure C / Turbo C <ext.h> functions for GEMDOS 386. */
#include <ext.h>
#include <osbind.h>
#include <errno.h>
#include <string.h>
#include <time.h>

int findfirst(const char *pathname, struct ffblk *ffblk, int attrib)
{
    _DTA *old = Fgetdta();
    LONG rc;
    Fsetdta((_DTA *)ffblk);
    rc = Fsfirst(pathname, (short)attrib);
    Fsetdta(old);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

int findnext(struct ffblk *ffblk)
{
    _DTA *old = Fgetdta();
    LONG rc;
    Fsetdta((_DTA *)ffblk);
    rc = Fsnext();
    Fsetdta(old);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

void getdfree(unsigned char drive, struct dfree *df)
{
    _DISKINFO di;
    LONG rc = Dfree(&di, (short)drive);
    if (rc < 0) {
        df->df_avail = 0xFFFFFFFFUL;    /* Pure C: -1 on error */
        df->df_total = df->df_bsec = df->df_sclus = 0;
        errno = _gemdos_to_errno(rc);
        return;
    }
    df->df_avail = (unsigned long)di.b_free;
    df->df_total = (unsigned long)di.b_total;
    df->df_bsec  = (unsigned long)di.b_secsiz;
    df->df_sclus = (unsigned long)di.b_clsiz;
}

int getdisk(void)
{
    return Dgetdrv();
}

int setdisk(int drive)
{
    unsigned long map = (unsigned long)Dsetdrv((short)drive);
    int n = 0;
    while (map) {
        n += (int)(map & 1);
        map >>= 1;
    }
    return n;
}

int getcurdir(int drive, char *dir)
{
    LONG rc = Dgetpath(dir, (short)drive);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    /* Pure C returns the directory without a leading backslash */
    if (dir[0] == '\\' || dir[0] == '/')
        memmove(dir, dir + 1, strlen(dir));
    return 0;
}

long filelength(int fd)
{
    LONG cur = Fseek(0, (short)fd, 1);
    LONG end;
    if (cur < 0) {
        errno = _gemdos_to_errno(cur);
        return -1L;
    }
    end = Fseek(0, (short)fd, 2);
    Fseek(cur, (short)fd, 0);
    if (end < 0) {
        errno = _gemdos_to_errno(end);
        return -1L;
    }
    return end;
}

int getftime(int fd, struct ftime *ft)
{
    _DOSTIME dt;
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    Fdatime(&dt, (short)fd, 0);
    ft->ft_tsec  = dt.time & 0x1f;
    ft->ft_min   = (dt.time >> 5) & 0x3f;
    ft->ft_hour  = (dt.time >> 11) & 0x1f;
    ft->ft_day   = dt.date & 0x1f;
    ft->ft_month = (dt.date >> 5) & 0x0f;
    ft->ft_year  = (dt.date >> 9) & 0x7f;
    return 0;
}

int setftime(int fd, struct ftime *ft)
{
    _DOSTIME dt;
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    dt.time = (UWORD)(((ft->ft_hour & 0x1f) << 11) | ((ft->ft_min & 0x3f) << 5) | (ft->ft_tsec & 0x1f));
    dt.date = (UWORD)(((ft->ft_year & 0x7f) << 9) | ((ft->ft_month & 0x0f) << 5) | (ft->ft_day & 0x1f));
    Fdatime(&dt, (short)fd, 1);
    return 0;
}

int kbhit(void)
{
    return Cconis() ? 1 : 0;
}

/* Cnecin returns the IKBD scancode in bits 16..23 and ASCII in bits 0..7.
 * Like Pure C, getch() returns the ASCII code; for keys without an ASCII
 * code it returns 0 and the next getch() returns the scancode. */
static int last_special = -1;

static int decode_key(LONG k)
{
    int asc = (int)(k & 0xff);
    int scan = (int)((k >> 16) & 0xff);
    if (asc)
        return asc;
    return 0x100 | scan;
}

int getch(void)
{
    if (last_special >= 0) {
        int r = last_special;
        last_special = -1;
        return r;
    }
    {
        int r = decode_key(Cnecin());
        if (r & 0x100) {
            last_special = r & 0xff;
            return 0;
        }
        return r;
    }
}

int getche(void)
{
    LONG k = Cnecin();
    int asc = (int)(k & 0xff);
    if (asc)
        Cconout((short)asc);
    return asc ? asc : (int)(0x100 | ((k >> 16) & 0xff));
}

int putch(int c)
{
    Cconout((short)c);
    return c;
}

void getdate(struct date *d)
{
    UWORD v = Tgetdate();
    d->da_day  = (char)(v & 0x1f);
    d->da_mon  = (char)((v >> 5) & 0x0f);
    d->da_year = 1980 + ((v >> 9) & 0x7f);
}

void setdate(struct date *d)
{
    UWORD v = (UWORD)((((d->da_year - 1980) & 0x7f) << 9)
              | ((d->da_mon & 0x0f) << 5) | (d->da_day & 0x1f));
    Tsetdate((short)v);
}

void gettime(struct time *t)
{
    UWORD v = Tgettime();
    t->ti_sec  = (unsigned char)((v & 0x1f) * 2);
    t->ti_min  = (unsigned char)((v >> 5) & 0x3f);
    t->ti_hour = (unsigned char)((v >> 11) & 0x1f);
    t->ti_hund = 0;
}

void settime(struct time *t)
{
    UWORD v = (UWORD)(((t->ti_hour & 0x1f) << 11) | ((t->ti_min & 0x3f) << 5)
              | ((t->ti_sec / 2) & 0x1f));
    Tsettime((short)v);
}

/* Page 0 (hz_200 at 0x4BA) is supervisor-only for ring 3 programs, so the
 * 200 Hz counter is read through Supexec, as clock() does. */
static LONG read_hz200(void)
{
    return *(volatile LONG *)0x4BAL;
}

static unsigned long hz200(void)
{
    return (unsigned long)Supexec(read_hz200);
}

void delay(unsigned int ms)
{
    unsigned long ticks = ((unsigned long)ms + 4) / 5;   /* 5 ms per tick */
    unsigned long start;
    if (ms == 0)
        return;
    if (ticks == 0)
        ticks = 1;
    start = hz200();
    while ((unsigned long)(hz200() - start) < ticks)
        ;
}

unsigned long coreleft(void)
{
    return (unsigned long)Malloc(-1L);
}
