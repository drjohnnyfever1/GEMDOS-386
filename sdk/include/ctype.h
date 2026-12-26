/* ctype.h - ASCII character classification for GEMDOS 386. */
#ifndef _CTYPE_H
#define _CTYPE_H

#define _CT_UPPER  0x01
#define _CT_LOWER  0x02
#define _CT_DIGIT  0x04
#define _CT_SPACE  0x08
#define _CT_PUNCT  0x10
#define _CT_CNTRL  0x20
#define _CT_BLANK  0x40
#define _CT_XDIGIT 0x80

extern const unsigned char _ctype_[257];   /* indexed by c + 1, c in -1..255 */

int isalnum(int c);
int isalpha(int c);
int isascii(int c);
int isblank(int c);
int iscntrl(int c);
int isdigit(int c);
int isgraph(int c);
int islower(int c);
int isprint(int c);
int ispunct(int c);
int isspace(int c);
int isupper(int c);
int isxdigit(int c);
int tolower(int c);
int toupper(int c);
int toascii(int c);
int _tolower(int c);
int _toupper(int c);

#endif /* _CTYPE_H */
