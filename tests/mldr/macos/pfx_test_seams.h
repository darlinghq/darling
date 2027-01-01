/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by launcher/prefix_account.c only in the unit test build (-DPFX_TEST_SEAMS): the calls the test replaces. The
 * functions are defined in prefix_account_unit.c; by default they call the real ones. */
#ifndef PFX_TEST_SEAMS_H
#define PFX_TEST_SEAMS_H
unsigned pfx_t_rand32(void);
#define PFX_RAND32() pfx_t_rand32()

#include <pwd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
int pfx_t_getpwuid_r(uid_t, struct passwd *, char *, size_t, struct passwd **);
pid_t pfx_t_waitpid(pid_t, int *, int);
ssize_t pfx_t_read(int, void *, size_t);
ssize_t pfx_t_write(int, const void *, size_t);
int pfx_t_mkdirat(int, const char *, mode_t);
#define PFX_GETPWUID_R pfx_t_getpwuid_r
#define PFX_WAITPID pfx_t_waitpid
#define PFX_READ pfx_t_read
#define PFX_WRITE pfx_t_write
#define PFX_MKDIRAT pfx_t_mkdirat
#endif
