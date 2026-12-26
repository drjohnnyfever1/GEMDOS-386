/* gemdos386.inc - constants and macros for GEMDOS 386 assembly programs.
 *
 * Use it from a preprocessed .S file:
 *     #include <gemdos386.inc>
 * or from a plain .s file (assembled with -I$(SDK)/include):
 *     .include "gemdos386.inc"
 *
 * The file only uses GNU as directives (.equ, .macro), so it works both
 * when the C preprocessor reads it and when the assembler reads it.
 * Comments are written with slash-star, because a line that starts with
 * '#' would be taken as a preprocessor directive in a .S file.
 *
 * ---------------------------------------------------------------------
 * Calling convention
 * ---------------------------------------------------------------------
 * GEMDOS (int 0x30), BIOS (int 0x31) and XBIOS (int 0x32) take their
 * arguments in a packed buffer on the caller's stack, laid out exactly
 * like the 68000 trap stack: a 16-bit function number first, then the
 * arguments, each a 16-bit word ('w') or a 32-bit long/pointer ('l').
 * The stack pointer at the interrupt must point at the function number.
 *
 * So the arguments are pushed last-to-first, each with the width of its
 * slot, and the function number is pushed last:
 *
 *     pushl   $msg            | argument (long)
 *     pushw   $0x09           | Cconws
 *     int     $0x30
 *     addl    $6, %esp        | remove the 6-byte buffer
 *
 * The result comes back in %eax.  All other general registers are
 * preserved by the kernel.  The caller removes the buffer afterwards.
 *
 * GEM (AES/VDI) is different: int 0x33, selector in %eax (200 = AES,
 * 115 = VDI), parameter block pointer in %edx, result in %eax.
 *
 * ---------------------------------------------------------------------
 * Program start
 * ---------------------------------------------------------------------
 * A loaded .PRG starts at the first byte of its text, in ring 3.  The
 * entry code must therefore be the very first thing in the text.  Put it
 * in the section .text._start, which tools/prg.ld places first:
 *
 *     .section .text._start,"ax",@progbits
 *     .globl _start
 * _start:
 *     movl    4(%esp), %ebx       | basepage pointer (as 4(sp) on the 68000)
 *
 * At entry (%esp) is a dummy return address (0) and 4(%esp) is the
 * basepage.  The stack is at the top of the TPA, so a program that wants
 * to release unused memory with Mshrink must move %esp down into the
 * memory it keeps (see examples/asmhello).
 */

/* ---------------- trap vectors ---------------- */
        .equ    INT_GEMDOS, 0x30
        .equ    INT_BIOS,   0x31
        .equ    INT_XBIOS,  0x32
        .equ    INT_GEM,    0x33

/* ---------------- basepage (PD) offsets, 256-byte structure ---------- */
        .equ    P_LOWTPA, 0x00      /* start of the TPA (= basepage) */
        .equ    P_HITPA,  0x04      /* end of the TPA + 1 */
        .equ    P_TBASE,  0x08      /* text */
        .equ    P_TLEN,   0x0c
        .equ    P_DBASE,  0x10      /* data */
        .equ    P_DLEN,   0x14
        .equ    P_BBASE,  0x18      /* bss */
        .equ    P_BLEN,   0x1c
        .equ    P_DTA,    0x20
        .equ    P_PARENT, 0x24
        .equ    P_FLAGS,  0x28
        .equ    P_ENV,    0x2c      /* environment strings */
        .equ    P_CMDLIN, 0x80      /* command tail: length byte, then text */

