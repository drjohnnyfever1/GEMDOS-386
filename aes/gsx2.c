/*
 * gsx2.c - VDI (GSX) bindings
 *
 * Copyright (C) 2014-2019 The EmuTOS development team
 *
 * Authors:
 *  VRI   Vincent Rivière
 *
 * This file is distributed under the GPL, version 2 or at your
 * option any later version.  See doc/license.txt for details.
 */

#include "emutos.h"
#include "gsx2.h"
#include "obdefs.h"
#include "gsxdefs.h"

VDIPB vdipb;

void gsx2(void)
{
    vdipb.contrl = contrl;

#ifdef PORT386
    {
        extern long trap2_gem(unsigned long opcode, void *pb);
        trap2_gem(0x73, &vdipb);     /* 386: int 0x33, eax = 115 (VDI) */
    }
#else

    __asm__ volatile
    (
        "move.l  %0,d1\n\t"
        "moveq   #0x73,d0\n\t"
        "trap    #2"
    :
    : "g"(&vdipb)
    : "d0", "d1", "d2", "a0", "a1", "a2", "memory", "cc"
    );
#endif
}
