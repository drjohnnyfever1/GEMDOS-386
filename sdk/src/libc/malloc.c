/* malloc.c - heap allocator for the GEMDOS 386 libc.
 *
 * Blocks are sub-allocated from arenas obtained with GEMDOS Malloc().
 * An arena is at least 64 KB and holds many small blocks, so programs
 * that do thousands of small malloc()s do not fill the small GEMDOS
 * memory-descriptor table.  Large requests get a suitably large arena.
 *
 * Every block has an 8-byte header: a size (including the header, with
 * flag bits in the low 3 bits) and a link word.
 *   F_START  first block of an arena; link = GEMDOS block to Mfree()
 *   F_END    zero-size sentinel after the last block of an arena
 *   F_FREE   block is on the free list
 * Free blocks are kept in an address-ordered free list and coalesced
 * with adjacent free neighbours (never across arena boundaries).
 * All blocks are multiples of 8 bytes, payload is 8-byte aligned.
 */
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <osbind.h>

#define HDR         8u
#define MINBLOCK    16u
#define ARENA_MIN   (64u * 1024u)
#define F_FREE      1u
#define F_START     2u
#define F_END       4u
#define FLAGMASK    7u

typedef struct blk {
    unsigned long size;
    struct blk *link;
} blk;

static blk *freelist;               /* address ordered */
static unsigned long n_arenas, n_bytes;

#define BSIZE(b)    ((b)->size & ~FLAGMASK)
#define NEXTB(b)    ((blk *)((char *)(b) + BSIZE(b)))

static unsigned long align8(unsigned long x) { return (x + 7u) & ~7u; }

/* Insert a free block, coalescing with free neighbours. */
static void insert_free(blk *b)
{
    blk *prev = NULL, *cur = freelist;

    b->size |= F_FREE;
    while (cur && cur < b) {
        prev = cur;
        cur = cur->link;
    }
    /* merge with the following free block if physically adjacent */
    if (cur && NEXTB(b) == cur && !(cur->size & F_START)) {
        b->size = ((b->size & FLAGMASK) | (BSIZE(b) + BSIZE(cur))) ;
        cur = cur->link;
    }
    /* merge with the preceding free block if physically adjacent */
    if (prev && NEXTB(prev) == b && !(b->size & F_START)) {
        prev->size = (prev->size & FLAGMASK) | (BSIZE(prev) + BSIZE(b));
        prev->link = cur;
        return;
    }
    b->link = cur;
    if (prev)
        prev->link = b;
    else
        freelist = b;
}

static void unlink_free(blk *prev, blk *b)
{
    if (prev)
        prev->link = b->link;
    else
        freelist = b->link;
    b->size &= ~F_FREE;
    b->link = NULL;
}

static int grow(unsigned long need)
{
    unsigned long want, avail;
    char *mem;
    blk *b, *end;

    want = need + HDR + 16;             /* header area + end sentinel + alignment */
    if (want < ARENA_MIN)
        want = ARENA_MIN;
    mem = (char *)Malloc((LONG)want);
    if ((!mem || (LONG)mem < 0) && want != need + HDR + 16) {
        want = need + HDR + 16;
        mem = (char *)Malloc((LONG)want);
    }
    if (!mem || (LONG)mem < 0)
        return 0;
    n_arenas++;
    n_bytes += want;

    b = (blk *)align8((unsigned long)mem);
    avail = want - (unsigned long)((char *)b - mem);
    avail &= ~7u;
    /* layout: first block, ..., end sentinel (HDR bytes) */
    b->size = (avail - HDR) | F_START;
    b->link = (blk *)mem;
    end = (blk *)((char *)b + (avail - HDR));
    end->size = F_END;
    end->link = NULL;
    insert_free(b);
    return 1;
}

void *malloc(size_t size)
{
    unsigned long need;
    int attempt;
    blk *prev, *cur;

    if (size == 0)
        size = 1;
    if (size > 0x7f000000u) {
        errno = ENOMEM;
        return NULL;
    }
    need = align8(size + HDR);
    if (need < MINBLOCK)
        need = MINBLOCK;

    for (attempt = 0; attempt < 2; attempt++) {
        prev = NULL;
        for (cur = freelist; cur; prev = cur, cur = cur->link) {
            unsigned long cs = BSIZE(cur);
            if (cs >= need) {
                if (cs >= need + MINBLOCK) {
                    blk *rest = (blk *)((char *)cur + need);
                    rest->size = (cs - need) | F_FREE;
                    rest->link = cur->link;
                    if (prev)
                        prev->link = rest;
                    else
                        freelist = rest;
                    cur->size = (cur->size & F_START) | need;
                } else {
                    unlink_free(prev, cur);
                }
                cur->size &= ~F_FREE;
                cur->link = NULL;
                return (char *)cur + HDR;
            }
        }
        if (!grow(need))
            break;
    }
    errno = ENOMEM;
    return NULL;
}

void free(void *p)
{
    if (!p)
        return;
    insert_free((blk *)((char *)p - HDR));
}

void *calloc(size_t n, size_t size)
{
    size_t total;
    void *p;
    if (n && size > (size_t)-1 / n) {
        errno = ENOMEM;
        return NULL;
    }
    total = n * size;
    p = malloc(total);
    if (p)
        memset(p, 0, total);
    return p;
}

void *realloc(void *p, size_t size)
{
    blk *b, *next, *prev, *cur;
    unsigned long old, need, total;
    void *q;

    if (!p)
        return malloc(size);
    if (size == 0) {
        free(p);
        return NULL;
    }
    if (size > 0x7f000000u) {
        errno = ENOMEM;
        return NULL;
    }
    b = (blk *)((char *)p - HDR);
    old = BSIZE(b);
    need = align8(size + HDR);
    if (need < MINBLOCK)
        need = MINBLOCK;

    if (old >= need) {
        if (old >= need + MINBLOCK) {
            blk *rest = (blk *)((char *)b + need);
            rest->size = old - need;
            b->size = (b->size & F_START) | need;
            insert_free(rest);
        }
        return p;
    }

    /* grow into the next block if it is free and big enough */
    next = NEXTB(b);
    if (!(next->size & (F_END | F_START)) && (next->size & F_FREE)) {
        prev = NULL;
        for (cur = freelist; cur && cur != next; prev = cur, cur = cur->link)
            ;
        if (cur && old + BSIZE(cur) >= need) {
            total = old + BSIZE(cur);
            unlink_free(prev, cur);
            if (total >= need + MINBLOCK) {
                blk *rest = (blk *)((char *)b + need);
                rest->size = total - need;
                b->size = (b->size & F_START) | need;
                insert_free(rest);
            } else {
                b->size = (b->size & F_START) | total;
            }
            return p;
        }
    }

    q = malloc(size);
    if (!q)
        return NULL;
    memcpy(q, p, old - HDR);
    free(p);
    return q;
}

void _malloc_stats_arenas(unsigned long *arenas, unsigned long *bytes_from_gemdos)
{
    if (arenas)
        *arenas = n_arenas;
    if (bytes_from_gemdos)
        *bytes_from_gemdos = n_bytes;
}
