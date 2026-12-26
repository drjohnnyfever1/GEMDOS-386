/*
 * sysvars386.c - TOS system variables, the OS header and small low-level
 * routines that the 68000 assembly files provide on Atari.
 *
 * The variables are ordinary globals here, not at the fixed Atari
 * addresses 0x400-0x5b0.  Code that uses the names works; programs that
 * read the fixed addresses do not see them (listed as a gap).
 */
#include "emutos.h"
#include "biosdefs.h"
#include "tosvars.h"
#include "bios.h"
#include "bdosdefs.h"
#include "asm.h"
#include "port386.h"

LONG proc_lives;
LONG proc_dregs[8];
LONG proc_aregs[8];
LONG proc_enum;
LONG proc_usp;
UWORD proc_stk[16];

LONG memvalid, memval2, memval3;
UBYTE conterm;
WORD cmdload;
UBYTE *v_bas_ad;
const UWORD *colorptr;
UBYTE *screenpt;
UBYTE defshiftmod, sshiftmod;
UBYTE *phystop;
WORD timer_ms = 20;
volatile LONG hz_200;
UBYTE *dskbufp;
volatile WORD flock;
WORD nflops;
LONG drvbits;
WORD bootdev;
WORD fverify;
WORD seekrate;
WORD dumpflg;
WORD nvbls;
volatile WORD vblsem;
PFVOID *vblqueue;
PFVOID vbl_list[8];
volatile LONG frclock;
struct cookie *p_cookies;
WORD save_row;
const OSHEADER *sysbase;
PRG_ENTRY *exec_os;
UBYTE *end_os;
UBYTE *membot;
UBYTE *memtop;
UBYTE *ramtop;
LONG ramvalid;
LONG savptr;
LONG trap_save_area[64];
struct _md themd;
struct _md md_extra[4];
struct _bcb *bufl[2];
void (*con_state)(WORD);
void (*prt_stat)(void);
void (*prt_vec)(void);
void (*aux_stat)(void);
void (*aux_vec)(void);
void (*dump_vec)(void);
LONG (*bconstat_vec[8])(void);
LONG (*bconin_vec[8])(void);
LONG (*bconout_vec[8])(WORD, WORD);
LONG (*bcostat_vec[8])(void);
LONG (*hdv_rw)(WORD rw, UBYTE *buf, WORD cnt, WORD recnr, WORD dev, LONG lrecnr);
LONG (*hdv_bpb)(WORD dev);
LONG (*hdv_mediach)(WORD dev);
LONG (*hdv_boot)(void);
void (*hdv_init)(void);
void (*bell_hook)(void);
void (*kcl_hook)(void);
ETV_TIMER_T etv_timer;
LONG (*etv_critic)(WORD err, WORD dev);
void (*etv_term)(void);
void (*swv_vec)(void);
WORD longframe = 1;
const char version[] = "GEMDOS 386";
WORD osxhbootdelay;
void *pun_ptr;
ULONG pmmutree[8] __attribute__((aligned(16)));
