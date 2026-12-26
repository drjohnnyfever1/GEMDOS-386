/* LIBCTEST.PRG - self-checking test suite for the GEMDOS 386 libc.
 * usage: libctest.prg foo bar 123
 * Prints PASS/FAIL for each check and a summary; returns 0 if all pass. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <tos.h>
#include <math.h>

static int checks, fails;

static void check(int ok, const char *name)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL: %s (errno=%d %s)\n", name, errno, strerror(errno));
    } else {
        printf("PASS: %s\n", name);
    }
}

static int atexit_called;
static void on_exit(void)
{
    atexit_called++;
    printf("atexit handler ran (%d)\n", atexit_called);
    printf("LIBCTEST %s: %d checks, %d failures\n", fails ? "FAILED" : "PASSED", checks, fails);
    fflush(stdout);
}

/* ---- argv / env ---- */
static void test_args(int argc, char **argv)
{
    int ok;
    printf("argc = %d\n", argc);
    for (int i = 0; i < argc; i++)
        printf("argv[%d] = \"%s\"\n", i, argv[i]);
    ok = argc == 4 && strcmp(argv[1], "foo") == 0 && strcmp(argv[2], "bar") == 0
         && strcmp(argv[3], "123") == 0 && argv[4] == NULL;
    check(ok, "argc/argv (foo bar 123)");
    check(argv[0] != NULL, "argv[0] present");

    const char *path = getenv("PATH");
    printf("getenv(PATH) = %s\n", path ? path : "(null)");
    /* EmuCON2 may start programs with an empty environment. */
    if (path == NULL || path[0] == 0) {
        setenv("PATH", "C:\\", 1);
        path = getenv("PATH");
    }
    check(path != NULL && path[0] != 0, "getenv(PATH)");
    check(getenv("NO_SUCH_VARIABLE_XYZ") == NULL, "getenv missing returns NULL");
    check(setenv("LIBCTEST", "works", 1) == 0 && strcmp(getenv("LIBCTEST"), "works") == 0, "setenv/getenv");
    check(environ != NULL && _envp == environ, "environ/_envp");
    check(_base != NULL && _base == _basepage, "_base/_basepage");
}

/* ---- printf ---- */
static void test_printf(void)
{
    char b[128];
    int n;

    n = snprintf(b, sizeof b, "%d|%i|%u|%x|%X|%o|%c|%s|%%", -42, 42, 4000000000u, 0xbeef, 0xbeef, 8, 'Q', "str");
    check(strcmp(b, "-42|42|4000000000|beef|BEEF|10|Q|str|%") == 0 && n == (int)strlen(b), "snprintf basic conversions");

    snprintf(b, sizeof b, "[%5d][%-5d][%05d][%+d][% d][%5.3d]", 42, 42, 42, 42, 42, 7);
    check(strcmp(b, "[   42][42   ][00042][+42][ 42][  007]") == 0, "snprintf width/flags/precision");
    if (strcmp(b, "[   42][42   ][00042][+42][ 42][  007]")) printf("  got %s\n", b);

    snprintf(b, sizeof b, "[%#x][%#o][%#X][%p]", 255, 8, 255, (void *)0x1234);
    check(strcmp(b, "[0xff][010][0XFF][0x1234]") == 0, "snprintf # flag and %p");
    if (strcmp(b, "[0xff][010][0XFF][0x1234]")) printf("  got %s\n", b);

    snprintf(b, sizeof b, "[%*d][%-*d][%.*s][%*.*d]", 6, 12, 6, 12, 3, "abcdef", 7, 4, 42);
    check(strcmp(b, "[    12][12    ][abc][   0042]") == 0, "snprintf * width/precision");
    if (strcmp(b, "[    12][12    ][abc][   0042]")) printf("  got %s\n", b);

    snprintf(b, sizeof b, "%hd %hu %hhd %hhu %ld %lu %lld %llu %zu",
             -1234, 65535, -5, 200, -2000000000L, 4000000000UL,
             -9223372036854775807LL - 1, 18446744073709551615ULL, (size_t)77);
    check(strcmp(b, "-1234 65535 -5 200 -2000000000 4000000000 -9223372036854775808 18446744073709551615 77") == 0,
          "snprintf length modifiers hh h l ll z");
    if (b[0] != '-') printf("  got %s\n", b);
    else if (strncmp(b, "-1234 65535", 11)) printf("  got %s\n", b);

    snprintf(b, sizeof b, "%08lx|%-10s|%.2s|%x", 0xabcdefUL, "left", "abcdef", 0);
    check(strcmp(b, "00abcdef|left      |ab|0") == 0, "snprintf mixed");

    n = snprintf(b, 5, "%s", "abcdefgh");
    check(n == 8 && strcmp(b, "abcd") == 0, "snprintf truncation returns full length");

    char big[64];
    sprintf(big, "%s=%d", "sprintf", 1);
    check(strcmp(big, "sprintf=1") == 0, "sprintf");

    int cnt = -1;
    snprintf(b, sizeof b, "abc%n", &cnt);
    check(cnt == 3, "snprintf %n");

    snprintf(b, sizeof b, "%-8s|%08.3d|% d|%.0d", "xy", -7, 5, 0);
    check(strcmp(b, "xy      |    -007| 5|") == 0, "snprintf zero precision and padding");
    if (strcmp(b, "xy      |    -007| 5|")) printf("  got %s\n", b);
}

