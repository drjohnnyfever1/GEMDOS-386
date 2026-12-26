/* portab.h - DRI / Alcyon / Pure C / Lattice C portable type header
 * for the GEMDOS 386 SDK. */
#ifndef _PORTAB_H
#define _PORTAB_H

#include <stddef.h>

/* osbind.h / tos.h define the same WORD..ULONG types; define them once. */
#ifndef _PORTAB_TYPES
#define _PORTAB_TYPES
#ifndef OSBIND_H
typedef signed char    BYTE;
typedef unsigned char  UBYTE;
typedef short          WORD;
typedef unsigned short UWORD;
typedef long           LONG;
typedef unsigned long  ULONG;
#else
typedef signed char    BYTE;
#endif
#endif

#ifndef _PORTAB_BOOLEAN
#define _PORTAB_BOOLEAN
typedef short          BOOLEAN;
#endif
#ifndef VOID
#define VOID void
#endif

/* storage classes */
#define REG     register
#define LOCAL   static
#define MLOCAL  static
#define EXTERN  extern
#define GLOBAL              /* global (default) storage */
#define DEFAULT int

/* Pure C / Turbo C calling-convention keyword. On i386 GCC the default
 * convention is already cdecl, so the keyword is simply ignored. */
#ifndef cdecl
#define cdecl
#endif

#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef NIL
#define NIL   (-1)
#endif
#ifndef EOF
#define EOF   (-1)
#endif
#define EOS     '\0'
#define SUCCESS 0
#define FAILURE (-1)

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef ABS
#define ABS(a)    ((a) < 0 ? -(a) : (a))
#endif

#endif /* _PORTAB_H */
