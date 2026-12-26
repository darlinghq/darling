/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_time.h for the private libSystem, written clean-room from public Darwin timebase API. */
#ifndef LS_MACH_TIME_H
#define LS_MACH_TIME_H

#include <sys/cdefs.h>
#include <stdint.h>
#include <mach/kern_return.h>
struct timespec;

struct mach_timebase_info {
	uint32_t numer;
	uint32_t denom;
};
typedef struct mach_timebase_info *mach_timebase_info_t;
typedef struct mach_timebase_info mach_timebase_info_data_t;

__BEGIN_DECLS
kern_return_t mach_timebase_info(mach_timebase_info_t info);
uint64_t mach_absolute_time(void);
uint64_t mach_approximate_time(void);
uint64_t mach_continuous_time(void);
uint64_t mach_continuous_approximate_time(void);
kern_return_t mach_wait_until(uint64_t deadline);
kern_return_t mach_get_times(uint64_t *absolute_time, uint64_t *continuous_time, struct timespec *tp);
__END_DECLS

#endif
