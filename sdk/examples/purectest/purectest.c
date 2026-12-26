/* purectest.c - self-checking test of the Pure C / Lattice C compatibility
 * additions to the GEMDOS 386 libc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <portab.h>
#include <ext.h>
#include <dos.h>
#include <dirent.h>
#include <screen.h>
#include <tos.h>
#include <osbind.h>
#include <errno.h>
#include <time.h>

static int checks, fails;

static void check(int ok, const char *name)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL: %s (errno=%d)\r\n", name, errno);
    } else {
        printf("PASS: %s\r\n", name);
    }
}

/* cdecl keyword must compile in a definition and a prototype */
int cdecl add3(int a, int b, int c);
int cdecl add3(int a, int b, int c) { return a + b + c; }
static WORD cdecl wmul(WORD a, WORD b) { return (WORD)(a * b); }

static int dta_is(const _DTA *want)
{
    return Fgetdta() == want;
}

static void test_portab(void)
{
    BYTE b = -1;
    UBYTE ub = 255;
    WORD w = -2;
    UWORD uw = 65535u;
    LONG l = -3;
    ULONG ul = 4000000000UL;
    BOOLEAN bo = TRUE;
    REG int r = 5;
    check(b == -1 && ub == 255 && w == -2 && uw == 65535u && l == -3
          && ul == 4000000000UL && bo == 1 && FALSE == 0 && r == 5, "portab types");
    check(NIL == -1 && EOF == -1 && EOS == '\0' && SUCCESS == 0 && FAILURE == -1, "portab constants");
    check(MIN(3, 4) == 3 && MAX(3, 4) == 4 && ABS(-7) == 7, "portab MIN/MAX/ABS");
    check(sizeof(WORD) == 2 && sizeof(LONG) == 4 && sizeof(BYTE) == 1, "portab sizes");
    check(add3(1, 2, 3) == 6 && wmul(6, 7) == 42, "cdecl keyword compiles");
}

static void test_strings(void)
{
    char b[64];
    char sw[8];
    char *p;
    strcpy(b, "Hello, World");
    check(strcmp(strlwr(b), "hello, world") == 0, "strlwr");
    check(strcmp(strupr(b), "HELLO, WORLD") == 0, "strupr");
    strcpy(b, "abcdef");
    check(strcmp(strrev(b), "fedcba") == 0, "strrev even");
    strcpy(b, "abcde");
    check(strcmp(strrev(b), "edcba") == 0, "strrev odd");
    strcpy(b, "");
    check(strcmp(strrev(b), "") == 0, "strrev empty");
    check(stricmp("AbC", "aBc") == 0 && stricmp("a", "b") < 0, "stricmp");
    check(strnicmp("ABCxxx", "abcYYY", 3) == 0 && strnicmp("ABCxxx", "abcYYY", 4) != 0, "strnicmp");
    p = stpcpy(b, "copy");
    check(strcmp(b, "copy") == 0 && p == b + 4 && *p == 0, "stpcpy returns end");
    p = memccpy(b, "abc\0def", 'c', 7);
    check(p == b + 3 && b[0] == 'a' && b[2] == 'c', "memccpy stops at c");
    check(memccpy(b, "xyz", 'q', 3) == NULL, "memccpy not found returns NULL");
    swab("abcdef", sw, 6);
    check(memcmp(sw, "badcfe", 6) == 0, "swab");
    swab("abcde", sw, 5);
    check(memcmp(sw, "badc", 4) == 0, "swab odd length ignores last byte");

    itoa(-1234, b, 10);
    check(strcmp(b, "-1234") == 0, "itoa decimal negative");
    itoa(255, b, 16);
    check(strcmp(b, "ff") == 0, "itoa hex");
    ltoa(-2000000000L, b, 10);
    check(strcmp(b, "-2000000000") == 0, "ltoa");
    ultoa(4000000000UL, b, 10);
    check(strcmp(b, "4000000000") == 0, "ultoa");
    ultoa(255, b, 2);
    check(strcmp(b, "11111111") == 0, "ultoa binary");
}

