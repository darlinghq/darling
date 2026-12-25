/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_UNISTD_H
#define LS_UNISTD_H
#include <stddef.h>
typedef long ssize_t;
typedef int pid_t;
typedef long long off_t;
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
int close(int);
off_t lseek(int, off_t, int);
int unlink(const char *);
int rmdir(const char *);
int isatty(int);
unsigned sleep(unsigned);
int usleep(unsigned);
pid_t getpid(void);
void _exit(int) __attribute__((__noreturn__));
extern char **environ;
int getopt(int, char *const *, const char *);
extern char *optarg;
extern int optind, opterr, optopt, optreset;
#endif
