/* stddef.h - freestanding common definitions for GEMDOS 386. */
#ifndef _STDDEF_H
#define _STDDEF_H

typedef __SIZE_TYPE__    size_t;
typedef __PTRDIFF_TYPE__ ptrdiff_t;
typedef __WCHAR_TYPE__   wchar_t;
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
typedef long long        max_align_t __attribute__((__aligned__(__alignof__(long long))));
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#undef offsetof
#define offsetof(type, member) __builtin_offsetof(type, member)

#endif /* _STDDEF_H */
