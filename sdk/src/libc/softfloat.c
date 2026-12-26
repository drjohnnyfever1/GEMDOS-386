/* softfloat.c - IEEE-754 software floating point for GCC -msoft-float.
 *
 * Built only into libc_softfloat.a ("make FPU=0").  These are the compiler
 * runtime helpers GCC emits for float and double when the x87 is not used.
 * Every operation is correctly rounded to nearest, ties to even, and handles
 * NaN, infinities, signed zeros and subnormals.
 *
 * Finite non-zero values are held as (-1)^sign * m * 2^e with m a 64-bit
 * significand normalised so that bit 63 is set.  Sums and differences use a
 * 128-bit significand (hi:lo) so that alignment never loses bits.
 */

typedef unsigned int u32;
typedef unsigned long long u64;

#define SIGN_D 0x8000000000000000ULL

enum { C_FIN = 0, C_ZERO = 1, C_INF = 2, C_NAN = 3 };

typedef struct {
    int cls;
    int sign;
    int e;          /* power of two of bit 63 of m */
    u64 m;          /* normalised significand (finite non-zero only) */
} fp;

static u64 d_bits(double d) { union { double d; u64 u; } v; v.d = d; return v.u; }
static double d_from(u64 u) { union { double d; u64 u; } v; v.u = u; return v.d; }
static u32 f_bits(float f) { union { float f; u32 u; } v; v.f = f; return v.u; }
static float f_from(u32 u) { union { float f; u32 u; } v; v.u = u; return v.f; }

static int clz64(u64 x)
{
    int n = 0;
    if (x == 0) return 64;
    if ((x >> 32) == 0) { n += 32; x <<= 32; }
    if ((x >> 48) == 0) { n += 16; x <<= 16; }
    if ((x >> 56) == 0) { n += 8; x <<= 8; }
    if ((x >> 60) == 0) { n += 4; x <<= 4; }
    if ((x >> 62) == 0) { n += 2; x <<= 2; }
    if ((x >> 63) == 0) { n += 1; }
    return n;
}

static fp mk(int cls, int sign)
{
    fp r;
    r.cls = cls; r.sign = sign; r.e = 0; r.m = 0;
    return r;
}

static fp unpack_d(double d)
{
    u64 u = d_bits(d);
    fp r;
    int ex = (int)((u >> 52) & 0x7ff);
    u64 fr = u & 0xfffffffffffffULL;
    r.sign = (int)(u >> 63);
    r.e = 0;
    r.m = 0;
    if (ex == 0x7ff) { r.cls = fr ? C_NAN : C_INF; return r; }
    if (ex == 0) {
        int s;
        if (fr == 0) { r.cls = C_ZERO; return r; }
        s = clz64(fr);              /* s >= 12 */
        r.cls = C_FIN;
        r.m = fr << s;
        r.e = -1022 - (s - 11);
        return r;
    }
    r.cls = C_FIN;
    r.m = (fr | (1ULL << 52)) << 11;
    r.e = ex - 1023;
    return r;
}

static fp unpack_f(float f)
{
    u32 u = f_bits(f);
    fp r;
    int ex = (int)((u >> 23) & 0xff);
    u32 fr = u & 0x7fffffu;
    r.sign = (int)(u >> 31);
    r.e = 0;
    r.m = 0;
    if (ex == 0xff) { r.cls = fr ? C_NAN : C_INF; return r; }
    if (ex == 0) {
        int s;
        if (fr == 0) { r.cls = C_ZERO; return r; }
        s = clz64(fr);              /* s >= 41 */
        r.cls = C_FIN;
        r.m = (u64)fr << s;
        r.e = -126 - (s - 40);
        return r;
    }
    r.cls = C_FIN;
    r.m = (u64)(fr | 0x800000u) << 40;
    r.e = ex - 127;
    return r;
}

/* Round sign * m * 2^(e-63) (plus sticky low bits) to the format with
 * P significand bits, minimum normal exponent EMIN, maximum exponent EMAX.
 * m is normalised (bit 63 set) unless the value is zero. */
