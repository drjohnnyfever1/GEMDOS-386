/* dirent.c - opendir/readdir/closedir/rewinddir over GEMDOS. */
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>

#define SEARCH_ATTR (FA_RDONLY | FA_HIDDEN | FA_SYSTEM | FA_SUBDIR)

/* Build the Fsfirst pattern for a directory path:
 *   ""        -> "*.*"
 *   "."       -> "*.*"
 *   "C:"      -> "C:*.*"
 *   "C:\\"    -> "C:\\*.*"
 *   "C:\\AUTO" -> "C:\\AUTO\\*.*"
 *   "AUTO/"   -> "AUTO\\*.*"  */
static int make_pattern(const char *path, char *out, size_t size)
{
    size_t n = strlen(path);
    size_t i;
    if (n + 5 >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (n == 0 || (n == 1 && path[0] == '.')) {
        strcpy(out, "*.*");
        return 0;
    }
    strcpy(out, path);
    for (i = 0; i < n; i++)
        if (out[i] == '/')
            out[i] = '\\';
    if (out[n - 1] == '\\' || out[n - 1] == ':')
        strcat(out, "*.*");
    else
        strcat(out, "\\*.*");
    return 0;
}

DIR *opendir(const char *path)
{
    DIR *d;
    struct stat st;
    if (!path) {
        errno = EINVAL;
        return NULL;
    }
    /* the directory must exist; reject a path that names a file */
    if (*path && strcmp(path, ".") != 0) {
        if (stat(path, &st) < 0)
            return NULL;        /* errno set by stat() */
        if (!S_ISDIR(st.st_mode)) {
            errno = ENOTDIR;
            return NULL;
        }
    }
    d = (DIR *)malloc(sizeof(DIR));
    if (!d) {
        errno = ENOMEM;
        return NULL;
    }
    if (make_pattern(path, d->pattern, sizeof d->pattern) < 0) {
        free(d);
        return NULL;
    }
    d->first = 1;
    d->eof = 0;
    return d;
}

struct dirent *readdir(DIR *d)
{
    _DTA *old;
    LONG rc;
    if (!d) {
        errno = EBADF;
        return NULL;
    }
    if (d->eof)
        return NULL;
    old = Fgetdta();
    Fsetdta(&d->dta);
    if (d->first) {
        rc = Fsfirst(d->pattern, SEARCH_ATTR);
        d->first = 0;
    } else {
        rc = Fsnext();
    }
    Fsetdta(old);
    if (rc < 0) {
        d->eof = 1;
        return NULL;
    }
    memset(&d->ent, 0, sizeof d->ent);
    strncpy(d->ent.d_name, d->dta.d_fname, sizeof d->ent.d_name - 1);
    d->ent.d_attrib = (unsigned char)d->dta.d_attrib;
    d->ent.d_size = d->dta.d_length;
    d->ent.d_time = d->dta.d_time;
    d->ent.d_date = d->dta.d_date;
    return &d->ent;
}

int closedir(DIR *d)
{
    if (!d) {
        errno = EBADF;
        return -1;
    }
    free(d);
    return 0;
}

void rewinddir(DIR *d)
{
    if (d) {
        d->first = 1;
        d->eof = 0;
    }
}
