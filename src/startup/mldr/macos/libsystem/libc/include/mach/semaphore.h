/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach semaphore.h for the private libSystem, written clean-room from public Mach semaphore API. */
#ifndef LS_MACH_SEMAPHORE_H
#define LS_MACH_SEMAPHORE_H

#include <sys/cdefs.h>
#include <mach/kern_return.h>
#include <mach/mach_types.h>
#include <mach/sync_policy.h>
#include <mach/clock_types.h>

__BEGIN_DECLS
kern_return_t semaphore_create(task_t task, semaphore_t *semaphore, sync_policy_t policy, int value);
kern_return_t semaphore_destroy(task_t task, semaphore_t semaphore);
kern_return_t semaphore_signal(semaphore_t semaphore);
kern_return_t semaphore_signal_all(semaphore_t semaphore);
kern_return_t semaphore_wait(semaphore_t semaphore);
kern_return_t semaphore_timedwait(semaphore_t semaphore, mach_timespec_t wait_time);
__END_DECLS

#endif
