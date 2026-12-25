/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach clock_types.h for the private libSystem, written clean-room from public Mach clock ABI. */
#ifndef LS_MACH_CLOCK_TYPES_H
#define LS_MACH_CLOCK_TYPES_H

#include <stdint.h>

typedef int clock_id_t;
typedef int clock_flavor_t;
typedef int clock_res_t;
typedef int alarm_type_t;
typedef int sleep_type_t;

struct mach_timespec {
	unsigned int tv_sec;
	int tv_nsec;
};
typedef struct mach_timespec mach_timespec_t;

#define SYSTEM_CLOCK   0
#define CALENDAR_CLOCK 1
#define REALTIME_CLOCK 0

#define TIME_ABSOLUTE 0
#define TIME_RELATIVE 1

#define NSEC_PER_SEC  1000000000ULL
#define NSEC_PER_MSEC 1000000ULL
#define NSEC_PER_USEC 1000ULL
#define USEC_PER_SEC  1000000ULL

#endif
