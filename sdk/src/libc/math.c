/* math.c - floating point math using the x87 FPU, or pure C when GEMDOS_SOFTFLOAT is defined. */
#include <math.h>
#include <errno.h>
#include <stdint.h>

int signgam;

#ifdef GEMDOS_SOFTFLOAT
/* ---------- pure software (no x87) ---------- */

typedef unsigned long long u64;

static u64 dbits(double d) { union { double d; u64 u; } v; v.d = d; return v.u; }
static double dbits_to(u64 u) { union { double d; u64 u; } v; v.u = u; return v.d; }

double fabs(double x) { return dbits_to(dbits(x) & 0x7fffffffffffffffULL); }

/* floor/ceil/trunc by clearing fractional bits */
static double trunc_bits(double x, int mode)
{
    /* mode: 0 trunc, 1 floor, 2 ceil */
    u64 u = dbits(x);
    int sign = (int)(u >> 63);
    int ex = (int)((u >> 52) & 0x7ff);
    int e = ex - 1023;
    u64 mask;
    if (ex == 0x7ff) return x;          /* inf/nan */
    if (e >= 52) return x;              /* already integral */
    if (e < 0) {
        /* |x| < 1 */
        if ((u & 0x7fffffffffffffffULL) == 0) return x;
        if (mode == 0) return dbits_to(u & 0x8000000000000000ULL);
        if (mode == 1) return sign ? -1.0 : 0.0;
        return sign ? dbits_to(0x8000000000000000ULL) : 1.0;
    }
    mask = (1ULL << (52 - e)) - 1;
    if ((u & mask) == 0) return x;
    u &= ~mask;
    if (mode == 1 && sign) return dbits_to(u) - 1.0;
    if (mode == 2 && !sign) return dbits_to(u) + 1.0;
    return dbits_to(u);
}

double trunc(double x) { return trunc_bits(x, 0); }
double floor(double x) { return trunc_bits(x, 1); }
double ceil(double x)  { return trunc_bits(x, 2); }

double sqrt(double x)
{
    u64 u = dbits(x);
    int ex = (int)((u >> 52) & 0x7ff);
    u64 fr = u & 0xfffffffffffffULL;
    int e;
    u64 m, res, rem, bit;
    if (x != x) return x;
    if (x < 0.0) { errno = EDOM; return NAN; }
    if (ex == 0x7ff) return x;          /* +inf */
    if ((u & 0x7fffffffffffffffULL) == 0) return x; /* +-0 */

    /* normalise: x = m * 2^e, m in [2^52, 2^53) */
    if (ex == 0) {
        e = -1022;
        m = fr;
        while ((m & (1ULL << 52)) == 0) { m <<= 1; e--; }
    } else {
        e = ex - 1023;
        m = fr | (1ULL << 52);
    }
    /* make exponent even, m in [2^52, 2^54) */
    if (e & 1) { m <<= 1; e--; }
    /* sqrt(x) = sqrt(m) * 2^(e/2).  Compute integer sqrt of m << 64
     * so the result has 53+ bits.  m << 64 is up to 2^118.
     * Use 128-bit? m<<64 needs 118 bits. We'll compute sqrt of (m << 11)
     * scaled so result has 53 bits, then refine.
     *
     * Simpler: Newton iteration in software arithmetic, then fix ulp.
     */
    {
        double y, t;
        int i;
        /* initial guess from exponent */
        y = dbits_to(((u64)((e / 2) + 1023) << 52));
        if (y == 0.0 || ex == 0) y = x > 1.0 ? x : 1.0;
        /* scale guess: sqrt(m * 2^e) roughly 2^(e/2) * sqrt(m) */
        {
            double md = (double)m / 4503599627370496.0; /* m / 2^52 */
            double sm = 1.0 + 0.5 * (md - 1.0); /* rough sqrt(md) */
            y = sm * dbits_to(((u64)((e / 2) + 1023) << 52));
        }
        if (!(y > 0.0)) y = 1.0;
        for (i = 0; i < 8; i++) {
            t = x / y;
            y = 0.5 * (y + t);
        }
        /* correct to nearest: compare y*y with x using next values */
        {
            double y2 = y * y;
            u64 yu = dbits(y);
            if (y2 > x) {
                /* maybe too big */
                double ym = dbits_to(yu - 1);
                double mid = 0.5 * (y + ym);
                if (mid * mid >= x) y = ym;
            } else if (y2 < x) {
                double yp = dbits_to(yu + 1);
                double mid = 0.5 * (y + yp);
                if (mid * mid <= x) y = yp;
            }
        }
        (void)res; (void)rem; (void)bit;
        return y;
    }
}