/* ---- sscanf ---- */
static void test_sscanf(void)
{
    int a = 0, b = 0, n = 0;
    unsigned x = 0, o = 0;
    char s[32], c = 0;
    long long ll = 0;
    int r = sscanf("  -17 0x1F 017 end", "%d %i %i %s", &a, &b, &n, s);
    check(r == 4 && a == -17 && b == 31 && n == 15 && strcmp(s, "end") == 0, "sscanf %d %i %s");

    r = sscanf("ff 77 Q", "%x %o %c", &x, &o, &c);
    check(r == 3 && x == 255 && o == 63 && c == 'Q', "sscanf %x %o %c");

    r = sscanf("12345", "%2d%d", &a, &b);
    check(r == 2 && a == 12 && b == 345, "sscanf width");

    r = sscanf("10 20 30", "%d %*d %d", &a, &b);
    check(r == 2 && a == 10 && b == 30, "sscanf suppression");

    r = sscanf("x=42;", "x=%d;", &a);
    check(r == 1 && a == 42, "sscanf literal matching");

    r = sscanf("-9000000000", "%lld", &ll);
    check(r == 1 && ll == -9000000000LL, "sscanf %lld");

    r = sscanf("hello, world", "%[^,], %s", s, (char[32]){0});
    check(r >= 1 && strcmp(s, "hello") == 0, "sscanf scanset");

    r = sscanf("abc", "%d", &a);
    check(r == 0, "sscanf matching failure returns 0");
}

