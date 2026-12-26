/*
 * lowlevel386.c - C replacements for small 68000 assembly routines used by
 * the EmuTOS C code (miscasm.S, processor.S, memory.S, panicasm.S,
 * setjmp.S, stringasm.S, delayasm.S, memset/bzero, natfeat.S ...).
 */
#include "emutos.h"
#include "biosdefs.h"
#include "tosvars.h"
#include "bios.h"
#include "ikbd.h"
#include "asm.h"
#include "setjmp.h"
#include "port386.h"
#include "../obj/header.h"

/* ---- processor ------------------------------------------------------- */
WORD mcpu = 30;             /* report a 68030-class CPU: long frames, 32-bit bus */
WORD fputype;
UBYTE is_apollo_68080;
/* cache_exists() is a function (bios/processor.S on the 68000), not a variable */
WORD cache_exists(void) { return 0; }

void processor_init(void) { mcpu = 30; fputype = 0; }
void invalidate_instruction_cache(void) { }
void instruction_cache_kludge(void *start, LONG size) { (void)start; (void)size; }
void flush_data_cache(void *start, LONG size) { (void)start; (void)size; }
void invalidate_data_cache(void *start, LONG size) { (void)start; (void)size; }
WORD set_cache(WORD newcacr) { (void)newcacr; return 0; }
WORD get_cache(void) { return 0; }
LONG detect_32bit_address_bus(void) { return 1; }

/* ---- misc ------------------------------------------------------------ */
void just_rts(void) { }
void just_rte(void) { }
void stop_until_interrupt(void) { __asm__ volatile ("sti; hlt"); }

WORD mul_div_round(WORD mult1, WORD mult2, WORD divisor)
{
    LONG r = (LONG)mult1 * (LONG)mult2;
    LONG d = divisor;
    if ((r < 0) != (d < 0))
        return (WORD)((r - d / 2) / d);
    return (WORD)((r + d / 2) / d);
}

/* protect_* only preserved d2/a2 on the 68000; plain calls on the 386 */
LONG protect_v(LONG (*func)(void)) { return func(); }
LONG protect_w(LONG (*func)(WORD), WORD arg) { return func(arg); }
LONG protect_ww(LONG (*func)(void), WORD a, WORD b)
{
    return ((LONG (*)(WORD, WORD))func)(a, b);
}
LONG protect_wlwwwl(LONG (*func)(void), WORD a, LONG b, WORD c, WORD d, WORD e, LONG f)
{
    return ((LONG (*)(WORD, LONG, WORD, WORD, WORD, LONG))func)(a, b, c, d, e, f);
}

LONG strlencpy(char *dst, const char *src, LONG len)
{
    LONG n = 0;
    while (src[n]) n++;
    if (dst) {
        LONG i;
        LONG c = n < len - 1 ? n : len - 1;
        if (len > 0) {
            for (i = 0; i < c; i++) dst[i] = src[i];
            dst[c] = 0;
        }
    }
    return n;
}

void bzero_nobuiltin(void *p, unsigned long n)
{
    UBYTE *d = p;
    while (n--) *d++ = 0;
}

/* setjmp/longjmp are in setjmp386.S */

/* ---- panic / halt ---------------------------------------------------- */
void dopanic(const char *fmt, ...) __attribute__((noreturn));
static void panic_msg(const char *what)
{
    vga_puts("\n");
    vga_puts(what);
    vga_puts("\n");
    for (;;) __asm__ volatile ("cli; hlt");
}
void panic(const char *fmt, ...) { (void)fmt; panic_msg("panic"); }
void halt(void) { panic_msg("halted"); }
void warm_reset(void) { panic_msg("warm reset requested"); }
void cold_reset(void) { panic_msg("cold reset requested"); }
void kill_program(void) { kill_current_program(); }

/* ---- native features: none on a PC ---------------------------------- */
LONG detect_native_features(void) { return 0; }
LONG natfeat_cookie;
LONG xhdi_vec;

/* ---- delay calibration ---------------------------------------------- */
extern ULONG loopcount_1_msec;
void run_calibration(void) { loopcount_1_msec = 1000; }

/* ---- OS header ------------------------------------------------------- */
#if WITH_AES
extern PRG_ENTRY ui_start;
#else
extern PRG_ENTRY coma_start;   /* PORT386: CLI-only kernel */
#endif
extern const GEM_MUPB ui_mupb;
extern UBYTE _end_os_stram[];
extern WORD *root[];
extern UBYTE shifty;
extern struct _pd *run;


static void reseth_386(void) { warm_reset(); }

const OSHEADER os_header = {
    0x6038,             /* not a 68000 branch */
    0x0104,
    reseth_386,
    (OSHEADER *)&os_header,
    _end_os_stram,
#if WITH_AES
    ui_start,
#else
    coma_start,
#endif
    (GEM_MUPB *)&ui_mupb,
    OS_DATE,
    0,
    OS_DOSDATE,
    root,
    &shifty,
    &run,
    { 'E', 'T', 'O', 'S' }
};
