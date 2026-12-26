/* libc_internal.h - private definitions shared by the GEMDOS 386 libc. */
#ifndef LIBC_INTERNAL_H
#define LIBC_INTERNAL_H

#include <stdio.h>

#define F_READ    0x0001
#define F_WRITE   0x0002
#define F_APPEND  0x0004
#define F_EOF     0x0008
#define F_ERR     0x0010
#define F_BIN     0x0020
#define F_MYBUF   0x0040
#define F_STRING  0x0080
#define F_CONS    0x0100
#define F_NBF     0x0200
#define F_LBF     0x0400
#define F_STD     0x0800
#define F_DIRTY   0x1000
#define F_NOBUF   0x2000
#define F_TEXTEND 0x4000

struct _FILE {
    short fd;
    unsigned short flags;
    unsigned char *buf;
    int bufsize;
    int pos;
    int cnt;
    int ungot;
    int rawpush;
    int last_out;
    int str_len;
    int str_pos;
    char *str;
    struct _FILE *next;
};

void _string_file_init_out(FILE *f, char *s, int n);
void _string_file_init_in(FILE *f, const char *s);
int  _string_file_finish(FILE *f);
void _stdio_init(void);
void _stdio_cleanup(void);

#endif
