/* sys/types.h - POSIX types for the GEMDOS 386 libc. */
#ifndef _SYS_TYPES_H
#define _SYS_TYPES_H

#include <stddef.h>
#include <stdint.h>

typedef long           off_t;
typedef long           ssize_t;
typedef int            pid_t;
typedef unsigned short mode_t;
typedef unsigned int   dev_t;
typedef unsigned int   ino_t;
typedef unsigned int   nlink_t;
typedef unsigned int   uid_t;
typedef unsigned int   gid_t;
typedef long           time_t;
typedef long           clock_t;
typedef long           blksize_t;
typedef long           blkcnt_t;

#endif /* _SYS_TYPES_H */
