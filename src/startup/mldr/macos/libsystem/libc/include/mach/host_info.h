/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach host_info.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_HOST_INFO_H
#define LS_MACH_HOST_INFO_H

#include <mach/std_types.h>

typedef int host_flavor_t;
typedef integer_t *host_info_t;
#define HOST_BASIC_INFO 1

#pragma pack(push, 4)
struct host_basic_info {
	integer_t max_cpus;
	integer_t avail_cpus;
	natural_t memory_size;
	int cpu_type;
	int cpu_subtype;
	int cpu_threadtype;
	integer_t physical_cpu;
	integer_t physical_cpu_max;
	integer_t logical_cpu;
	integer_t logical_cpu_max;
	uint64_t max_mem;
};
#pragma pack(pop)
typedef struct host_basic_info host_basic_info_data_t;
#define HOST_BASIC_INFO_COUNT ((mach_msg_type_number_t)(sizeof(host_basic_info_data_t) / sizeof(integer_t)))

#endif
