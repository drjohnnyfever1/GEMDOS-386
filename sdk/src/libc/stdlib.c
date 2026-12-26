/* stdlib.c - conversions, exit handling, rand, qsort, bsearch, environment. */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <osbind.h>
#include <inttypes.h>

/* ---------------- exit ---------------- */
#define ATEXIT_MAX 32
static void (*atexit_funcs[ATEXIT_MAX])(void);
static int atexit_count;
extern void _stdio_cleanup(void);

int atexit(void (*func)(void))
{
    if (atexit_count >= ATEXIT_MAX)
        return -1;
    atexit_funcs[atexit_count++] = func;
    return 0;
}

void _exit(int status)
{
    Pterm((short)status);
    for (;;)
        ;
}

void _Exit(int status) { _exit(status); }

void exit(int status)
{
    while (atexit_count > 0) {
        void (*f)(void) = atexit_funcs[--atexit_count];
        f();
    }
    _stdio_cleanup();
    _exit(status);
}

void abort(void)
{
    static const char msg[] = "\r\nAbnormal program termination (abort)\r\n";
    Fwrite(2, (LONG)(sizeof(msg) - 1), msg);
    _exit(EXIT_FAILURE);
}

void __assert_fail(const char *expr, const char *file, int line, const char *func)
{
    fprintf(stderr, "%s:%d: %s: Assertion `%s' failed.\n", file, line, func, expr);
    abort();
}

/* ---------------- integer conversion ---------------- */
static int digit_val(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

unsigned long long _strtoull_internal(const char *s, char **end, int base, int *neg)
{
    const char *start = s;
    unsigned long long v = 0, cutoff;
    int any = 0, overflow = 0, n = 0;

    if (neg)
        *neg = 0;
    while (isspace((unsigned char)*s))
        s++;
    if (*s == '+' || *s == '-') {
        if (*s == '-')
            *neg = 1;
        s++;
    }
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')
        && isxdigit((unsigned char)s[2])) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (s[0] == '0') ? 8 : 10;
    }
    if (base < 2 || base > 36) {
        if (end) *end = (char *)start;
        errno = EINVAL;
        return 0;
    }
    cutoff = ULLONG_MAX / (unsigned)base;
    while ((n = digit_val((unsigned char)*s)) < base) {
        if (v > cutoff || (v == cutoff && (unsigned long long)n > ULLONG_MAX % (unsigned)base))
            overflow = 1;
        v = v * (unsigned)base + (unsigned)n;
        s++;
        any = 1;
    }
    if (!any) {
        if (end) *end = (char *)start;
        return 0;
    }
    if (end) *end = (char *)s;
    if (overflow) {
        errno = ERANGE;
        return ULLONG_MAX;
    }
    return v;
}

unsigned long long strtoull(const char *s, char **end, int base)
{
    int neg;
    unsigned long long v = _strtoull_internal(s, end, base, &neg);
    return neg ? 0ULL - v : v;
}

long long strtoll(const char *s, char **end, int base)
{
    int neg;
    unsigned long long v = _strtoull_internal(s, end, base, &neg);
    if (neg) {
        if (v > (unsigned long long)LLONG_MAX + 1ULL) {
            errno = ERANGE;
            return LLONG_MIN;
        }
        return (long long)(0ULL - v);
    }
    if (v > (unsigned long long)LLONG_MAX) {
        errno = ERANGE;
        return LLONG_MAX;
    }
    return (long long)v;
}

unsigned long strtoul(const char *s, char **end, int base)
{
    int neg;
    unsigned long long v = _strtoull_internal(s, end, base, &neg);
    if (v > ULONG_MAX) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    v = neg ? 0ULL - v : v;
    return (unsigned long)v;
}

