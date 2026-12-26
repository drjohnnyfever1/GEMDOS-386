/* fcntl.h - open() flags for the GEMDOS 386 libc. */
#ifndef _FCNTL_H
#define _FCNTL_H

#define O_RDONLY    0x0000
#define O_WRONLY    0x0001
#define O_RDWR      0x0002
#define O_ACCMODE   0x0003
#define O_APPEND    0x0008
#define O_CREAT     0x0200
#define O_TRUNC     0x0400
#define O_EXCL      0x0800
#define O_BINARY    0x1000   /* accepted, files are always binary at this level */
#define O_TEXT      0x2000   /* accepted, no translation at this level */

int open(const char *path, int flags, ...);
int creat(const char *path, int mode);

#endif /* _FCNTL_H */