static void test_lattice_conv(void)
{
    char b[40];
    int iv;
    long lv;
    check(stci_d(b, -42) == 3 && strcmp(b, "-42") == 0, "stci_d");
    check(stcu_d(b, 4000000000u) == 10 && strcmp(b, "4000000000") == 0, "stcu_d");
    stci_h(b, 0xbeef);
    check(stricmp(b, "BEEF") == 0, "stci_h");
    stcl_d(b, -1234567890L);
    check(strcmp(b, "-1234567890") == 0, "stcl_d");
    stcl_h(b, 0x7fffffffL);
    check(stricmp(b, "7FFFFFFF") == 0, "stcl_h");
    check(stcd_i("  -321xyz", &iv) >= 5 && iv == -321, "stcd_i");
    check(stch_i("1a", &iv) == 2 && iv == 26, "stch_i");
    check(stcd_l("2147483647", &lv) == 10 && lv == 2147483647L, "stcd_l");
    check(stch_l("0xFF", &lv) == 4 && lv == 255, "stch_l");
    check(stcd_i("abc", &iv) == 0, "stcd_i no digits returns 0");
}

static void test_lattice_names(void)
{
    char node[32], ext[16], path[64], drive[4], name[80];
    const char *full = "C:\\AUTO\\SUB\\FILE.TXT";
    check(stcgfn(node, full) == 4 && strcmp(node, "FILE") == 0, "stcgfn");
    check(stcgfe(ext, full) == 3 && strcmp(ext, "TXT") == 0, "stcgfe");
    stcgfp(path, full);
    check(strcmp(path, "AUTO\\SUB") == 0, "stcgfp");
    stcgfp(path, "C:\\README.TXT");
    check(strcmp(path, "") == 0, "stcgfp root file has empty path");
    stcgfe(ext, "NOEXT");
    check(strcmp(ext, "") == 0, "stcgfe none");
    strsfn(full, drive, path, node, ext);
    check(strcmp(drive, "C:") == 0 && strcmp(path, "AUTO\\SUB") == 0
          && strcmp(node, "FILE") == 0 && strcmp(ext, "TXT") == 0, "strsfn");
    strmfn(name, "C", "AUTO\\SUB", "FILE", "TXT");
    check(strcmp(name, "C:\\AUTO\\SUB\\FILE.TXT") == 0, "strmfn");
    strmfn(name, "D:", "DIR\\", "N", ".C");
    check(strcmp(name, "D:\\DIR\\N.C") == 0, "strmfn keeps separators");
    strmfp(name, "C:\\AUTO", "CTEST.PRG");
    check(strcmp(name, "C:\\AUTO\\CTEST.PRG") == 0, "strmfp");
    strmfp(name, "C:", "X.Y");
    check(strcmp(name, "C:X.Y") == 0, "strmfp drive only");
}

static int count_ff(const char *pat, int attr, char *seen, size_t seensz)
{
    struct ffblk ff;
    int n = 0;
    seen[0] = 0;
    if (findfirst(pat, &ff, attr) == 0) {
        do {
            n++;
            if (strlen(seen) + strlen(ff.ff_name) + 2 < seensz) {
                strcat(seen, ff.ff_name);
                strcat(seen, " ");
            }
        } while (findnext(&ff) == 0);
    }
    return n;
}

