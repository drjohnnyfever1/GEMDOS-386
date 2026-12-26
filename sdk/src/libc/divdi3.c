/* divdi3.c - 64-bit division helpers for i386.
 * The host toolchain has no 32-bit libgcc, so the libc provides the
 * helpers GCC emits for long long division and modulo. */

typedef unsigned long long u64;
typedef long long s64;

static u64 udivmod64(u64 n, u64 d, u64 *rem)
{
    u64 q = 0, r = 0;
    int i;
    if (d == 0) {
        /* division by zero: return 0 rather than faulting */
        if (rem) *rem = 0;
        return 0;
    }
    if ((d >> 32) == 0 && (n >> 32) == 0) {
        if (rem) *rem = (unsigned long)n % (unsigned long)d;
        return (unsigned long)n / (unsigned long)d;
    }
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) {
            r -= d;
            q |= 1ULL << i;
        }
    }
    if (rem) *rem = r;
    return q;
}

u64 __udivdi3(u64 n, u64 d) { return udivmod64(n, d, 0); }
u64 __umoddi3(u64 n, u64 d) { u64 r; udivmod64(n, d, &r); return r; }
u64 __udivmoddi4(u64 n, u64 d, u64 *rem) { return udivmod64(n, d, rem); }

s64 __divdi3(s64 a, s64 b)
{
    int neg = 0;
    u64 ua, ub, q;
    if (a < 0) { ua = 0ULL - (u64)a; neg = !neg; } else ua = (u64)a;
    if (b < 0) { ub = 0ULL - (u64)b; neg = !neg; } else ub = (u64)b;
    q = udivmod64(ua, ub, 0);
    return neg ? -(s64)q : (s64)q;
}

s64 __moddi3(s64 a, s64 b)
{
    int neg = a < 0;
    u64 ua = a < 0 ? 0ULL - (u64)a : (u64)a;
    u64 ub = b < 0 ? 0ULL - (u64)b : (u64)b;
    u64 r;
    udivmod64(ua, ub, &r);
    return neg ? -(s64)r : (s64)r;
}

s64 __divmoddi4(s64 a, s64 b, s64 *rem)
{
    s64 q = __divdi3(a, b);
    if (rem) *rem = __moddi3(a, b);
    return q;
}
