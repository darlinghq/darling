/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_interface.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_INTERFACE_H
#define LS_MACH_INTERFACE_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>
#include <mach/clock_types.h>

__BEGIN_DECLS
kern_return_t semaphore_create(task_t task, semaphore_t *semaphore, int policy, int value);
kern_return_t semaphore_destroy(task_t task, semaphore_t semaphore);
kern_return_t semaphore_signal(semaphore_t semaphore);
kern_return_t semaphore_signal_all(semaphore_t semaphore);
kern_return_t semaphore_wait(semaphore_t semaphore);
kern_return_t semaphore_timedwait(semaphore_t semaphore, mach_timespec_t wait_time);
kern_return_t task_get_special_port(task_t task, int which_port, mach_port_t *special_port);
kern_return_t task_set_special_port(task_t task, int which_port, mach_port_t special_port);
__END_DECLS

#define SYNC_POLICY_FIFO 0

#endif
