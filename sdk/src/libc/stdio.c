/* stdio.c - standard I/O for the GEMDOS 386 libc.
 *
 * Streams sit on GEMDOS handles.  Output is buffered (files: fully,
 * stdout: line buffered on the console, fully buffered when redirected;
 * stderr: unbuffered).  Input uses a read-ahead buffer.
 *
 * Text mode translation:
 *   output: '\n' is written as "\r\n"
 *   input:  "\r\n" is read as '\n' (a lone '\r' stays '\r'),
 *           Ctrl-Z (0x1A) ends a disk file.
 * Console input (text mode, console device) is read a line at a time
 * with GEMDOS Cconrs(), which gives line editing and echo.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <osbind.h>

#define F_READ    0x0001
#define F_WRITE   0x0002
#define F_APPEND  0x0004
#define F_EOF     0x0008
#define F_ERR     0x0010
#define F_BIN     0x0020
#define F_MYBUF   0x0040    /* buffer allocated by libc */
#define F_STRING  0x0080    /* sprintf/sscanf target */
#define F_CONS    0x0100    /* console input via Cconrs */
#define F_NBF     0x0200
#define F_LBF     0x0400
#define F_STD     0x0800    /* stdin/stdout/stderr: never close the handle */
#define F_DIRTY   0x1000    /* buffer holds unwritten output */
#define F_NOBUF   0x2000    /* buffering decided */
#define F_TEXTEND 0x4000    /* Ctrl-Z seen */

struct _FILE {
    short fd;
    unsigned short flags;
    unsigned char *buf;
    int bufsize;
    int pos;            /* next byte to read / next write position */
    int cnt;            /* valid bytes in read buffer */
    int ungot;          /* pushed-back translated character, or -1 */
    int rawpush;        /* pushed-back raw byte, or -1 */
    int last_out;       /* last translated output char (for ungetc) */
    int str_len;        /* string streams: capacity */
    int str_pos;
    char *str;
    struct _FILE *next;
};

static FILE f_stdin, f_stdout, f_stderr;
FILE *const stdin = &f_stdin;
FILE *const stdout = &f_stdout;
FILE *const stderr = &f_stderr;

static FILE *open_files;    /* list of fopen() streams */
static int stdio_ready;

static unsigned char buf_stdin[BUFSIZ];
static unsigned char buf_stdout[BUFSIZ];

/* console line input state */
static char con_line[258];
static int con_len, con_pos;
static int con_eof;

void _stdio_init(void)
{
    if (stdio_ready)
        return;
    stdio_ready = 1;
    memset(&f_stdin, 0, sizeof f_stdin);
    memset(&f_stdout, 0, sizeof f_stdout);
    memset(&f_stderr, 0, sizeof f_stderr);
    f_stdin.fd = 0;
    f_stdin.flags = F_READ | F_STD;
    f_stdin.buf = buf_stdin;
    f_stdin.bufsize = BUFSIZ;
    f_stdin.ungot = -1;
    f_stdin.rawpush = -1;
    f_stdout.fd = 1;
    f_stdout.flags = F_WRITE | F_STD | F_LBF;
    f_stdout.buf = buf_stdout;
    f_stdout.bufsize = BUFSIZ;
    f_stdout.ungot = -1;
    f_stdout.rawpush = -1;
    f_stderr.fd = 2;
    f_stderr.flags = F_WRITE | F_STD | F_NBF | F_NOBUF;
    f_stderr.ungot = -1;
    f_stderr.rawpush = -1;
}

static void ensure_init(void)
{
    if (!stdio_ready)
        _stdio_init();
}

/* Does handle h refer to a file (seekable) rather than a device? */
static int handle_is_file(short h)
{
    LONG cur, end;
    cur = Fseek(0, h, 1);
    if (cur < 0)
        return 0;
    end = Fseek(0, h, 2);
    Fseek(cur, h, 0);
    return end >= 0;
}

