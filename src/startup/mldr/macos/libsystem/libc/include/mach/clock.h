/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach clock.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_CLOCK_H
#define LS_MACH_CLOCK_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>
#include <mach/clock_types.h>

__BEGIN_DECLS
kern_return_t clock_get_time(clock_serv_t clock_serv, mach_timespec_t *cur_time);
kern_return_t clock_sleep_trap(mach_port_name_t clock_name, sleep_type_t sleep_type, int sleep_sec, int sleep_nsec, mach_timespec_t *wakeup_time);
__END_DECLS

#endif
