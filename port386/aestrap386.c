/*
 * aestrap386.c - install/remove the GEM entry on interrupt 0x33.
 */
#include "port386.h"

static struct idt_gate saved_gate33;

void set_aestrap(void)
{
    saved_gate33 = idt[0x33];
    set_user_gate(0x33, gem_int33);
}

void unset_aestrap(void)
{
    idt[0x33] = saved_gate33;
}

/*
 * retake(): reinstall the AES trap and the critical error handler.
 * The critical error part (Setexc(0x101, ...)) is a GEMDOS variable and
 * stays in the original retake(); here only the trap is reinstalled.
 */
void retake_trap386(void)
{
    set_user_gate(0x33, gem_int33);
}