static double scalbn_i(double x, int n);

double ldexp(double x, int n)
{
    return scalbn_i(x, n);
}

static double scalbn_i(double x, int n)
{
    /* multiply by 2^n exactly, with proper overflow/underflow */
    if (x == 0.0 || x != x || isinf(x) || n == 0) return x;
    if (n > 2100) n = 2100;
    if (n < -2100) n = -2100;
    while (n > 1000) { x *= 0x1p1000; n -= 1000; }
    while (n < -1000) { x *= 0x1p-1000; n += 1000; }
    if (n > 0) x *= dbits_to((u64)(1023 + n) << 52);
    else if (n >= -1022) x *= dbits_to((u64)(1023 + n) << 52);
    else {
        x *= dbits_to((u64)(1023 + n + 53) << 52);
        x *= 0x1p-53;
    }
    return x;
}

/* exact remainder via integer division of significands */
double fmod(double x, double y)
{
    u64 ux = dbits(x), uy = dbits(y);
    int sx = (int)(ux >> 63);
    int ex = (int)((ux >> 52) & 0x7ff), ey = (int)((uy >> 52) & 0x7ff);
    u64 mx, my;
    int expx, expy;
    if (y == 0.0 || ex == 0x7ff || x != x || y != y) {
        if (x != x) return x;
        if (y != y) return y;
        errno = EDOM;
        return NAN;
    }
    if (ey == 0x7ff) return x;          /* finite % inf = x */
    if ((ux & 0x7fffffffffffffffULL) == 0) return x;
    /* unpack */
    if (ex == 0) { mx = ux & 0xfffffffffffffULL; expx = -1022; while (mx && (mx & (1ULL << 52)) == 0) { mx <<= 1; expx--; } }
    else { mx = (ux & 0xfffffffffffffULL) | (1ULL << 52); expx = ex - 1023; }
    if (ey == 0) { my = uy & 0xfffffffffffffULL; expy = -1022; while (my && (my & (1ULL << 52)) == 0) { my <<= 1; expy--; } }
    else { my = (uy & 0xfffffffffffffULL) | (1ULL << 52); expy = ey - 1023; }

    if (expx < expy || (expx == expy && mx < my)) return x;

    /* align: subtract multiples by shifting */
    {
        int d = expx - expy;
        while (d > 0) {
            if (mx >= my) mx -= my;
            mx <<= 1;
            d--;
        }
        if (mx >= my) mx -= my;
        if (mx == 0) return sx ? -0.0 : 0.0;
        /* normalise mx, exponent expy - 52 */
        while ((mx & (1ULL << 52)) == 0) { mx <<= 1; expy--; }
        {
            double r;
            u64 frac = mx & 0xfffffffffffffULL;
            int biased = expy + 1023;
            if (biased <= 0) {
                /* subnormal */
                int sh = 1 - biased;
                frac = mx >> sh;
                r = dbits_to(frac);
            } else {
                r = dbits_to(((u64)biased << 52) | frac);
            }
            return sx ? -r : r;
        }
    }
}

/* ---------- transcendentals ---------- */

static const double
    S1 = -1.66666666666666324348e-01,
    S2 =  8.33333333332248946124e-03,
    S3 = -1.98412698298579493134e-04,
    S4 =  2.75573137070700676789e-06,
    S5 = -2.50507602534068634195e-08,
    S6 =  1.58969099521155010221e-10;

static double k_sin(double x)
{
    double z = x * x;
    return x + x * z * (S1 + z * (S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)))));
}

static const double
    C1 =  4.16666666666666019037e-02,
    C2 = -1.38888888888741095749e-03,
    C3 =  2.48015872894767294178e-05,
    C4 = -2.75573143513906633035e-07,
    C5 =  2.08757232129817482790e-09,
    C6 = -1.13596475577881948265e-11;

static double k_cos(double x)
{
    double z = x * x;
    return 1.0 - 0.5 * z + z * z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
}

/* reduce x modulo pi/2, return quadrant and remainder */
static int rem_pio2(double x, double *y)
{
    const double pio2 = 1.5707963267948966;
    const double pio2_lo = 6.123233995736766e-17;
    double fn = floor(x / pio2 + 0.5);
    int n = (int)fn;
    double r = (x - fn * pio2) - fn * pio2_lo;
    *y = r;
    return n & 3;
}

