/*
 * proc386.c - per-process save areas and the 386 proc_go()
 */
#include "emutos.h"
#include "bdosdefs.h"
#include "port386.h"
#include "string.h"
#include "setjmp.h"

extern LONG gemdos_depth;
#define KEXEC_MAX 8
static jmp_buf kexec_env[KEXEC_MAX];
static PD *kexec_child[KEXEC_MAX];
static LONG kexec_rc[KEXEC_MAX];
static int kexec_sp;

/* Called from xterm(): if the terminating process was started by a direct
 * kernel call of Pexec (not through int 0x30), there is no saved caller
 * state to return to, so resume the kernel caller through its setjmp. */
int kexec_return(PD *child, LONG rc)
{
    if (kexec_sp > 0 && kexec_child[kexec_sp-1] == child) {
        kexec_sp--;
        kexec_rc[kexec_sp] = rc;
        longjmp(kexec_env[kexec_sp], 1);
    }
    return 0;
}

extern PD *run;
extern char __kernel_start[], __kernel_end[];

#define MAX_SAVES 64
static struct {
    PD *pd;
    struct proc_save s;
} saves[MAX_SAVES];

struct proc_save *save_for(void *vp)
{
    PD *p = vp;
    int i, free_i = -1;
    for (i = 0; i < MAX_SAVES; i++) {
        if (saves[i].pd == p)
            return &saves[i].s;
        if (saves[i].pd == NULL && free_i < 0)
            free_i = i;
    }
    if (free_i < 0)
        free_i = 0;             /* table full: reuse slot 0 (documented limit) */
    saves[free_i].pd = p;
    memset(&saves[free_i].s, 0, sizeof(struct proc_save));
    return &saves[free_i].s;
}

void save_release(void *vp)
{
    PD *p = vp;
    int i;
    for (i = 0; i < MAX_SAVES; i++)
        if (saves[i].pd == p)
            saves[i].pd = NULL;
}

struct user_start {
    ULONG dummy_ret;
    PD   *basepage;
};

/*
 * 386 proc_go(): replaces the static proc_go() in bdos/proc.c.
 * The user stack holds only the dummy return address and the base page,
 * so the base page is at [esp+4] when the program starts.  The iret frame
 * is kept in the save area and gouser() pushes it just before returning.
 */
volatile ULONG r3_starts;

void fpu_before_child(PD *parent);

LONG proc_go386(PD *p)
{
    struct user_start *us;
    struct proc_save *s;

    p->p_parent = run;
    fpu_before_child(run);      /* save parent's x87 state, clean FPU for child */

    us = (struct user_start *)(p->p_hitpa - sizeof(struct user_start));
    us->dummy_ret = 0;
    us->basepage = p;

    s = save_for(p);
    memset(s, 0, sizeof(*s));
    s->eip = (ULONG)p->p_tbase;
    s->eflags = 0x00000202;       /* interrupts enabled, IOPL 0 */
    s->esp = (ULONG)us;
    s->in_ring0 = 0;
    /*
     * The built-in AES (ui_start) is linked into the kernel image, whose
     * pages are supervisor-only, so a ring 3 start would fault on the
     * first instruction fetch.  Programs whose text lies inside the
     * kernel therefore start in ring 0; loaded programs start in ring 3.
     */
    if ((ULONG)p->p_tbase >= (ULONG)__kernel_start &&
        (ULONG)p->p_tbase <  (ULONG)__kernel_end) {
        s->cs = KERN_CS;
        s->ss = KERN_DS;
        s->ring3 = 0;
    } else {
        s->cs = USER_CS;
        s->ss = USER_DS;
        s->ring3 = 1;
        r3_starts++;
    }
    /* saved eax stays 0, so a normal program does not look like an accessory */

    run = p;
    if (gemdos_depth == 0 && kexec_sp < KEXEC_MAX) {
        int slot = kexec_sp++;
        kexec_child[slot] = p;
        if (setjmp(kexec_env[slot]) != 0) {
            save_release(p);
            return kexec_rc[slot];
        }
    }
    gouser();
    return 0;
}

/* ======================= x87 FPU support =============================
 *
 * The x87 register stack is global CPU state, so it must be saved and
 * restored whenever the running process changes:
 *  - GEMDOS Pexec / Pterm: proc_go386() saves the parent's live x87 state
 *    in the parent's save area and gives the child a clean FPU (fninit);
 *    termuser() calls fpu_on_terminate() which restores the parent's state.
 *  - AES process switches (WITH_AES=1): dsptch() calls fpu_aes_save() for
 *    the UDA of the process being switched out and switchto() calls
 *    fpu_aes_restore() for the UDA being switched in.  A UDA that has no
 *    saved state yet (new process) starts with fninit.
 * fnsave resets the FPU, so saving does fnsave followed by frstor.
 */