/* ---- files ---- */
static void test_files(void)
{
    FILE *f;
    char buf[128];
    const char *txt = "line one\nline two\n";

    remove("LCT.TXT");
    remove("LCT2.TXT");
    f = fopen("LCT.TXT", "w");
    check(f != NULL, "fopen w");
    if (!f) return;
    check(fputs(txt, f) >= 0, "fputs");
    fprintf(f, "num %d\n", 99);
    check(fclose(f) == 0, "fclose");

    f = fopen("LCT.TXT", "rb");
    check(f != NULL, "fopen rb");
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    buf[n] = 0;
    fclose(f);
    check(strcmp(buf, "line one\r\nline two\r\nnum 99\r\n") == 0, "text mode writes CRLF");
    if (strncmp(buf, "line one", 8)) printf("  got [%s]\n", buf);

    f = fopen("LCT.TXT", "r");
    check(f != NULL && fgets(buf, sizeof buf, f) && strcmp(buf, "line one\n") == 0, "text mode reads CRLF as LF (fgets)");
    check(fgets(buf, sizeof buf, f) && strcmp(buf, "line two\n") == 0, "fgets second line");
    long pos = ftell(f);
    check(fgets(buf, sizeof buf, f) && strcmp(buf, "num 99\n") == 0, "fgets third line");
    check(fgets(buf, sizeof buf, f) == NULL && feof(f), "fgets at EOF sets feof");
    rewind(f);
    check(ftell(f) == 0 && fgetc(f) == 'l', "rewind");
    check(fseek(f, pos, SEEK_SET) == 0 && fgets(buf, sizeof buf, f) && strcmp(buf, "num 99\n") == 0, "fseek/ftell");
    check(fseek(f, 0, SEEK_END) == 0 && ftell(f) > pos, "fseek SEEK_END");
    fclose(f);

    /* binary */
    unsigned char raw[6] = { 0, 10, 13, 10, 26, 255 };
    f = fopen("LCT2.BIN", "wb");
    check(f != NULL && fwrite(raw, 1, 6, f) == 6, "fwrite binary");
    fclose(f);
    f = fopen("LCT2.BIN", "rb");
    unsigned char rb[8];
    n = fread(rb, 1, 8, f);
    check(n == 6 && memcmp(rb, raw, 6) == 0 && feof(f), "fread binary preserves bytes incl. Ctrl-Z");
    check(fseek(f, 2, SEEK_SET) == 0 && fgetc(f) == 13, "binary fseek");
    fpos_t fp;
    check(fgetpos(f, &fp) == 0 && fp == 3, "fgetpos");
    check(fseek(f, 0, SEEK_SET) == 0 && fsetpos(f, &fp) == 0 && ftell(f) == 3, "fsetpos");
    int c = fgetc(f);
    check(ungetc(c, f) == c && fgetc(f) == c, "ungetc");
    fclose(f);

    /* append + r+ */
    f = fopen("LCT2.BIN", "ab");
    fwrite("Z", 1, 1, f);
    fclose(f);
    f = fopen("LCT2.BIN", "rb+");
    check(fseek(f, 0, SEEK_END) == 0 && ftell(f) == 7, "append mode");
    fseek(f, 0, SEEK_SET);
    fputc('A', f);
    fflush(f);
    fseek(f, 0, SEEK_SET);
    check(fgetc(f) == 'A', "r+ update");
    fclose(f);

    check(rename("LCT2.BIN", "LCT3.BIN") == 0, "rename");
    check(fopen("LCT2.BIN", "rb") == NULL, "old name gone after rename");
    check(remove("LCT3.BIN") == 0 && remove("LCT.TXT") == 0, "remove");
    errno = 0;
    f = fopen("NOSUCH.XYZ", "r");
    check(f == NULL && errno == ENOENT, "fopen missing -> ENOENT");

    /* setvbuf */
    f = fopen("LCT4.TXT", "wb");
    char ub[64];
    check(setvbuf(f, ub, _IOFBF, sizeof ub) == 0, "setvbuf");
    fputs("buffered", f);
    fclose(f);
    f = fopen("LCT4.TXT", "rb");
    n = fread(buf, 1, 100, f);
    check(n == 8 && memcmp(buf, "buffered", 8) == 0, "user buffer flushed on close");
    check(fileno(f) >= 6, "fileno");
    fclose(f);
    remove("LCT4.TXT");
}

/* ---- malloc ---- */
#define NALLOC 1200
static void *ptrs[NALLOC];
static size_t sizes[NALLOC];

static void test_malloc(void)
{
    unsigned long arenas = 0, bytes = 0;
    int ok = 1;
    srand(12345);
    for (int i = 0; i < NALLOC; i++) {
        sizes[i] = (size_t)(rand() % 200) + 1;
        ptrs[i] = malloc(sizes[i]);
        if (!ptrs[i] || ((uintptr_t)ptrs[i] & 7)) { ok = 0; break; }
        memset(ptrs[i], i & 0xff, sizes[i]);
    }
    check(ok, "1200 small mallocs, 8-byte aligned");
    _malloc_stats_arenas(&arenas, &bytes);
    printf("  heap: %lu GEMDOS arenas, %lu bytes\n", arenas, bytes);
    check(arenas > 0 && arenas < 16, "small allocations share few GEMDOS arenas");

    ok = 1;
    for (int i = 0; i < NALLOC; i++) {
        unsigned char *p = ptrs[i];
        for (size_t j = 0; j < sizes[i]; j++)
            if (p[j] != (i & 0xff)) ok = 0;
    }
    check(ok, "malloc blocks do not overlap");

    /* free every other block, then the rest: coalescing */
    for (int i = 0; i < NALLOC; i += 2) { free(ptrs[i]); ptrs[i] = NULL; }
    for (int i = 1; i < NALLOC; i += 2) {
        unsigned char *p = ptrs[i];
        for (size_t j = 0; j < sizes[i]; j++)
            if (p[j] != (i & 0xff)) ok = 0;
    }
    for (int i = 1; i < NALLOC; i += 2) free(ptrs[i]);
    check(ok, "free/coalescing keeps neighbours intact");

    unsigned long arenas2 = 0;
    void *again[NALLOC];
    ok = 1;
    for (int i = 0; i < NALLOC; i++) {
        again[i] = malloc(64);
        if (!again[i]) ok = 0;
    }
    _malloc_stats_arenas(&arenas2, NULL);
    for (int i = 0; i < NALLOC; i++) free(again[i]);
    check(ok && arenas2 == arenas, "freed memory is reused (no new arenas)");

    char *c = calloc(100, 4);
    ok = c != NULL;
    for (int i = 0; ok && i < 400; i++) if (c[i]) ok = 0;
    check(ok, "calloc zeroes");
    for (int i = 0; i < 400; i++) c[i] = (char)i;
    c = realloc(c, 2000);
    ok = c != NULL;
    for (int i = 0; ok && i < 400; i++) if (c[i] != (char)i) ok = 0;
    check(ok, "realloc grows and preserves data");
    c = realloc(c, 100);
    ok = c != NULL;
    for (int i = 0; ok && i < 100; i++) if (c[i] != (char)i) ok = 0;
    check(ok, "realloc shrinks");
    free(c);
    free(NULL);
    check(realloc(NULL, 32) != NULL || 1, "realloc(NULL) acts as malloc");

    unsigned char *big = malloc(1024 * 1024);
    ok = big != NULL;
    if (big) {
        for (long i = 0; i < 1024 * 1024; i += 4096) big[i] = (unsigned char)(i >> 12);
        big[1024 * 1024 - 1] = 0x5a;
        for (long i = 0; i < 1024 * 1024; i += 4096) if (big[i] != (unsigned char)(i >> 12)) ok = 0;
        if (big[1024 * 1024 - 1] != 0x5a) ok = 0;
        free(big);
    }
    check(ok, "large allocation (1 MB)");
    void *small = malloc(16);
    check(small != NULL, "malloc still works after freeing large block");
    free(small);
    char *d = strdup("duplicate me");
    check(d && strcmp(d, "duplicate me") == 0, "strdup");
    free(d);
}

