/* printf.c - formatted output for the GEMDOS 386 libc.
 * Supports %d %i %u %o %x %X %p %s %c %% %n, flags - + space 0 #,
 * width and precision (including *), length modifiers hh h l ll z t j.
 * Floating point conversions (%f %e %g) are not supported and are
 * printed literally. */
#include <stdio.h>
#include "libc_internal.h"
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

extern void _string_file_init_out(FILE *f, char *s, int n);
extern int _string_file_finish(FILE *f);

#define FL_LEFT   0x01
#define FL_PLUS   0x02
#define FL_SPACE  0x04
#define FL_ZERO   0x08
#define FL_ALT    0x10

typedef struct {
    FILE *f;
    int count;
} out_t;

static void outc(out_t *o, char c)
{
    if (fputc((unsigned char)c, o->f) == EOF) {
        o->count = -1;
        return;
    }
    if (o->count >= 0)
        o->count++;
}

static void out_pad(out_t *o, char c, int n)
{
    while (n-- > 0 && o->count >= 0)
        outc(o, c);
}

enum { LEN_DEF, LEN_HH, LEN_H, LEN_L, LEN_LL, LEN_Z, LEN_T, LEN_J };


/* ---------------- floating point ---------------- */
#include <math.h>

/* print a non-negative finite value with nd digits after the decimal
 * point (fixed notation).  Rounds half away from zero via the carry. */
static void fmt_fixed(out_t *o, double v, int nd, int alt)
{
    char ibuf[400];
    char fbuf[64];
    int ni = 0, i;
    double ip, fp;

    if (nd > 60) nd = 60;
    fp = modf(v, &ip);
    /* integer part, least significant digit first */
    if (ip < 1.0) {
        ibuf[ni++] = '0';
    } else {
        while (ip >= 1.0 && ni < (int)sizeof ibuf) {
            double q = floor(ip / 10.0);
            int d = (int)(ip - q * 10.0 + 0.5);
            if (d > 9) { d = 0; q += 1.0; }
            ibuf[ni++] = (char)('0' + d);
            ip = q;
        }
    }
    for (i = 0; i < nd; i++) {
        int d;
        fp *= 10.0;
        d = (int)fp;
        if (d > 9) d = 9;
        fbuf[i] = (char)d;
        fp -= d;
    }
    /* round */
    if (fp >= 0.5) {
        int k = nd - 1;
        while (k >= 0 && fbuf[k] == 9) fbuf[k--] = 0;
        if (k >= 0) {
            fbuf[k]++;
        } else {
            k = 0;
            while (k < ni && ibuf[k] == '9') ibuf[k++] = '0';
            if (k < ni) ibuf[k]++;
            else if (ni < (int)sizeof ibuf) ibuf[ni++] = '1';
        }
    }
    for (i = ni - 1; i >= 0; i--)
        outc(o, ibuf[i]);
    if (nd > 0 || alt)
        outc(o, '.');
    for (i = 0; i < nd; i++)
        outc(o, (char)('0' + fbuf[i]));
}

static int fixed_len(double v, int nd, int alt)
{
    int n = 0;
    double ip;
    modf(v, &ip);
    /* length ignoring rounding carry (carry can add one digit: handled by caller slack) */
    if (ip < 1.0) n = 1;
    else while (ip >= 1.0) { n++; ip = floor(ip / 10.0); }
    if (nd > 60) nd = 60;
    if (nd > 0 || alt) n += 1 + nd;
    return n;
}

static void fmt_exp(out_t *o, double v, int nd, int alt, int upper)
{
    int e = 0;
    char eb[8];
    int n, i;
    if (v != 0.0) {
        e = (int)floor(log10(v));
        v /= pow(10.0, (double)e);
        if (v >= 10.0) { v /= 10.0; e++; }
        else if (v < 1.0) { v *= 10.0; e--; }
    }
    fmt_fixed(o, v, nd, alt);
    outc(o, upper ? 'E' : 'e');
    outc(o, e < 0 ? '-' : '+');
    if (e < 0) e = -e;
    n = 0;
    do { eb[n++] = (char)('0' + e % 10); e /= 10; } while (e);
    while (n < 2) eb[n++] = '0';
    for (i = n - 1; i >= 0; i--)
        outc(o, eb[i]);
}