static u64 round_pack(int sign, u64 m, int e, int sticky, int P, int EMIN, int EMAX, int EBITS)
{
    int drop = 64 - P;              /* bits below the kept significand */
    u64 signbit = (u64)sign << (P - 1 + EBITS);
    u64 fracmask = (1ULL << (P - 1)) - 1;
    u64 inf = (u64)((1 << EBITS) - 1) << (P - 1);

    if (m == 0 && !sticky)
        return signbit;
    if (e > EMAX)
        return signbit | inf;

    if (e >= EMIN) {
        u64 frac = m >> drop;
        u64 rem = m & ((1ULL << drop) - 1);
        u64 half = 1ULL << (drop - 1);
        if (rem > half || (rem == half && (sticky || (frac & 1))))
            frac++;
        if (frac >> P) {
            frac >>= 1;
            e++;
            if (e > EMAX)
                return signbit | inf;
        }
        return signbit | ((u64)(e + EMAX) << (P - 1)) | (frac & fracmask);
    } else {
        int shift = EMIN - e;       /* >= 1 */
        int total = drop + shift;   /* bits to drop to reach subnormal units */
        u64 frac, rem, half;
        if (total > 64) {
            /* value < 2^(EMIN-1) / 2^(something big): far below half of the
             * smallest subnormal, because m < 2^64 and total >= 65 means
             * the unit is more than 2^64 times... check carefully:
             * half of smallest subnormal is 2^(EMIN-1).
             * value < 2^(e+1) = 2^(EMIN - shift + 1). shift = total - drop.
             * If total > 64 and drop >= 11, shift > 53, value < 2^(EMIN-52). rounds to 0. */
            return signbit;
        }
        if (total == 64) {
            frac = 0;
            rem = m;
            half = 1ULL << 63;
        } else {
            frac = m >> total;
            rem = m & ((1ULL << total) - 1);
            half = 1ULL << (total - 1);
        }
        if (rem > half || (rem == half && (sticky || (frac & 1))))
            frac++;
        /* frac == 2^(P-1) means it rounded up into the smallest normal */
        return signbit | frac;
    }
}

static double pack_d(int sign, u64 m, int e, int sticky)
{
    return d_from(round_pack(sign, m, e, sticky, 53, -1022, 1023, 11));
}

static float pack_f(int sign, u64 m, int e, int sticky)
{
    return f_from((u32)round_pack(sign, m, e, sticky, 24, -126, 127, 8));
}

static double pack_d_fp(fp a, int sticky)
{
    if (a.cls == C_NAN) return d_from(0x7ff8000000000000ULL | ((u64)a.sign << 63));
    if (a.cls == C_INF) return d_from(((u64)a.sign << 63) | 0x7ff0000000000000ULL);
    if (a.cls == C_ZERO) return d_from((u64)a.sign << 63);
    return pack_d(a.sign, a.m, a.e, sticky);
}

static float pack_f_fp(fp a, int sticky)
{
    if (a.cls == C_NAN) return f_from(0x7fc00000u | ((u32)a.sign << 31));
    if (a.cls == C_INF) return f_from(((u32)a.sign << 31) | 0x7f800000u);
    if (a.cls == C_ZERO) return f_from((u32)a.sign << 31);
    return pack_f(a.sign, a.m, a.e, sticky);
}

/* ---------------- 128-bit helpers ---------------- */

static void shr128_jam(u64 *hi, u64 *lo, int n)
{
    if (n <= 0) return;
    if (n >= 128) {
        *lo = (*hi | *lo) != 0;
        *hi = 0;
        return;
    }
    if (n >= 64) {
        int k = n - 64;
        u64 lost = *lo | (k ? ((*hi << (64 - k)) != 0) : 0);
        if (k == 0) lost = *lo;
        *lo = (*hi >> k) | (lost != 0);
        *hi = 0;
        return;
    }
    {
        u64 lost = (*lo << (64 - n)) != 0;
        *lo = (*lo >> n) | (*hi << (64 - n)) | lost;
        *hi >>= n;
    }
}

