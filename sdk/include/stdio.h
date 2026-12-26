/* stdio.h - freestanding standard I/O for GEMDOS 386, backed by GEMDOS handles.
 *
 * Text mode (default, "r", "w", "a") translates '\n' to "\r\n" on output
 * and "\r\n" to '\n' on input, and treats Ctrl-Z as end of file on input.
 * Binary mode ("rb", "wb", "ab", or 'b' anywhere in the mode) passes bytes
 * unchanged.  stdin, stdout and stderr are text streams on GEMDOS handles
 * 0, 1 and 2, so they follow EmuCON2 redirection (<, >).
 */
#ifndef _STDIO_H
#define _STDIO_H

#include <stddef.h>
#include <stdarg.h>

#define EOF        (-1)
#define BUFSIZ     1024
#define FILENAME_MAX 128
#define FOPEN_MAX  32
#define L_tmpnam   32
#define TMP_MAX    1000

#define SEEK_SET   0
#define SEEK_CUR   1
#define SEEK_END   2

#define _IOFBF     0
#define _IOLBF     1
#define _IONBF     2

typedef long fpos_t;

typedef struct _FILE FILE;

extern FILE *const stdin;
extern FILE *const stdout;
extern FILE *const stderr;

FILE  *fopen(const char *path, const char *mode);
FILE  *freopen(const char *path, const char *mode, FILE *f);
FILE  *fdopen(int fd, const char *mode);
int    fclose(FILE *f);
int    fflush(FILE *f);

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *f);
size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *f);

int    fseek(FILE *f, long offset, int whence);
long   ftell(FILE *f);
void   rewind(FILE *f);
int    fgetpos(FILE *f, fpos_t *pos);
int    fsetpos(FILE *f, const fpos_t *pos);

int    feof(FILE *f);
int    ferror(FILE *f);
void   clearerr(FILE *f);
int    fileno(FILE *f);
int    setvbuf(FILE *f, char *buf, int mode, size_t size);
void   setbuf(FILE *f, char *buf);

int    fgetc(FILE *f);
int    getc(FILE *f);
int    getchar(void);
int    ungetc(int c, FILE *f);
int    fputc(int c, FILE *f);
int    putc(int c, FILE *f);
int    putchar(int c);
char  *fgets(char *s, int n, FILE *f);
int    fputs(const char *s, FILE *f);
int    puts(const char *s);
char  *gets(char *s);          /* unsafe, provided for old TOS sources */

int    printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int    fprintf(FILE *f, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int    sprintf(char *s, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int    snprintf(char *s, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int    vprintf(const char *fmt, va_list ap);
int    vfprintf(FILE *f, const char *fmt, va_list ap);
int    vsprintf(char *s, const char *fmt, va_list ap);
int    vsnprintf(char *s, size_t n, const char *fmt, va_list ap);

int    scanf(const char *fmt, ...) __attribute__((format(scanf, 1, 2)));
int    fscanf(FILE *f, const char *fmt, ...) __attribute__((format(scanf, 2, 3)));
int    sscanf(const char *s, const char *fmt, ...) __attribute__((format(scanf, 2, 3)));
int    vscanf(const char *fmt, va_list ap);
int    vfscanf(FILE *f, const char *fmt, va_list ap);
int    vsscanf(const char *s, const char *fmt, va_list ap);

int    remove(const char *path);
int    rename(const char *oldpath, const char *newpath);
void   perror(const char *s);

FILE  *tmpfile(void);
char  *tmpnam(char *s);

#endif /* _STDIO_H */
