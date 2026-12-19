/* SPDX-License-Identifier: GPL-3.0-only */
/* Stands in for musl's pthread_impl.h, which musl's putc.h and getc.h include to read the calling thread's number from a thread pointer this libc
 * does not have. The number is the one our __lockfile stores in a FILE's lock word (libsystem_thread_id). */
#ifndef LS_PTHREAD_IMPL_H
#define LS_PTHREAD_IMPL_H
#include "libc.h"
#include "atomic.h"
#include "syscall.h"

struct pthread { int tid; };
extern int libsystem_thread_id(void);
extern void libsystem_wake_word(volatile unsigned *, int);
#define __pthread_self() (&(struct pthread){ libsystem_thread_id() })
#define __wake(addr, cnt, priv) libsystem_wake_word((volatile unsigned *)(addr), 0)
#endif