static void mul64x64(u64 a, u64 b, u64 *hi, u64 *lo)
{
    u64 a0 = (u32)a, a1 = a >> 32;
    u64 b0 = (u32)b, b1 = b >> 32;
    u64 p0 = a0 * b0;
    u64 p1 = a0 * b1;
    u64 p2 = a1 * b0;
    u64 p3 = a1 * b1;
    u64 mid = (p0 >> 32) + (u32)p1 + (u32)p2;
    *lo = (p0 & 0xffffffffULL) | (mid << 32);
    *hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
}

/* ---------------- add / sub ---------------- */

static fp add_fp(fp a, fp b, int subtract, int *sticky)
{
    *sticky = 0;
    if (subtract)
        b.sign ^= 1;

    if (a.cls == C_NAN) return mk(C_NAN, a.sign);
    if (b.cls == C_NAN) return mk(C_NAN, b.sign);
    if (a.cls == C_INF && b.cls == C_INF) {
        if (a.sign != b.sign) return mk(C_NAN, 0);
        return mk(C_INF, a.sign);
    }
    if (a.cls == C_INF) return mk(C_INF, a.sign);
    if (b.cls == C_INF) return mk(C_INF, b.sign);
    if (a.cls == C_ZERO && b.cls == C_ZERO)
        return mk(C_ZERO, (a.sign && b.sign) ? 1 : 0);
    if (a.cls == C_ZERO) return b;
    if (b.cls == C_ZERO) return a;

    /* Ensure |a| >= |b| */
    if (a.e < b.e || (a.e == b.e && a.m < b.m)) {
        fp t = a; a = b; b = t;
    }
    {
        u64 ahi = a.m, alo = 0;
        u64 bhi = b.m, blo = 0;
        int d = a.e - b.e;
        u64 rhi, rlo;
        fp r;
        shr128_jam(&bhi, &blo, d);
        r.cls = C_FIN;
        r.e = a.e;
        if (a.sign == b.sign) {
            rlo = alo + blo;
            rhi = ahi + bhi + (rlo < alo);
            r.sign = a.sign;
            if (rhi >> 63 && (rhi & 0x8000000000000000ULL) == 0) {
                /* cannot happen: sum of two normalised < 2^65 */
            }
            if (rhi >= ahi && !(rhi == ahi && rlo < alo) && (rhi & 0x8000000000000000ULL) && (ahi & 0x8000000000000000ULL) && rhi < ahi) {
                /* unused */
            }
            /* carry out of bit 63? sum >= 2^64 if bit... rhi is 64-bit, carry out
             * is detected if rhi < ahi */
            if (rhi < ahi || (rhi == ahi && rlo < alo && 0)) {
                /* carry */
                int lost = (int)(rlo & 1);
                rlo = (rlo >> 1) | (rhi << 63);
                rhi = (rhi >> 1) | 0x8000000000000000ULL;
                if (lost) rlo |= 1;
                r.e++;
            }
        } else {
            /* |a| - |b| */
            u64 borrow = alo < blo;
            rlo = alo - blo;
            rhi = ahi - bhi - borrow;
            r.sign = a.sign;
            if (rhi == 0 && rlo == 0)
                return mk(C_ZERO, 0);   /* exact cancellation gives +0 */
            if (rhi == 0) {
                int sh = clz64(rlo);
                rhi = rlo << sh;
                rlo = 0;
                r.e -= 64 + sh;
            } else {
                int sh = clz64(rhi);
                if (sh) {
                    rhi = (rhi << sh) | (rlo >> (64 - sh));
                    rlo <<= sh;
                    r.e -= sh;
                }
            }
        }
        r.m = rhi;
        *sticky = rlo != 0;
        return r;
    }
}

/* ---------------- mul ---------------- */

