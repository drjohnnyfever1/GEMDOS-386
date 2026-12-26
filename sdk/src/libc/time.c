/* time.c - time functions for GEMDOS 386. */
#include <time.h>
#include <string.h>
#include <stdio.h>
#include <osbind.h>

#define SECS_PER_DAY 86400L

static int is_leap(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static const int mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

static int month_days(int y, int m)
{
    return mdays[m] + (m == 1 && is_leap(y));
}

/* days since 1970-01-01 for y-m-d (m 0..11) */
static long days_from_civil(int y, int m, int d)
{
    long days = 0;
    int i;
    if (y >= 1970) {
        for (i = 1970; i < y; i++)
            days += 365 + is_leap(i);
    } else {
        for (i = y; i < 1970; i++)
            days -= 365 + is_leap(i);
    }
    for (i = 0; i < m; i++)
        days += month_days(y, i);
    return days + d - 1;
}

static void civil_from_days(long z, int *y, int *m, int *d, int *wday, int *yday)
{
    int year = 1970;
    *wday = (int)((z + 4) % 7);     /* 1970-01-01 was a Thursday */
    if (*wday < 0)
        *wday += 7;
    if (z >= 0) {
        while (z >= 365 + is_leap(year)) {
            z -= 365 + is_leap(year);
            year++;
        }
    } else {
        while (z < 0) {
            year--;
            z += 365 + is_leap(year);
        }
    }
    *yday = (int)z;
    *y = year;
    for (*m = 0; z >= month_days(year, *m); (*m)++)
        z -= month_days(year, *m);
    *d = (int)z + 1;
}

time_t _gemdos_datetime_to_time(unsigned short date, unsigned short tm)
{
    int year = 1980 + ((date >> 9) & 0x7f);
    int mon = ((date >> 5) & 0x0f);
    int day = date & 0x1f;
    long days;
    if (mon < 1) mon = 1;
    if (mon > 12) mon = 12;
    if (day < 1) day = 1;
    days = days_from_civil(year, mon - 1, day);
    return days * SECS_PER_DAY + ((tm >> 11) & 0x1f) * 3600L
         + ((tm >> 5) & 0x3f) * 60L + (tm & 0x1f) * 2L;
}

void _time_to_gemdos_datetime(time_t t, unsigned short *date, unsigned short *tm)
{
    struct tm tmv;
    time_t tt = t;
    struct tm *p = gmtime(&tt);
    tmv = *p;
    if (date)
        *date = (unsigned short)((((tmv.tm_year + 1900 - 1980) & 0x7f) << 9)
                | (((tmv.tm_mon + 1) & 0x0f) << 5) | (tmv.tm_mday & 0x1f));
    if (tm)
        *tm = (unsigned short)(((tmv.tm_hour & 0x1f) << 11)
              | ((tmv.tm_min & 0x3f) << 5) | ((tmv.tm_sec / 2) & 0x1f));
}

time_t time(time_t *tp)
{
    unsigned short d = Tgetdate();
    unsigned short t = Tgettime();
    time_t r = _gemdos_datetime_to_time(d, t);
    if (tp)
        *tp = r;
    return r;
}

static LONG read_hz200(void)
{
    return *(volatile LONG *)0x4BAL;
}

clock_t clock(void)
{
    return (clock_t)Supexec(read_hz200);
}

double difftime(time_t t1, time_t t0)
{
    return (double)t1 - (double)t0;
}

static struct tm tm_buf;

struct tm *gmtime(const time_t *tp)
{
    time_t t = *tp;
    long days = t / SECS_PER_DAY;
    long secs = t % SECS_PER_DAY;
    int y, m, d, wd, yd;
    if (secs < 0) {
        secs += SECS_PER_DAY;
        days--;
    }
    civil_from_days(days, &y, &m, &d, &wd, &yd);
    tm_buf.tm_sec = (int)(secs % 60);
    tm_buf.tm_min = (int)((secs / 60) % 60);
    tm_buf.tm_hour = (int)(secs / 3600);
    tm_buf.tm_mday = d;
    tm_buf.tm_mon = m;
    tm_buf.tm_year = y - 1900;
    tm_buf.tm_wday = wd;
    tm_buf.tm_yday = yd;
    tm_buf.tm_isdst = 0;
    return &tm_buf;
}

struct tm *localtime(const time_t *tp)
{
    return gmtime(tp);
}

time_t mktime(struct tm *tm)
{
    int y = tm->tm_year + 1900;
    int m = tm->tm_mon;
    long days;
    time_t t;
    struct tm *n;

    while (m < 0) { m += 12; y--; }
    while (m > 11) { m -= 12; y++; }
    days = days_from_civil(y, m, 1) + tm->tm_mday - 1;
    t = days * SECS_PER_DAY + tm->tm_hour * 3600L + tm->tm_min * 60L + tm->tm_sec;
    n = gmtime(&t);
    *tm = *n;
    return t;
}

static const char *const wday_short[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char *const wday_long[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *const mon_short[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static const char *const mon_long[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };

/* append, tracking total length; returns new length or -1 on overflow */
static int out_str(char *s, size_t max, int len, const char *p)
{
    while (*p) {
        if ((size_t)len + 1 >= max)
            return -1;
        s[len++] = *p++;
    }
    return len;
}

static int out_num(char *s, size_t max, int len, int v, int width, char pad)
{
    char tmp[12];
    int n = 0;
    unsigned int u = (unsigned int)(v < 0 ? -v : v);
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n < width) tmp[n++] = pad;
    while (n) {
        if ((size_t)len + 1 >= max)
            return -1;
        s[len++] = tmp[--n];
    }
    return len;
}

size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm)
{
    int len = 0;
    if (max == 0)
        return 0;
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            if ((size_t)len + 1 >= max)
                return 0;
            s[len++] = *fmt;
            continue;
        }
        fmt++;
        switch (*fmt) {
        case 'a': len = out_str(s, max, len, wday_short[tm->tm_wday % 7]); break;
        case 'A': len = out_str(s, max, len, wday_long[tm->tm_wday % 7]); break;
        case 'b': case 'h': len = out_str(s, max, len, mon_short[tm->tm_mon % 12]); break;
        case 'B': len = out_str(s, max, len, mon_long[tm->tm_mon % 12]); break;
        case 'c': {
            char b[64];
            strftime(b, sizeof b, "%a %b %e %H:%M:%S %Y", tm);
            len = out_str(s, max, len, b);
            break;
        }
        case 'd': len = out_num(s, max, len, tm->tm_mday, 2, '0'); break;
        case 'e': len = out_num(s, max, len, tm->tm_mday, 2, ' '); break;
        case 'H': len = out_num(s, max, len, tm->tm_hour, 2, '0'); break;
        case 'I': {
            int h = tm->tm_hour % 12;
            len = out_num(s, max, len, h ? h : 12, 2, '0');
            break;
        }
        case 'j': len = out_num(s, max, len, tm->tm_yday + 1, 3, '0'); break;
        case 'm': len = out_num(s, max, len, tm->tm_mon + 1, 2, '0'); break;
        case 'M': len = out_num(s, max, len, tm->tm_min, 2, '0'); break;
        case 'p': len = out_str(s, max, len, tm->tm_hour < 12 ? "AM" : "PM"); break;
        case 'S': len = out_num(s, max, len, tm->tm_sec, 2, '0'); break;
        case 'w': len = out_num(s, max, len, tm->tm_wday, 1, '0'); break;
        case 'x': {
            char b[32];
            strftime(b, sizeof b, "%m/%d/%y", tm);
            len = out_str(s, max, len, b);
            break;
        }
        case 'X': {
            char b[32];
            strftime(b, sizeof b, "%H:%M:%S", tm);
            len = out_str(s, max, len, b);
            break;
        }
        case 'y': len = out_num(s, max, len, (tm->tm_year + 1900) % 100, 2, '0'); break;
        case 'Y': len = out_num(s, max, len, tm->tm_year + 1900, 4, '0'); break;
        case 'z': len = out_str(s, max, len, "+0000"); break;
        case 'Z': len = out_str(s, max, len, "UTC"); break;
        case '%': len = out_str(s, max, len, "%"); break;
        case 0: fmt--; break;
        default:
            if ((size_t)len + 2 >= max)
                return 0;
            s[len++] = '%';
            s[len++] = *fmt;
            break;
        }
        if (len < 0)
            return 0;
    }
    s[len] = 0;
    return (size_t)len;
}

static char asc_buf[26];

char *asctime(const struct tm *tm)
{
    sprintf(asc_buf, "%s %s %2d %02d:%02d:%02d %d\n",
            wday_short[tm->tm_wday % 7], mon_short[tm->tm_mon % 12],
            tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec, tm->tm_year + 1900);
    return asc_buf;
}

char *ctime(const time_t *t)
{
    return asctime(localtime(t));
}
