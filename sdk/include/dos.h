/* dos.h - Lattice C / Pure C DOS-style header for the GEMDOS 386 SDK.
 *
 * Lattice C directory search (dfind/dnext), drive and directory helpers,
 * and the Lattice filename and string conversion routines. */
#ifndef _DOS_H
#define _DOS_H

#include <stddef.h>

#ifndef cdecl
#define cdecl
#endif

#ifndef FA_RDONLY
#define FA_RDONLY 0x01
#define FA_HIDDEN 0x02
#define FA_SYSTEM 0x04
#endif
#ifndef FA_LABEL
#define FA_LABEL  0x08
#define FA_DIREC  0x10
#define FA_ARCH   0x20
#endif

/* Lattice C directory entry: same layout as the GEMDOS _DTA. */
struct FILEINFO {
    char           reserved[21];
    unsigned char  attr;
    unsigned short time;
    unsigned short date;
    long           size;
    char           name[14];
};

int  dfind(struct FILEINFO *info, const char *name, int attr);
int  dnext(struct FILEINFO *info);

int  getcd(int drive, char *path);
int  chgdir(const char *path);
int  getdsk(void);
int  chgdsk(int drive);
int  dsize(int drive, long *free_bytes, long *total_bytes);

/* filename parsing and building; each returns the length of the string
 * written to its first output argument */
int  stcgfn(char *node, const char *name);
int  stcgfe(char *ext, const char *name);
int  stcgfp(char *path, const char *name);
int  strmfn(char *name, const char *drive, const char *path, const char *node, const char *ext);
int  strmfp(char *name, const char *path, const char *node);
int  strsfn(const char *name, char *drive, char *path, char *node, char *ext);

/* integer <-> string conversion; return the number of characters written
 * or consumed */
int  stci_d(char *out, int val);
int  stcu_d(char *out, unsigned int val);
int  stci_h(char *out, int val);
int  stcl_d(char *out, long val);
int  stcl_h(char *out, long val);
int  stcd_i(const char *in, int *val);
int  stch_i(const char *in, int *val);
int  stcd_l(const char *in, long *val);
int  stch_l(const char *in, long *val);

#endif /* _DOS_H */
