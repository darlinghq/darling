/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX sys/time.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_SYS_TIME_H
#define LS_SYS_TIME_H

#include <sys/types.h>
#include <time.h>

struct timeval {
	time_t tv_sec;
	suseconds_t tv_usec;
};

struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};

struct itimerval {
	struct timeval it_interval;
	struct timeval it_value;
};

__BEGIN_DECLS
int gettimeofday(struct timeval *, void *);
int settimeofday(const struct timeval *, const struct timezone *);
__END_DECLS

#endif