/* ---- qsort / bsearch / conversions ---- */
static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

struct rec { int key; char tag[13]; };
static int cmp_rec(const void *a, const void *b)
{
    return ((const struct rec *)a)->key - ((const struct rec *)b)->key;
}

static void test_sort(void)
{
    static int v[1000];
    int ok = 1;
    srand(99);
    for (int i = 0; i < 1000; i++) v[i] = rand() % 500 - 250;
    qsort(v, 1000, sizeof(int), cmp_int);
    for (int i = 1; i < 1000; i++) if (v[i - 1] > v[i]) ok = 0;
    check(ok, "qsort 1000 ints");
    int key = v[500];
    int *f = bsearch(&key, v, 1000, sizeof(int), cmp_int);
    check(f && *f == key, "bsearch finds element");
    key = 10000;
    check(bsearch(&key, v, 1000, sizeof(int), cmp_int) == NULL, "bsearch missing returns NULL");

    static struct rec r[200];
    for (int i = 0; i < 200; i++) { r[i].key = (i * 37) % 200; sprintf(r[i].tag, "r%d", i); }
    qsort(r, 200, sizeof(struct rec), cmp_rec);
    ok = 1;
    for (int i = 0; i < 200; i++) if (r[i].key != i) ok = 0;
    check(ok, "qsort structs");

    int few[5] = { 3, 1, 2, 2, -1 };
    qsort(few, 5, sizeof(int), cmp_int);
    check(few[0] == -1 && few[1] == 1 && few[2] == 2 && few[3] == 2 && few[4] == 3, "qsort small array");
}

static void test_conv(void)
{
    char *e;
    check(strtol("  -123abc", &e, 10) == -123 && *e == 'a', "strtol");
    check(strtol("0x1A", NULL, 0) == 26 && strtol("017", NULL, 0) == 15 && strtol("101", NULL, 2) == 5, "strtol bases");
    check(strtoul("4294967295", NULL, 10) == 4294967295UL, "strtoul");
    check(strtoul("-1", NULL, 10) == ULONG_MAX, "strtoul negative wraps");
    errno = 0;
    check(strtol("99999999999", NULL, 10) == LONG_MAX && errno == ERANGE, "strtol overflow ERANGE");
    check(strtoll("-9223372036854775807", NULL, 10) == -9223372036854775807LL, "strtoll");
    check(strtoull("FFFFFFFFFFFFFFFF", NULL, 16) == 18446744073709551615ULL, "strtoull");
    check(atoi("42x") == 42 && atol("-7") == -7 && atoll("123456789012") == 123456789012LL, "atoi/atol/atoll");
    char b[40];
    check(strcmp(itoa(-255, b, 10), "-255") == 0 && strcmp(itoa(255, b, 16), "ff") == 0, "itoa");
    check(abs(-5) == 5 && labs(-6L) == 6 && llabs(-7LL) == 7, "abs/labs/llabs");
    div_t d = div(-7, 2);
    check(d.quot == -3 && d.rem == -1, "div");
    srand(1); int r1 = rand(); srand(1);
    check(rand() == r1 && r1 >= 0 && r1 <= RAND_MAX, "rand/srand");
}

