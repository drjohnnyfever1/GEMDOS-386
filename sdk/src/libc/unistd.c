/* unistd.c - POSIX-style file, directory and status calls over GEMDOS. */
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <osbind.h>
#include <stdarg.h>

extern int _fileno_is_tty_default(int fd);

static int fail(long rc)
{
    errno = _gemdos_to_errno(rc);
    return -1;
}

int open(const char *path, int flags, ...)
{
    short h;
    int acc = flags & O_ACCMODE;

    if (flags & O_CREAT) {
        int exists = 0;
        _DTA dta, *old = Fgetdta();
        Fsetdta(&dta);
        if (Fsfirst(path, FA_RDONLY | FA_HIDDEN | FA_SYSTEM) == 0)
            exists = 1;
        Fsetdta(old);
        if (exists && (flags & O_EXCL)) {
            errno = EEXIST;
            return -1;
        }
        if (!exists || (flags & O_TRUNC)) {
            h = Fcreate(path, 0);
            if (h < 0)
                return fail(h);
            if (acc == O_RDONLY) {
                /* created; keep handle (GEMDOS Fcreate opens read/write) */
            }
            return h;
        }
    }
    h = Fopen(path, (short)acc);
    if (h < 0)
        return fail(h);
    if (flags & O_TRUNC) {
        /* GEMDOS has no truncate: recreate */
        Fclose(h);
        h = Fcreate(path, 0);
        if (h < 0)
            return fail(h);
        if (acc == O_RDONLY)
            ;
    }
    if (flags & O_APPEND)
        Fseek(0, h, 2);
    return h;
}

int creat(const char *path, int mode)
{
    (void)mode;
    return open(path, O_WRONLY | O_CREAT | O_TRUNC);
}

int close(int fd)
{
    short rc;
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    rc = Fclose((short)fd);
    if (rc < 0)
        return fail(rc);
    return 0;
}

ssize_t read(int fd, void *buf, size_t count)
{
    LONG n = Fread((short)fd, (LONG)count, buf);
    if (n < 0)
        return fail(n);
    return (ssize_t)n;
}

ssize_t write(int fd, const void *buf, size_t count)
{
    LONG n = Fwrite((short)fd, (LONG)count, buf);
    if (n < 0)
        return fail(n);
    return (ssize_t)n;
}

off_t lseek(int fd, off_t offset, int whence)
{
    LONG n = Fseek((LONG)offset, (short)fd, (short)whence);
    if (n < 0)
        return fail(n);
    return (off_t)n;
}

int unlink(const char *path)
{
    LONG rc = Fdelete(path);
    if (rc < 0)
        return fail(rc);
    return 0;
}

int remove(const char *path)
{
    LONG rc = Fdelete(path);
    if (rc < 0) {
        LONG rc2 = Ddelete(path);
        if (rc2 == 0)
            return 0;
        return fail(rc);
    }
    return 0;
}

int rmdir(const char *path)
{
    LONG rc = Ddelete(path);
    if (rc < 0)
        return fail(rc);
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    LONG rc;
    (void)mode;
    rc = Dcreate(path);
    if (rc < 0)
        return fail(rc);
    return 0;
}

int chdir(const char *path)
{
    LONG rc;
    if (path && path[0] && path[1] == ':') {
        int d = path[0];
        if (d >= 'a' && d <= 'z') d -= 'a' - 'A';
        Dsetdrv((short)(d - 'A'));
        path += 2;
        if (!*path)
            return 0;
    }
    rc = Dsetpath(path && *path ? path : "\\");
    if (rc < 0)
        return fail(rc);
    return 0;
}

char *getcwd(char *buf, size_t size)
{
    char tmp[128];
    int drv = Dgetdrv();
    size_t len;
    LONG rc = Dgetpath(tmp + 2, 0);
    if (rc < 0) {
        fail(rc);
        return NULL;
    }
    tmp[0] = (char)('A' + drv);
    tmp[1] = ':';
    if (tmp[2] == 0)
        strcpy(tmp + 2, "\\");
    len = strlen(tmp);
    if (!buf) {
        if (size == 0)
            size = len + 1;
        buf = (char *)malloc(size);
        if (!buf)
            return NULL;
    } else if (size < len + 1) {
        errno = ERANGE;
        return NULL;
    }
    strcpy(buf, tmp);
    return buf;
}