int port386_fpu_present;

static inline void fpu_save_area(void *area)
{
    __asm__ volatile ("fnsave %0\n\tfrstor %0" : "=m"(*(char (*)[108])area) : : "memory");
}

static inline void fpu_restore_area(const void *area)
{
    __asm__ volatile ("frstor %0" : : "m"(*(const char (*)[108])area) : "memory");
}

static inline void fpu_clean(void)
{
    __asm__ volatile ("fninit" ::: "memory");
}

void fpu_init(void)
{
    ULONG cr0;
    volatile UWORD sw = 0x5A5A, cw = 0x5A5A;
    int present;

    /* x87 instructions must not trap during the probe: clear EM and TS */
    __asm__ volatile ("movl %%cr0, %0" : "=r"(cr0));
    cr0 &= ~0x0cUL;
    __asm__ volatile ("movl %0, %%cr0" : : "r"(cr0) : "memory");

    /* Without an x87 the stores do not happen and the 0x5A5A markers stay. */
    __asm__ volatile ("fninit\n\tfnstsw %0" : "=m"(sw) : : "memory");
    present = (sw & 0xff) == 0;
    if (present) {
        __asm__ volatile ("fnstcw %0" : "=m"(cw) : : "memory");
        present = (cw & 0x103f) == 0x003f;
    }
    port386_fpu_present = present;

    __asm__ volatile ("movl %%cr0, %0" : "=r"(cr0));
    if (present) {
        cr0 |= 0x02UL;                  /* MP = 1 */
        cr0 &= ~0x0cUL;                 /* EM = 0, TS = 0 */
    } else {
        cr0 |= 0x04UL;                  /* EM = 1: ESC instructions raise #NM */
        cr0 &= ~0x0aUL;                 /* MP = 0, TS = 0 */
    }
    __asm__ volatile ("movl %0, %%cr0" : : "r"(cr0) : "memory");
}

/* parent starts child: remember the parent's x87 state, child gets a clean FPU */
void fpu_before_child(PD *parent)
{
    struct proc_save *s;
    if (!port386_fpu_present)
        return;
    if (parent) {
        s = save_for(parent);
        fpu_save_area(s->fpu);
        s->fpu_valid = 1;
    }
    fpu_clean();
}

/* run is the parent again (xterm set it); called from termuser() */
void fpu_on_terminate(void)
{
    struct proc_save *s;
    if (!port386_fpu_present)
        return;
    s = save_for(run);
    if (s->fpu_valid)
        fpu_restore_area(s->fpu);
    else
        fpu_clean();
}

#if WITH_AES
#define AES_FPU_SLOTS 64
static struct {
    void *uda;
    ULONG valid;
    UBYTE fpu[108] __attribute__((aligned(4)));
} aes_fpu[AES_FPU_SLOTS];

static int aes_fpu_slot(void *uda, int create)
{
    int i, free_i = -1;
    for (i = 0; i < AES_FPU_SLOTS; i++) {
        if (aes_fpu[i].uda == uda)
            return i;
        if (aes_fpu[i].uda == NULL && free_i < 0)
            free_i = i;
    }
    if (!create)
        return -1;
    if (free_i < 0)
        free_i = 0;
    aes_fpu[free_i].uda = uda;
    aes_fpu[free_i].valid = 0;
    return free_i;
}

void fpu_aes_save(void *uda)
{
    int i;
    if (!port386_fpu_present || !uda)
        return;
    i = aes_fpu_slot(uda, 1);
    fpu_save_area(aes_fpu[i].fpu);
    aes_fpu[i].valid = 1;
}

void fpu_aes_restore(void *uda)
{
    int i;
    if (!port386_fpu_present || !uda)
        return;
    i = aes_fpu_slot(uda, 0);
    if (i >= 0 && aes_fpu[i].valid)
        fpu_restore_area(aes_fpu[i].fpu);
    else
        fpu_clean();
}

/* psetup(): a (re)started AES process begins with a clean FPU */
void fpu_aes_new(void *pd)
{
    /* pd is an AES process descriptor (AESPD); its UDA pointer is at offset 8 */
    int i;
    void *uda;
    if (!port386_fpu_present || !pd)
        return;
    uda = *(void **)((char *)pd + 8);
    i = aes_fpu_slot(uda, 0);
    if (i >= 0)
        aes_fpu[i].valid = 0;
}
#endif /* WITH_AES */