/* ---------------- GEMDOS function numbers (int 0x30) ---------------- */
        .equ    GEMDOS_PTERM0,   0x00
        .equ    GEMDOS_CCONIN,   0x01
        .equ    GEMDOS_CCONOUT,  0x02
        .equ    GEMDOS_CAUXIN,   0x03
        .equ    GEMDOS_CAUXOUT,  0x04
        .equ    GEMDOS_CPRNOUT,  0x05
        .equ    GEMDOS_CRAWIO,   0x06
        .equ    GEMDOS_CRAWCIN,  0x07
        .equ    GEMDOS_CNECIN,   0x08
        .equ    GEMDOS_CCONWS,   0x09
        .equ    GEMDOS_CCONRS,   0x0a
        .equ    GEMDOS_CCONIS,   0x0b
        .equ    GEMDOS_DSETDRV,  0x0e
        .equ    GEMDOS_CCONOS,   0x10
        .equ    GEMDOS_CPRINOS,  0x11
        .equ    GEMDOS_CAUXIS,   0x12
        .equ    GEMDOS_CAUXOS,   0x13
        .equ    GEMDOS_DGETDRV,  0x19
        .equ    GEMDOS_FSETDTA,  0x1a
        .equ    GEMDOS_SUPER,    0x20
        .equ    GEMDOS_TGETDATE, 0x2a
        .equ    GEMDOS_TSETDATE, 0x2b
        .equ    GEMDOS_TGETTIME, 0x2c
        .equ    GEMDOS_TSETTIME, 0x2d
        .equ    GEMDOS_FGETDTA,  0x2f
        .equ    GEMDOS_SVERSION, 0x30
        .equ    GEMDOS_PTERMRES, 0x31
        .equ    GEMDOS_DFREE,    0x36
        .equ    GEMDOS_DCREATE,  0x39
        .equ    GEMDOS_DDELETE,  0x3a
        .equ    GEMDOS_DSETPATH, 0x3b
        .equ    GEMDOS_FCREATE,  0x3c
        .equ    GEMDOS_FOPEN,    0x3d
        .equ    GEMDOS_FCLOSE,   0x3e
        .equ    GEMDOS_FREAD,    0x3f
        .equ    GEMDOS_FWRITE,   0x40
        .equ    GEMDOS_FDELETE,  0x41
        .equ    GEMDOS_FSEEK,    0x42
        .equ    GEMDOS_FATTRIB,  0x43
        .equ    GEMDOS_MXALLOC,  0x44
        .equ    GEMDOS_FDUP,     0x45
        .equ    GEMDOS_FFORCE,   0x46
        .equ    GEMDOS_DGETPATH, 0x47
        .equ    GEMDOS_MALLOC,   0x48
        .equ    GEMDOS_MFREE,    0x49
        .equ    GEMDOS_MSHRINK,  0x4a
        .equ    GEMDOS_PEXEC,    0x4b
        .equ    GEMDOS_PTERM,    0x4c
        .equ    GEMDOS_FSFIRST,  0x4e
        .equ    GEMDOS_FSNEXT,   0x4f
        .equ    GEMDOS_FRENAME,  0x56
        .equ    GEMDOS_FDATIME,  0x57

/* ---------------- BIOS function numbers (int 0x31) ---------------- */
        .equ    BIOS_GETMPB,   0x00
        .equ    BIOS_BCONSTAT, 0x01
        .equ    BIOS_BCONIN,   0x02
        .equ    BIOS_BCONOUT,  0x03
        .equ    BIOS_RWABS,    0x04
        .equ    BIOS_SETEXC,   0x05
        .equ    BIOS_TICKCAL,  0x06
        .equ    BIOS_GETBPB,   0x07
        .equ    BIOS_BCOSTAT,  0x08
        .equ    BIOS_MEDIACH,  0x09
        .equ    BIOS_DRVMAP,   0x0a
        .equ    BIOS_KBSHIFT,  0x0b

        .equ    DEV_PRINTER, 0
        .equ    DEV_AUX,     1
        .equ    DEV_CONSOLE, 2
        .equ    DEV_MIDI,    3
        .equ    DEV_IKBD,    4
        .equ    DEV_RAW,     5

/* ---------------- XBIOS function numbers (int 0x32) ---------------- */
        .equ    XBIOS_INITMOUS,  0x00
        .equ    XBIOS_PHYSBASE,  0x02
        .equ    XBIOS_LOGBASE,   0x03
        .equ    XBIOS_GETREZ,    0x04
        .equ    XBIOS_SETSCREEN, 0x05
        .equ    XBIOS_SETPALETTE,0x06
        .equ    XBIOS_SETCOLOR,  0x07
        .equ    XBIOS_RANDOM,    0x11
        .equ    XBIOS_GETTIME,   0x17
        .equ    XBIOS_SETTIME,   0x16
        .equ    XBIOS_KBDVBASE,  0x22
        .equ    XBIOS_VSYNC,     0x25
        .equ    XBIOS_SUPEXEC,   0x26

