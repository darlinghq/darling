/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_traps.h for the private libSystem, written clean-room matching libsystem_mach.c. */
#ifndef LS_MACH_TRAPS_H
#define LS_MACH_TRAPS_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>

#define SWITCH_OPTION_NONE           0
#define SWITCH_OPTION_DEPRESS        1
#define SWITCH_OPTION_WAIT           2
#define SWITCH_OPTION_OSLOCK_DEPRESS 4

enum thread_destruct_special_reply_port_rights {
	THREAD_SPECIAL_REPLY_PORT_ALL = 0,
	THREAD_SPECIAL_REPLY_PORT_RECEIVE_ONLY = 1,
	THREAD_SPECIAL_REPLY_PORT_SEND_ONLY = 2,
};

__BEGIN_DECLS
mach_port_t mach_task_self(void);
mach_port_t mach_thread_self(void);
mach_port_t mach_host_self(void);
mach_port_t mach_reply_port(void);
mach_port_t thread_get_special_reply_port(void);
kern_return_t thread_destruct_special_reply_port(mach_port_name_t reply_port,
	enum thread_destruct_special_reply_port_rights rights);
kern_return_t thread_switch(mach_port_name_t thread_name, int option, mach_msg_timeout_t option_time);
extern mach_port_t mach_task_self_;
#define mach_task_self() mach_task_self_ /* as in the SDK: the function adds a reference per call */
__END_DECLS

#endif