static int exp_len(double v, int nd, int alt)
{
    int e = 0, n;
    if (v != 0.0) {
        double m;
        e = (int)floor(log10(v));
        m = v / pow(10.0, (double)e);
        if (m >= 10.0) e++;
        else if (m < 1.0) e--;
    }
    n = fixed_len(v == 0.0 ? 0.0 : 1.0, nd, alt) + 2;
    if (e < 0) e = -e;
    n += e >= 100 ? 3 : 2;
    return n;
}

static void fmt_float(out_t *o, double v, char conv, int flags, int width, int prec)
{
    int upper = (conv == 'F' || conv == 'E' || conv == 'G');
    char c = upper ? (char)(conv - 'A' + 'a') : conv;
    char sign = 0;
    int len, pad, neg = 0;
    const char *special = NULL;

    if (signbit(v)) { neg = 1; v = -v; }
    if (neg) sign = '-';
    else if (flags & FL_PLUS) sign = '+';
    else if (flags & FL_SPACE) sign = ' ';

    if (isnan(v)) special = upper ? "NAN" : "nan";
    else if (isinf(v)) special = upper ? "INF" : "inf";

    if (special) {
        len = 3 + (sign ? 1 : 0);
        pad = width - len;
        if (!(flags & FL_LEFT)) out_pad(o, ' ', pad);
        if (sign) outc(o, sign);
        while (*special) outc(o, *special++);
        if (flags & FL_LEFT) out_pad(o, ' ', pad);
        return;
    }

    if (prec < 0) prec = 6;

    if (c == 'g') {
        int p = prec == 0 ? 1 : prec;
        int e = 0;
        if (v != 0.0) {
            double m;
            e = (int)floor(log10(v));
            m = v / pow(10.0, (double)e);
            if (m >= 10.0) e++;
            else if (m < 1.0) e--;
        }
        if (e < -4 || e >= p) {
            c = 'e';
            prec = p - 1;
        } else {
            c = 'f';
            prec = p - 1 - e;
            if (prec < 0) prec = 0;
        }
        if (!(flags & FL_ALT)) {
            /* strip trailing zeros later: generate into buffer */
            char tmp[128];
            FILE sf;
            out_t so;
            int k, dot = -1, end;
            _string_file_init_out(&sf, tmp, (int)sizeof tmp);
            so.f = &sf;
            so.count = 0;
            if (c == 'e') fmt_exp(&so, v, prec, 0, upper);
            else fmt_fixed(&so, v, prec, 0);
            end = _string_file_finish(&sf);
            if (end > (int)sizeof tmp - 1) end = (int)sizeof tmp - 1;
            for (k = 0; k < end; k++)
                if (tmp[k] == '.') { dot = k; break; }
            if (dot >= 0) {
                int stop = end, exppos = end;
                for (k = dot; k < end; k++)
                    if (tmp[k] == 'e' || tmp[k] == 'E') { exppos = k; break; }
                stop = exppos;
                while (stop > dot && tmp[stop - 1] == '0') stop--;
                if (stop == dot + 1) stop = dot;
                if (exppos != end) {
                    int j;
                    for (j = exppos; j < end; j++) tmp[stop++] = tmp[j];
                }
                end = stop;
            }
            len = end + (sign ? 1 : 0);
            pad = width - len;
            if (!(flags & FL_LEFT) && !(flags & FL_ZERO)) out_pad(o, ' ', pad);
            if (sign) outc(o, sign);
            if (!(flags & FL_LEFT) && (flags & FL_ZERO)) out_pad(o, '0', pad);
            for (k = 0; k < end; k++) outc(o, tmp[k]);
            if (flags & FL_LEFT) out_pad(o, ' ', pad);
            return;
        }
        if (c == 'e') conv = upper ? 'E' : 'e';
        else conv = 'f';
    }

    if (c == 'e')
        len = exp_len(v, prec, flags & FL_ALT);
    else
        len = fixed_len(v, prec, flags & FL_ALT);
    len += sign ? 1 : 0;
    /* rounding may add one digit; compute exactly through a temporary */
    {
        char tmp[512];
        FILE sf;
        out_t so;
        int k, n;
        _string_file_init_out(&sf, tmp, (int)sizeof tmp);
        so.f = &sf;
        so.count = 0;
        if (c == 'e') fmt_exp(&so, v, prec, flags & FL_ALT, upper);
        else fmt_fixed(&so, v, prec, flags & FL_ALT);
        n = _string_file_finish(&sf);
        if (n > (int)sizeof tmp - 1) n = (int)sizeof tmp - 1;
        len = n + (sign ? 1 : 0);
        pad = width - len;
        if (!(flags & FL_LEFT) && !(flags & FL_ZERO)) out_pad(o, ' ', pad);
        if (sign) outc(o, sign);
        if (!(flags & FL_LEFT) && (flags & FL_ZERO)) out_pad(o, '0', pad);
        for (k = 0; k < n; k++) outc(o, tmp[k]);
        if (flags & FL_LEFT) out_pad(o, ' ', pad);
    }
    (void)conv;
}