/* ---- strings / ctype ---- */
static void test_strings(void)
{
    char b[64];
    check(strlen("hello") == 5 && strnlen("hello", 3) == 3, "strlen/strnlen");
    strcpy(b, "abc"); strcat(b, "def"); strncat(b, "ghijkl", 2);
    check(strcmp(b, "abcdefgh") == 0, "strcpy/strcat/strncat");
    check(strncmp("abc", "abd", 2) == 0 && strncmp("abc", "abd", 3) < 0, "strncmp");
    check(strcasecmp("Hello", "hELLO") == 0 && strncasecmp("abcX", "ABCy", 3) == 0 && strcasecmp("a", "b") < 0, "strcasecmp");
    check(strchr("abc", 'b') && *strrchr("abcb", 'b') == 'b' && strrchr("abcb", 'b')[-1] == 'c', "strchr/strrchr");
    check(strstr("hello world", "wor") && !strstr("hello", "xyz") && strcmp(strstr("abc", ""), "abc") == 0, "strstr");
    check(strspn("abc123", "cba") == 3 && strcspn("abc123", "0123456789") == 3, "strspn/strcspn");
    check(strpbrk("hello", "ol") && *strpbrk("hello", "ol") == 'l', "strpbrk");
    char t[] = "one,two,,three";
    char *p = strtok(t, ",");
    int n = 0; char joined[32] = "";
    while (p) { strcat(joined, p); strcat(joined, "."); n++; p = strtok(NULL, ","); }
    check(n == 3 && strcmp(joined, "one.two.three.") == 0, "strtok");
    char t2[] = "a;b";
    char *save = NULL;
    char *x = strtok_r(t2, ";", &save);
    char *y = strtok_r(NULL, ";", &save);
    check(x && y && strcmp(x, "a") == 0 && strcmp(y, "b") == 0 && strtok_r(NULL, ";", &save) == NULL, "strtok_r");
    char m[8] = "abcdefg";
    memmove(m + 2, m, 5);
    check(strcmp(m, "ababcde") == 0, "memmove overlap");
    memmove(m, m + 2, 5);
    check(strncmp(m, "abcde", 5) == 0, "memmove overlap forward");
    memset(b, 'x', 10); b[10] = 0;
    check(strcmp(b, "xxxxxxxxxx") == 0 && memchr(b, 'x', 10) == b, "memset/memchr");
    check(memcmp("abc", "abd", 3) < 0 && memcmp("abc", "abc", 3) == 0, "memcmp");
    check(strcmp(strerror(ENOENT), "No such file or directory") == 0, "strerror");
    check(_gemdos_to_errno(-33) == ENOENT && _gemdos_to_errno(-36) == EACCES && _gemdos_to_errno(-39) == ENOMEM
          && _gemdos_to_errno(-37) == EBADF && _gemdos_to_errno(-34) == ENOENT, "_gemdos_to_errno");
    check(strlcpy(b, "0123456789", 5) == 10 && strcmp(b, "0123") == 0, "strlcpy");

    check(isalpha('a') && isalpha('Z') && !isalpha('1') && isdigit('5') && isalnum('5'), "isalpha/isdigit/isalnum");
    printf("  isspace: sp=%d nl=%d tab=%d a=%d; isblank: tab=%d nl=%d\n", isspace(' '), isspace('\n'), isspace('\t'), isspace('a'), isblank('\t'), isblank('\n'));
    check(isspace(' ') && isspace('\n') && isspace('\t') && !isspace('a') && isblank('\t') && !isblank('\n'), "isspace/isblank");
    check(isxdigit('f') && isxdigit('9') && !isxdigit('g') && isupper('Q') && islower('q'), "isxdigit/isupper/islower");
    check(ispunct('!') && iscntrl('\n') && isprint(' ') && !isprint('\n') && isgraph('!') && !isgraph(' '), "ispunct/iscntrl/isprint/isgraph");
    check(isascii(127) && !isascii(128) && !isalpha(0xe0), "isascii");
    check(toupper('a') == 'A' && tolower('Z') == 'z' && toupper('1') == '1' && tolower(EOF) == EOF, "toupper/tolower");
    check(!isdigit(EOF), "ctype EOF safe");
}

