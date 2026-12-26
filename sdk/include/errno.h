/* errno.h - error numbers for the GEMDOS 386 libc. */
#ifndef _ERRNO_H
#define _ERRNO_H

extern int errno;

#define EPERM            1
#define ENOENT           2
#define ESRCH            3
#define EINTR            4
#define EIO              5
#define ENXIO            6
#define E2BIG            7
#define ENOEXEC          8
#define EBADF            9
#define ECHILD          10
#define EAGAIN          11
#define ENOMEM          12
#define EACCES          13
#define EFAULT          14
#define ENOTBLK         15
#define EBUSY           16
#define EEXIST          17
#define EXDEV           18
#define ENODEV          19
#define ENOTDIR         20
#define EISDIR          21
#define EINVAL          22
#define ENFILE          23
#define EMFILE          24
#define ENOTTY          25
#define ETXTBSY         26
#define EFBIG           27
#define ENOSPC          28
#define ESPIPE          29
#define EROFS           30
#define EMLINK          31
#define EPIPE           32
#define EDOM            33
#define ERANGE          34
#define EDEADLK         35
#define ENAMETOOLONG    36
#define ENOLCK          37
#define ENOSYS          38
#define ENOTEMPTY       39
#define ELOOP           40
#define EWOULDBLOCK     EAGAIN
#define EILSEQ          84

/* Atari GEMDOS / BIOS error codes (negative return values). */
#define E_OK       0
#define ERROR     -1
#define EDRVNR    -2
#define EUNCMD    -3
#define E_CRC     -4
#define EBADRQ    -5
#define E_SEEK    -6
#define EMEDIA    -7
#define ESECNF    -8
#define EPAPER    -9
#define EWRITF   -10
#define EREADF   -11
#define EWRPRO   -13
#define E_CHNG   -14
#define EUNDEV   -15
#define EBADSF   -16
#define EOTHER   -17
#define EINVFN   -32
#define EFILNF   -33
#define EPTHNF   -34
#define ENHNDL   -35
#define EACCDN   -36
#define EIHNDL   -37
#define ENSMEM   -39
#define EIMBA    -40
#define EDRIVE   -46
#define ENSAME   -48
#define ENMFIL   -49
#define ELOCKED  -58
#define ENSLOCK  -59
#define ERANGE_GEMDOS -64
#define EINTRN   -65
#define EPLFMT   -66
#define EGSBF    -67
#define EBREAK   -68
#define EXCPT    -69

/* Map a GEMDOS (or BIOS) negative error code to a POSIX errno value.
 * Non-negative values map to 0. */
int _gemdos_to_errno(long err);

#endif /* _ERRNO_H */
