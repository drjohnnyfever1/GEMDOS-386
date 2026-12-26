/* dirent.h - POSIX-style directory reading over GEMDOS Fsfirst/Fsnext. */
#ifndef _DIRENT_H
#define _DIRENT_H

#include <osbind.h>

struct dirent {
    char          d_name[256];  /* 8.3 name, NUL terminated */
    unsigned char d_attrib;     /* GEMDOS attribute byte */
    long          d_size;       /* file size in bytes */
    unsigned short d_time;      /* GEMDOS time */
    unsigned short d_date;      /* GEMDOS date */
};

typedef struct _DIR {
    _DTA          dta;          /* private DTA holding the search state */
    struct dirent ent;
    char          pattern[256]; /* "path\\*.*" used to (re)start the search */
    short         first;        /* next readdir() must call Fsfirst */
    short         eof;
} DIR;

DIR           *opendir(const char *path);
struct dirent *readdir(DIR *dir);
int            closedir(DIR *dir);
void           rewinddir(DIR *dir);

#endif /* _DIRENT_H */
