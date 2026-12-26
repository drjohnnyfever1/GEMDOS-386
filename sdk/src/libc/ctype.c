/* ctype.c - ASCII character classification. Index 0 is EOF (-1). */
#include <ctype.h>

#define U _CT_UPPER
#define L _CT_LOWER
#define D _CT_DIGIT
#define S _CT_SPACE
#define P _CT_PUNCT
#define C _CT_CNTRL
#define B _CT_BLANK
#define X _CT_XDIGIT

const unsigned char _ctype_[257] = {
    0,                                                          /* EOF */
    C, C, C, C, C, C, C, C, C, C|S|B, C|S, C|S, C|S, C|S, C, C,   /* 00-0F */
    C, C, C, C, C, C, C, C, C, C, C, C, C, C, C, C,             /* 10-1F */
    S|B, P, P, P, P, P, P, P, P, P, P, P, P, P, P, P,           /* 20-2F */
    D|X, D|X, D|X, D|X, D|X, D|X, D|X, D|X, D|X, D|X, P, P, P, P, P, P, /* 30-3F */
    P, U|X, U|X, U|X, U|X, U|X, U|X, U, U, U, U, U, U, U, U, U, /* 40-4F */
    U, U, U, U, U, U, U, U, U, U, U, P, P, P, P, P,             /* 50-5F */
    P, L|X, L|X, L|X, L|X, L|X, L|X, L, L, L, L, L, L, L, L, L, /* 60-6F */
    L, L, L, L, L, L, L, L, L, L, L, P, P, P, P, C,             /* 70-7F */
    /* 80-FF: no classification */
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

#define CT(c) (_ctype_[((c) & 0xff) + 1])
#define INRANGE(c) ((c) >= -1 && (c) <= 255)

int isupper(int c)  { return INRANGE(c) && (CT(c) & U); }
int islower(int c)  { return INRANGE(c) && (CT(c) & L); }
int isalpha(int c)  { return INRANGE(c) && (CT(c) & (U|L)); }
int isdigit(int c)  { return INRANGE(c) && (CT(c) & D); }
int isxdigit(int c) { return INRANGE(c) && (CT(c) & X); }
int isalnum(int c)  { return INRANGE(c) && (CT(c) & (U|L|D)); }
int isspace(int c)  { return INRANGE(c) && (CT(c) & S); }
int isblank(int c)  { return INRANGE(c) && (CT(c) & B); }
int ispunct(int c)  { return INRANGE(c) && (CT(c) & P); }
int iscntrl(int c)  { return INRANGE(c) && (CT(c) & C); }
int isprint(int c)  { return c >= 0x20 && c <= 0x7e; }
int isgraph(int c)  { return c > 0x20 && c <= 0x7e; }
int isascii(int c)  { return (unsigned int)c <= 0x7f; }
int toascii(int c)  { return c & 0x7f; }

int toupper(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    return c;
}

int tolower(int c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

int _toupper(int c) { return c - 'a' + 'A'; }
int _tolower(int c) { return c - 'A' + 'a'; }
