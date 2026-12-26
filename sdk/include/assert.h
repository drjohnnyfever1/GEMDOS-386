/* assert.h - assertion macro for GEMDOS 386. */
#undef assert

#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
#define assert(expr) ((expr) ? (void)0 : __assert_fail(#expr, __FILE__, __LINE__, __func__))
#endif

#ifndef _ASSERT_H_DECLARED
#define _ASSERT_H_DECLARED
void __assert_fail(const char *expr, const char *file, int line, const char *func);
#endif
