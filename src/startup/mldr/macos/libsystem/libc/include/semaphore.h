/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX semaphore.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_SEMAPHORE_H
#define LS_SEMAPHORE_H

#include <sys/types.h>
#include <sys/cdefs.h>

typedef int sem_t;
#define SEM_FAILED ((sem_t *)-1)
#define SEM_VALUE_MAX 32767

__BEGIN_DECLS
int sem_init(sem_t *, int, unsigned int);
int sem_destroy(sem_t *);
int sem_wait(sem_t *);
int sem_trywait(sem_t *);
int sem_post(sem_t *);
sem_t *sem_open(const char *, int, ...);
int sem_close(sem_t *);
int sem_unlink(const char *);
__END_DECLS

#endif