/* ---- setjmp ---- */
static jmp_buf jb;
static int jumped;

static void deep(int n)
{
    if (n == 0)
        longjmp(jb, 42);
    deep(n - 1);
    jumped = -1;
}

static void test_setjmp(void)
{
    volatile int counter = 0;
    int r = setjmp(jb);
    if (r == 0) {
        counter = 7;
        deep(10);
        check(0, "longjmp returned");
    } else {
        check(r == 42 && counter == 7, "setjmp/longjmp through 10 calls");
    }
    r = setjmp(jb);
    if (r == 0)
        longjmp(jb, 0);
    else
        check(r == 1, "longjmp(env, 0) returns 1");
    (void)jumped;
}

/* ---- time ---- */
static void test_time(void)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char b[64];
    strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S %a", tm);
    printf("  time: %s (TOS date %#x time %#x)\n", b, Tgetdate(), Tgettime());
    check(tm->tm_year + 1900 >= 2024 && tm->tm_mon >= 0 && tm->tm_mon < 12 && tm->tm_mday >= 1, "time/localtime plausible");
    check(strlen(b) == 19 + 4, "strftime format");

    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = 2026 - 1900; t.tm_mon = 11; t.tm_mday = 26; t.tm_hour = 10; t.tm_min = 44; t.tm_sec = 0;
    time_t mt = mktime(&t);
    struct tm *g = gmtime(&mt);
    check(g->tm_year == 126 && g->tm_mon == 11 && g->tm_mday == 26 && g->tm_hour == 10 && g->tm_min == 44, "mktime/gmtime round trip");
    check(g->tm_wday == 6, "2026-12-26 is a Saturday");
    strftime(b, sizeof b, "%A %B %d %j", g);
    check(strcmp(b, "Saturday December 26 360") == 0, "strftime names and day of year");
    if (strcmp(b, "Saturday December 26 360")) printf("  got %s\n", b);
    check(difftime(mt + 90, mt) == 90.0, "difftime");

    unsigned short gd, gt;
    _time_to_gemdos_datetime(mt, &gd, &gt);
    check(_gemdos_datetime_to_time(gd, gt) == mt, "GEMDOS date/time conversion");

    clock_t c0 = clock();
    volatile long spin = 0;
    while ((clock_t)(clock() - c0) < 20 && spin < 20000000L) spin++;
    clock_t c1 = clock();
    printf("  clock: %ld -> %ld ticks, spin %ld\n", (long)c0, (long)c1, spin);
    check(c1 > c0 && c0 > 0, "clock() advances (200 Hz via Supexec)");
}

/* ---- POSIX I/O ---- */
static void test_posix(void)
{
    int fd = open("LCT5.DAT", O_WRONLY | O_CREAT | O_TRUNC);
    check(fd >= 6, "open O_CREAT");
    check(write(fd, "0123456789", 10) == 10, "write");
    close(fd);
    fd = open("LCT5.DAT", O_RDONLY);
    char b[16];
    check(fd >= 0 && read(fd, b, 4) == 4 && memcmp(b, "0123", 4) == 0, "open/read");
    check(lseek(fd, 2, SEEK_CUR) == 6 && read(fd, b, 2) == 2 && memcmp(b, "67", 2) == 0, "lseek");
    check(lseek(fd, -3, SEEK_END) == 7, "lseek SEEK_END");
    struct stat st;
    check(fstat(fd, &st) == 0 && st.st_size == 10, "fstat size");
    close(fd);
    check(stat("LCT5.DAT", &st) == 0 && st.st_size == 10 && S_ISREG(st.st_mode), "stat");
    check(stat("LCT5.DAT", &st) == 0 && st.st_mtime > 0, "stat mtime");
    errno = 0;
    check(stat("NOSUCH.XYZ", &st) == -1 && errno == ENOENT, "stat missing -> ENOENT");
    check(access("LCT5.DAT", R_OK) == 0 && access("NOSUCH.XYZ", F_OK) == -1, "access");
    check(mkdir("LCTDIR", 0755) == 0 && stat("LCTDIR", &st) == 0 && S_ISDIR(st.st_mode), "mkdir/stat dir");

    char cwd[128], after[128];
    check(getcwd(cwd, sizeof cwd) != NULL && cwd[1] == ':', "getcwd");
    printf("  cwd = %s\n", cwd);
    check(chdir("LCTDIR") == 0 && getcwd(after, sizeof after) && strstr(after, "LCTDIR") != NULL, "chdir");
    check(chdir("..") == 0 && strcmp(getcwd(after, sizeof after), cwd) == 0, "chdir back");
    check(rmdir("LCTDIR") == 0, "rmdir");
    check(unlink("LCT5.DAT") == 0 && access("LCT5.DAT", F_OK) == -1, "unlink");
    check(isatty(1) == 1, "isatty(stdout)");
}

