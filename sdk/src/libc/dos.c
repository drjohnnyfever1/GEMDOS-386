/* dos.c - Lattice C <dos.h> functions for GEMDOS 386. */
#include <dos.h>
#include <osbind.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>

int dfind(struct FILEINFO *info, const char *name, int attr)
{
    _DTA *old = Fgetdta();
    LONG rc;
    Fsetdta((_DTA *)info);
    rc = Fsfirst(name, (short)attr);
    Fsetdta(old);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

int dnext(struct FILEINFO *info)
{
    _DTA *old = Fgetdta();
    LONG rc;
    Fsetdta((_DTA *)info);
    rc = Fsnext();
    Fsetdta(old);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

int getcd(int drive, char *path)
{
    LONG rc = Dgetpath(path, (short)drive);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

int chgdir(const char *path)
{
    LONG rc = Dsetpath(path);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

int getdsk(void)
{
    return Dgetdrv();
}

int chgdsk(int drive)
{
    Dsetdrv((short)drive);
    return Dgetdrv();
}

int dsize(int drive, long *free_bytes, long *total_bytes)
{
    _DISKINFO di;
    long unit;
    LONG rc = Dfree(&di, (short)drive);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    unit = di.b_secsiz * di.b_clsiz;
    if (free_bytes)
        *free_bytes = di.b_free * unit;
    if (total_bytes)
        *total_bytes = di.b_total * unit;
    return 0;
}

/* ---------------- filename parsing ---------------- */

static int is_sep(char c)
{
    return c == '\\' || c == '/';
}

/* index just past the drive spec and past the last separator */
static void split_pos(const char *name, size_t *base, size_t *dot)
{
    size_t i, b = 0, d = 0;
    int have_dot = 0;
    if (name[0] && name[1] == ':')
        b = 2;
    for (i = b; name[i]; i++) {
        if (is_sep(name[i])) {
            b = i + 1;
            have_dot = 0;
        } else if (name[i] == '.') {
            d = i;
            have_dot = 1;
        }
    }
    *base = b;
    *dot = have_dot ? d : i;    /* if no dot, dot == end */
}

int stcgfn(char *node, const char *name)
{
    size_t base, dot, n;
    split_pos(name, &base, &dot);
    n = dot - base;             /* filename without extension */
    memcpy(node, name + base, n);
    node[n] = 0;
    return (int)n;
}

int stcgfe(char *ext, const char *name)
{
    size_t base, dot, n;
    split_pos(name, &base, &dot);
    if (!name[dot]) {
        ext[0] = 0;
        return 0;
    }
    n = strlen(name + dot + 1);
    memcpy(ext, name + dot + 1, n + 1);
    return (int)n;
}

int stcgfp(char *path, const char *name)
{
    size_t base, dot, start = 0, n;
    split_pos(name, &base, &dot);
    if (name[0] && name[1] == ':')
        start = 2;
    if (is_sep(name[start]))     /* skip the leading separator: "\AUTO\SUB" -> "AUTO\SUB" */
        start++;
    n = base > start ? base - start : 0;
    /* drop one trailing separator unless the path is the root "\\" */
    /* drop the trailing separator ("C:\README.TXT" -> "") */
    if (n > 0 && is_sep(name[start + n - 1]))
        n--;
    memcpy(path, name + start, n);
    path[n] = 0;
    return (int)n;
}

static size_t put(char *dst, size_t at, const char *s)
{
    while (s && *s)
        dst[at++] = *s++;
    return at;
}

int strmfn(char *name, const char *drive, const char *path, const char *node, const char *ext)
{
    size_t at = 0, plen;
    if (drive && *drive) {
        name[at++] = drive[0];
        name[at++] = ':';
    }
    if (path && *path) {
        if (at && !is_sep(path[0]) && path[0] != ':')
            name[at++] = '\\';     /* "C:" + "AUTO" -> "C:\AUTO" */
        at = put(name, at, path);
        plen = strlen(path);
        if (!is_sep(path[plen - 1]))
            name[at++] = '\\';
    } else if (at && node && *node) {
        name[at++] = '\\';
    }
    at = put(name, at, node);
    if (ext && *ext) {
        if (ext[0] != '.')
            name[at++] = '.';
        at = put(name, at, ext);
    }
    name[at] = 0;
    return (int)at;
}

int strmfp(char *name, const char *path, const char *node)
{
    size_t at = 0;
    if (path && *path) {
        size_t plen = strlen(path);
        at = put(name, at, path);
        if (!is_sep(path[plen - 1]) && path[plen - 1] != ':' && node && *node)
            name[at++] = '\\';
    }
    at = put(name, at, node);
    name[at] = 0;
    return (int)at;
}

int strsfn(const char *name, char *drive, char *path, char *node, char *ext)
{
    if (drive) {
        if (name[0] && name[1] == ':') {
            drive[0] = name[0];
            drive[1] = ':';
            drive[2] = 0;
        } else {
            drive[0] = 0;
        }
    }
    if (path)
        stcgfp(path, name);
    if (node)
        stcgfn(node, name);
    if (ext)
        stcgfe(ext, name);
    return (int)strlen(name);
}

/* ---------------- integer/string conversion ---------------- */

static int utoa_base(char *out, unsigned long v, int base, int neg)
{
    char tmp[34];
    int n = 0, i = 0;
    do {
        int d = (int)(v % (unsigned)base);
        tmp[n++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
        v /= (unsigned)base;
    } while (v);
    if (neg)
        out[i++] = '-';
    while (n)
        out[i++] = tmp[--n];
    out[i] = 0;
    return i;
}

int stci_d(char *out, int val)
{
    if (val < 0)
        return utoa_base(out, (unsigned long)(-(long)val), 10, 1);
    return utoa_base(out, (unsigned long)val, 10, 0);
}

int stcu_d(char *out, unsigned int val)
{
    return utoa_base(out, val, 10, 0);
}

int stci_h(char *out, int val)
{
    return utoa_base(out, (unsigned int)val, 16, 0);
}

int stcl_d(char *out, long val)
{
    if (val < 0)
        return utoa_base(out, (unsigned long)(-(val + 1)) + 1, 10, 1);
    return utoa_base(out, (unsigned long)val, 10, 0);
}

int stcl_h(char *out, long val)
{
    return utoa_base(out, (unsigned long)val, 16, 0);
}

static int parse_num(const char *in, int base, unsigned long *out, int *neg)
{
    const char *p = in;
    int n = 0;
    unsigned long v = 0;
    *neg = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == '-' || *p == '+') {
        *neg = (*p == '-');
        p++;
    }
    if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
        p += 2;
    for (;;) {
        int d;
        unsigned char c = (unsigned char)*p;
        if (c >= '0' && c <= '9')
            d = c - '0';
        else if (c >= 'a' && c <= 'f')
            d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            d = c - 'A' + 10;
        else
            break;
        if (d >= base)
            break;
        v = v * (unsigned)base + (unsigned)d;
        p++;
        n++;
    }
    *out = v;
    if (n == 0)
        return 0;
    return (int)(p - in);
}

int stcd_l(const char *in, long *val)
{
    unsigned long v;
    int neg, n = parse_num(in, 10, &v, &neg);
    *val = neg ? -(long)v : (long)v;
    return n;
}

int stch_l(const char *in, long *val)
{
    unsigned long v;
    int neg, n = parse_num(in, 16, &v, &neg);
    *val = neg ? -(long)v : (long)v;
    return n;
}

int stcd_i(const char *in, int *val)
{
    long v;
    int n = stcd_l(in, &v);
    *val = (int)v;
    return n;
}

int stch_i(const char *in, int *val)
{
    long v;
    int n = stch_l(in, &v);
    *val = (int)v;
    return n;
}