/* ---------------- GEM selectors (int 0x33, in %eax) ---------------- */
        .equ    GEM_PTERM0, 0
        .equ    GEM_AES,    200
        .equ    GEM_VDI,    115

/* ---------------- file modes and Pexec modes ---------------- */
        .equ    FO_READ,  0
        .equ    FO_WRITE, 1
        .equ    FO_RW,    2
        .equ    PE_LOADGO, 0
        .equ    PE_LOAD,   3
        .equ    PE_GO,     4

/* =====================================================================
 * Generic calls.
 *
 * Push the arguments yourself, last first, with pushw for a word slot
 * and pushl for a long slot, then use one of these.  The number after
 * the trap name is the size of the arguments in bytes (not counting the
 * function word).  Example, Fopen("A.TXT", 0):
 *
 *     pushw   $FO_READ
 *     pushl   $fname
 *     GEMDOS_CALL $GEMDOS_FOPEN, 6
 * ===================================================================== */

        .macro  GEMDOS_CALL fn, argbytes
        pushw   \fn
        int     $INT_GEMDOS
        addl    $(\argbytes + 2), %esp
        .endm

        .macro  BIOS_CALL fn, argbytes
        pushw   \fn
        int     $INT_BIOS
        addl    $(\argbytes + 2), %esp
        .endm

        .macro  XBIOS_CALL fn, argbytes
        pushw   \fn
        int     $INT_XBIOS
        addl    $(\argbytes + 2), %esp
        .endm

/* GEM: selector in a register or immediate, parameter block pointer. */
        .macro  GEM_CALL selector, pb
        movl    \pb, %edx
        movl    \selector, %eax
        int     $INT_GEM
        .endm

/* =====================================================================
 * Named GEMDOS calls.  Operands are written as assembler operands:
 * an immediate is $value, a register is %eax, memory is symbol or
 * 4(%ebx).  Operands that contain a comma must be wrapped in parentheses.
 * ===================================================================== */

        /* no arguments */
        .macro  Pterm0
        pushw   $GEMDOS_PTERM0
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Cconin
        pushw   $GEMDOS_CCONIN
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Crawcin
        pushw   $GEMDOS_CRAWCIN
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Cnecin
        pushw   $GEMDOS_CNECIN
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Cconis
        pushw   $GEMDOS_CCONIS
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Dgetdrv
        pushw   $GEMDOS_DGETDRV
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Sversion
        pushw   $GEMDOS_SVERSION
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Tgetdate
        pushw   $GEMDOS_TGETDATE
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Tgettime
        pushw   $GEMDOS_TGETTIME
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Fgetdta
        pushw   $GEMDOS_FGETDTA
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        .macro  Fsnext
        pushw   $GEMDOS_FSNEXT
        int     $INT_GEMDOS
        addl    $2, %esp
        .endm

        /* one word argument */
        .macro  Cconout c
        pushw   \c
        pushw   $GEMDOS_CCONOUT
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Cauxout c
        pushw   \c
        pushw   $GEMDOS_CAUXOUT
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Cprnout c
        pushw   \c
        pushw   $GEMDOS_CPRNOUT
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Crawio c
        pushw   \c
        pushw   $GEMDOS_CRAWIO
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Dsetdrv d
        pushw   \d
        pushw   $GEMDOS_DSETDRV
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Pterm rc
        pushw   \rc
        pushw   $GEMDOS_PTERM
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        .macro  Fclose h
        pushw   \h
        pushw   $GEMDOS_FCLOSE
        int     $INT_GEMDOS
        addl    $4, %esp
        .endm

        /* one long argument */
        .macro  Cconws s
        pushl   \s
        pushw   $GEMDOS_CCONWS
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Cconrs buf
        pushl   \buf
        pushw   $GEMDOS_CCONRS
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Fsetdta dta
        pushl   \dta
        pushw   $GEMDOS_FSETDTA
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Super stk
        pushl   \stk
        pushw   $GEMDOS_SUPER
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Malloc amt
        pushl   \amt
        pushw   $GEMDOS_MALLOC
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Mfree blk
        pushl   \blk
        pushw   $GEMDOS_MFREE
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Fdelete name
        pushl   \name
        pushw   $GEMDOS_FDELETE
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        .macro  Dsetpath path
        pushl   \path
        pushw   $GEMDOS_DSETPATH
        int     $INT_GEMDOS
        addl    $6, %esp
        .endm

        /* long + word */
        .macro  Fopen name, mode
        pushw   \mode
        pushl   \name
        pushw   $GEMDOS_FOPEN
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        .macro  Fcreate name, attr
        pushw   \attr
        pushl   \name
        pushw   $GEMDOS_FCREATE
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        .macro  Fsfirst spec, attr
        pushw   \attr
        pushl   \spec
        pushw   $GEMDOS_FSFIRST
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        .macro  Dfree buf, drv
        pushw   \drv
        pushl   \buf
        pushw   $GEMDOS_DFREE
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        .macro  Mxalloc amt, mode
        pushw   \mode
        pushl   \amt
        pushw   $GEMDOS_MXALLOC
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        .macro  Dgetpath buf, drv
        pushw   \drv
        pushl   \buf
        pushw   $GEMDOS_DGETPATH
        int     $INT_GEMDOS
        addl    $8, %esp
        .endm

        /* word + long + long */
        .macro  Fread h, cnt, buf
        pushl   \buf
        pushl   \cnt
        pushw   \h
        pushw   $GEMDOS_FREAD
        int     $INT_GEMDOS
        addl    $12, %esp
        .endm

        .macro  Fwrite h, cnt, buf
        pushl   \buf
        pushl   \cnt
        pushw   \h
        pushw   $GEMDOS_FWRITE
        int     $INT_GEMDOS
        addl    $12, %esp
        .endm

        /* Mshrink(0, block, size): the leading word is the unused zero
         * that the 68000 binding passes. */
        .macro  Mshrink blk, siz
        pushl   \siz
        pushl   \blk
        pushw   $0
        pushw   $GEMDOS_MSHRINK
        int     $INT_GEMDOS
        addl    $12, %esp
        .endm

        .macro  Pexec mode, name, cmd, env
        pushl   \env
        pushl   \cmd
        pushl   \name
        pushw   \mode
        pushw   $GEMDOS_PEXEC
        int     $INT_GEMDOS
        addl    $16, %esp
        .endm