static int format(FILE *f, const char *fmt, va_list ap)
{
    out_t o;
    o.f = f;
    o.count = 0;

    for (; *fmt; fmt++) {
        int flags = 0, width = -1, prec = -1, len = LEN_DEF;
        char conv;
        if (*fmt != '%') {
            outc(&o, *fmt);
            continue;
        }
        fmt++;
        for (;; fmt++) {
            if (*fmt == '-') flags |= FL_LEFT;
            else if (*fmt == '+') flags |= FL_PLUS;
            else if (*fmt == ' ') flags |= FL_SPACE;
            else if (*fmt == '0') flags |= FL_ZERO;
            else if (*fmt == '#') flags |= FL_ALT;
            else break;
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                flags |= FL_LEFT;
                width = -width;
            }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') {
                if (width < 0) width = 0;
                width = width * 10 + (*fmt - '0');
                fmt++;
            }
        }
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                fmt++;
            } else {
                while (*fmt >= '0' && *fmt <= '9') {
                    prec = prec * 10 + (*fmt - '0');
                    fmt++;
                }
            }
        }
        if (*fmt == 'h') {
            len = LEN_H;
            fmt++;
            if (*fmt == 'h') { len = LEN_HH; fmt++; }
        } else if (*fmt == 'l') {
            len = LEN_L;
            fmt++;
            if (*fmt == 'l') { len = LEN_LL; fmt++; }
        } else if (*fmt == 'z') {
            len = LEN_Z; fmt++;
        } else if (*fmt == 't') {
            len = LEN_T; fmt++;
        } else if (*fmt == 'j') {
            len = LEN_J; fmt++;
        } else if (*fmt == 'q') {
            len = LEN_LL; fmt++;
        }
        conv = *fmt;
        if (conv == 0)
            break;

        switch (conv) {
        case '%':
            outc(&o, '%');
            break;
        case 'c': {
            char c = (char)va_arg(ap, int);
            if (!(flags & FL_LEFT)) out_pad(&o, ' ', width - 1);
            outc(&o, c);
            if (flags & FL_LEFT) out_pad(&o, ' ', width - 1);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            int n, k;
            if (!s) s = "(null)";
            n = (int)(prec >= 0 ? strnlen(s, (size_t)prec) : strlen(s));
            if (!(flags & FL_LEFT)) out_pad(&o, ' ', width - n);
            for (k = 0; k < n; k++) outc(&o, s[k]);
            if (flags & FL_LEFT) out_pad(&o, ' ', width - n);
            break;
        }
        case 'n': {
            void *p = va_arg(ap, void *);
            if (len == LEN_HH) *(signed char *)p = (signed char)o.count;
            else if (len == LEN_H) *(short *)p = (short)o.count;
            else if (len == LEN_L) *(long *)p = o.count;
            else if (len == LEN_LL || len == LEN_J) *(long long *)p = o.count;
            else *(int *)p = o.count;
            break;
        }
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'p': {
            unsigned long long v;
            int neg = 0, base = 10, nd = 0, i, digits_out, prefix = 0;
            char digits[70];
            const char *xd = conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            int is_signed = (conv == 'd' || conv == 'i');
            char sign = 0;

            if (conv == 'o') base = 8;
            else if (conv == 'x' || conv == 'X' || conv == 'p') base = 16;

            if (conv == 'p') {
                v = (unsigned long)va_arg(ap, void *);
                len = LEN_DEF;
            } else if (is_signed) {
                long long sv;
                if (len == LEN_LL || len == LEN_J) sv = va_arg(ap, long long);
                else if (len == LEN_L) sv = va_arg(ap, long);
                else sv = va_arg(ap, int);
                if (len == LEN_H) sv = (short)sv;
                else if (len == LEN_HH) sv = (signed char)sv;
                if (sv < 0) { neg = 1; v = 0ULL - (unsigned long long)sv; }
                else v = (unsigned long long)sv;
            } else {
                if (len == LEN_LL || len == LEN_J) v = va_arg(ap, unsigned long long);
                else if (len == LEN_L) v = va_arg(ap, unsigned long);
                else v = va_arg(ap, unsigned int);
                if (len == LEN_H) v = (unsigned short)v;
                else if (len == LEN_HH) v = (unsigned char)v;
            }

            if (v == 0 && prec == 0) {
                nd = 0;
            } else {
                do {
                    digits[nd++] = xd[v % (unsigned)base];
                    v /= (unsigned)base;
                } while (v);
            }
            if (conv == 'o' && (flags & FL_ALT)) {
                if (nd == 0 || digits[nd - 1] != '0')
                    digits[nd++] = '0';
            }
            if ((flags & FL_ALT) && (conv == 'x' || conv == 'X')) {
                /* prefix only if value non-zero: check digits */
                int nonzero = 0;
                for (i = 0; i < nd; i++)
                    if (digits[i] != '0') nonzero = 1;
                if (nonzero) prefix = 2;
            }
            if (conv == 'p')
                prefix = 2;

            if (is_signed) {
                if (neg) sign = '-';
                else if (flags & FL_PLUS) sign = '+';
                else if (flags & FL_SPACE) sign = ' ';
            }
            digits_out = nd;
            if (prec > digits_out)
                digits_out = prec;
            {
                int total = digits_out + (sign ? 1 : 0) + prefix;
                int pad = width - total;
                char padc = ((flags & FL_ZERO) && !(flags & FL_LEFT) && prec < 0) ? '0' : ' ';
                if (!(flags & FL_LEFT) && padc == ' ')
                    out_pad(&o, ' ', pad);
                if (sign)
                    outc(&o, sign);
                if (prefix) {
                    outc(&o, '0');
                    outc(&o, conv == 'X' ? 'X' : 'x');
                }
                if (!(flags & FL_LEFT) && padc == '0')
                    out_pad(&o, '0', pad);
                out_pad(&o, '0', digits_out - nd);
                for (i = nd - 1; i >= 0; i--)
                    outc(&o, digits[i]);
                if (flags & FL_LEFT)
                    out_pad(&o, ' ', pad);
            }
            break;
        }
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
            double v;
            if (len == LEN_L) { v = va_arg(ap, double); }
            else v = va_arg(ap, double);
            fmt_float(&o, v, conv, flags, width < 0 ? 0 : width, prec);
            break;
        }
        default:
            outc(&o, '%');
            outc(&o, conv);
            break;
        }
    }
    return o.count;
}

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
    return format(f, fmt, ap);
}

int vprintf(const char *fmt, va_list ap)
{
    return vfprintf(stdout, fmt, ap);
}

int fprintf(FILE *f, const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = vfprintf(f, fmt, ap);
    va_end(ap);
    return r;
}

int printf(const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return r;
}

static int vsnprintf_impl(char *s, size_t n, const char *fmt, va_list ap)
{
    FILE f;
    int r;
    if (n > 0x7fffffffU)
        n = 0x7fffffffU;
    _string_file_init_out(&f, s, (int)n);
    r = format(&f, fmt, ap);
    _string_file_finish(&f);
    return r;
}

int vsnprintf(char *s, size_t n, const char *fmt, va_list ap)
{
    return vsnprintf_impl(s, n, fmt, ap);
}

int snprintf(char *s, size_t n, const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = vsnprintf_impl(s, n, fmt, ap);
    va_end(ap);
    return r;
}

int vsprintf(char *s, const char *fmt, va_list ap)
{
    return vsnprintf_impl(s, 0x7fffffffU, fmt, ap);
}

int sprintf(char *s, const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = vsnprintf_impl(s, 0x7fffffffU, fmt, ap);
    va_end(ap);
    return r;
}