static int stdout_redirected(void)
{
    short d = Fdup(1);
    int r;
    if (d < 0)
        return 0;
    if (d < 6 && d == 1)
        return 0;
    r = handle_is_file(d);
    if (d != 1)
        Fclose(d);
    return r;
}

/* ---------------- raw handle I/O ---------------- */

static long con_read(char *buf, long count)
{
    long n = 0;
    if (con_eof)
        return 0;
    if (con_pos >= con_len) {
        unsigned char line[256];
        int len;
        line[0] = 253;
        line[1] = 0;
        Cconrs(line);
        len = line[1];
        Cconws("\r\n");
        if (len > 0 && line[2] == 0x1A) {
            con_eof = 1;
            return 0;
        }
        memcpy(con_line, line + 2, (size_t)len);
        con_line[len] = '\n';
        con_len = len + 1;
        con_pos = 0;
    }
    while (n < count && con_pos < con_len)
        buf[n++] = con_line[con_pos++];
    return n;
}

static long raw_read(FILE *f, void *buf, long count)
{
    if (f->flags & F_CONS)
        return con_read((char *)buf, count);
    return Fread(f->fd, count, buf);
}

static long raw_write(FILE *f, const void *buf, long count)
{
    return Fwrite(f->fd, count, buf);
}

/* ---------------- output ---------------- */

static int flush_out(FILE *f)
{
    int n;
    if (!(f->flags & F_DIRTY))
        return 0;
    n = f->pos;
    f->pos = 0;
    f->flags &= (unsigned short)~F_DIRTY;
    if (n == 0)
        return 0;
    if (f->flags & F_APPEND)
        Fseek(0, f->fd, 2);
    if (raw_write(f, f->buf, n) != n) {
        f->flags |= F_ERR;
        errno = EIO;
        return EOF;
    }
    return 0;
}

/* Drop buffered input, moving the handle back over unread raw bytes. */
static void drop_read_buf(FILE *f)
{
    if (f->cnt > 0) {
        int unread = f->cnt - f->pos;
        if (f->rawpush >= 0)
            unread++;
        if (unread > 0 && !(f->flags & F_CONS) && !(f->flags & F_STRING))
            Fseek(-(LONG)unread, f->fd, 1);
    }
    f->cnt = f->pos = 0;
    f->rawpush = -1;
}

int fflush(FILE *f)
{
    int rc = 0;
    ensure_init();
    if (!f) {
        FILE *p;
        if (fflush(stdout) == EOF) rc = EOF;
        if (fflush(stderr) == EOF) rc = EOF;
        for (p = open_files; p; p = p->next)
            if (fflush(p) == EOF) rc = EOF;
        return rc;
    }
    if (f->flags & F_STRING)
        return 0;
    return flush_out(f);
}

static int put_raw(FILE *f, unsigned char c)
{
    if (f->flags & F_STRING) {
        if (f->str_pos < f->str_len - 1)
            f->str[f->str_pos] = (char)c;
        f->str_pos++;
        return c;
    }
    if ((f->flags & F_NBF) || !f->buf) {
        if (f->flags & F_APPEND)
            Fseek(0, f->fd, 2);
        if (raw_write(f, &c, 1) != 1) {
            f->flags |= F_ERR;
            return EOF;
        }
        return c;
    }
    if (!(f->flags & F_DIRTY)) {
        drop_read_buf(f);
        f->pos = 0;
        f->flags |= F_DIRTY;
    }
    f->buf[f->pos++] = c;
    if (f->pos >= f->bufsize)
        return flush_out(f) == EOF ? EOF : c;
    return c;
}

static void setup_buffer(FILE *f)
{
    if (f->flags & (F_NOBUF | F_STRING))
        return;
    f->flags |= F_NOBUF;
    if (f->flags & F_STD) {
        if (f == stdout && stdout_redirected())
            f->flags &= (unsigned short)~F_LBF;
        if (f == stdin && !(f->flags & F_BIN)) {
            short d = Fdup(0);
            int isfile = 0;
            if (d >= 0) {
                isfile = handle_is_file(d);
                if (d != 0)
                    Fclose(d);
            }
            if (!isfile)
                f->flags |= F_CONS;
        }
        return;
    }
    if (!f->buf) {
        f->buf = (unsigned char *)malloc(BUFSIZ);
        if (f->buf) {
            f->bufsize = BUFSIZ;
            f->flags |= F_MYBUF;
        } else {
            f->flags |= F_NBF;
        }
    }
}

