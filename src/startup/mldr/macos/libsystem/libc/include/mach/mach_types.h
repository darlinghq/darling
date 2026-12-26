/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_types.h for the private libSystem, written clean-room from public Mach ABI. */
#ifndef LS_MACH_TYPES_H
#define LS_MACH_TYPES_H

#include <mach/std_types.h>
#include <mach/port.h>

typedef mach_port_t task_t;
typedef mach_port_t task_name_t;
typedef mach_port_t task_read_t;
typedef mach_port_t thread_t;
typedef mach_port_t thread_act_t;
typedef mach_port_t host_t;
typedef mach_port_t host_name_t;
typedef mach_port_t host_priv_t;
typedef mach_port_t vm_map_t;
typedef mach_port_t semaphore_t;
typedef mach_port_t clock_serv_t;
typedef mach_port_t ipc_space_t;
typedef mach_port_t ipc_voucher_t;
typedef mach_port_t mach_voucher_t;
#define MACH_VOUCHER_NULL ((mach_voucher_t)0)
typedef mach_port_t mem_entry_name_port_t;
typedef mach_port_t exception_handler_t;

#endif