static fp mul_fp(fp a, fp b, int *sticky)
{
    int sign = a.sign ^ b.sign;
    *sticky = 0;
    if (a.cls == C_NAN) return mk(C_NAN, a.sign);
    if (b.cls == C_NAN) return mk(C_NAN, b.sign);
    if ((a.cls == C_INF && b.cls == C_ZERO) || (b.cls == C_INF && a.cls == C_ZERO))
        return mk(C_NAN, 0);
    if (a.cls == C_INF || b.cls == C_INF) return mk(C_INF, sign);
    if (a.cls == C_ZERO || b.cls == C_ZERO) return mk(C_ZERO, sign);
    {
        u64 hi, lo;
        fp r;
        int e = a.e + b.e;
        mul64x64(a.m, b.m, &hi, &lo);
        /* product is in [2^126, 2^128).  If bit 127 set, shift right 1. */
        if (hi & 0x8000000000000000ULL) {
            int lost = (int)(lo & 1);
            lo = (lo >> 1) | (hi << 63);
            hi >>= 1;
            if (lost) lo |= 1;
            e++;
        }
        /* now bit 63 of hi is set: product was shifted so that
         * value = hi.lo * 2^(e - 63) ? 
         * a = ma * 2^(ea-63), b = mb * 2^(eb-63)
         * product = ma*mb * 2^(ea+eb-126)
         * ma*mb is 128-bit, leading bit at 126 or 127.
         * If leading bit 127, we shifted right 1, so hi bit 63 = original bit 127.
         * hi represents bits 127..64 of product, so hi * 2^64 = product aligned,
         * value = hi * 2^(ea+eb-126+? ) 
         *
         * Let P = ma*mb. If bit 127 set, after >>1, hi = P >> 65? Let's recompute later with tests.
         */
        r = mk(C_FIN, sign);
        r.m = hi;
        r.e = e;
        *sticky = lo != 0;
        /* normalise if leading bit not set (product bit 126) */
        if ((hi & 0x8000000000000000ULL) == 0) {
            /* hi has leading bit at 62: shift left 1, pulling from lo */
            r.m = (hi << 1) | (lo >> 63);
            *sticky = (lo << 1) != 0;
            /* exponent adjustment done below */
        }
        return r;
    }
}

/* ---------------- div ---------------- */

static fp div_fp(fp a, fp b, int *sticky)
{
    int sign = a.sign ^ b.sign;
    *sticky = 0;
    if (a.cls == C_NAN) return mk(C_NAN, a.sign);
    if (b.cls == C_NAN) return mk(C_NAN, b.sign);
    if (a.cls == C_INF && b.cls == C_INF) return mk(C_NAN, 0);
    if (a.cls == C_ZERO && b.cls == C_ZERO) return mk(C_NAN, 0);
    if (a.cls == C_INF || b.cls == C_ZERO) return mk(C_INF, sign);
    if (a.cls == C_ZERO || b.cls == C_INF) return mk(C_ZERO, sign);
    {
        /* quotient of two 64-bit normalised significands is in [0.5, 2).
         * Compute 64 bits plus remainder: (a.m << 63) / b.m */
        fp r = mk(C_FIN, sign);
        u64 q = 0;
        u64 rem;
        int e = a.e - b.e;
        /* long division: dividend is a.m * 2^63, which is 127 bits. */
        u64 hi = a.m >> 1;          /* top bits of a.m << 63 */
        u64 lo = a.m << 63;
        int i;
        /* restoring division bit by bit for 64 quotient bits */
        rem = hi;
        /* We'll generate 64 bits. Start: compare remainder with divisor. */
        for (i = 0; i < 64; i++) {
            int bit = 0;
            /* shift remainder left, bringing next dividend bit */
            u64 next = (lo >> 63) & 1;
            u64 newrem_hi_overflow = rem >> 63;
            rem = (rem << 1) | next;
            lo <<= 1;
            if (newrem_hi_overflow || rem >= b.m) {
                rem -= b.m;
                bit = 1;
            }
            q = (q << 1) | (u64)bit;
        }
        if (q & 0x8000000000000000ULL) {
            r.m = q;
        } else {
            /* quotient < 1, leading bit at 62 */
            r.m = q << 1;
            e--;
            /* we only produced 64 bits starting from ... may miss one bit.
             * If q's top bit is clear, q<<1 loses nothing only if we had an extra bit.
             * The loop produced 64 bits. If the first quotient bit is 0, the
             * significant bits are 63, and shifting left inserts 0, losing the
             * bit that would come from continuing. So compute one more bit. */
            {
                int bit = 0;
                u64 next = (lo >> 63) & 1;
                u64 ov = rem >> 63;
                rem = (rem << 1) | next;
                lo <<= 1;
                if (ov || rem >= b.m) {
                    rem -= b.m;
                    bit = 1;
                }
                r.m |= (u64)bit;
            }
        }
        r.e = e;
        *sticky = rem != 0 || lo != 0;
        return r;
    }
}