int isatty(int fd)
{
    /* GEMDOS standard handles 0..2 are the console unless redirected;
     * -1/-2/-3 are BIOS console/aux/printer handles. */
    if (fd >= 0 && fd <= 2)
        return 1;
    if (fd == -1)
        return 1;
    errno = ENOTTY;
    return 0;
}

static int fill_stat_from_dta(const _DTA *dta, struct stat *st)
{
    time_t t;
    memset(st, 0, sizeof(*st));
    st->st_attr = (unsigned char)dta->d_attrib;
    st->st_size = dta->d_length;
    if (dta->d_attrib & FA_SUBDIR) {
        st->st_mode = S_IFDIR | 0755;
        st->st_size = 0;
    } else {
        st->st_mode = S_IFREG | 0644;
        if (dta->d_attrib & FA_RDONLY)
            st->st_mode &= (mode_t)~0222;
    }
    st->st_nlink = 1;
    st->st_blksize = 1024;
    st->st_blocks = (st->st_size + 1023) / 1024;
    t = _gemdos_datetime_to_time(dta->d_date, dta->d_time);
    st->st_atime = st->st_mtime = st->st_ctime = t;
    return 0;
}

static const char *base_name(const char *p)
{
    const char *b = p, *s;
    for (s = p; *s; s++)
        if (*s == '\\' || *s == '/' || *s == ':')
            b = s + 1;
    return b;
}

int stat(const char *path, struct stat *st)
{
    _DTA dta, *old;
    LONG rc;
    const char *bn;
    size_t l = strlen(path);

    /* root directory of a drive, or "." */
    bn = base_name(path);
    if (!*bn || strcmp(bn, ".") == 0 || strcmp(bn, "..") == 0 ||
        (l && (path[l - 1] == '\\' || path[l - 1] == '/'))) {
        memset(st, 0, sizeof(*st));
        st->st_mode = S_IFDIR | 0755;
        st->st_attr = FA_SUBDIR;
        st->st_nlink = 1;
        return 0;
    }
    old = Fgetdta();
    Fsetdta(&dta);
    rc = Fsfirst(path, FA_RDONLY | FA_HIDDEN | FA_SYSTEM | FA_SUBDIR);
    Fsetdta(old);
    if (rc < 0)
        return fail(rc);
    return fill_stat_from_dta(&dta, st);
}

int fstat(int fd, struct stat *st)
{
    if (fd >= 0 && fd <= 2) {
        /* standard handles: report a character device unless we can tell */
        memset(st, 0, sizeof(*st));
        st->st_mode = S_IFCHR | 0666;
        st->st_nlink = 1;
        st->st_blksize = 1024;
        return 0;
    }
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }
    /* Regular file: size = distance from current position to end. */
    {
        LONG cur = Fseek(0, (short)fd, 1);
        LONG end;
        if (cur < 0)
            return fail(cur);
        end = Fseek(0, (short)fd, 2);
        Fseek(cur, (short)fd, 0);
        memset(st, 0, sizeof(*st));
        st->st_mode = S_IFREG | 0644;
        st->st_nlink = 1;
        st->st_size = end < 0 ? 0 : end;
        st->st_blksize = 1024;
        return 0;
    }
}

int access(const char *path, int mode)
{
    struct stat st;
    if (stat(path, &st) < 0)
        return -1;
    if ((mode & W_OK) && (st.st_attr & FA_RDONLY)) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

int chmod(const char *path, mode_t mode)
{
    short attr = Fattrib(path, 0, 0);
    LONG rc;
    if (attr < 0)
        return fail(attr);
    if (mode & S_IWUSR)
        attr &= (short)~FA_RDONLY;
    else
        attr |= FA_RDONLY;
    rc = Fattrib(path, 1, attr);
    if (rc < 0)
        return fail(rc);
    return 0;
}

int dup(int fd)
{
    short h = Fdup((short)fd);
    if (h < 0)
        return fail(h);
    return h;
}

int dup2(int fd, int fd2)
{
    short rc = Fforce((short)fd2, (short)fd);
    if (rc < 0)
        return fail(rc);
    return fd2;
}

int fsync(int fd) { (void)fd; return 0; }
pid_t getpid(void) { return 1; }
int chown(const char *path, uid_t o, gid_t g) { (void)path; (void)o; (void)g; return 0; }

unsigned int sleep(unsigned int seconds)
{
    clock_t start = clock();
    while ((clock_t)(clock() - start) < (clock_t)(seconds * CLOCKS_PER_SEC))
        ;
    return 0;
}