double sin(double x)
{
    double y;
    int q;
    if (x != x || isinf(x)) { if (isinf(x)) { errno = EDOM; return NAN; } return x; }
    q = rem_pio2(x, &y);
    switch (q) {
    case 0: return k_sin(y);
    case 1: return k_cos(y);
    case 2: return -k_sin(y);
    default: return -k_cos(y);
    }
}

double cos(double x)
{
    double y;
    int q;
    if (x != x || isinf(x)) { if (isinf(x)) { errno = EDOM; return NAN; } return x; }
    q = rem_pio2(x, &y);
    switch (q) {
    case 0: return k_cos(y);
    case 1: return -k_sin(y);
    case 2: return -k_cos(y);
    default: return k_sin(y);
    }
}

double tan(double x)
{
    double y;
    int q;
    double s, c;
    if (x != x || isinf(x)) { if (isinf(x)) { errno = EDOM; return NAN; } return x; }
    q = rem_pio2(x, &y);
    s = k_sin(y);
    c = k_cos(y);
    if (q & 1) return -c / s;
    return s / c;
}

static double k_atan(double x)
{
    /* atan on |x| <= tan(pi/8) or after reduction */
    static const double a[] = {
        3.33333333333329318027e-01,
        -1.99999999998764832476e-01,
        1.42857142725034663711e-01,
        -1.11111104054623557880e-01,
        9.09088713343650656196e-02,
        -7.69187620504482999495e-02,
        6.66107313738753120669e-02,
        -5.83357013379057348645e-02,
        4.97687799461593236017e-02,
        -3.65315727442169155270e-02,
        1.62858201153657823623e-02
    };
    double z = x * x;
    double p = a[10];
    int i;
    for (i = 9; i >= 0; i--) p = a[i] + z * p;
    return x - x * z * p;
}

double atan(double x)
{
    int sign = 0;
    double r;
    if (x != x) return x;
    if (x < 0.0 || (x == 0.0 && dbits(x) >> 63)) { sign = 1; x = -x; }
    if (isinf(x)) {
        r = M_PI_2;
    } else {
        int invert = 0, sixth = 0;
        if (x > 1.0) { x = 1.0 / x; invert = 1; }
        /* |x| <= 1.  Reduce further to |x| <= tan(pi/12) = 2 - sqrt(3). */
        if (x > 0.2679491924311227) {
            x = (x * 1.7320508075688772 - 1.0) / (1.7320508075688772 + x);
            sixth = 1;
        }
        r = k_atan(x);
        if (sixth) r += M_PI / 6.0;
        if (invert) r = M_PI_2 - r;
    }
    return sign ? -r : r;
}

double atan2(double y, double x)
{
    if (x != x || y != y) return x + y;
    if (y == 0.0) {
        if (x > 0.0 || (x == 0.0 && !(dbits(x) >> 63))) return y;
        return (dbits(y) >> 63) ? -M_PI : M_PI;
    }
    if (x == 0.0) return y < 0.0 ? -M_PI_2 : M_PI_2;
    if (isinf(x) && isinf(y)) {
        double base = (dbits(x) >> 63) ? 3.0 * M_PI_4 : M_PI_4;
        return y < 0.0 ? -base : base;
    }
    if (isinf(y)) return y < 0.0 ? -M_PI_2 : M_PI_2;
    if (isinf(x)) {
        if (dbits(x) >> 63) return y < 0.0 ? -M_PI : M_PI;
        return y < 0.0 ? -0.0 : 0.0;
    }
    {
        double a = atan(y / x);
        if (x < 0.0) {
            if (y < 0.0 || (y == 0.0 && (dbits(y) >> 63))) return a - M_PI;
            return a + M_PI;
        }
        return a;
    }
}