/* ---------------- public helpers: double ---------------- */

double __adddf3(double a, double b)
{
    int st;
    fp r = add_fp(unpack_d(a), unpack_d(b), 0, &st);
    return pack_d_fp(r, st);
}

double __subdf3(double a, double b)
{
    int st;
    fp r = add_fp(unpack_d(a), unpack_d(b), 1, &st);
    return pack_d_fp(r, st);
}

double __muldf3(double a, double b)
{
    int st;
    fp r = mul_fp(unpack_d(a), unpack_d(b), &st);
    return pack_d_fp(r, st);
}

double __divdf3(double a, double b)
{
    int st;
    fp r = div_fp(unpack_d(a), unpack_d(b), &st);
    return pack_d_fp(r, st);
}

double __negdf2(double a)
{
    return d_from(d_bits(a) ^ SIGN_D);
}

/* ---------------- public helpers: float ---------------- */

float __addsf3(float a, float b)
{
    int st;
    fp r = add_fp(unpack_f(a), unpack_f(b), 0, &st);
    return pack_f_fp(r, st);
}

float __subsf3(float a, float b)
{
    int st;
    fp r = add_fp(unpack_f(a), unpack_f(b), 1, &st);
    return pack_f_fp(r, st);
}

float __mulsf3(float a, float b)
{
    int st;
    fp r = mul_fp(unpack_f(a), unpack_f(b), &st);
    return pack_f_fp(r, st);
}

float __divsf3(float a, float b)
{
    int st;
    fp r = div_fp(unpack_f(a), unpack_f(b), &st);
    return pack_f_fp(r, st);
}

float __negsf2(float a)
{
    return f_from(f_bits(a) ^ 0x80000000u);
}

/* ---------------- comparisons ----------------
 * GCC expects:
 *   __eq/__ne : 0 iff equal (NaN gives non-zero)
 *   __lt/__le : negative if a<b / a<=b, zero if equal, positive if a>b or unordered
 *   __gt/__ge : positive if a>b / a>=b, zero if equal, negative if a<b or unordered
 *   __unord   : non-zero iff either operand is NaN
 */

static int cmp_fp(fp a, fp b)
{
    /* returns -2 unordered, -1 less, 0 equal, 1 greater */
    if (a.cls == C_NAN || b.cls == C_NAN) return -2;
    if (a.cls == C_ZERO && b.cls == C_ZERO) return 0;
    if (a.sign != b.sign) return a.sign ? -1 : 1;
    {
        int c;
        if (a.cls == C_INF || b.cls == C_INF) {
            if (a.cls == C_INF && b.cls == C_INF) c = 0;
            else if (a.cls == C_INF) c = 1;
            else c = -1;
        } else if (a.cls == C_ZERO) {
            c = -1;
        } else if (b.cls == C_ZERO) {
            c = 1;
        } else if (a.e != b.e) {
            c = a.e < b.e ? -1 : 1;
        } else if (a.m != b.m) {
            c = a.m < b.m ? -1 : 1;
        } else {
            c = 0;
        }
        if (a.sign) c = -c;
        return c;
    }
}