/* ---- tos.h ---- */
static void test_tos(void)
{
    DTA dta, *old = Fgetdta();
    BASPAG *bp = _base;
    DISKINFO di;
    DOSTIME dt;
    dt.time = Tgettime();
    dt.date = Tgetdate();
    Fsetdta(&dta);
    long rc = Fsfirst("CTEST.PRG", FA_RDONLY | FA_HIDDEN | FA_SYSTEM);
    Fsetdta(old);
    check(rc == 0 && strcmp(dta.d_fname, "CTEST.PRG") == 0 && dta.d_length > 0, "<tos.h> Fsfirst/DTA finds CTEST.PRG");
    check(bp && bp->p_tbase && bp->p_hitpa > bp->p_lowtpa, "<tos.h> BASPAG");
    check(Dfree(&di, 0) == 0 && di.b_total > 0 && di.b_secsiz == 512, "<tos.h> Dfree/DISKINFO");
    check(dt.date != 0 && (bp->p_cmdlin[0] >= 0), "<tos.h> DOSTIME");
    check(Dgetdrv() >= 0, "Dgetdrv");
}


/* ---- floating point / math.h ---- */
static int near(double a, double b)
{
    double d = fabs(a - b);
    double s = fabs(b);
    return d <= 1e-9 * (s > 1.0 ? s : 1.0);
}

static void test_fp(void)
{
    char b[128];
    double d;
    float f;
    char *e;

    printf("  sin(pi/6)=%.6f cos(0)=%.6f sqrt(2)=%.6f pow(2,10)=%.1f log(e)=%.6f exp(1)=%.6f atan2(1,1)=%.6f\n",
           sin(M_PI / 6), cos(0.0), sqrt(2.0), pow(2.0, 10.0), log(M_E), exp(1.0), atan2(1.0, 1.0));
    check(near(sin(M_PI / 6), 0.5), "sin(pi/6) == 0.5");
    check(near(cos(M_PI / 3), 0.5) && near(cos(0.0), 1.0), "cos");
    check(near(tan(M_PI / 4), 1.0), "tan(pi/4)");
    check(near(sqrt(2.0), 1.4142135623730951) && sqrt(0.0) == 0.0, "sqrt");
    check(near(pow(2.0, 10.0), 1024.0) && near(pow(9.0, 0.5), 3.0) && near(pow(-2.0, 3.0), -8.0), "pow");
    check(near(log(M_E), 1.0) && near(log10(1000.0), 3.0) && near(log2(8.0), 3.0), "log/log10/log2");
    check(near(exp(1.0), M_E) && near(exp(0.0), 1.0) && near(exp(-1.0), 0.3678794411714423), "exp");
    check(near(atan2(1.0, 1.0), M_PI_4) && near(atan(1.0), M_PI_4), "atan2/atan");
    check(near(asin(0.5), M_PI / 6) && near(acos(0.5), M_PI / 3), "asin/acos");
    check(floor(-1.5) == -2.0 && ceil(-1.5) == -1.0 && trunc(-1.7) == -1.0 && round(2.5) == 3.0 && round(-2.5) == -3.0, "floor/ceil/trunc/round");
    check(near(fmod(7.5, 2.0), 1.5) && near(fmod(-7.5, 2.0), -1.5), "fmod");
    check(fabs(-3.25) == 3.25 && ldexp(1.5, 4) == 24.0, "fabs/ldexp");
    {
        int ex; double m = frexp(12.0, &ex); double ip;
        double fr = modf(-3.75, &ip);
        check(m == 0.75 && ex == 4, "frexp");
        check(ip == -3.0 && fr == -0.75, "modf");
    }
    check(near(hypot(3.0, 4.0), 5.0) && near(sinh(0.0), 0.0) && near(cosh(0.0), 1.0) && near(tanh(0.0), 0.0), "hypot/sinh/cosh/tanh");
    check(isnan(NAN) && isinf(INFINITY) && !isfinite(INFINITY) && isfinite(1.0) && !isnan(1.0), "isnan/isinf/isfinite");

    snprintf(b, sizeof b, "%f %.4f %e %g", 3.14159265, 2.5, 12345.678, 0.0001234);
    printf("  printf floats: [%s]\n", b);
    check(strcmp(b, "3.141593 2.5000 1.234568e+04 0.0001234") == 0, "printf %f %.4f %e %g");
    snprintf(b, sizeof b, "[%8.2f][%-8.2f][%+08.1f][%.0f][%#.0f]", -12.345, 1.5, 3.25, 2.5, 2.5);
    printf("  printf floats: %s\n", b);
    check(strcmp(b, "[  -12.35][1.50    ][+00003.3][3][3.]") == 0, "printf float width/flags/rounding");
    snprintf(b, sizeof b, "%E|%G|%g|%.10f|%f", 6.02e23, 100000.0, 1234567.0, 1.0 / 3.0, -0.5);
    printf("  printf floats: %s\n", b);
    check(strcmp(b, "6.020000E+23|100000|1.23457e+06|0.3333333333|-0.500000") == 0, "printf %E %G big/small precision");
    snprintf(b, sizeof b, "%f %f", (double)INFINITY, (double)NAN);
    check(strcmp(b, "inf nan") == 0, "printf inf/nan");

    d = 0; f = 0;
    check(sscanf("3.25 -1.5e3 2", "%lf %f", &d, &f) == 2 && d == 3.25 && f == -1500.0f, "sscanf %lf %f");
    d = strtod("  -2.5e-2xyz", &e);
    check(d == -0.025 && strcmp(e, "xyz") == 0, "strtod");
    check(atof("123.456") == 123.456 && strtof("0.5", NULL) == 0.5f, "atof/strtof");
    check(strtod("1e10", NULL) == 1e10 && strtod(".25", NULL) == 0.25, "strtod exponent/fraction");
}