int fputc(int c, FILE *f)
{
    unsigned char ch = (unsigned char)c;
    ensure_init();
    if (!(f->flags & F_WRITE)) {
        f->flags |= F_ERR;
        errno = EBADF;
        return EOF;
    }
    setup_buffer(f);
    if (!(f->flags & F_BIN) && ch == '\n') {
        if (put_raw(f, '\r') == EOF)
            return EOF;
    }
    if (put_raw(f, ch) == EOF)
        return EOF;
    f->last_out = ch;
    if ((f->flags & F_LBF) && ch == '\n')
        if (flush_out(f) == EOF)
            return EOF;
    return ch;
}

int putc(int c, FILE *f) { return fputc(c, f); }
int putchar(int c) { return fputc(c, stdout); }

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *f)
{
    const unsigned char *p = (const unsigned char *)ptr;
    size_t total = size * nmemb, i;
    if (size == 0 || nmemb == 0)
        return 0;
    for (i = 0; i < total; i++)
        if (fputc(p[i], f) == EOF)
            return i / size;
    return nmemb;
}

int fputs(const char *s, FILE *f)
{
    while (*s)
        if (fputc((unsigned char)*s++, f) == EOF)
            return EOF;
    return 0;
}

int puts(const char *s)
{
    if (fputs(s, stdout) == EOF)
        return EOF;
    return fputc('\n', stdout) == EOF ? EOF : 0;
}

/* ---------------- input ---------------- */

static int raw_getc(FILE *f)
{
    long n;
    if (f->rawpush >= 0) {
        int c = f->rawpush;
        f->rawpush = -1;
        return c;
    }
    if (f->flags & F_STRING) {
        unsigned char c = (unsigned char)f->str[f->str_pos];
        if (c == 0)
            return EOF;
        f->str_pos++;
        return c;
    }
    if (f->pos < f->cnt)
        return f->buf[f->pos++];
    if (f->flags & F_DIRTY)
        flush_out(f);
    setup_buffer(f);
    if (f->buf && !(f->flags & F_NBF)) {
        n = raw_read(f, f->buf, f->bufsize);
    } else {
        unsigned char tmp;
        n = raw_read(f, &tmp, 1);
        if (n > 0) {
            if (!f->buf) {
                f->rawpush = -1;
                /* use a tiny static? store in a per-file byte: reuse buf if any */
                f->cnt = 0;
                f->pos = 0;
                return tmp;
            }
            f->buf[0] = tmp;
        }
    }
    if (n < 0) {
        f->flags |= F_ERR;
        errno = _gemdos_to_errno(n);
        return EOF;
    }
    if (n == 0) {
        f->flags |= F_EOF;
        return EOF;
    }
    f->cnt = (int)n;
    f->pos = 1;
    return f->buf[0];
}

int fgetc(FILE *f)
{
    int c;
    ensure_init();
    if (!(f->flags & F_READ)) {
        f->flags |= F_ERR;
        errno = EBADF;
        return EOF;
    }
    if (f->ungot >= 0) {
        c = f->ungot;
        f->ungot = -1;
        return c;
    }
    if (f->flags & F_TEXTEND) {
        f->flags |= F_EOF;
        return EOF;
    }
    c = raw_getc(f);
    if (c == EOF)
        return EOF;
    if (!(f->flags & F_BIN)) {
        if (c == '\r') {
            int d = raw_getc(f);
            if (d == '\n')
                return '\n';
            if (d != EOF)
                f->rawpush = d;
            return '\r';
        }
        if (c == 0x1A && !(f->flags & F_CONS) && !(f->flags & F_STRING)) {
            f->flags |= F_EOF | F_TEXTEND;
            return EOF;
        }
    }
    return c;
}