long strtol(const char *s, char **end, int base)
{
    int neg;
    unsigned long long v = _strtoull_internal(s, end, base, &neg);
    if (neg) {
        if (v > (unsigned long long)LONG_MAX + 1ULL) {
            errno = ERANGE;
            return LONG_MIN;
        }
        return (long)(0UL - (unsigned long)v);
    }
    if (v > (unsigned long long)LONG_MAX) {
        errno = ERANGE;
        return LONG_MAX;
    }
    return (long)v;
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
long long atoll(const char *s) { return strtoll(s, NULL, 10); }

intmax_t strtoimax(const char *s, char **end, int base) { return strtoll(s, end, base); }
uintmax_t strtoumax(const char *s, char **end, int base) { return strtoull(s, end, base); }

static char *utoa_rev(unsigned long long v, char *str, int base, int neg)
{
    char tmp[68];
    int n = 0, i = 0;
    if (base < 2 || base > 36)
        base = 10;
    do {
        int d = (int)(v % (unsigned)base);
        tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        v /= (unsigned)base;
    } while (v);
    if (neg)
        str[i++] = '-';
    while (n)
        str[i++] = tmp[--n];
    str[i] = 0;
    return str;
}

char *itoa(int value, char *str, int base)
{
    if (base == 10 && value < 0)
        return utoa_rev((unsigned long long)(-(long long)value), str, base, 1);
    return utoa_rev((unsigned int)value, str, base, 0);
}
char *ltoa(long value, char *str, int base)
{
    if (base == 10 && value < 0)
        return utoa_rev((unsigned long long)(-(long long)value), str, base, 1);
    return utoa_rev((unsigned long)value, str, base, 0);
}
char *ultoa(unsigned long value, char *str, int base) { return utoa_rev(value, str, base, 0); }

/* ---------------- arithmetic ---------------- */
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }
intmax_t imaxabs(intmax_t x) { return x < 0 ? -x : x; }

div_t div(int n, int d) { div_t r; r.quot = n / d; r.rem = n % d; return r; }
ldiv_t ldiv(long n, long d) { ldiv_t r; r.quot = n / d; r.rem = n % d; return r; }
lldiv_t lldiv(long long n, long long d) { lldiv_t r; r.quot = n / d; r.rem = n % d; return r; }
imaxdiv_t imaxdiv(intmax_t n, intmax_t d) { imaxdiv_t r; r.quot = n / d; r.rem = n % d; return r; }

static unsigned long rand_next = 1;

int rand(void)
{
    rand_next = rand_next * 1103515245UL + 12345UL;
    return (int)((rand_next >> 16) & 0x7fff);
}

void srand(unsigned int seed) { rand_next = seed; }

/* ---------------- qsort / bsearch ---------------- */
static void swap_bytes(char *a, char *b, size_t n)
{
    while (n--) {
        char t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

/* Simple median-of-three quicksort with insertion sort for small ranges. */
static void qs(char *base, long lo, long hi, size_t size, int (*cmp)(const void *, const void *))
{
    while (hi - lo > 8) {
        long mid = lo + (hi - lo) / 2, i, j;
        char *plo = base + lo * (long)size, *phi = base + hi * (long)size, *pmid = base + mid * (long)size;
        if (cmp(pmid, plo) < 0) swap_bytes(pmid, plo, size);
        if (cmp(phi, plo) < 0) swap_bytes(phi, plo, size);
        if (cmp(phi, pmid) < 0) swap_bytes(phi, pmid, size);
        swap_bytes(pmid, base + (hi - 1) * (long)size, size);
        {
            char *pivot = base + (hi - 1) * (long)size;
            i = lo;
            j = hi - 1;
            for (;;) {
                while (cmp(base + (++i) * (long)size, pivot) < 0) ;
                while (j > lo && cmp(base + (--j) * (long)size, pivot) > 0) ;
                if (i >= j)
                    break;
                swap_bytes(base + i * (long)size, base + j * (long)size, size);
            }
            swap_bytes(base + i * (long)size, pivot, size);
        }
        /* recurse on smaller part, loop on larger */
        if (i - 1 - lo < hi - (i + 1)) {
            qs(base, lo, i - 1, size, cmp);
            lo = i + 1;
        } else {
            qs(base, i + 1, hi, size, cmp);
            hi = i - 1;
        }
    }
    {
        long i, j;
        for (i = lo + 1; i <= hi; i++) {
            for (j = i; j > lo && cmp(base + (j - 1) * (long)size, base + j * (long)size) > 0; j--)
                swap_bytes(base + (j - 1) * (long)size, base + j * (long)size, size);
        }
    }
}

void qsort(void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *))
{
    if (nmemb < 2 || size == 0)
        return;
    qs((char *)base, 0, (long)nmemb - 1, size, cmp);
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*cmp)(const void *, const void *))
{
    size_t lo = 0, hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const void *p = (const char *)base + mid * size;
        int c = cmp(key, p);
        if (c == 0)
            return (void *)p;
        if (c < 0)
            hi = mid;
        else
            lo = mid + 1;
    }
    return NULL;
}

