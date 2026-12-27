/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_UNISTD_H
#define LS_UNISTD_H
#include <stddef.h>
#ifndef _LS_SSIZE_T_DEFINED
#define _LS_SSIZE_T_DEFINED
typedef long ssize_t;
#endif
#ifndef _LS_PID_T_DEFINED
#define _LS_PID_T_DEFINED
typedef int pid_t;
#endif
#ifndef _LS_OFF_T_DEFINED
#define _LS_OFF_T_DEFINED
typedef long long off_t;
#endif
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#ifdef __cplusplus
extern "C" {
#endif
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
ssize_t pread(int, void *, size_t, off_t);
ssize_t pwrite(int, const void *, size_t, off_t);
int close(int);
off_t lseek(int, off_t, int);
int unlink(const char *);
int rmdir(const char *);
int isatty(int);
pid_t getpid(void);
int getpagesize(void);
unsigned int sleep(unsigned int);
void _exit(int) __attribute__((__noreturn__));
int fsync(int);
ssize_t readlink(const char *__restrict, char *__restrict, size_t);
int ftruncate(int, off_t);
int issetugid(void);
int getopt(int, char *const *, const char *);
extern char *optarg;
extern int optind, opterr, optopt, optreset;
extern char **environ;
#ifdef __cplusplus
}
#endif
#endif