static void test_ext(void)
{
    struct ffblk ff;
    _DTA mine, *before;
    struct dfree df;
    char dir[128], seen[512];
    int drv, n, h;
    long len;
    struct ftime ft, ft2;
    struct date d;
    struct time t;
    clock_t c0, c1;

    before = Fgetdta();
    Fsetdta(&mine);
    n = findfirst("C:\\*.*", &ff, FA_RDONLY | FA_HIDDEN | FA_SYSTEM | FA_DIREC | FA_ARCH);
    check(n == 0, "findfirst C:\\*.*");
    check(dta_is(&mine), "findfirst restores caller DTA");
    n = 1;
    while (findnext(&ff) == 0)
        n++;
    check(n >= 2, "findnext enumerates root");
    check(dta_is(&mine), "findnext restores caller DTA");
    check(findfirst("C:\\NOSUCH\\*.*", &ff, 0) == -1, "findfirst missing path fails");
    check(dta_is(&mine), "failed findfirst restores caller DTA");
    n = count_ff("C:\\*.PRG", 0, seen, sizeof seen);
    check(n >= 1 && strstr(seen, "CTEST.PRG") != NULL, "findfirst *.PRG finds CTEST.PRG");
    n = count_ff("C:\\*.*", FA_DIREC, seen, sizeof seen);
    check(strstr(seen, "AUTO") != NULL, "directory AUTO listed");
    Fsetdta(before);

    drv = getdisk();
    check(drv == 2, "getdisk is C: (2)");
    check(setdisk(drv) >= 1, "setdisk returns drive count");
    check(getdisk() == drv, "setdisk kept current drive");
    check(getcurdir(0, dir) == 0, "getcurdir");
    getdfree(0, &df);
    check(df.df_total > 0 && df.df_avail <= df.df_total && df.df_bsec >= 512 && df.df_sclus >= 1,
          "getdfree");
    printf("  disk: total %lu avail %lu bsec %lu sclus %lu curdir '%s'\r\n",
           df.df_total, df.df_avail, df.df_bsec, df.df_sclus, dir);

    h = Fopen("C:\\CTEST.PRG", 0);
    check(h >= 6, "open CTEST.PRG");
    len = filelength(h);
    check(len == 13112L, "filelength(CTEST.PRG) == 13112");
    check(Fseek(0, (short)h, 1) == 0, "filelength preserves position");
    check(getftime(h, &ft) == 0 && ft.ft_month <= 12 && ft.ft_day <= 31
          && ft.ft_hour < 24 && ft.ft_min < 60, "getftime");
    ft2 = ft;
    ft2.ft_year = 46;   /* 2026 */
    ft2.ft_month = 12;
    ft2.ft_day = 26;
    ft2.ft_hour = 11;
    ft2.ft_min = 30;
    ft2.ft_tsec = 10;
    check(setftime(h, &ft2) == 0, "setftime");
    getftime(h, &ft);
    check(ft.ft_year == 46 && ft.ft_month == 12 && ft.ft_day == 26
          && ft.ft_hour == 11 && ft.ft_min == 30 && ft.ft_tsec == 10, "getftime reads back setftime");
    Fclose((short)h);
    check(filelength(-5) == -1L, "filelength bad handle");

    getdate(&d);
    check(d.da_year >= 1980 && d.da_mon >= 1 && d.da_mon <= 12 && d.da_day >= 1, "getdate");
    gettime(&t);
    check(t.ti_hour < 24 && t.ti_min < 60 && t.ti_sec < 60, "gettime");
    printf("  date %04d-%02d-%02d time %02d:%02d:%02d\r\n", d.da_year, d.da_mon, d.da_day,
           t.ti_hour, t.ti_min, t.ti_sec);

    c0 = clock();
    delay(50);
    c1 = clock();
    check((unsigned long)(c1 - c0) >= 10 && (unsigned long)(c1 - c0) < 200, "delay(50) waits >= 50 ms");
    printf("  delay(50) ticks: %ld\r\n", (long)(c1 - c0));
    c0 = clock();
    sleep(1);
    c1 = clock();
    check((unsigned long)(c1 - c0) >= 200, "sleep(1) from <ext.h>");

    check(coreleft() > 0, "coreleft");
    check(kbhit() == 0 || kbhit() == 1, "kbhit returns 0/1");
    check(putch(' ') == ' ', "putch");
    putch('\r');

    {
        struct stat st;
        check(stat("C:\\CTEST.PRG", &st) == 0 && st.st_size == 13112, "stat via <ext.h>");
        check(isatty(1) == 1, "isatty via <ext.h>");
    }
}

static void test_dos(void)
{
    struct FILEINFO fi;
    _DTA mine, *before = Fgetdta();
    char path[128];
    long fb = 0, tb = 0;
    int n = 0, found = 0;

    Fsetdta(&mine);
    check(dfind(&fi, "C:\\*.*", 0x37) == 0, "dfind C:\\*.*");
    check(dta_is(&mine), "dfind restores caller DTA");
    do {
        n++;
        if (strcmp(fi.name, "CTEST.PRG") == 0 && fi.size == 13112)
            found = 1;
    } while (dnext(&fi) == 0);
    check(n >= 2 && found, "dnext finds CTEST.PRG");
    check(dta_is(&mine), "dnext restores caller DTA");
    check(dfind(&fi, "C:\\NOPE.XYZ", 0) == -1, "dfind missing fails");
    Fsetdta(before);

    check(getdsk() == 2, "getdsk");
    check(chgdsk(2) == 2, "chgdsk");
    check(getcd(0, path) == 0, "getcd");
    check(chgdir("\\") == 0, "chgdir root");
    check(chgdir("C:\\NOSUCHDIR") == -1, "chgdir missing fails");
    check(dsize(0, &fb, &tb) == 0 && tb > 0 && fb <= tb, "dsize");
    printf("  dsize free %ld total %ld\r\n", fb, tb);
}

