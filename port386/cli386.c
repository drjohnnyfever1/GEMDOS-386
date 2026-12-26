/*
 * cli386.c - 386 replacements for the Line-A queries in cli/cmdasm.S.
 *
 * getwh() returns v_cel_mx in the high word and v_cel_my in the low word
 * (screen columns/rows minus 1); getht() returns the character cell height.
 */
#include "port386.h"

extern UWORD v_cel_mx, v_cel_my, v_cel_ht;

ULONG getwh(void)
{
    return ((ULONG)v_cel_mx << 16) | v_cel_my;
}

WORD getht(void)
{
    return v_cel_ht;
}