/* log */
static double k_log(double x)
{
    /* x in [sqrt(1/2), sqrt(2)] roughly after frexp-like reduction */
    int e = 0;
    double m, s;
    u64 u = dbits(x);
    int ex = (int)((u >> 52) & 0x7ff);
    if (ex == 0) {
        x *= 18014398509481984.0;
        u = dbits(x);
        ex = (int)((u >> 52) & 0x7ff);
        e -= 54;
    }
    e += ex - 1023;
    m = dbits_to((u & 0x800fffffffffffffULL) | (1023ULL << 52));
    if (m > 1.4142135623730951) { m *= 0.5; e++; }
    s = (m - 1.0) / (m + 1.0);
        /* ln(m) = 2s + 2s^3/3 + 2s^5/5 + ... */
    {
        double s2 = s * s;
        double p = s2 * (1.0/3.0 + s2 * (1.0/5.0 + s2 * (1.0/7.0 + s2 * (1.0/9.0 + s2 * (1.0/11.0 + s2 * (1.0/13.0 + s2 * (1.0/15.0 + s2 * (1.0/17.0 + s2 * (1.0/19.0)))))))));
        double lm = 2.0 * s + 2.0 * s * p;
        return lm + (double)e * M_LN2;
    }
}

double log(double x)
{
    if (x != x) return x;
    if (x < 0.0) { errno = EDOM; return NAN; }
    if (x == 0.0) { errno = ERANGE; return -HUGE_VAL; }
    if (isinf(x)) return x;
    return k_log(x);
}

double log2(double x) { return log(x) * M_LOG2E; }
double log10(double x) { return log(x) * M_LOG10E; }

double exp(double x)
{
    double fn, r, y;
    int n;
    if (x != x) return x;
    if (x > 709.782712893384) { errno = ERANGE; return HUGE_VAL; }
    if (x < -745.1332191019411) { errno = ERANGE; return 0.0; }
    fn = floor(x * M_LOG2E + 0.5);
    n = (int)fn;
    r = (x - fn * 0.6931471803691238) - fn * 1.9082149292705877e-10;
    /* exp(r) polynomial, |r| <= ln2/2 */
    {
        static const double c[] = {1.0/3628800.0, 1.0/362880.0, 1.0/40320.0, 1.0/5040.0,
            1.0/720.0, 1.0/120.0, 1.0/24.0, 1.0/6.0, 1.0/2.0, 1.0};
        int k;
        y = c[0];
        for (k = 1; k < 10; k++) y = c[k] + r * y;
        y = 1.0 + r * y;
    }
    return scalbn_i(y, n);
}

#else /* x87 */
#define X87_1(op, x) ({ double _r; __asm__ (op : "=t"(_r) : "0"(x)); _r; })

double fabs(double x) { return X87_1("fabs", x); }
double sqrt(double x)
{
    if (x < 0.0) errno = EDOM;
    return X87_1("fsqrt", x);
}

/* rounding: save control word, set rounding mode, frndint, restore */
static double rnd(double x, unsigned short mode)
{
    unsigned short cw, ncw;
    double r;
    __asm__ volatile ("fnstcw %0" : "=m"(cw));
    ncw = (unsigned short)((cw & ~0x0c00) | mode);
    __asm__ volatile ("fldcw %2\n\tfrndint\n\tfldcw %3" : "=t"(r) : "0"(x), "m"(ncw), "m"(cw));
    return r;
}

double floor(double x) { return rnd(x, 0x0400); }
double ceil(double x)  { return rnd(x, 0x0800); }
double trunc(double x) { return rnd(x, 0x0c00); }

double fmod(double x, double y)
{
    double r;
    if (y == 0.0) { errno = EDOM; return NAN; }
    __asm__ ("1:\n\tfprem\n\tfnstsw %%ax\n\ttestb $4, %%ah\n\tjnz 1b"
             : "=t"(r) : "0"(x), "u"(y) : "ax");
    return r;
}

double sin(double x) { return X87_1("fsin", x); }
double cos(double x) { return X87_1("fcos", x); }

double tan(double x)
{
    double r;
    __asm__ ("fptan\n\tfstp %%st(0)" : "=t"(r) : "0"(x));
    return r;
}

