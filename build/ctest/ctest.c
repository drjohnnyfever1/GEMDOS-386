/* CTEST: Atari TOS style C program for the GEMDOS 386 port */
#include "emutos.h"
#include "bdosbind.h"
#include "biosbind.h"
#include "xbiosbind.h"

extern void *basepage;
extern long shrink_res;
extern short appl_init(void);
extern short appl_exit(void);
extern short global[];
extern long trap1(int, ...);

static char out[2048];
static int op;

static void puts_(const char *s) { while (*s) out[op++] = *s++; }
static void puthex(unsigned long v)
{
    static const char h[] = "0123456789ABCDEF";
    int i;
    for (i = 28; i >= 0; i -= 4) out[op++] = h[(v >> i) & 15];
}
static void putdec(long v)
{
    char b[12]; int n = 0;
    if (v < 0) { out[op++] = '-'; v = -v; }
    do { b[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) out[op++] = b[--n];
}
static void nl(void) { out[op++] = '\r'; out[op++] = '\n'; }
static void res(const char *name, long v) { puts_(name); puts_(" = "); putdec(v); puts_(" (0x"); puthex((unsigned long)v); puts_(")"); nl(); }

static const char msg[] = "CTEST: hello from a C program\r\n";
static char rbuf[64];
static unsigned short cs_reg;
static void flush(void) { long h = Fcreate("CTEST.TXT", 0); if (h >= 0) { Fwrite((short)h, op, out); Fclose((short)h); } }

int main(void)
{
    long r, h, n;
    char *m;
    int i, ok;
    unsigned char *bp = basepage;

    __asm__ volatile ("movw %%cs, %0" : "=r"(cs_reg));
    puts_("CTEST results\r\n");
    flush();
    puts_("CS = 0x"); puthex(cs_reg); puts_((cs_reg & 3) == 3 ? " (ring 3)" : " (not ring 3)"); nl();
    flush();
    res("Mshrink at startup", shrink_res);
    puts_("basepage = 0x"); puthex((unsigned long)bp);
    flush();
    puts_(" tbase = 0x"); puthex(*(unsigned long *)(bp + 8)); nl();
    flush();

    r = Cconws("CTEST says hello on the console\r\n");
    res("Cconws", r);
    flush();
    Bconout(2, 'C'); Bconout(2, '!'); Bconout(2, '\r'); Bconout(2, '\n');
    puts_("Bconout(2) done\r\n");
    flush();

    r = trap1(0x20, 1L);
    res("Super(1) inquiry in user mode", r);
    flush();
    r = trap1(0x20, 0L);
    res("Super(0)", r);
    flush();
    __asm__ volatile ("movw %%cs, %0" : "=r"(cs_reg));
    puts_("CS in supervisor = 0x"); puthex(cs_reg); nl();
    flush();
    r = trap1(0x20, 1L);
    res("Super(1) inquiry in supervisor", r);
    flush();
    r = trap1(0x20, 0L);
    res("Super(0) back", r);
    __asm__ volatile ("movw %%cs, %0" : "=r"(cs_reg));
    puts_("CS after return = 0x"); puthex(cs_reg); puts_((cs_reg & 3) == 3 ? " (ring 3)" : " (not ring 3)"); nl();
    flush();

    r = Malloc(-1L);
    res("Malloc(-1) largest free", r);
    flush();
    m = (char *)Malloc(4096L);
    puts_("Malloc(4096) = 0x"); puthex((unsigned long)m); nl();
    flush();
    if ((long)m > 0) {
        for (i = 0; i < 4096; i++) m[i] = (char)(i * 7);
        ok = 1;
        for (i = 0; i < 4096; i++) if (m[i] != (char)(i * 7)) ok = 0;
        res("Malloc block read/write ok", ok);
    flush();
        res("Mfree", Mfree(m));
    flush();
    }

    h = Fcreate("CDATA.DAT", 0);
    res("Fcreate CDATA.DAT", h);
    flush();
    if (h >= 0) {
        n = Fwrite((short)h, (long)sizeof(msg) - 1, msg);
        res("Fwrite", n);
    flush();
        res("Fclose", Fclose((short)h));
    flush();
    }
    h = Fopen("CDATA.DAT", 0);
    res("Fopen CDATA.DAT", h);
    flush();
    if (h >= 0) {
        n = Fread((short)h, 63L, rbuf);
        res("Fread", n);
    flush();
        Fclose((short)h);
        ok = (n == (long)sizeof(msg) - 1);
        for (i = 0; ok && i < n; i++) if (rbuf[i] != msg[i]) ok = 0;
        res("read back matches", ok);
    flush();
    }

    res("BIOS Drvmap", Drvmap());
    flush();
    res("BIOS Tickcal", Tickcal());
    flush();
    res("XBIOS Getrez", Getrez());
    flush();
    puts_("XBIOS Logbase = 0x"); puthex((unsigned long)Logbase()); nl();
    flush();
    puts_("XBIOS Physbase = 0x"); puthex((unsigned long)Physbase()); nl();
    flush();
    res("XBIOS Gettime", Gettime());
    flush();
    res("GEMDOS Tgetdate", trap1(0x2a));
    flush();

    r = appl_init();
    res("AES appl_init", r);
    flush();
    puts_("AES global[0] version ="); puthex((unsigned short)global[0]);
    puts_(" global[2] ap_id ="); putdec(global[2]); nl();
    flush();
    if (r >= 0) res("AES appl_exit", appl_exit());
    flush();

    puts_("CTEST done\r\n");
    flush();

    h = Fcreate("CTEST.TXT", 0);
    if (h >= 0) {
        Fwrite((short)h, op, out);
        Fclose((short)h);
    }
    return 0;
}
