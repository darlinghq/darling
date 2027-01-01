/* SPDX-License-Identifier: GPL-3.0-only */
/* The check the tests use for the doorbells of a CREATE while guest and provider share a process. The real dh_bell_target_ok
 * (dh_pbell.h) also refuses a receive right in the same process, and these tests hold the receive rights themselves; the run with a
 * second process that holds them uses the real one. */
#ifndef VDEC_BELL_STAND_IN_H
#define VDEC_BELL_STAND_IN_H
#include <mach/mach.h>

extern int (*vdec_test_bell_ok)(mach_port_t);
static inline int bell_ok_in_process(mach_port_t p)
{
	natural_t type = 0;
	mach_vm_address_t addr = 0;
	mach_port_type_t ty = 0;
	return MACH_PORT_VALID(p) && !mach_port_type(mach_task_self(), p, &ty) && (ty & MACH_PORT_TYPE_SEND) &&
	    !mach_port_kobject(mach_task_self(), p, &type, &addr) && (type == 0 || type == (natural_t)~0u);
}

#endif