double atan2(double y, double x)
{
    double r;
    __asm__ ("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
    return r;
}

double atan(double x) { return atan2(x, 1.0); }

/* log2(x) */
static double fyl2x(double x)
{
    double r;
    __asm__ ("fyl2x" : "=t"(r) : "0"(x), "u"(1.0) : "st(1)");
    return r;
}

double log2(double x)
{
    if (x < 0.0) { errno = EDOM; return NAN; }
    if (x == 0.0) { errno = ERANGE; return -HUGE_VAL; }
    return fyl2x(x);
}

double log(double x) { return log2(x) * M_LN2; }
double log10(double x) { return log(x) * M_LOG10E; }

double ldexp(double x, int e)
{
    double r;
    double de = (double)e;
    __asm__ ("fscale" : "=t"(r) : "0"(x), "u"(de));
    return r;
}

double exp(double x)
{
    /* e^x = 2^(x/ln2) = 2^i * 2^f, f2xm1 needs |f| <= 1; use |f| <= 0.5 */
    double t = x * M_LOG2E;
    double i, f, r;
    if (x > 709.8) { errno = ERANGE; return HUGE_VAL; }
    if (x < -745.2) { errno = ERANGE; return 0.0; }
    i = rnd(t, 0x0000);     /* nearest */
    f = t - i;
    __asm__ ("f2xm1" : "=t"(r) : "0"(f));
    r += 1.0;
    return ldexp(r, (int)i);
}

#endif /* GEMDOS_SOFTFLOAT */

double round(double x)
{
    double t = trunc(x);
    double d = x - t;
    if (d >= 0.5) return t + 1.0;
    if (d <= -0.5) return t - 1.0;
    return t;
}

double asin(double x)
{
    if (x < -1.0 || x > 1.0) { errno = EDOM; return NAN; }
    if (x == 1.0) return M_PI_2;
    if (x == -1.0) return -M_PI_2;
    return atan2(x, sqrt(1.0 - x * x));
}

double acos(double x)
{
    if (x < -1.0 || x > 1.0) { errno = EDOM; return NAN; }
    return atan2(sqrt(1.0 - x * x), x);
}

double frexp(double x, int *e)
{
    union { double d; uint64_t u; } v;
    int ex;
    v.d = x;
    ex = (int)((v.u >> 52) & 0x7ff);
    if (ex == 0x7ff || x == 0.0) {
        *e = 0;
        return x;
    }
    if (ex == 0) {
        v.d = x * 18014398509481984.0; /* 2^54 */
        ex = (int)((v.u >> 52) & 0x7ff) - 54;
    }
    *e = ex - 1022;
    v.u = (v.u & 0x800fffffffffffffULL) | (1022ULL << 52);
    return v.d;
}

double modf(double x, double *iptr)
{
    double i = trunc(x);
    *iptr = i;
    if (isinf(x)) return 0.0;
    return x - i;
}

double pow(double x, double y)
{
    double yi;
    if (x == 1.0 || y == 0.0) return 1.0;
    if (isnan(x) || isnan(y)) return NAN;
    yi = trunc(y);
    if (x == 0.0) {
        if (y < 0.0) { errno = ERANGE; return HUGE_VAL; }
        return 0.0;
    }
    if (x < 0.0) {
        if (yi != y) { errno = EDOM; return NAN; }
        {
            double r = exp(y * log(-x));
            /* odd integer exponent keeps the sign */
            if (fmod(yi, 2.0) != 0.0) r = -r;
            return r;
        }
    }
    if (isinf(y)) {
        if (fabs(x) < 1.0) return y > 0 ? 0.0 : HUGE_VAL;
        return y > 0 ? HUGE_VAL : 0.0;
    }
    return exp(y * log(x));
}

double hypot(double x, double y)
{
    x = fabs(x); y = fabs(y);
    if (x < y) { double t = x; x = y; y = t; }
    if (x == 0.0) return 0.0;
    y /= x;
    return x * sqrt(1.0 + y * y);
}

double sinh(double x) { double e = exp(x); return (e - 1.0 / e) / 2.0; }
double cosh(double x) { double e = exp(x); return (e + 1.0 / e) / 2.0; }
double tanh(double x)
{
    double e;
    if (x > 20.0) return 1.0;
    if (x < -20.0) return -1.0;
    e = exp(2.0 * x);
    return (e - 1.0) / (e + 1.0);
}

double copysign(double x, double y)
{
    union { double d; uint64_t u; } a, b;
    a.d = x; b.d = y;
    a.u = (a.u & 0x7fffffffffffffffULL) | (b.u & 0x8000000000000000ULL);
    return a.d;
}

double fmin(double x, double y) { if (isnan(x)) return y; if (isnan(y)) return x; return x < y ? x : y; }
double fmax(double x, double y) { if (isnan(x)) return y; if (isnan(y)) return x; return x > y ? x : y; }

float fabsf(float x) { return (float)fabs(x); }
float sqrtf(float x) { return (float)sqrt(x); }
float floorf(float x) { return (float)floor(x); }
float ceilf(float x) { return (float)ceil(x); }