static int list_dir(const char *path, char *seen, size_t seensz, int *auto_dir)
{
    DIR *d = opendir(path);
    struct dirent *e;
    int n = 0;
    seen[0] = 0;
    if (!d)
        return -1;
    while ((e = readdir(d)) != NULL) {
        n++;
        if (strlen(seen) + strlen(e->d_name) + 2 < seensz) {
            strcat(seen, e->d_name);
            strcat(seen, " ");
        }
        if (auto_dir && strcmp(e->d_name, "AUTO") == 0 && (e->d_attrib & FA_DIREC))
            *auto_dir = 1;
    }
    closedir(d);
    return n;
}

static void test_dirent(void)
{
    char a[512], b[512], c[512];
    int na, nb, nc, autod = 0;
    DIR *d;
    struct dirent *e;
    int first_count = 0, second_count = 0;
    char first_name[256];

    na = list_dir("C:\\", a, sizeof a, &autod);
    check(na >= 2 && strstr(a, "CTEST.PRG") != NULL && autod, "opendir C:\\ lists CTEST.PRG and AUTO");
    nb = list_dir("C:", b, sizeof b, NULL);
    check(nb == na && strcmp(a, b) == 0, "opendir C:");
    nc = list_dir(".", c, sizeof c, NULL);
    check(nc == na && strcmp(a, c) == 0, "opendir .");
    nb = list_dir("", b, sizeof b, NULL);
    check(nb == na, "opendir empty string");
    nb = list_dir("C:/", b, sizeof b, NULL);
    check(nb == na && strcmp(a, b) == 0, "opendir C:/ (forward slash)");
    nb = list_dir("C:\\AUTO", b, sizeof b, NULL);
    check(nb >= 0, "opendir C:\\AUTO");
    nb = list_dir("C:\\AUTO\\", b, sizeof b, NULL);
    check(nb >= 0, "opendir C:\\AUTO\\ trailing backslash");
    nb = list_dir("AUTO", b, sizeof b, NULL);
    check(nb >= 0, "opendir relative AUTO");
    printf("  root: %s\r\n", a);

    check(opendir("C:\\CTEST.PRG") == NULL, "opendir on a file fails");
    check(opendir("C:\\NOSUCH") == NULL, "opendir missing fails");

    d = opendir("C:\\");
    while ((e = readdir(d)) != NULL) {
        if (first_count == 0)
            strcpy(first_name, e->d_name);
        first_count++;
    }
    check(readdir(d) == NULL, "readdir stays at end");
    rewinddir(d);
    e = readdir(d);
    check(e && strcmp(e->d_name, first_name) == 0, "rewinddir restarts at first entry");
    second_count = e ? 1 : 0;
    while ((e = readdir(d)) != NULL)
        second_count++;
    check(second_count == first_count, "rewinddir repeats the same count");
    check(closedir(d) == 0, "closedir");

    /* interleaved directory streams keep separate search state */
    {
        DIR *d1 = opendir("C:\\");
        DIR *d2 = opendir("C:\\");
        struct dirent *e1 = readdir(d1);
        struct dirent *e2;
        char n1[256];
        strcpy(n1, e1 ? e1->d_name : "");
        readdir(d2);
        e2 = readdir(d1);
        e1 = readdir(d2);
        check(e2 && e1 && strcmp(e2->d_name, e1->d_name) == 0 && strcmp(n1, e2->d_name) != 0,
              "two DIR streams are independent");
        closedir(d1);
        closedir(d2);
    }
}

static void test_screen(void)
{
    Save_pos();
    Rest_pos();
    Cur_off();
    Cur_on();
    Rev_on();
    Rev_off();
    Wrap_on();
    Goto_pos(20, 0);
    Clear_eol();
    Blink_off();
    Blink_on();
    check(1, "screen.h macros execute");
}

int main(void)
{
    printf("PURECTEST start\r\n");
    test_portab();
    test_strings();
    test_lattice_conv();
    test_lattice_names();
    test_ext();
    test_dos();
    test_dirent();
    test_screen();
    printf("PURECTEST %s: %d checks, %d failures\r\n", fails ? "FAILED" : "PASSED", checks, fails);
    return fails ? 1 : 0;
}
