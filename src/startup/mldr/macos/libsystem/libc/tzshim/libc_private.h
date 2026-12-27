// SPDX-License-Identifier: GPL-3.0-only
// What Darwin's private Libc header gives stdtime/FreeBSD/localtime.c, over this libSystem.
#include <errno.h>
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

// what our headers do not declare yet, with Darwin's values; no SDK header is read
#define FILENAME_MAX 1024
#define R_OK 4
extern int access(const char *, int);

// fstat and lstat fill the platform's layout
_Static_assert(sizeof(struct stat) == 144, "struct stat size");
_Static_assert(offsetof(struct stat, st_mode) == 4, "st_mode offset");
_Static_assert(offsetof(struct stat, st_mtimespec) == 48, "st_mtimespec offset");

#define __isthreaded 1
extern char *getenv_copy_np(const char *);
extern int issetugid(void);
extern void libsystem_lock(volatile unsigned *);
extern void libsystem_unlock(volatile unsigned *);

// One exclusive lock does, as no path takes it twice. The word is the first of our zero-initialised pthread_rwlock_t,
// so nothing needs a run-time set up.
#define LS_TZ_WORD(l) (&(l)->__word)
#define _pthread_rwlock_rdlock(l) libsystem_lock(LS_TZ_WORD(l))
#define _pthread_rwlock_wrlock(l) libsystem_lock(LS_TZ_WORD(l))
#define _pthread_rwlock_unlock(l) libsystem_unlock(LS_TZ_WORD(l))

#define _open open
#define _read read
#define _close close
#define _fstat fstat
#define _pthread_once pthread_once
#define _pthread_getspecific pthread_getspecific
#define _pthread_setspecific pthread_setspecific

// Only the unexported localtime, gmtime, ctime and ctime_r reach these.
#define __LIBC_PTHREAD_KEY_LOCALTIME 0
#define __LIBC_PTHREAD_KEY_GMTIME 0
#define pthread_key_init_np(k, d) ((void)(k), (void)(d), ENOTSUP)
#define asctime_r(t, b) ((void)(t), (b))
#define asctime(t) ((void)(t), (char *)0)