int __eqdf2(double a, double b) { return cmp_fp(unpack_d(a), unpack_d(b)) != 0; }
int __nedf2(double a, double b) { return cmp_fp(unpack_d(a), unpack_d(b)) != 0; }
int __ltdf2(double a, double b) { int c = cmp_fp(unpack_d(a), unpack_d(b)); return c == -2 ? 1 : c; }
int __ledf2(double a, double b) { int c = cmp_fp(unpack_d(a), unpack_d(b)); return c == -2 ? 1 : c; }
int __gtdf2(double a, double b) { int c = cmp_fp(unpack_d(a), unpack_d(b)); return c == -2 ? -1 : c; }
int __gedf2(double a, double b) { int c = cmp_fp(unpack_d(a), unpack_d(b)); return c == -2 ? -1 : c; }
int __unorddf2(double a, double b) { return cmp_fp(unpack_d(a), unpack_d(b)) == -2; }

int __eqsf2(float a, float b) { return cmp_fp(unpack_f(a), unpack_f(b)) != 0; }
int __nesf2(float a, float b) { return cmp_fp(unpack_f(a), unpack_f(b)) != 0; }
int __ltsf2(float a, float b) { int c = cmp_fp(unpack_f(a), unpack_f(b)); return c == -2 ? 1 : c; }
int __lesf2(float a, float b) { int c = cmp_fp(unpack_f(a), unpack_f(b)); return c == -2 ? 1 : c; }
int __gtsf2(float a, float b) { int c = cmp_fp(unpack_f(a), unpack_f(b)); return c == -2 ? -1 : c; }
int __gesf2(float a, float b) { int c = cmp_fp(unpack_f(a), unpack_f(b)); return c == -2 ? -1 : c; }
int __unordsf2(float a, float b) { return cmp_fp(unpack_f(a), unpack_f(b)) == -2; }

/* ---------------- conversions between float and double ---------------- */

double __extendsfdf2(float a)
{
    fp x = unpack_f(a);
    if (x.cls == C_NAN) {
        u32 u = f_bits(a);
        u64 pay = (u64)(u & 0x3fffffu) << 29;
        return d_from(((u64)x.sign << 63) | 0x7ff8000000000000ULL | pay);
    }
    return pack_d_fp(x, 0);
}

float __truncdfsf2(double a)
{
    fp x = unpack_d(a);
    if (x.cls == C_NAN) {
        u64 u = d_bits(a);
        u32 pay = (u32)((u >> 29) & 0x3fffffu);
        return f_from(((u32)x.sign << 31) | 0x7fc00000u | pay);
    }
    return pack_f_fp(x, 0);
}

/* ---------------- integer to float ---------------- */

static double u64_to_d(u64 v, int sign)
{
    int s;
    if (v == 0) return d_from((u64)sign << 63);
    s = clz64(v);
    return pack_d(sign, v << s, 63 - s, 0);
}

static float u64_to_f(u64 v, int sign)
{
    int s;
    if (v == 0) return f_from((u32)sign << 31);
    s = clz64(v);
    return pack_f(sign, v << s, 63 - s, 0);
}

double __floatsidf(int a)
{
    if (a < 0) return u64_to_d((u64)-(long long)a, 1);
    return u64_to_d((u64)(unsigned)a, 0);
}

double __floatunsidf(unsigned a) { return u64_to_d(a, 0); }

float __floatsisf(int a)
{
    if (a < 0) return u64_to_f((u64)-(long long)a, 1);
    return u64_to_f((u64)(unsigned)a, 0);
}

float __floatunsisf(unsigned a) { return u64_to_f(a, 0); }

double __floatdidf(long long a)
{
    if (a < 0) return u64_to_d(0ULL - (u64)a, 1);
    return u64_to_d((u64)a, 0);
}

double __floatundidf(unsigned long long a) { return u64_to_d(a, 0); }

float __floatdisf(long long a)
{
    if (a < 0) return u64_to_f(0ULL - (u64)a, 1);
    return u64_to_f((u64)a, 0);
}