/* =====================================================================
 * Named BIOS calls
 * ===================================================================== */

        .macro  Bconstat dev
        pushw   \dev
        pushw   $BIOS_BCONSTAT
        int     $INT_BIOS
        addl    $4, %esp
        .endm

        .macro  Bconin dev
        pushw   \dev
        pushw   $BIOS_BCONIN
        int     $INT_BIOS
        addl    $4, %esp
        .endm

        .macro  Bconout dev, c
        pushw   \c
        pushw   \dev
        pushw   $BIOS_BCONOUT
        int     $INT_BIOS
        addl    $6, %esp
        .endm

        .macro  Bcostat dev
        pushw   \dev
        pushw   $BIOS_BCOSTAT
        int     $INT_BIOS
        addl    $4, %esp
        .endm

        .macro  Kbshift mode
        pushw   \mode
        pushw   $BIOS_KBSHIFT
        int     $INT_BIOS
        addl    $4, %esp
        .endm

        .macro  Drvmap
        pushw   $BIOS_DRVMAP
        int     $INT_BIOS
        addl    $2, %esp
        .endm

        .macro  Tickcal
        pushw   $BIOS_TICKCAL
        int     $INT_BIOS
        addl    $2, %esp
        .endm

/* =====================================================================
 * Named XBIOS calls
 * ===================================================================== */

        .macro  Physbase
        pushw   $XBIOS_PHYSBASE
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Logbase
        pushw   $XBIOS_LOGBASE
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Getrez
        pushw   $XBIOS_GETREZ
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Vsync
        pushw   $XBIOS_VSYNC
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Gettime
        pushw   $XBIOS_GETTIME
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Random
        pushw   $XBIOS_RANDOM
        int     $INT_XBIOS
        addl    $2, %esp
        .endm

        .macro  Setcolor n, c
        pushw   \c
        pushw   \n
        pushw   $XBIOS_SETCOLOR
        int     $INT_XBIOS
        addl    $6, %esp
        .endm

        .macro  Supexec func
        pushl   \func
        pushw   $XBIOS_SUPEXEC
        int     $INT_XBIOS
        addl    $6, %esp
        .endm