int getc(FILE *f) { return fgetc(f); }
int getchar(void) { return fgetc(stdin); }

int ungetc(int c, FILE *f)
{
    if (c == EOF)
        return EOF;
    f->ungot = (unsigned char)c;
    f->flags &= (unsigned short)~(F_EOF | F_TEXTEND);
    return (unsigned char)c;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *f)
{
    unsigned char *p = (unsigned char *)ptr;
    size_t total = size * nmemb, i;
    if (size == 0 || nmemb == 0)
        return 0;
    for (i = 0; i < total; i++) {
        int c = fgetc(f);
        if (c == EOF)
            break;
        p[i] = (unsigned char)c;
    }
    return i / size;
}

char *fgets(char *s, int n, FILE *f)
{
    int i = 0, c;
    if (n <= 0)
        return NULL;
    while (i < n - 1) {
        c = fgetc(f);
        if (c == EOF)
            break;
        s[i++] = (char)c;
        if (c == '\n')
            break;
    }
    if (i == 0)
        return NULL;
    s[i] = 0;
    return s;
}

char *gets(char *s)
{
    int i = 0, c;
    for (;;) {
        c = fgetc(stdin);
        if (c == EOF || c == '\n')
            break;
        s[i++] = (char)c;
    }
    if (c == EOF && i == 0)
        return NULL;
    s[i] = 0;
    return s;
}

/* ---------------- positioning ---------------- */

long ftell(FILE *f)
{
    LONG cur;
    long unread = 0;
    ensure_init();
    if (f->flags & F_STRING)
        return f->str_pos - (f->ungot >= 0 ? 1 : 0);
    fflush(f);
    cur = Fseek(0, f->fd, 1);
    if (cur < 0) {
        errno = ESPIPE;
        return -1L;
    }
    if (f->cnt > 0)
        unread += f->cnt - f->pos;
    if (f->rawpush >= 0)
        unread++;
    cur -= unread;
    if (f->ungot >= 0)
        cur--;
    return cur;
}

