/* HELLO.PRG - console and file I/O using only <osbind.h>. */
#include <osbind.h>

static char logbuf[2048];
static int loglen;

static void put(const char *s)
{
    while (*s)
        logbuf[loglen++] = *s++;
}

static void putn(long v)
{
    char b[12];
    int n = 0;
    unsigned long u;
    if (v < 0) {
        logbuf[loglen++] = '-';
        u = (unsigned long)(-v);
    } else {
        u = (unsigned long)v;
    }
    do {
        b[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    while (n)
        logbuf[loglen++] = b[--n];
}

static void puthex(unsigned long v)
{
    static const char h[] = "0123456789ABCDEF";
    int i;
    for (i = 28; i >= 0; i -= 4)
        logbuf[loglen++] = h[(v >> i) & 15];
}

static void nl(void)
{
    logbuf[loglen++] = '\r';
    logbuf[loglen++] = '\n';
}

static void line(const char *name, long v)
{
    put(name);
    put(" = ");
    putn(v);
    nl();
}

static void save_log(void)
{
    short h = Fcreate("HELLO.TXT", 0);
    if (h >= 0) {
        Fwrite(h, loglen, logbuf);
        (void)Fclose(h);
    }
}

static const char payload[] = "HELLO: written by the GEMDOS 386 SDK\r\n";
static char readback[80];

int main(void)
{
    unsigned short cs;
    short h;
    long n;
    int i, ok;
    _DTA dta;

    __asm__ volatile ("movw %%cs, %0" : "=r"(cs));

    put("HELLO results\r\n");
    put("CS = 0x");
    puthex(cs);
    put((cs & 3) == 3 ? " (ring 3)" : " (not ring 3)");
    nl();
    line("Mshrink at startup", _shrink_res);
    put("basepage = 0x");
    puthex((unsigned long)_basepage);
    nl();

    line("Cconws", Cconws("HELLO from the GEMDOS 386 SDK\r\n"));
    Bconout(DEV_CONSOLE, 'H');
    Bconout(DEV_CONSOLE, 'I');
    Bconout(DEV_CONSOLE, '\r');
    Bconout(DEV_CONSOLE, '\n');
    put("Bconout(2) done\r\n");

    line("Dgetdrv", Dgetdrv());
    line("BIOS Drvmap", Drvmap());
    line("BIOS Tickcal", Tickcal());
    line("XBIOS Getrez", Getrez());
    line("GEMDOS Sversion", Sversion());
    line("GEMDOS Tgetdate", Tgetdate());

    h = Fcreate("HELLO.DAT", 0);
    line("Fcreate HELLO.DAT", h);
    if (h >= 0) {
        n = Fwrite(h, (long)(sizeof(payload) - 1), payload);
        line("Fwrite", n);
        line("Fclose", Fclose(h));
    }

    h = Fopen("HELLO.DAT", 0);
    line("Fopen HELLO.DAT", h);
    ok = 0;
    if (h >= 0) {
        n = Fread(h, (long)sizeof(readback) - 1, readback);
        line("Fread", n);
        (void)Fclose(h);
        ok = (n == (long)(sizeof(payload) - 1));
        for (i = 0; ok && i < n; i++)
            if (readback[i] != payload[i])
                ok = 0;
    }
    line("read back matches", ok);

    Fsetdta(&dta);
    line("Fsfirst HELLO.DAT", Fsfirst("HELLO.DAT", 0));
    put("DTA name = ");
    put(dta.d_fname);
    nl();
    line("DTA length", dta.d_length);

    put("HELLO done\r\n");
    save_log();
    return 0;
}