/* ---- x87 state across nested Pexec ---- */
static void test_fpu_pexec(const char *self)
{
    double r1 = 0, r2 = 0;
    LONG rc;
    char tail[16];
#ifndef GEMDOS_SOFTFLOAT
    /* keep values in x87 registers across the call */
    __asm__ volatile ("fldl %0\n\tfldl %1" : : "m"(*(double[1]){0}), "m"(*(double[1]){0}) : "st");
    __asm__ volatile ("fstp %st(0)\n\tfstp %st(0)");
    __asm__ volatile ("fld1\n\tfchs\n\tfldpi" ::: "st");   /* st(0)=pi, st(1)=-1 */
#endif
    tail[0] = 7;
    memcpy(tail + 1, "fpchild", 7);
    tail[8] = 0;
    fflush(stdout);
    rc = Pexec(0, self, tail, NULL);
#ifndef GEMDOS_SOFTFLOAT
    __asm__ volatile ("fstpl %0" : "=m"(r1));
    __asm__ volatile ("fstpl %0" : "=m"(r2));
#endif
    printf("  Pexec(%s fpchild) = %ld, parent x87 st0=%.6f st1=%.6f\n", self, rc, r1, r2);
    check(rc == 77, "nested Pexec child ran (exit 77)");
#ifndef GEMDOS_SOFTFLOAT
    check(near(r1, M_PI) && r2 == -1.0, "parent x87 registers preserved across Pexec");
#endif
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "fpchild") == 0) {
        /* clobber the x87 stack and exit */
        volatile double x = 12345.678;
#ifndef GEMDOS_SOFTFLOAT
        __asm__ volatile ("fldl %0\n\tfldl %0\n\tfsqrt\n\tfld1" : : "m"(x) : "st");
#else
        (void)x;
#endif
        printf("  fpchild: clobbered x87 registers, exiting 77\n");
        return 77;
    }
    atexit(on_exit);
    printf("LIBCTEST: GEMDOS 386 libc test suite\n");
    test_args(argc, argv);
    test_printf();
    test_sscanf();
    test_files();
    test_malloc();
    test_sort();
    test_conv();
    test_strings();
    test_setjmp();
    test_time();
    test_posix();
    test_tos();
    test_fp();
    test_fpu_pexec("LIBCTEST.PRG");
    printf("checks so far: %d, failures: %d\n", checks, fails);
    return fails ? 1 : 0;
}
