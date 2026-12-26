/* ext.h - Pure C / Turbo C extensions for the GEMDOS 386 SDK.
 *
 * Directory searches (findfirst/findnext), drive and disk information,
 * file length and timestamps, console helpers, date/time and delays. */
#ifndef _EXT_H
#define _EXT_H

#include <stddef.h>
#include <sys/stat.h>       /* stat(), fstat() */
#include <unistd.h>         /* isatty(), sleep() */

#ifndef cdecl
#define cdecl
#endif

/* file attributes (same values as FA_* in osbind.h) */
#ifndef FA_RDONLY
#define FA_RDONLY 0x01
#define FA_HIDDEN 0x02
#define FA_SYSTEM 0x04
#endif
#define FA_LABEL  0x08
#define FA_DIREC  0x10
#define FA_ARCH   0x20
#define FA_UPDATE 0x40      /* Pure C: find files changed since last backup */

/* findfirst()/findnext() result: same layout as the GEMDOS _DTA. */
struct ffblk {
    char          ff_reserved[21];
    char          ff_attrib;
    unsigned short ff_ftime;
    unsigned short ff_fdate;
    long          ff_fsize;
    char          ff_name[14];
};

/* getdfree() result */
struct dfree {
    unsigned long df_avail;     /* free clusters */
    unsigned long df_total;     /* total clusters */
    unsigned long df_bsec;      /* bytes per sector */
    unsigned long df_sclus;     /* sectors per cluster */
};

/* getftime()/setftime() */
struct ftime {
    unsigned ft_tsec  : 5;      /* seconds / 2 */
    unsigned ft_min   : 6;
    unsigned ft_hour  : 5;
    unsigned ft_day   : 5;
    unsigned ft_month : 4;
    unsigned ft_year  : 7;      /* years since 1980 */
};

struct date {
    int  da_year;               /* full year, e.g. 2026 */
    char da_day;
    char da_mon;
};

struct time {
    unsigned char ti_min;
    unsigned char ti_hour;
    unsigned char ti_hund;      /* hundredths of a second (always 0 on TOS) */
    unsigned char ti_sec;
};

int  findfirst(const char *pathname, struct ffblk *ffblk, int attrib);
int  findnext(struct ffblk *ffblk);

void getdfree(unsigned char drive, struct dfree *df);
int  getdisk(void);
int  setdisk(int drive);
int  getcurdir(int drive, char *dir);

long filelength(int fd);
int  getftime(int fd, struct ftime *ft);
int  setftime(int fd, struct ftime *ft);

int  kbhit(void);
int  getch(void);
int  getche(void);
int  putch(int c);

void getdate(struct date *d);
void setdate(struct date *d);
void gettime(struct time *t);
void settime(struct time *t);
void delay(unsigned int ms);

unsigned long coreleft(void);

#endif /* _EXT_H */
