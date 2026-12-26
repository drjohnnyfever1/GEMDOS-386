/* crt0_c.c - C startup for GEMDOS 386 programs.
 *
 * Called by crt0.S / crt0_acc.S after the basepage is stored and (for a
 * .PRG) the TPA has been shrunk.  Builds argc/argv, sets up environ,
 * initialises the standard streams, calls main() and exits through
 * exit(), which runs atexit() handlers and flushes stdio.
 *
 * argv comes from the Atari "ARGV=" extended command line in the
 * environment when present:
 *     "ARGV=" NUL [flags NUL] argv0 NUL argv1 NUL ... NUL NUL  rest...
 * Otherwise the command tail (p_cmdlin: length byte + text) is split on
 * blanks, honouring '...' and "..." quoting, and argv[0] is "".
 */
#include <stdlib.h>
#include <string.h>
#include <osbind.h>

extern BASEPAGE *_basepage;
extern int main(int argc, char **argv);
extern void _stdio_init(void);
void _crt0_start(BASEPAGE *bp);

BASEPAGE *_base;            /* Pure C name for the basepage */

static char *empty_argv[2] = { (char *)"", NULL };
static char *empty_env[1] = { NULL };

static int is_sep(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* Count and optionally fill argv from the ARGV= block. Returns argc. */
static int parse_argv_env(char *p, char **argv)
{
    int argc = 0;
    /* p points after "ARGV=" */
    if (*p)
        p++;                    /* skip flags string (usually empty) */
    while (*p) {
        if (argv)
            argv[argc] = p;
        argc++;
        while (*p)
            p++;
        p++;
    }
    return argc;
}

static int find_argv_env(char *env, char **start)
{
    char *p = env;
    if (!p)
        return 0;
    while (*p) {
        if (strncmp(p, "ARGV=", 5) == 0) {
            *start = p + 5;
            return 1;
        }
        while (*p)
            p++;
        p++;
    }
    return 0;
}

/* Split the command tail in place (copy) into words. */
static int split_tail(char *buf, char **argv)
{
    int argc = 0;
    char *r = buf, *w = buf;
    if (argv)
        argv[argc] = (char *)"";
    argc++;
    for (;;) {
        char quote = 0;
        while (is_sep(*r))
            r++;
        if (!*r)
            break;
        if (argv)
            argv[argc] = w;
        argc++;
        while (*r) {
            char c = *r;
            if (quote) {
                if (c == quote) {
                    quote = 0;
                    r++;
                    continue;
                }
            } else if (c == '\'' || c == '"') {
                quote = c;
                r++;
                continue;
            } else if (is_sep(c)) {
                /* Leave r on the separator.  When the tail has no quotes
                 * w == r, so the terminating NUL below overwrites this
                 * separator; the next skip loop must start after it. */
                r++;
                break;
            }
            if (argv)
                *w++ = c;
            r++;
        }
        if (argv)
            *w++ = 0;
    }
    if (argv)
        argv[argc] = NULL;
    return argc;
}

static void build_environ(char *env)
{
    int n = 0;
    char *p = env, *skip_from = NULL, *skip_to = NULL;
    char **vec;

    if (!env) {
        environ = empty_env;
        _envp = empty_env;
        return;
    }
    /* locate ARGV= block so it can be hidden from getenv() */
    {
        char *q = env;
        while (*q) {
            if (strncmp(q, "ARGV=", 5) == 0) {
                char *a = q + 5;
                skip_from = q;
                if (*a)
                    a++;
                while (*a) {
                    while (*a)
                        a++;
                    a++;
                }
                skip_to = a + 1;    /* after the terminating empty string */
                break;
            }
            while (*q)
                q++;
            q++;
        }
    }
    while (*p) {
        if (!(skip_from && p >= skip_from && p < skip_to))
            n++;
        while (*p)
            p++;
        p++;
    }
    vec = (char **)malloc(sizeof(char *) * (size_t)(n + 1));
    if (!vec) {
        environ = empty_env;
        _envp = empty_env;
        return;
    }
    n = 0;
    p = env;
    while (*p) {
        if (!(skip_from && p >= skip_from && p < skip_to))
            vec[n++] = p;
        while (*p)
            p++;
        p++;
    }
    vec[n] = NULL;
    environ = vec;
    _envp = vec;
}

void _crt0_start(BASEPAGE *bp)
{
    int argc;
    char **argv;
    char *astart = NULL;
    char *env = bp ? bp->p_env : NULL;

    _base = bp;
    _basepage = bp;
    build_environ(env);

    if (find_argv_env(env, &astart)) {
        argc = parse_argv_env(astart, NULL);
        argv = (char **)malloc(sizeof(char *) * (size_t)(argc + 1));
        if (argv) {
            parse_argv_env(astart, argv);
            argv[argc] = NULL;
        }
    } else {
        int len = bp ? (unsigned char)bp->p_cmdlin[0] : 0;
        char *copy;
        if (len > 126)
            len = 126;
        copy = (char *)malloc((size_t)len + 1);
        if (copy && bp) {
            memcpy(copy, bp->p_cmdlin + 1, (size_t)len);
            copy[len] = 0;
            argc = split_tail(copy, NULL);
            argv = (char **)malloc(sizeof(char *) * (size_t)(argc + 1));
            if (argv)
                split_tail(copy, argv);
        } else {
            argv = NULL;
        }
    }
    if (!argv) {
        argv = empty_argv;
        argc = 1;
    }

    _stdio_init();
    exit(main(argc, argv));
}
