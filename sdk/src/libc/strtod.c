/* strtod.c - string to floating point conversion. */
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

double strtod(const char *s, char **end)
{
    const char *start = s, *p;
    int neg = 0, any = 0;
    double v = 0.0;
    int exp10 = 0, bexp = 0;

    while (isspace((unsigned char)*s))
        s++;
    if (*s == '+' || *s == '-') {
        neg = (*s == '-');
        s++;
    }

    /* inf / nan */
    if ((s[0] == 'i' || s[0] == 'I') && (s[1] == 'n' || s[1] == 'N') && (s[2] == 'f' || s[2] == 'F')) {
        s += 3;
        if ((s[0] == 'i' || s[0] == 'I') && (s[1] == 'n' || s[1] == 'N') && (s[2] == 'i' || s[2] == 'I')
            && (s[3] == 'n' || s[3] == 'N') && (s[4] == 'i' || s[4] == 'I') && (s[5] == 't' || s[5] == 'T')
            && (s[6] == 'y' || s[6] == 'Y'))
            s += 5;
        if (end) *end = (char *)s;
        return neg ? -HUGE_VAL : HUGE_VAL;
    }
    if ((s[0] == 'n' || s[0] == 'N') && (s[1] == 'a' || s[1] == 'A') && (s[2] == 'n' || s[2] == 'N')) {
        s += 3;
        if (*s == '(') {
            p = s + 1;
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            if (*p == ')') s = p + 1;
        }
        if (end) *end = (char *)s;
        return neg ? -NAN : NAN;
    }

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X') && (hexval(s[2]) >= 0 || (s[2] == '.' && hexval(s[3]) >= 0))) {
        s += 2;
        while (hexval(*s) >= 0) { v = v * 16.0 + hexval(*s); s++; any = 1; }
        if (*s == '.') {
            s++;
            while (hexval(*s) >= 0) { v = v * 16.0 + hexval(*s); bexp -= 4; s++; any = 1; }
        }
        if (any && (*s == 'p' || *s == 'P')) {
            int eneg = 0, e = 0, edig = 0;
            p = s + 1;
            if (*p == '+' || *p == '-') { eneg = (*p == '-'); p++; }
            while (isdigit((unsigned char)*p)) { if (e < 100000) e = e * 10 + (*p - '0'); p++; edig = 1; }
            if (edig) { bexp += eneg ? -e : e; s = p; }
        }
        if (!any) {
            if (end) *end = (char *)start;
            return 0.0;
        }
        v = ldexp(v, bexp);
        if (end) *end = (char *)s;
        return neg ? -v : v;
    }

    {
        /* decimal: accumulate up to 19 significant digits exactly in 64 bits */
        unsigned long long mant = 0;
        int digits = 0, frac = 0, dropped = 0;
        while (isdigit((unsigned char)*s)) {
            any = 1;
            if (digits < 19) {
                mant = mant * 10 + (unsigned)(*s - '0');
                if (mant) digits++;
            } else {
                dropped++;
            }
            s++;
        }
        if (*s == '.') {
            s++;
            while (isdigit((unsigned char)*s)) {
                any = 1;
                if (digits < 19) {
                    mant = mant * 10 + (unsigned)(*s - '0');
                    if (mant) digits++;
                    frac++;
                }
                s++;
            }
        }
        if (!any) {
            if (end) *end = (char *)start;
            return 0.0;
        }
        exp10 = dropped - frac;
        if (*s == 'e' || *s == 'E') {
            int eneg = 0, e = 0, edig = 0;
            p = s + 1;
            if (*p == '+' || *p == '-') { eneg = (*p == '-'); p++; }
            while (isdigit((unsigned char)*p)) { if (e < 100000) e = e * 10 + (*p - '0'); p++; edig = 1; }
            if (edig) { exp10 += eneg ? -e : e; s = p; }
        }
#ifdef GEMDOS_SOFTFLOAT
        /* No x87 80-bit type: scale with correctly rounded double powers
         * of ten built from exact 5^k factors where possible. */
        v = (double)mant;
        if (v != 0.0 && exp10 != 0) {
            int e = exp10 < 0 ? -exp10 : exp10;
            if (e > 5000) e = 5000;
            if (exp10 < 0) {
                while (e > 0) {
                    int k = e > 22 ? 22 : e;
                    double pw = 1.0;
                    int j;
                    for (j = 0; j < k; j++) pw *= 10.0;
                    v /= pw;
                    e -= k;
                }
            } else {
                while (e > 0) {
                    int k = e > 22 ? 22 : e;
                    double pw = 1.0;
                    int j;
                    for (j = 0; j < k; j++) pw *= 10.0;
                    v *= pw;
                    e -= k;
                }
            }
        }
#else
        /* Scale in 80-bit long double so the final conversion to double
         * is correctly rounded for ordinary inputs. */
        {
            long double lv = (long double)mant;
            if (lv != 0.0L && exp10 != 0) {
                int e = exp10 < 0 ? -exp10 : exp10;
                long double pw = 1.0L;
                int k;
                if (e > 5000) e = 5000;
                for (k = 0; k < e; k++)
                    pw *= 10.0L;
                if (exp10 < 0) lv /= pw;
                else lv *= pw;
            }
            v = (double)lv;
        }
#endif
        if (isinf(v)) errno = ERANGE;
        if (end) *end = (char *)s;
        return neg ? -v : v;
    }
}

float strtof(const char *s, char **end) { return (float)strtod(s, end); }
double atof(const char *s) { return strtod(s, NULL); }
