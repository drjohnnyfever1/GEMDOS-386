/* unistd.h - POSIX-style file and directory calls over GEMDOS. */
#ifndef _UNISTD_H
#define _UNISTD_H

#include <stddef.h>
#include <sys/types.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

extern char **environ;

int     close(int fd);
ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
off_t   lseek(int fd, off_t offset, int whence);
int     unlink(const char *path);
int     remove(const char *path);
int     rmdir(const char *path);
int     chdir(const char *path);
char   *getcwd(char *buf, size_t size);
int     isatty(int fd);
int     access(const char *path, int mode);
int     dup(int fd);
int     dup2(int fd, int fd2);
int     fsync(int fd);
pid_t   getpid(void);
unsigned int sleep(unsigned int seconds);
int     chown(const char *path, uid_t owner, gid_t group);

#endif /* _UNISTD_H */
