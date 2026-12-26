/* stdlib.h - freestanding standard library for GEMDOS 386.
 * malloc()/free() sub-allocate from 64 KB+ arenas obtained with GEMDOS
 * Malloc(), so many small allocations do not exhaust the GEMDOS MD table. */
#ifndef _STDLIB_H
#define _STDLIB_H

#include <stddef.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     32767
#define MB_CUR_MAX   1

typedef struct { int quot; int rem; } div_t;
typedef struct { long quot; long rem; } ldiv_t;
typedef struct { long long quot; long long rem; } lldiv_t;

void  *malloc(size_t size);
void  *calloc(size_t nmemb, size_t size);
void  *realloc(void *ptr, size_t size);
void   free(void *ptr);
void   _malloc_stats_arenas(unsigned long *arenas, unsigned long *bytes_from_gemdos); /* debug */

void   exit(int status) __attribute__((noreturn));
void   _exit(int status) __attribute__((noreturn));
void   _Exit(int status) __attribute__((noreturn));
int    atexit(void (*func)(void));
void   abort(void) __attribute__((noreturn));

double     strtod(const char *s, char **end);
float      strtof(const char *s, char **end);
double     atof(const char *s);
int        atoi(const char *s);
long       atol(const char *s);
long long  atoll(const char *s);
long       strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
long long  strtoll(const char *s, char **end, int base);
unsigned long long strtoull(const char *s, char **end, int base);

int        abs(int x);
long       labs(long x);
long long  llabs(long long x);
div_t      div(int numer, int denom);
ldiv_t     ldiv(long numer, long denom);
lldiv_t    lldiv(long long numer, long long denom);

int        rand(void);
void       srand(unsigned int seed);

void       qsort(void *base, size_t nmemb, size_t size,
                 int (*cmp)(const void *, const void *));
void      *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
                   int (*cmp)(const void *, const void *));

extern char **environ;          /* NULL-terminated "KEY=VALUE" list */
extern char **_envp;            /* same pointer */
char  *getenv(const char *name);
int    putenv(char *str);
int    setenv(const char *name, const char *value, int overwrite);
int    unsetenv(const char *name);
int    system(const char *command);

char  *itoa(int value, char *str, int base);   /* TOS/Pure C extension */
char  *ltoa(long value, char *str, int base);
char  *ultoa(unsigned long value, char *str, int base);

#endif /* _STDLIB_H */
