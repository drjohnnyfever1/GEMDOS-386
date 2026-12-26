/* HEXDUMP.PRG - portable ANSI C hex dump.
 * usage: hexdump [-n bytes] file */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

static void dump_line(unsigned long off, const unsigned char *b, size_t n)
{
    size_t i;
    printf("%08lx  ", off);
    for (i = 0; i < 16; i++) {
        if (i < n)
            printf("%02x ", b[i]);
        else
            printf("   ");
        if (i == 7)
            putchar(' ');
    }
    printf(" |");
    for (i = 0; i < n; i++)
        putchar(isprint(b[i]) ? b[i] : '.');
    printf("|\n");
}

int main(int argc, char **argv)
{
    const char *name = NULL;
    unsigned long limit = 0, off = 0;
    int have_limit = 0, i;
    FILE *f;
    unsigned char buf[16];
    size_t n;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            limit = strtoul(argv[++i], NULL, 0);
            have_limit = 1;
        } else if (!name) {
            name = argv[i];
        } else {
            fprintf(stderr, "usage: %s [-n bytes] file\n", argv[0]);
            return 1;
        }
    }
    if (!name) {
        fprintf(stderr, "usage: %s [-n bytes] file\n", argv[0]);
        return 1;
    }
    f = fopen(name, "rb");
    if (!f) {
        fprintf(stderr, "%s: %s: %s\n", argv[0], name, strerror(errno));
        return 1;
    }
    while (!have_limit || off < limit) {
        size_t want = 16;
        if (have_limit && limit - off < want)
            want = (size_t)(limit - off);
        n = fread(buf, 1, want, f);
        if (n == 0)
            break;
        dump_line(off, buf, n);
        off += n;
    }
    if (ferror(f)) {
        fprintf(stderr, "%s: read error\n", name);
        fclose(f);
        return 1;
    }
    fclose(f);
    printf("%08lx\n", off);
    return 0;
}
