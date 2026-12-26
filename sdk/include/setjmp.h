/* setjmp.h - i386 setjmp/longjmp for GEMDOS 386.
 * jmp_buf saves ebx, esi, edi, ebp, esp and the return address. */
#ifndef _SETJMP_H
#define _SETJMP_H

typedef long jmp_buf[8];
typedef long sigjmp_buf[8];

int  setjmp(jmp_buf env) __attribute__((returns_twice));
void longjmp(jmp_buf env, int val) __attribute__((noreturn));
int  _setjmp(jmp_buf env) __attribute__((returns_twice));
void _longjmp(jmp_buf env, int val) __attribute__((noreturn));
#define sigsetjmp(env, savemask) setjmp(env)
#define siglongjmp(env, val)     longjmp(env, val)

#endif /* _SETJMP_H */
