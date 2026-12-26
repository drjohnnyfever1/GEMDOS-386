/* scanf.c - formatted input for the GEMDOS 386 libc.
 * Supports %d %i %u %o %x %X %p %s %c %[ %n %%, width, '*' suppression,
 * and length modifiers hh h l ll z j t. */
#include <stdio.h>
#include "libc_internal.h"
#include <stdarg.h>
#include <stddef.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

extern void _string_file_init_in(FILE *f, const char *s);

typedef struct {
    FILE *f;
    int nread;      /* characters read from input */
    int eof;
} in_t;

static int get(in_t *in)
{
    int c = fgetc(in->f);
    if (c == EOF)
        in->eof = 1;
    else
        in->nread++;
    return c;
}

static void unget(in_t *in, int c)
{
    if (c != EOF) {
        ungetc(c, in->f);
        in->nread--;
    }
}

static int digit_val(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

enum { LEN_DEF, LEN_HH, LEN_H, LEN_L, LEN_LL, LEN_Z };

static void store_int(void *p, int len, unsigned long long v, int is_signed, int neg)
{
    if (is_signed && neg)
        v = 0ULL - v;
    switch (len) {
    case LEN_HH: *(unsigned char *)p = (unsigned char)v; break;
    case LEN_H:  *(unsigned short *)p = (unsigned short)v; break;
    case LEN_L: case LEN_Z: *(unsigned long *)p = (unsigned long)v; break;
    case LEN_LL: *(unsigned long long *)p = v; break;
    default:     *(unsigned int *)p = (unsigned int)v; break;
    }
}

int vfscanf(FILE *f, const char *fmt, va_list ap)
{
    in_t in;
    int assigned = 0;
    in.f = f;
    in.nread = 0;
    in.eof = 0;

    for (; *fmt; fmt++) {
        int suppress = 0, width = 0, len = LEN_DEF, c;

        if (isspace((unsigned char)*fmt)) {
            while (isspace((unsigned char)*fmt))
                fmt++;
            fmt--;
            do {
                c = get(&in);
            } while (c != EOF && isspace(c));
            unget(&in, c);
            continue;
        }
        if (*fmt != '%') {
            c = get(&in);
            if (c == EOF)
                return assigned ? assigned : EOF;
            if (c != (unsigned char)*fmt) {
                unget(&in, c);
                return assigned;
            }
            continue;
        }
        fmt++;
        if (*fmt == '*') {
            suppress = 1;
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
        if (*fmt == 'h') {
            len = LEN_H; fmt++;
            if (*fmt == 'h') { len = LEN_HH; fmt++; }
        } else if (*fmt == 'l') {
            len = LEN_L; fmt++;
            if (*fmt == 'l') { len = LEN_LL; fmt++; }
        } else if (*fmt == 'z' || *fmt == 't') {
            len = LEN_Z; fmt++;
        } else if (*fmt == 'j') {
            len = LEN_LL; fmt++;
        }

        switch (*fmt) {
        case '%':
            c = get(&in);
            if (c == EOF) return assigned ? assigned : EOF;
            if (c != '%') { unget(&in, c); return assigned; }
            break;

        case 'c': {
            char *dst = suppress ? NULL : va_arg(ap, char *);
            int n = width ? width : 1, i;
            for (i = 0; i < n; i++) {
                c = get(&in);
                if (c == EOF)
                    return (i == 0 && assigned == 0) ? EOF : assigned;
                if (dst) dst[i] = (char)c;
            }
            if (!suppress) assigned++;
            break;
        }

        case 's': {
            char *dst = suppress ? NULL : va_arg(ap, char *);
            int n = 0;
            do { c = get(&in); } while (c != EOF && isspace(c));
            if (c == EOF)
                return assigned ? assigned : EOF;
            while (c != EOF && !isspace(c) && (width == 0 || n < width)) {
                if (dst) dst[n] = (char)c;
                n++;
                if (width && n >= width) { c = EOF; break; }
                c = get(&in);
            }
            if (c != EOF) unget(&in, c);
            if (n == 0)
                return assigned;
            if (dst) dst[n] = 0;
            if (!suppress) assigned++;
            break;
        }

        case '[': {
            char *dst = suppress ? NULL : va_arg(ap, char *);
            unsigned char set[256];
            int negate = 0, n = 0, i;
            memset(set, 0, sizeof set);
            fmt++;
            if (*fmt == '^') { negate = 1; fmt++; }
            if (*fmt == ']') { set[(unsigned char)']'] = 1; fmt++; }
            while (*fmt && *fmt != ']') {
                if (fmt[1] == '-' && fmt[2] && fmt[2] != ']') {
                    for (i = (unsigned char)fmt[0]; i <= (unsigned char)fmt[2]; i++)
                        set[i] = 1;
                    fmt += 3;
                } else {
                    set[(unsigned char)*fmt] = 1;
                    fmt++;
                }
            }
            c = get(&in);
            if (c == EOF)
                return assigned ? assigned : EOF;
            while (c != EOF && (set[(unsigned char)c] ? !negate : negate) && (width == 0 || n < width)) {
                if (dst) dst[n] = (char)c;
                n++;
                if (width && n >= width) { c = EOF; break; }
                c = get(&in);
            }
            if (c != EOF) unget(&in, c);
            if (n == 0)
                return assigned;
            if (dst) dst[n] = 0;
            if (!suppress) assigned++;
            break;
        }

        case 'n': {
            if (!suppress) {
                void *p = va_arg(ap, void *);
                store_int(p, len, (unsigned long long)in.nread, 0, 0);
            }
            break;
        }

        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'p': {
            int base = 10, neg = 0, nd = 0, n = 0;
            unsigned long long v = 0;
            int is_signed = (*fmt == 'd' || *fmt == 'i');
            void *dst;
            if (*fmt == 'o') base = 8;
            else if (*fmt == 'x' || *fmt == 'X' || *fmt == 'p') base = 16;
            else if (*fmt == 'i') base = 0;

            do { c = get(&in); } while (c != EOF && isspace(c));
            if (c == EOF)
                return assigned ? assigned : EOF;
            if (c == '+' || c == '-') {
                neg = (c == '-');
                n++;
                c = (width && n >= width) ? EOF : get(&in);
            }
            if (c == '0') {
                nd++;
                n++;
                if (base == 0 || base == 16) {
                    int d = (width && n >= width) ? EOF : get(&in);
                    if (d == 'x' || d == 'X') {
                        int e = (width && n + 1 >= width) ? EOF : get(&in);
                        if (e != EOF && isxdigit(e)) {
                            base = 16;
                            n += 2;
                            c = e;
                            goto digits;
                        }
                        unget(&in, e);
                        unget(&in, d);
                    } else {
                        unget(&in, d);
                        if (base == 0) base = 8;
                    }
                } else if (base == 0) {
                    base = 8;
                }
                c = (width && n >= width) ? EOF : get(&in);
            } else if (base == 0) {
                base = 10;
            }
        digits:
            while (c != EOF && digit_val(c) < base && (width == 0 || n < width)) {
                v = v * (unsigned)base + (unsigned)digit_val(c);
                nd++;
                n++;
                c = (width && n >= width) ? EOF : get(&in);
            }
            if (c != EOF) unget(&in, c);
            if (nd == 0)
                return assigned;
            if (!suppress) {
                dst = va_arg(ap, void *);
                store_int(dst, (*fmt == 'p') ? LEN_Z : len, v, is_signed || neg, neg);
                assigned++;
            }
            break;
        }

        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': {
            char nb[512];
            int n = 0, digits = 0;
            void *dst;
            double dv;
            do { c = get(&in); } while (c != EOF && isspace(c));
            if (c == EOF)
                return assigned ? assigned : EOF;
            if (c == '+' || c == '-') {
                nb[n++] = (char)c;
                c = (width && n >= width) ? EOF : get(&in);
            }
            while (c != EOF && isdigit(c) && (width == 0 || n < width) && n < 500) {
                nb[n++] = (char)c; digits++;
                c = (width && n >= width) ? EOF : get(&in);
            }
            if (c == '.' && (width == 0 || n < width)) {
                nb[n++] = '.';
                c = (width && n >= width) ? EOF : get(&in);
                while (c != EOF && isdigit(c) && (width == 0 || n < width) && n < 500) {
                    nb[n++] = (char)c; digits++;
                    c = (width && n >= width) ? EOF : get(&in);
                }
            }
            if (digits && (c == 'e' || c == 'E') && (width == 0 || n < width)) {
                int save_n = n, save_d = digits;
                nb[n++] = (char)c;
                c = (width && n >= width) ? EOF : get(&in);
                if ((c == '+' || c == '-') && (width == 0 || n < width)) {
                    nb[n++] = (char)c;
                    c = (width && n >= width) ? EOF : get(&in);
                }
                if (c != EOF && isdigit(c)) {
                    while (c != EOF && isdigit(c) && (width == 0 || n < width) && n < 500) {
                        nb[n++] = (char)c;
                        c = (width && n >= width) ? EOF : get(&in);
                    }
                } else {
                    /* no exponent digits: back up (approximate) */
                    n = save_n; digits = save_d;
                }
            }
            if (c != EOF) unget(&in, c);
            if (!digits)
                return assigned;
            nb[n] = 0;
            dv = strtod(nb, NULL);
            if (!suppress) {
                dst = va_arg(ap, void *);
                if (len == LEN_L) *(double *)dst = dv;
                else if (len == LEN_LL) {
#ifdef GEMDOS_SOFTFLOAT
                    /* Store the 80-bit extended value directly: converting
                     * through long double would call x87 soft helpers. */
                    unsigned char *xp = (unsigned char *)dst;
                    union { double d; unsigned long long u; } cv;
                    unsigned long long fr;
                    unsigned int ex, sgn;
                    int i;
                    cv.d = dv;
                    sgn = (unsigned int)(cv.u >> 63);
                    ex = (unsigned int)((cv.u >> 52) & 0x7ff);
                    fr = cv.u & 0xfffffffffffffULL;
                    for (i = 0; i < 10; i++) xp[i] = 0;
                    if (ex == 0x7ff) {
                        unsigned long long m = (1ULL << 63) | (fr << 11);
                        for (i = 0; i < 8; i++) xp[i] = (unsigned char)(m >> (8 * i));
                        xp[8] = 0xff; xp[9] = (unsigned char)(0x7f | (sgn << 7));
                    } else if (ex == 0 && fr == 0) {
                        xp[9] = (unsigned char)(sgn << 7);
                    } else {
                        int e2 = (int)ex;
                        if (ex == 0) {
                            e2 = 1;
                            while ((fr & (1ULL << 52)) == 0) { fr <<= 1; e2--; }
                        }
                        {
                            unsigned long long m = (fr | (1ULL << 52)) << 11;
                            unsigned int xe = (unsigned int)(e2 - 1023 + 16383);
                            for (i = 0; i < 8; i++) xp[i] = (unsigned char)(m >> (8 * i));
                            xp[8] = (unsigned char)xe;
                            xp[9] = (unsigned char)((xe >> 8) | (sgn << 7));
                        }
                    }
#else
                    *(long double *)dst = (long double)dv;
#endif
                }
                else *(float *)dst = (float)dv;
                assigned++;
            }
            break;
        }
        default:
            return assigned;
        }
    }
    return assigned;
}

int vscanf(const char *fmt, va_list ap) { return vfscanf(stdin, fmt, ap); }

int fscanf(FILE *f, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt);
    r = vfscanf(f, fmt, ap);
    va_end(ap);
    return r;
}

int scanf(const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt);
    r = vfscanf(stdin, fmt, ap);
    va_end(ap);
    return r;
}

int vsscanf(const char *s, const char *fmt, va_list ap)
{
    FILE f;
    _string_file_init_in(&f, s);
    return vfscanf(&f, fmt, ap);
}

int sscanf(const char *s, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt);
    r = vsscanf(s, fmt, ap);
    va_end(ap);
    return r;
}