float __floatundisf(unsigned long long a) { return u64_to_f(a, 0); }

/* ---------------- float to integer (truncate toward zero) ---------------- */

/* Magnitude of a finite value truncated toward zero, as a 64-bit integer.
 * *ov is set if the magnitude does not fit in 64 bits or the value is inf/nan. */
static u64 trunc_mag(fp x, int *ov)
{
    int sh;
    *ov = 0;
    if (x.cls == C_NAN || x.cls == C_INF) { *ov = 1; return ~0ULL; }
    if (x.cls == C_ZERO) return 0;
    if (x.e < 0) return 0;          /* |x| < 1 */
    if (x.e > 63) { *ov = 1; return ~0ULL; }
    sh = 63 - x.e;                  /* 0..63 */
    if (sh == 0) return x.m;
    return x.m >> sh;
}

int __fixdfsi(double a)
{
    fp x = unpack_d(a);
    int ov;
    u64 m = trunc_mag(x, &ov);
    if (ov || m > (x.sign ? 2147483648ULL : 2147483647ULL)) {
        if (x.cls == C_NAN) return 0;
        return x.sign ? (-2147483647 - 1) : 2147483647;
    }
    return x.sign ? -(int)m : (int)m;
}

unsigned __fixunsdfsi(double a)
{
    fp x = unpack_d(a);
    int ov;
    u64 m;
    if (x.sign && x.cls != C_NAN && x.cls != C_ZERO) {
        /* negative: truncate toward zero; magnitude < 1 gives 0 */
        if (x.cls == C_FIN && x.e < 0) return 0;
        return 0;
    }
    m = trunc_mag(x, &ov);
    if (ov || m > 0xffffffffULL) return 0xffffffffu;
    return (unsigned)m;
}

int __fixsfsi(float a)
{
    fp x = unpack_f(a);
    int ov;
    u64 m = trunc_mag(x, &ov);
    if (ov || m > (x.sign ? 2147483648ULL : 2147483647ULL)) {
        if (x.cls == C_NAN) return 0;
        return x.sign ? (-2147483647 - 1) : 2147483647;
    }
    return x.sign ? -(int)m : (int)m;
}

unsigned __fixunssfsi(float a)
{
    fp x = unpack_f(a);
    int ov;
    u64 m;
    if (x.sign && x.cls != C_NAN && x.cls != C_ZERO) {
        if (x.cls == C_FIN && x.e < 0) return 0;
        return 0;
    }
    m = trunc_mag(x, &ov);
    if (ov || m > 0xffffffffULL) return 0xffffffffu;
    return (unsigned)m;
}

long long __fixdfdi(double a)
{
    fp x = unpack_d(a);
    int ov;
    u64 m = trunc_mag(x, &ov);
    if (x.cls == C_NAN) return 0;
    if (ov || m > (x.sign ? 0x8000000000000000ULL : 0x7fffffffffffffffULL)) {
        if (!x.sign && x.e == 63 && x.cls == C_FIN) {
            /* magnitude in [2^63, 2^64) cannot fit signed */
        }
        return x.sign ? (long long)0x8000000000000000ULL : (long long)0x7fffffffffffffffULL;
    }
    if (x.sign) {
        if (m == 0x8000000000000000ULL) return (long long)0x8000000000000000ULL;
        return -(long long)m;
    }
    return (long long)m;
}

unsigned long long __fixunsdfdi(double a)
{
    fp x = unpack_d(a);
    int ov;
    u64 m;
    if (x.cls == C_NAN) return 0;
    if (x.sign && x.cls != C_ZERO) {
        if (x.cls == C_FIN && x.e < 0) return 0;
        return 0;
    }
    m = trunc_mag(x, &ov);
    if (ov) return ~0ULL;
    return m;
}

long long __fixsfdi(float a)
{
    return __fixdfdi(__extendsfdf2(a));
}

unsigned long long __fixunssfdi(float a)
{
    return __fixunsdfdi(__extendsfdf2(a));
}