int fseek(FILE *f, long offset, int whence)
{
    LONG rc;
    ensure_init();
    if (f->flags & F_STRING) {
        long base = whence == SEEK_SET ? 0 : f->str_pos;
        if (whence == SEEK_END)
            base = (long)strlen(f->str);
        f->str_pos = (int)(base + offset);
        f->ungot = -1;
        return 0;
    }
    if (fflush(f) == EOF)
        return -1;
    if (whence == SEEK_CUR) {
        long cur = ftell(f);
        if (cur < 0)
            return -1;
        offset += cur;
        whence = SEEK_SET;
    }
    drop_read_buf(f);
    f->ungot = -1;
    f->flags &= (unsigned short)~(F_EOF | F_TEXTEND);
    rc = Fseek(offset, f->fd, (short)whence);
    if (rc < 0) {
        f->flags |= F_ERR;
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

void rewind(FILE *f)
{
    fseek(f, 0L, SEEK_SET);
    f->flags &= (unsigned short)~F_ERR;
}

int fgetpos(FILE *f, fpos_t *pos)
{
    long p = ftell(f);
    if (p < 0)
        return -1;
    *pos = p;
    return 0;
}

int fsetpos(FILE *f, const fpos_t *pos)
{
    return fseek(f, *pos, SEEK_SET);
}

int feof(FILE *f) { return (f->flags & F_EOF) != 0; }
int ferror(FILE *f) { return (f->flags & F_ERR) != 0; }
void clearerr(FILE *f) { f->flags &= (unsigned short)~(F_EOF | F_ERR | F_TEXTEND); }
int fileno(FILE *f) { return f->fd; }

int setvbuf(FILE *f, char *buf, int mode, size_t size)
{
    fflush(f);
    if (f->flags & F_MYBUF) {
        free(f->buf);
        f->flags &= (unsigned short)~F_MYBUF;
    }
    f->buf = NULL;
    f->bufsize = 0;
    f->flags &= (unsigned short)~(F_NBF | F_LBF);
    f->flags |= F_NOBUF;
    if (mode == _IONBF) {
        f->flags |= F_NBF;
        return 0;
    }
    if (mode == _IOLBF)
        f->flags |= F_LBF;
    if (buf && size) {
        f->buf = (unsigned char *)buf;
        f->bufsize = (int)size;
    } else {
        size_t n = size ? size : BUFSIZ;
        f->buf = (unsigned char *)malloc(n);
        if (!f->buf) {
            f->flags |= F_NBF;
            return -1;
        }
        f->bufsize = (int)n;
        f->flags |= F_MYBUF;
    }
    return 0;
}

void setbuf(FILE *f, char *buf)
{
    setvbuf(f, buf, buf ? _IOFBF : _IONBF, BUFSIZ);
}

/* ---------------- open / close ---------------- */

static int parse_mode(const char *mode, int *rw, int *bin, int *append, int *trunc, int *create)
{
    int plus = 0;
    *bin = 0;
    *append = 0;
    *trunc = 0;
    *create = 0;
    if (!mode)
        return -1;
    switch (*mode) {
    case 'r': *rw = 0; break;
    case 'w': *rw = 1; *trunc = 1; *create = 1; break;
    case 'a': *rw = 1; *append = 1; *create = 1; break;
    default: return -1;
    }
    for (mode++; *mode; mode++) {
        if (*mode == '+') plus = 1;
        else if (*mode == 'b') *bin = 1;
    }
    if (plus)
        *rw = 2;
    return 0;
}

static void init_file(FILE *f, short fd, int rw, int bin, int append)
{
    memset(f, 0, sizeof *f);
    f->fd = fd;
    f->ungot = -1;
    f->rawpush = -1;
    if (rw == 0) f->flags = F_READ;
    else if (rw == 1) f->flags = F_WRITE;
    else f->flags = F_READ | F_WRITE;
    if (bin) f->flags |= F_BIN;
    if (append) f->flags |= F_APPEND;
}

FILE *fdopen(int fd, const char *mode)
{
    int rw, bin, append, trunc, create;
    FILE *f;
    ensure_init();
    if (parse_mode(mode, &rw, &bin, &append, &trunc, &create) < 0) {
        errno = EINVAL;
        return NULL;
    }
    f = (FILE *)malloc(sizeof *f);
    if (!f)
        return NULL;
    init_file(f, (short)fd, rw, bin, append);
    f->next = open_files;
    open_files = f;
    return f;
}

FILE *fopen(const char *path, const char *mode)
{
    int rw, bin, append, trunc, create;
    short h;
    FILE *f;

    ensure_init();
    if (parse_mode(mode, &rw, &bin, &append, &trunc, &create) < 0) {
        errno = EINVAL;
        return NULL;
    }
    if (rw == 0 && !trunc && !append && !(mode[0] == 'r' && strchr(mode, '+'))) {
        h = Fopen(path, 0);
    } else if (mode[0] == 'r') {
        h = Fopen(path, 2);
    } else if (mode[0] == 'w') {
        h = Fcreate(path, 0);
    } else { /* append */
        h = Fopen(path, (short)(rw == 2 ? 2 : 1));
        if (h < 0)
            h = Fcreate(path, 0);
    }
    if (h < 0) {
        errno = _gemdos_to_errno(h);
        return NULL;
    }
    if (append)
        Fseek(0, h, 2);
    f = (FILE *)malloc(sizeof *f);
    if (!f) {
        Fclose(h);
        errno = ENOMEM;
        return NULL;
    }
    init_file(f, h, rw, bin, append);
    f->next = open_files;
    open_files = f;
    return f;
}

FILE *freopen(const char *path, const char *mode, FILE *f)
{
    int rw, bin, append, trunc, create;
    short h;
    ensure_init();
    fflush(f);
    if (!(f->flags & F_STD) && f->fd >= 0)
        Fclose(f->fd);
    if (parse_mode(mode, &rw, &bin, &append, &trunc, &create) < 0) {
        errno = EINVAL;
        return NULL;
    }
    if (mode[0] == 'r')
        h = Fopen(path, (short)(strchr(mode, '+') ? 2 : 0));
    else if (mode[0] == 'w')
        h = Fcreate(path, 0);
    else {
        h = Fopen(path, 1);
        if (h < 0)
            h = Fcreate(path, 0);
    }
    if (h < 0) {
        errno = _gemdos_to_errno(h);
        return NULL;
    }
    if (f->flags & F_STD) {
        /* redirect the standard handle */
        if (Fforce(f->fd, h) < 0) {
            Fclose(h);
            return NULL;
        }
        Fclose(h);
        h = f->fd;
    }
    {
        unsigned short keep = (unsigned short)(f->flags & F_STD);
        short fd = h;
        if (f->flags & F_MYBUF)
            free(f->buf);
        init_file(f, fd, rw, bin, append);
        f->flags |= keep;
        if (keep) {
            if (f == stdin) { f->buf = buf_stdin; f->bufsize = BUFSIZ; }
            if (f == stdout) { f->buf = buf_stdout; f->bufsize = BUFSIZ; f->flags |= F_LBF; }
            if (f == stderr) { f->flags |= F_NBF | F_NOBUF; }
        }
    }
    if (append)
        Fseek(0, f->fd, 2);
    return f;
}

int fclose(FILE *f)
{
    int rc = 0;
    FILE **pp;
    ensure_init();
    if (!f)
        return EOF;
    if (fflush(f) == EOF)
        rc = EOF;
    if (!(f->flags & F_STD) && !(f->flags & F_STRING)) {
        if (Fclose(f->fd) < 0)
            rc = EOF;
    }
    for (pp = &open_files; *pp; pp = &(*pp)->next) {
        if (*pp == f) {
            *pp = f->next;
            break;
        }
    }
    if (f->flags & F_MYBUF)
        free(f->buf);
    if (!(f->flags & F_STD))
        free(f);
    else
        f->flags = 0;
    return rc;
}

void _stdio_cleanup(void)
{
    ensure_init();
    fflush(NULL);
    while (open_files)
        fclose(open_files);
}

int rename(const char *oldpath, const char *newpath)
{
    LONG rc = Frename(0, oldpath, newpath);
    if (rc < 0) {
        errno = _gemdos_to_errno(rc);
        return -1;
    }
    return 0;
}

void perror(const char *s)
{
    if (s && *s) {
        fputs(s, stderr);
        fputs(": ", stderr);
    }
    fputs(strerror(errno), stderr);
    fputc('\n', stderr);
}

static int tmp_counter;

char *tmpnam(char *s)
{
    static char buf[L_tmpnam];
    if (!s)
        s = buf;
    sprintf(s, "TMP%05d.TMP", ++tmp_counter);
    return s;
}

FILE *tmpfile(void)
{
    char name[L_tmpnam];
    FILE *f = fopen(tmpnam(name), "wb+");
    if (f)
        remove(name);   /* name gone; handle stays open until close (GEMDOS keeps it) */
    return f;
}

/* ---------------- string streams used by sprintf/sscanf ---------------- */

void _string_file_init_out(FILE *f, char *s, int n)
{
    memset(f, 0, sizeof *f);
    f->flags = F_WRITE | F_STRING | F_BIN | F_NOBUF;
    f->str = s;
    f->str_len = n;
    f->str_pos = 0;
    f->ungot = -1;
    f->rawpush = -1;
    f->fd = -1;
}

void _string_file_init_in(FILE *f, const char *s)
{
    memset(f, 0, sizeof *f);
    f->flags = F_READ | F_STRING | F_BIN | F_NOBUF;
    f->str = (char *)s;
    f->str_pos = 0;
    f->ungot = -1;
    f->rawpush = -1;
    f->fd = -1;
}

int _string_file_finish(FILE *f)
{
    int n = f->str_pos;
    if (f->str_len > 0)
        f->str[n < f->str_len - 1 ? n : f->str_len - 1] = 0;
    return n;
}
