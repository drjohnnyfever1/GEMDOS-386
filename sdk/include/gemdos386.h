/*
 * gemdos386.h - umbrella header for GEMDOS 386 programs.
 * Pulls in the OS bindings, the AES/VDI bindings and a small freestanding
 * string library.  Since the SDK gained a freestanding libc, the standard
 * headers (<stdio.h>, <stdlib.h>, <string.h>, ...) can be used directly.
 */
#ifndef GEMDOS386_H
#define GEMDOS386_H

#include <osbind.h>
#include <gem.h>

#include <stddef.h>
#include <string.h>

void  *memcpy(void *dst, const void *src, size_t n);
void  *memmove(void *dst, const void *src, size_t n);
void  *memset(void *dst, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char  *strcpy(char *dst, const char *src);
char  *strncpy(char *dst, const char *src, size_t n);
char  *strcat(char *dst, const char *src);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strchr(const char *s, int c);

#endif /* GEMDOS386_H */
