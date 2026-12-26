/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_traps.h for the private libSystem, written clean-room matching libsystem_mach.c. */
#ifndef LS_MACH_TRAPS_H
#define LS_MACH_TRAPS_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>

__BEGIN_DECLS
mach_port_t mach_task_self(void);
mach_port_t mach_thread_self(void);
mach_port_t mach_host_self(void);
mach_port_t mach_reply_port(void);
extern mach_port_t mach_task_self_;
__END_DECLS

#endif