/* ---------------- environment ---------------- */
char **environ;
char **_envp;

static int env_match(const char *entry, const char *name, size_t len)
{
    return strncmp(entry, name, len) == 0 && entry[len] == '=';
}

char *getenv(const char *name)
{
    size_t len = strlen(name);
    char **e;
    if (!name || !*name || strchr(name, '='))
        return NULL;
    for (e = environ; e && *e; e++)
        if (env_match(*e, name, len))
            return *e + len + 1;
    return NULL;
}

static int env_count(void)
{
    int n = 0;
    if (environ)
        while (environ[n])
            n++;
    return n;
}

int setenv(const char *name, const char *value, int overwrite)
{
    size_t nl, vl;
    char **e, **ne;
    int n, i;
    char *s;

    if (!name || !*name || strchr(name, '=')) {
        errno = EINVAL;
        return -1;
    }
    nl = strlen(name);
    vl = strlen(value);
    n = env_count();
    for (i = 0, e = environ; i < n; i++, e++) {
        if (env_match(*e, name, nl)) {
            if (!overwrite)
                return 0;
            s = (char *)malloc(nl + vl + 2);
            if (!s) return -1;
            memcpy(s, name, nl);
            s[nl] = '=';
            strcpy(s + nl + 1, value);
            *e = s;
            return 0;
        }
    }
    ne = (char **)malloc(sizeof(char *) * (size_t)(n + 2));
    if (!ne) return -1;
    for (i = 0; i < n; i++)
        ne[i] = environ[i];
    s = (char *)malloc(nl + vl + 2);
    if (!s) { free(ne); return -1; }
    memcpy(s, name, nl);
    s[nl] = '=';
    strcpy(s + nl + 1, value);
    ne[n] = s;
    ne[n + 1] = NULL;
    environ = ne;
    _envp = ne;
    return 0;
}

int putenv(char *str)
{
    char *eq = strchr(str, '=');
    size_t nl;
    int n, i;
    char **ne;
    if (!eq) {
        /* remove */
        return unsetenv(str);
    }
    nl = (size_t)(eq - str);
    n = env_count();
    for (i = 0; i < n; i++) {
        if (env_match(environ[i], str, nl)) {
            environ[i] = str;
            return 0;
        }
    }
    ne = (char **)malloc(sizeof(char *) * (size_t)(n + 2));
    if (!ne) return -1;
    for (i = 0; i < n; i++)
        ne[i] = environ[i];
    ne[n] = str;
    ne[n + 1] = NULL;
    environ = ne;
    _envp = ne;
    return 0;
}

int unsetenv(const char *name)
{
    size_t nl;
    int n, i, j;
    if (!name || !*name || strchr(name, '=')) {
        errno = EINVAL;
        return -1;
    }
    nl = strlen(name);
    n = env_count();
    for (i = 0, j = 0; i < n; i++) {
        if (!env_match(environ[i], name, nl))
            environ[j++] = environ[i];
    }
    if (environ)
        environ[j] = NULL;
    return 0;
}

/* ---------------- system ---------------- */
/* Run COMMAND through the EmuCON2 shell if it can be found, otherwise try
 * to execute COMMAND as a program (first word = program, rest = tail). */
int system(const char *command)
{
    char tail[128];
    size_t len;
    LONG rc;

    if (!command)
        return 1;   /* a command processor is available */

    len = strlen(command);
    if (len > 125)
        len = 125;
    tail[0] = (char)len;
    memcpy(tail + 1, command, len);
    tail[1 + len] = 0;

    rc = Pexec(0, "C:\\EMUCON2.PRG", tail, NULL);
    if (rc == EPTHNF || rc == EFILNF)
        rc = Pexec(0, "EMUCON2.PRG", tail, NULL);
    if (rc == EPTHNF || rc == EFILNF) {
        /* run the command itself */
        char prog[128];
        const char *p = command;
        size_t n = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && n < sizeof(prog) - 1)
            prog[n++] = *p++;
        prog[n] = 0;
        while (*p == ' ') p++;
        len = strlen(p);
        if (len > 125) len = 125;
        tail[0] = (char)len;
        memcpy(tail + 1, p, len);
        tail[1 + len] = 0;
        rc = Pexec(0, prog, tail, NULL);
    }
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return (int)rc;
}
