/* time.h - date and time for GEMDOS 386.
 * time() uses GEMDOS Tgetdate()/Tgettime(); clock() reads the 200 Hz
 * system timer through Supexec() (page 0 is supervisor-only in ring 3).
 * Local time equals GEMDOS time (no time zones). */
#ifndef _TIME_H
#define _TIME_H

#include <stddef.h>

#define CLOCKS_PER_SEC 200

typedef long time_t;
typedef long clock_t;

struct tm {
    int tm_sec;     /* 0..59 */
    int tm_min;     /* 0..59 */
    int tm_hour;    /* 0..23 */
    int tm_mday;    /* 1..31 */
    int tm_mon;     /* 0..11 */
    int tm_year;    /* years since 1900 */
    int tm_wday;    /* 0 = Sunday */
    int tm_yday;    /* 0..365 */
    int tm_isdst;   /* always 0 */
};

time_t     time(time_t *t);
clock_t    clock(void);
double     difftime(time_t t1, time_t t0);
struct tm *gmtime(const time_t *t);
struct tm *localtime(const time_t *t);
time_t     mktime(struct tm *tm);
size_t     strftime(char *s, size_t max, const char *fmt, const struct tm *tm);
char      *asctime(const struct tm *tm);
char      *ctime(const time_t *t);

/* Helpers converting GEMDOS packed date/time words. */
time_t     _gemdos_datetime_to_time(unsigned short date, unsigned short time);
void       _time_to_gemdos_datetime(time_t t, unsigned short *date, unsigned short *time);

#endif /* _TIME_H */
